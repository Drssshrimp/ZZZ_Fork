# 阶段三专项优化设计（V2 修订版）：角色阴影捕捉系统（ShadowCapture）

> **关联文档**：[TODO.md](./TODO.md) · [Performance_Analysis.md](./Performance_Analysis.md) · [AI_Technical_Reference.md](./AI_Technical_Reference.md)
> **分支**：`CharacterRendering`
> **状态**：V2 方案已完成蓝图改造、双关卡实例同步与 PIE 运行时回归验证（待开发者实机目视与 `stat` 帧耗时截图归档）
> **版本说明**：本修订版基于 UE 5.8 渲染器源码（`SceneCaptureRendering.cpp`、`SceneRendering.cpp`、`SceneTextures.cpp`、`SceneCapturePixelShader.usf`）与项目资产（`BP_ZZZLightDriver`、`AC_ZZZShadowTarget`、`MF_ZZZ_SampleShadowMap`、`MF_ZZZ_SampleShadowCascade`、`MF_ZZZ_FaceExtShadow`、`MF_ZZZ_RimShadowGate`）的全链路交叉核验，修正了 V1 方案中的 8 项底层盲区与几何/时序缺陷。

---

## 一、优化目标与硬性约束

本阶段围绕 `BP_ZZZLightDriver` 驱动的角色双级联阴影捕捉系统展开性能优化与多角色适配，必须同时满足以下硬性约束：

1. **不影响角色正常表现**：保证角色自阴影、角色间相互投影以及场景环境向角色投影的完整性与正确性。
2. **不干扰现有着色器材质**：**零修改** `M_ZZZ_Universal`、`M_ZZZ_Hair`、`M_ZZZ_Face`、`M_ZZZ_Outline` 及全部 21 个 `MF_ZZZ_*` 材质函数，保持现有 `MPC_ZZZGlobal` 参数契约与双 RenderTarget（`RT_CharShadowMap`、`RT_SceneShadowMap`）不变。
3. **不降低近景焦点角色阴影品质**：焦点角色在单人近景态继续保持 `0.25 cm/texel` 高精度（`Cascade0OrthoWidth = 512`, `Cascade0TexSize = 2048`）及 `ComputeSnappedCamPos` 的 Texel Snapping 防抖稳定性。
4. **支持多角色同时在场**：多角色并排展示或同屏战斗时，各自渲染互不干扰，不出现局部角色全亮失影、“黑身亮脸”割裂、级联边缘硬切或抢夺焦点导致的闪烁。

---

## 二、过往方案（V1）复盘审视与底层根因修正

经逐行核对 UE 5.8 渲染源码与项目资产真实配置，V1 方案存在 **8 项核心缺陷或盲区**，汇总如下：

| # | 问题类别 | V1 原设计假设 / 做法 | 源码与资产交叉核验结论 | V2 修正方向 |
| :-: | :--- | :--- | :--- | :--- |
| 1 | **引擎管线盲区**（`Base pass drawing: CallCount = 3`） | 认为关闭 `ShowFlagSettings` 后即为纯深度渲染，仅靠 `ShowOnlyList` 减负 | `SceneRendering.cpp:248` 中 `GSceneCaptureDepthPrepassOptimization` 默认为 `0`；`bRenderInMainRenderer = false` 时 `SCS_SceneDepth` 仍走 `ERendererOutput::FinalSceneColor`，每帧在 `2048²` 与 `1024²` 下完整重跑主材质 `BasePass`（`M_ZZZ_Universal` 1,620 PS / `M_ZZZ_Hair` 1,501 PS / `M_ZZZ_Face` 1,290 PS）与 Substrate GBuffer，最后仅拷出深度并丢弃颜色。且当前 `bExcludeFromSceneTextureExtents = false`，在编辑器强制 `Grow` 策略（`SceneTextures.cpp:253`）下，`2048×2048` 捕获会把全局 `SceneTextures` 缓冲池高度从主视口 `1538×887` 永久撑大至 `2048`，加剧 VRAM 压力（实测已占 `87%`） | 开启原生 Custom Render Pass（CRP）纯深度铁三角：`bRenderInMainRenderer = true`、`bExcludeFromSceneTextureExtents = true`、`bMainViewFamily = true`、`bUseRayTracingIfEnabled = false` |
| 2 | **球形空间裁剪几何 Bug** | 按球形半径 `Cascade0OrthoWidth * 0.85 + 边距`（约 `535 cm`）筛选 Near 静态网格 | 忽略了平行光阴影投射体是沿 `MainLightDir` 上溯 `Cascade0BackDist = 2200 cm` 的斜向正交棱柱。低角度斜阳下 `1000+ cm` 外的高墙/屋檐/树冠不在球内会被剔除，而主角处 `nearWeight = 1.0` 完全覆盖 Far 级联，导致建筑对主角的投影凭空消失 | 改用**光空间正交棱柱（Light-Space Ortho Slab / OBB）相交测试**，并补充下行光纯地板高度剪枝 |
| 3 | **`MaxViewDistanceOverride` 过窄引发晴空死黑** | 将 `MaxViewDistanceOverride` 设为 `2600~3000 cm`（Near）与 `5000~5500 cm`（Far） | `SceneCaptureRendering.cpp:1272` 将其直接作为正交 `OrthoFarPlane`；`SceneCapturePixelShader.usf:51` 对空背景像素（`DeviceZ = 0`）输出 `CalcSceneDepth = OrthoFarPlane`（`> 0`，不会触发 `MF_ZZZ_SampleShadowMap` 中 `closestDepth <= 0.0 ? 1.0` 的保护）。一旦背光侧或下坡处角色的 `currentDepth > OrthoFarPlane`，自身深度被远裁剪面削掉且 `closestDepth (OrthoFarPlane) < currentDepth`，会在无遮挡晴空下出现 100% 死黑伪影 | 大幅放宽安全远平面：Near `MaxViewDistanceOverride = 6000 cm`（`+3800 cm` 余量），Far `MaxViewDistanceOverride = 12000 cm`（`+8500 cm` 余量），在 `RTF_R32f` 下仍保留亚毫米精度 |
| 4 | **`M_ZZZ_Face` 单级联盲区** | 锚点锁单人，假设框外同屏角色可由 Far 级联兜底 | `MF_ZZZ_FaceExtShadow` **仅采样单张 `RT_CharShadowMap`（Near）**，无 Far 级联兜底，UV 越出 `[0,1]` 直接返回 `1.0`。在 `L_ZZZRenderTest`（三角色跨度 `400 cm`）镜头拉近一侧角色时，另一侧同屏角色会出现“身体有环境/武器阴影而脸部全亮失影”的割裂 | 改用**视锥可见群组加权包围**，在安全上限内将同屏近邻角色纳入 Near 级联，保护面部外部阴影一致性 |
| 5 | **连续平滑缩放 `OrthoWidth` 击穿防抖** | 将 `Cascade0OrthoWidth` 平滑连续插值放宽至 `768 cm` | `ComputeSnappedCamPos` 依赖恒定的 `TexelSize = OrthoWidth / TexSize` 对齐世界网格。连续缩放会导致纹素步长与网格相位每帧呼吸变化，引发近景自阴影边缘剧烈闪烁（Shadow Swimming） | 改为**离散阶梯档位量化** `{512, 640, 768}`（可选 `896`）配合**快扩慢缩迟滞死区（Hysteresis）** |
| 6 | **`CaptureScene()` 同步风暴与 TickGroup 倒挂** | 按帧间隔显式调用 `ShadowCapture_Far.CaptureScene()` | `SceneCaptureComponent.cpp:866` 中 `CaptureScene()` 每次调用都在 GameThread 强制执行同步 `World->SendAllEndOfFrameUpdates()`，在 `bRenderInMainRenderer = true` 下非渲染帧重复调用会向 `CustomRenderPassRendererInputs` 队列堆积重复 Pass；且 `BP_ZZZLightDriver` Actor Tick 位于 `TG_PostUpdateWork`，晚于组件 `TG_DuringPhysics`，动态开关 `bCaptureEveryFrame` 会产生 1 帧矩阵撕裂 | 改为 **`bCaptureEveryFrame = false` + `bCaptureOnMovement = true`**，通过条件触发 `SetWorldLocationAndRotation`（静止需刷新时加 `±0.001 cm` 微扰）零阻塞走 `CaptureSceneDeferred()` |
| 7 | **`ShowOnlyActors` 粗粒度污染** | 直接把角色与静态环境 Actor 放入 `ShowOnlyActors` | `SceneCaptureRendering.cpp:664` 对 `ShowOnlyActors` 会收录 Actor 下全部 `UPrimitiveComponent`，而相机 `DepthPass` 不检查 `CastShadow` 属性。复合 Actor 中 `CastShadow = false` 的不透明辅助体或背景壳体一旦混入，会直接挡死阴影相机 | 全面切换为组件级 **`ShowOnlyComponents`**（`ShowOnlyComponent` / `RemoveShowOnlyComponent` / `ClearShowOnlyComponents`），逐组件严格校验 `CastShadow` |
| 8 | **`AC_ZZZShadowTarget` 零引用导致漏影** | 仅靠 `AC_ZZZShadowTarget` 注册 + `BeginPlay` 单次扫描 | 全工程引用核查证实 `AC_ZZZShadowTarget` 与 `E_ZZZShadowMultiCharMode` 当前均为 **`0` 引用**（`BP_ZZZCharacterBase`、`BP_ZZZThirdPerson`、`BP_Miyabi` 均未挂载）。仅靠该组件与初始扫描，会导致战斗中途动态 Spawn 的角色/敌人/独立武器 Actor 漏入白名单而全亮失影 | 由 `BP_ZZZLightDriver` 自闭环监听：`BeginPlay` 扫描 + 世界 `OnActorSpawned` 事件 + `0.5 s` 低频弱引用清理与增量兜底；`AC_ZZZShadowTarget` 收敛为可选元数据覆盖组件 |

---

## 三、V2 核心架构设计（四层协同，零材质 / 零 C++ / 零 `.ini` 改动）

### 层级 1：原生 Custom Render Pass（CRP）纯深度管线切换

在 `BP_ZZZLightDriver` 的 `ShadowCapture` 与 `ShadowCapture_Far` 上同步配置以下关键属性，彻底消除重复 `BasePass` 与 GBuffer 显存膨胀：

1. **原生 CRP 铁三角配置**
   - **`bRenderInMainRenderer = true`**：将 `SCS_SceneDepth` 切换至 `FSceneCapturePass` 的 `ERenderMode::DepthPass`（仅运行 `RenderPrepassAndVelocity` Position-Only 深度通道，0 条材质 PS 指令，0 GBuffer/Substrate 开销）。在项目 `r.Shadow.Virtual.Enable=1` 默认的 `EarlyZPassMode`（`DDM_AllOpaque` / `DDM_AllOpaqueNoVelocity`）下，100% 覆盖静态与动态骨骼网格深度，同时天然 100% 剔除 4 槽 `BLEND_TRANSLUCENT` 的 `M_ZZZ_Outline` 描边蒙皮提交。预期 `Base pass drawing` 与 `Translucency drawing` 的 `CallCount` 从 **`3` 降至 `1`**。
   - **`bExcludeFromSceneTextureExtents = true`**：为 CRP 分配独立轻量的 RDG Depth 纹理，绝不将主视口 `1538×887` 的 GBuffer / Substrate 纹理池撑大至 `2048×2048`，也不污染编辑器 `Grow` 历史尺寸。
   - **`bMainViewFamily = true`**：严格限定仅由主视口 `bIsMainViewFamily` 消费，防止编辑器缩略图或辅助视口抢消费。
   - **`bUseRayTracingIfEnabled = false`**：显式阻断捕获视图光追加速结构/查询开销。
2. **安全 `MaxViewDistanceOverride`（`OrthoFarPlane`）设定**
   - `ShadowCapture`（Near，`Cascade0BackDist = 2200`）：设为 **`6000 cm`**（预留 `+3800 cm` 背光与高低落差安全余量）。
   - `ShadowCapture_Far`（Far，`Cascade1BackDist = 3500`）：设为 **`12000 cm`**（预留 `+8500 cm` 背光与地形落差安全余量）。
   - 在 `RTF_R32f`（23-bit 尾数）下深度精度仍达亚毫米级，彻底消除空背景像素输出 `OrthoFarPlane` 导致的远平面削顶与晴空死黑断层。
3. **精简 `ShowFlagSettings`**
   - 保持关闭 `Atmosphere`、`Fog`、`PostProcessing`、`Translucency`、`Particles`、`VolumetricFog`、`DynamicShadows`、`Bloom`、`EyeAdaptation`、`MotionBlur`、`AmbientOcclusion`、`LumenGlobalIllumination`、`LumenReflections`，并额外关闭 `BSP`、`Decals`、`TemporalAA`、`TextRender`。

---

### 层级 2：组件级精确白名单（`ShowOnlyComponents`）与光空间正交棱柱裁剪

将 `ShadowCapture` 与 `ShadowCapture_Far` 的 `PrimitiveRenderMode` 切换为 `PRM_UseShowOnlyList`，**全面弃用 `ShowOnlyActors`**，统一使用组件级 API（`ShowOnlyComponent` / `RemoveShowOnlyComponent` / `ClearShowOnlyComponents`）：

1. **零侵入动态角色池（自闭环管理）**
   - `BP_ZZZLightDriver` 在 `BeginPlay` 执行初始扫描，并绑定世界 `OnActorSpawned` 事件监听，辅以 `0.5 s` 低频定时器清理失效弱引用并做增量兜底。
   - 自动收录所有拥有 `SkeletalMeshComponent`（及挂载其上的可见武器子组件）且满足 `CastShadow == true && !bHiddenInGame && IsVisible()`、无 `NoZZZShadowCaster` Tag 的图元组件，**无需修改 `BP_Miyabi` 等战斗蓝图**即可自动覆盖动态生成的角色、敌人与武器。
   - 所有有效动态角色组件常驻加入 `ShadowCapture` 与 `ShadowCapture_Far` 的 `ShowOnlyComponents`。

2. **静态环境投影池与下行光纯地板剪枝（Floor Receiver Pruning）**
   - 初始化时扫描关卡内静态网格 / 地形组件，仅保留满足 `CastShadow == true && !bHiddenInGame && IsVisible()`、无 `NoZZZShadowCaster` Tag、且包围球半径 `<= MaxEnvCasterBoundsRadius`（默认 `15000 cm`，自动过滤超大天空球或远景背景壳；支持 `ForceZZZShadowCaster` Tag 显式放行）的静态组件。
   - **下行光纯地板剪枝**：由于环境地面自身通过 `DirectionalLight` 原生 VSM 接收阴影、不采样 `RT_*ShadowMap`，当主光向下照射（`MainLightDir.Z > 0.05`）时，任何最高点满足 `CasterBoxMax.Z <= MinActiveCharFootZ + 5.0 cm` 的纯底层水平地板（如 `StaticMeshActor_0`）在几何光学上不可能遮挡上方角色。
     - 该类纯地板组件自动跳过加入 `ShadowCapture`（可选在无高差测试关中同样从 `ShadowCapture_Far` 剔除）；一旦角色跳落至更低平台使 `MinActiveCharFootZ` 下降，则自动重触发刷新并恢复收录。
     - 零手动 Tag 立省 `2048²` 全屏地板深度光栅化并消除脚底接触深度噪声；当 `MainLightDir.Z <= 0.05`（仰射/水平戏剧光）或组件所属 Actor 打有 `ForceZZZShadowCaster` Tag 时自动关闭剪枝。

3. **Near 光空间正交棱柱（Light-Space Ortho Slab / OBB）裁剪**
   - 仅当 **Near 锚点累计位移 `> 100 cm`**、**主光方向变化 `> 0.5°`**、**离散 `NearOrthoWidth` 档位变化** 或 **场景池增删** 时刷新一次，常规帧 **0 遍历开销**。
   - 设静态组件世界 AABB 为 `(Origin, Extent)`，`D = Origin - NearAnchorPos`，在阴影相机正交基 `(CamRight, CamUp, CamForward)` 下的投影半径为：
     - `rRight = dot(Extent, abs(CamRight))`
     - `rUp = dot(Extent, abs(CamUp))`
     - `rFwd = dot(Extent, abs(CamForward))`
     - `HalfW = 0.5 * CurrentNearOrthoWidth + NearCullMarginXY`（`NearCullMarginXY = 150 cm`，覆盖移动阈值缓冲）
   - 相交判定条件（全部满足则收录进 `ShadowCapture.ShowOnlyComponents`）：
     - `abs(dot(D, CamRight)) <= HalfW + rRight`
     - `abs(dot(D, CamUp)) <= HalfW + rUp`
     - `-Cascade0BackDist - rFwd <= dot(D, CamForward) <= NearReceiverDepthHalf + rFwd`（`NearReceiverDepthHalf = max(HalfW, 600 cm)`）
   - 该判定在数学上 100% 捕获沿任意低角度斜阳从 `2200 cm` 外投向主角的高墙、屋檐与树冠，同时剔除一切侧方与背光侧无关建筑。

---

### 层级 3：基于 `bCaptureOnMovement` 的零阻塞 Far 分频与严格同帧矩阵锁

1. **Near 保持高响应**
   - `ShadowCapture`（Near）保持 `bCaptureEveryFrame = true`，确保焦点与同屏近景角色的动作阴影 60+ fps 零延迟、零撕裂。

2. **Far 零阻塞延迟分频机制**
   - 将 `ShadowCapture_Far` 设为 **`bCaptureEveryFrame = false`**、**`bCaptureOnMovement = true`**，并关闭组件 Tick（`PrimaryComponentTick.bStartWithTickEnabled = false`），彻底规避 `CaptureScene()` 的 `SendAllEndOfFrameUpdates` 同步风暴与 TickGroup 倒挂问题。
   - 在 `BP_ZZZLightDriver:UpdateLightMPC`（`TG_PostUpdateWork`）中计算 `bShouldRefreshFar`：满足以下任一条件即为 `true`：
     - `FrameCounter % FarUpdateInterval == 0`（默认 `FarUpdateInterval = 2` 隔帧；纯静态大场景可调至 `3~4`）；
     - 主光旋转 / 强度发生变更；
     - 首帧初始化或 `bForceRefreshFar == true`；
     - Far 锚点位移跨过半纹素阈值。
   - **当 `bShouldRefreshFar == false` 时**：**完全跳过** `ShadowCapture_Far->SetWorldLocationAndRotation` **及** `MPC_ZZZGlobal` 中 `FarShadowCam*` 的写入。由于组件渲染变换未脏，`SendRenderTransform_Concurrent` 不会触发捕获，本帧 Far 零 CPU/GPU 成本且矩阵与 `RT_SceneShadowMap` 100% 锁死匹配。
   - **当 `bShouldRefreshFar == true` 时**：计算 `SnappedFarCamPos`；若与上次捕获坐标完全重合（距离 `< 1e-3 cm`，但远景内有移动角色需刷新深度），则在 `CamForward` 轴叠加交替微扰 `±0.001 cm`（仅为 `1.95 cm` 纹素与 `DepthBias` 的千分之一，视觉零影响但保证触发 `MarkRenderTransformDirty()`），调用 `SetWorldLocationAndRotation` 并**紧接着同帧更新 `MPC_ZZZGlobal` 的 `FarShadowCam*`**。帧末引擎自动通过 `SendRenderTransform_Concurrent -> CaptureSceneDeferred()` 将其排入同一帧主渲染器 CRP 队列，实现 100% 同帧严格同步。

3. **编辑态同步**
   - `UserConstructionScript` 与 `EditorTickSync` 置 `bForceRefreshFar = true` 调用同一套 `UpdateLightMPC`，旋转主光或移动 `EditorAnchorActor` 时通过同一 `bCaptureOnMovement -> CaptureSceneDeferred()` 链路自动刷新，全程不调用同步 `CaptureScene()`。

---

### 层级 4：视锥感知多角色焦点选择 + 离散阶梯弹性 Near 包围

1. **活跃相机焦点选择（Camera-Aware Focus Selection）**
   - 运行态通过 `PlayerCameraManager` 获取相机位置 `CamLoc` 与视线 `CamDir`（编辑态依次回退至 `EditorAnchorActor`、`PlayerPawn(0)`、`Self`）。
   - 对每个允许聚焦（`bCanBeNearFocus = true`）的候选角色，综合玩家主控 Pawn 身份加成、距相机距离及视线夹角评分，选出 `PrimaryFocusActor`（战斗时稳定锁定主控角色；`L_ZZZRenderTest` 检视镜头靠近任意展示角色即平滑切换主焦点）。

2. **视锥可见群组加权包围（解决 `M_ZZZ_Face` 单级联无 Far 兜底）**
   - 筛选满足 `WasRecentlyRendered(0.1s)` 且距 `PrimaryFocusActor` 光空间平面距离在可包入上限内（使所需包围框宽度 `<= MaxNearOrthoWidth`）的同屏近邻角色。
   - **单人近景态**：若无符合条件的近邻角色，锚点直接取 `PrimaryFocusActor + (0, 0, 90)`，档位取 **`512 cm`**（`0.25 cm/texel`）。
   - **多人同框态**：若存在近邻角色（如 `L_ZZZRenderTest` 三角色并排跨度 `400 cm`），在光空间 `(CamRight, CamUp)` 平面计算包含 `PrimaryFocusActor` 与可包入近邻角色（各自扩充阴影包围半径 `CharShadowRadius = 85 cm`）的最小二维包围框，取包围框中心作为 `NearAnchorPos`，并施加**焦点安全区钳制**（强制 `PrimaryFocusActor` 及其自身半径始终落在 Near UV `[0.12, 0.88]` 内，防止远处同伴拉扯导致主焦点越界或靠近边缘）。三人 `400 cm` 跨度 + 两侧 `2 × 85 cm = 570 cm`，轻松落入 `640 cm` 或 `768 cm` 档位，**三人面部外部阴影（`M_ZZZ_Face`）与高精度身体阴影同时完整保留**。

3. **离散阶梯档位量化 + 迟滞死区（保护 Texel Snapping 零闪烁）**
   - **严禁连续插值 `OrthoWidth`**，仅使用离散阶梯档位：`{512.0, 640.0, 768.0}`（可选上限档 `896.0`），对应纹素精度依次为 `0.25 / 0.3125 / 0.375 / 0.4375 cm/texel`，均远高于 Far 的 `1.95 cm/texel`。
   - **快扩慢缩迟滞（Hysteresis）**：
     - 当 `RequiredWidth > CurrentTierWidth` 时**立即升档**（防止角色切入瞬间面部或边缘裁切）；
     - 当 `RequiredWidth < LowerTierWidth - HysteresisMargin`（`HysteresisMargin = 60 cm`）且连续稳定维持 `TierDownCooldown = 0.5 s` 后才**降回小档**。
   - 在档位保持期间 `OrthoWidth` 为绝对常数，`ComputeSnappedCamPos` 的纹素对齐防抖 100% 稳定无闪烁。

4. **附属收敛：`AC_ZZZShadowTarget` 职责净化**
   - 定位调整为**可选的角色阴影元数据覆盖组件**：普通角色无需挂载即可由 `BP_ZZZLightDriver` 自动管理；仅特殊体型 Boss 或剧情特写道具需定制 `bCanBeNearFocus`、`ShadowBoundsRadius`、`bAlwaysIncludeInNear` 时按需挂载。
   - 彻底停用 `UpdatePerCharacterShadow` 中动态创建 `PerCharRenderTarget`、`CreateDynamicMaterialInstance`（`PerCharMIDs`）及无材质读取的 `SetCustomPrimitiveData*` 逻辑；默认 `bAutoNotifyOnTick = false`、`PrimaryComponentTick.bStartWithTickEnabled = false`。

---

## 四、实施清单与协同红线

### 待实施改动范围（仅在获得确认后执行）
- `Content/Characters/BluePrint/BP_ZZZLightDriver.uasset`：
  - 配置 `ShadowCapture` 与 `ShadowCapture_Far` 的原生 CRP 纯深度铁三角（`bRenderInMainRenderer = true`、`bExcludeFromSceneTextureExtents = true`、`bMainViewFamily = true`、`bUseRayTracingIfEnabled = false`）、安全 `MaxViewDistanceOverride`（`6000 / 12000`）与 `PRM_UseShowOnlyList`。
  - 实现动态角色池自闭环管理（`BeginPlay` + `OnActorSpawned` + `0.5 s` 低频清理兜底）、静态环境池与下行光纯地板剪枝、光空间正交棱柱 OBB 裁剪及组件级 `ShowOnlyComponents` 同步。
  - 实现基于 `bCaptureOnMovement = true` 的零阻塞 Far 分频（`FarUpdateInterval = 2` + `±0.001 cm` 微扰 + 同帧矩阵锁）。
  - 实现视锥感知多角色焦点选择、群组包围与离散阶梯迟滞档位 `{512, 640, 768}`（可选 `896`）。
- `Content/Characters/BluePrint/AC_ZZZShadowTarget.uasset`：收敛为可选元数据覆盖组件，停用每角色 RT / MID / `CustomPrimitiveData` 重型逻辑，默认关闭 Tick。
- 已加载关卡实例（如 `L_ZZZRenderTest`）：在编译 `BP_ZZZLightDriver` 后对实例执行 `Reset to Default`，防止旧实例残留零值覆盖 CDO 默认值。

### 绝对红线（Zero-Touch）
- 不修改 `Source/**`、`Config/**`、`Content/Input/**`、`Content/Blueprints/ABP/**`、`Content/Blueprints/Characters/BP_Miyabi.uasset`、`SK_*_Full_Skeleton`、`SK_*_Full_PhysicsAsset`。
- 不修改 `M_ZZZ_Universal`、`M_ZZZ_Hair`、`M_ZZZ_Face`、`M_ZZZ_Outline` 及全部 21 个 `MF_ZZZ_*`。

---

## 五、量化实机验收标准

### 1. 性能与显存验收（`L_ZZZRenderTest` 与 `BasicLevel` PIE 实测）
- **`stat scenerendering`**：**`Base pass drawing` 与 `Translucency drawing` 的 `CallCount` 由 `3` 降至 `1`**（核心硬指标，验证 CRP `DepthPass` 生效）；`ShadowCapture` / `ShadowCapture_Far` 仅出现在 `CustomRenderPasses` 下的 `PrePass` 中，提交图元数显著下降。
- **`stat unit` / `stat gpu`**：记录优化前后 `GPU Time`、`Depth drawing` 及 `CustomRenderPasses` 耗时对比，并补充进 `Performance_Analysis.md`。
- **显存防膨胀校验**：运行 `r.SceneCapture.DumpMemory` 或对比 `stat unit` VRAM，确认开启 `bExcludeFromSceneTextureExtents` 后主视口 `SceneTextures` 未被 `2048×2048` 撑大。

### 2. 画质与边界场景验收
1. **单角色特写防抖**：缓慢平移角色与旋转镜头，近景 `512` 档自阴影锐度 `0.25 cm/texel` 无退化、无纹素呼吸闪烁（Shadow Swimming）。
2. **多角色同框与面部外部阴影（`M_ZZZ_Face` 专项）**：在 `L_ZZZRenderTest` 三角色（跨度 `400 cm`）同屏并在斜前方放置遮挡物（或观察手臂/武器对脸部投影），检视镜头无论看中间还是拉近左/右侧角色，同屏角色均无“身体在阴影中而脸部全亮失影”的断层，档位切换干脆无反复横跳。
3. **低角度斜阳高处建筑投影专项**：将 `BP_ZZZLightDriver` Pitch 调至 `-20°`，在距角色水平 `1000~1500 cm` 处放置高柱/墙体使其影子斜投至角色身上，验证光空间正交棱柱裁剪下角色完整接收高处远距建筑阴影。
4. **背光远距与高低落差专项**：将角色置于焦点背光侧 `600~1500 cm` 及低处区域，验证 `MaxViewDistanceOverride = 6000 / 12000` 下无远平面削顶与“晴空死黑”伪影。
5. **分频运动防抽搐专项**：在 `FarUpdateInterval = 2` 下快速移动角色并旋转相机，验证远景阴影无 1 帧矩阵错位抽搐。
6. **回归校验**：日志零 Error/Fatal，旧路径 `/Game/Characters/(Miyabi|Lycaon|Soukaku)/` 二进制扫描计数为 `0`。

---

## 六、实施与 PIE 运行时回归记录（2027-01-02）

### 1. 已完成资产改动（红线零越界）
- `Content/Characters/BluePrint/BP_ZZZLightDriver.uasset`：
  - 两个 SCS 组件模板已配置原生 CRP 纯深度铁三角：`bRenderInMainRenderer=true`、`bExcludeFromSceneTextureExtents=true`、`bMainViewFamily=true`、`bUseRayTracingIfEnabled=false`、`PRM_UseShowOnlyList`、安全远平面 `6000 / 12000`、`Far` 关闭 `bCaptureEveryFrame` 并开启 `bCaptureOnMovement`、关闭 17 项无关 `ShowFlagSettings`。
  - 已新增配置/运行态变量与 `RegisterShadowTarget`、`UnregisterShadowTarget`、`AddCharActorToPool`、`CollectShadowPools`、`ComputeFocusAndNearFraming`、`RebuildShadowShowOnlyLists`、`RefreshDynamicShadowPool` 函数，并完成 `UpdateLightMPC`、`UserConstructionScript`、`EditorTickSync`、`EventGraph` 改造与编译保存。
- `Content/Characters/BluePrint/AC_ZZZShadowTarget.uasset`：
  - 新增 `bCanBeNearFocus`、`bAlwaysIncludeInNear`、`ShadowBoundsRadius` 元数据，停用 Tick 与 `UpdatePerCharacterShadow` 重型逻辑，`EventGraph` 改为 `BeginPlay / EndPlay` 注册/注销。
- `Content/Maps/ZZZRenderTest/L_ZZZRenderTest.umap`、`Content/BasicLevel.umap`：
  - 已同步 `ShadowCapture` / `ShadowCapture_Far` 全部 CRP、安全远平面、白名单与分频字段，并保留各自原有 Transform 与主光色/强度。

### 2. PIE 运行时验证结果
- **`L_ZZZRenderTest` PIE**：`bIsPlaying=true`、`bHasCollectedStaticPool=true`、`bHasCapturedFarOnce=true`、`farFrameCounter=12`、`currentNearTierWidth=640`（三人同屏精准自动升档至离散 `640` 档），自动收录 4 个角色 Actor 与 4 个骨骼组件及 2 个静态环境组件，脏标记均清零。
- **`BasicLevel` PIE**：`bIsPlaying=true`、`bHasCollectedStaticPool=true`、`bHasCapturedFarOnce=true`、`farFrameCounter=12`、`currentNearTierWidth=640`，零挂载 `AC_ZZZShadowTarget` 自动收录 `DummyEnemy_C_1` 与 `BP_Miyabi_C_0` 及其 `CharacterMesh0`。
- **红线与日志**：`git status --short` 仅含上述 4 个资产与本文档；无 `LogRenderer: Error` / `Blueprint Runtime Error` / `Accessed None`；本次改动范围旧路径扫描命中 `0`（注：`Content/Animation/Lycaon/Materials/M_Lycaon_*.uasset` 有 4 个未触碰历史资产命中）。
- **待人工确认项**：请在编辑器内按 Play 目视检查阴影锐度、三人面部阴影及斜阳建筑投影，并通过 `stat scenerendering`（确认 `Base pass drawing` / `Translucency drawing` `CallCount` 降至 `1`）与 `stat gpu` 截图归档至 `Performance_Analysis.md`。
- **已知备注**：`BP_ZZZLightDriver` 编译期 MCP 输出有一条 `尝试读取非UClass中的(real)属性PrimaryFocus，结果为无` 的提示（`PrimaryFocus` 节点实测为合法 `Actor 对象引用`，PIE 运行时功能正常）；`BasicLevel` 日志存在既有战斗 C++ `ACharacterBase::GrantAbilities()` / `GameplayTagsManager.cpp` 的无关 Ensure，未作修改。
