# ZZZ_Fork 角色卡通渲染系统 — AI 技术对照文档

> 本文档面向 AI Agent 与技术美术/程序开发者，提供 `CharacterRendering` 分支的精确资产路径、参数规范、架构边界、关键蓝图逻辑与已知坑点。所有路径、数量与配置均基于项目实测结果。
> 实机 PIE 性能数据、瓶颈拆解与后续优化路线图见 [`Performance_Analysis.md`](./Performance_Analysis.md)。

---

## 1. 项目环境与协作边界（红线清单）

| 项目项 | 值 |
| :--- | :--- |
| 引擎版本 | Unreal Engine **5.8+**（`r.Substrate=True`，`r.Substrate.ProjectGBufferFormat=0`） |
| 工程路径 | `F:\UE\Unreal Projects\test\ZZZ_Fork\ZZZ_Fork.uproject` |
| Git 分支 | `CharacterRendering`（基于 `main` 提交 `806366f`，PR #1 已于 `2026-12-30` 合并进 `origin/main`，后续渲染更新继续在 `CharacterRendering` 提交推送） |
| Git Remote | `origin` = `https://github.com/Drssshrimp/ZZZ_Fork.git` |
| 主工作区约定 | **后续所有工作均在 `ZZZ_Fork` 进行，不再回同步旧工程 `T1`** |
| 文档目录 | `Docs/CharacterRendering/` |

### 严禁修改的协作者核心资产（Zero-Touch Redline）

在进行渲染调试、脚本自动化或迁移操作时，**绝对不要修改、重导或覆盖**以下路径：

- `Source/**`（C++ 战斗与框架源码）
- `Config/**`（尤其是 `Config/DefaultEngine.ini`，临时 CoreRedirects 仅允许通过命令行 `-ini:` 传入）
- `Content/BP_ZZZBasicGameMode.uasset`
- `Content/Blueprints/ABP/**`（如 `ABP_MiyabiLocomotion`）
- `Content/GA/**`、`Content/TimelineRule/**`
- `Content/Input/**`（含 `IMC_Default`、`IMC_MouseLook`、`IA_*`）
- `Content/Animation/**/SK_*_Full_Skeleton.uasset`（包含战斗用 `Weapon_Base` / `Weapon_Tip` Socket）
- `Content/Animation/**/SK_*_Full_PhysicsAsset.uasset`
- `Content/Animation/**/Montage/**`

> **已按用户要求完成的战斗侧渲染适配（仅限渲染接入，零战斗逻辑改动）**：
> - `Content/Blueprints/Characters/BP_Miyabi.uasset`：已挂载 `AC_ZZZHeadDriver`（组件名 `ZZZHeadDriver`）并编译保存。
> - `Content/BasicLevel.umap`：已新增 `PP_Global`（手动曝光 `EV100=0.0`、`MotionBlurAmount=0.0`、关闭 `Lumen GI` 与 `Lumen Reflections`）、移除 `VolumetricCloud_0`、`SkyLight_0` 设 `Intensity=0.6` 且 `bRealTimeCapture=false`、`BP_ZZZLightDriver_C_4` 归零 `Roll`（`Pitch=-35, Yaw=42, Roll=0`）并对齐暖白主光色 `(1.0, 0.973324, 0.901042, 1.0)`。

---

## 2. 完整资产架构与路径索引

### 2.1 主材质与全局数据（`/Game/Characters/Mat/`）

| 资产路径 | 表达式统计 / 说明 |
| :--- | :--- |
| `/Game/Characters/Mat/M_ZZZ_Universal` | 通用身体/武器主材质；保留 `Auto1` 原版 **19 个折叠子图（`Composite_0..22` / 38 个 `PinBase`）**。已清理导致崩溃的 14 条非法跨子图连线并补回 `MF_ZZZ_AdditionalLights` + `ZZZ Combine Additional Lights` 分支；同步修正了低亮度下非金属高光（`Multiply_6` 改接 `Multiply_4 = MainLightColor * MainLightIntensity`）、金属高光（`Multiply_52` 乘入 `MainLightIntensity`）、金属 MatCap 底色（`LinearInterpolate_6.A` 接入 `Max(0.15, Lerp(1.0, MainLightIntensity, 0.75))`）与边缘光 Rim（`Add_18.B` 乘入 `Max(0.2, MainLightIntensity) * Lerp(1.0, MainLightColor.RGB, 0.5)`）对主光强度的响应。 |
| `/Game/Characters/Mat/M_ZZZ_Face` | 面部 SDF 阴影主材质；`171` 表达式（`0` Composite） |
| `/Game/Characters/Mat/M_ZZZ_Hair` | 头发各向异性 / MatCap / SpecMask 主材质；已修复金属高光 `Multiply_16`（为 `LinearInterpolate_8` 分支乘入 `MainLightIntensity`，与非金属高光对齐） |
| `/Game/Characters/Mat/M_ZZZ_Outline` | 背面挤出描边主材质（配合 `OverlayMaterial` 使用）；`66` 表达式（`0` Composite） |
| `/Game/Characters/Mat/BlackMask` | 默认黑遮罩贴图 |
| `/Game/Characters/Mat/WhiteMask` | 默认白遮罩贴图 |
| `/Game/Characters/Mat/Data/MPC_ZZZGlobal` | 全局材质参数集合（光照方向、颜色、阴影开关等） |
| `/Game/Characters/Mat/Data/RT_CharShadowMap` | 角色近景阴影 RenderTarget |
| `/Game/Characters/Mat/Data/RT_SceneShadowMap` | 场景远景阴影 RenderTarget |
| `/Game/Characters/Mat/Data/RTC_CharEnvCube` | 角色环境立方体捕获 RenderTarget |
| `/Game/Characters/Mat/Data/E_ZZZShadowMultiCharMode` | 多角色阴影模式枚举 |
| `/Game/Characters/Mat/Data/ZZZ_MaskDebugMode` | 遮罩调试模式枚举 |
| `/Game/Characters/Mat/Data/T_ZZZ_Ramp_Placeholder` | 默认 Ramp 占位贴图（源图：`Data/Source/T_ZZZ_Ramp_Placeholder.png`） |

### 2.2 材质函数（`/Game/Characters/Mat/Mat_Functions/`，共 21 个）

- `MF_ZZZ_AdditionalLights`
- `MF_ZZZ_Debug`
- `MF_ZZZ_DecodeSmoothNormalUV1`（已去除早期 `-n.y` 补丁，配合修正后的 Binormal + UV1 八面体平滑法线使用）
- `MF_ZZZ_EnvGI`
- `MF_ZZZ_FaceExtShadow`
- `MF_ZZZ_FaceSDF`
- `MF_ZZZ_GetMatIDMask`
- `MF_ZZZ_GetSkinMaskFromID`
- `MF_ZZZ_OutlineOffset`
- `MF_ZZZ_RimAndFresnel`
- `MF_ZZZ_RimAndFresnelV2`
- `MF_ZZZ_RimShadowGate`
- `MF_ZZZ_SampleEnvCube`
- `MF_ZZZ_SampleNormalMap`
- `MF_ZZZ_SampleRampByID`
- `MF_ZZZ_SampleShadowCascade`
- `MF_ZZZ_SampleShadowMap`
- `MF_ZZZ_SkinLitGrade`
- `MF_ZZZ_SkinShadowGrade`
- `MF_ZZZ_SSS`
- `MF_ZZZ_Stocking`

### 2.3 角色材质实例（共 24 个，零 null 贴图参数）

| 角色 | 所在目录 | 主材质实例 | 描边材质实例（OverlayMaterial） |
| :--- | :--- | :--- | :--- |
| **Miyabi（星见雅）** | `/Game/Animation/Miyabi/Materials/` | `MI_ZZZ_Miyabi_Body1`<br>`MI_ZZZ_Miyabi_Face`<br>`MI_ZZZ_Miyabi_Hair`<br>`MI_ZZZ_Miyabi_Weapon` | `MI_ZZZ_Miyabi_Body1_Outline`<br>`MI_ZZZ_Miyabi_Face_Outline`<br>`MI_ZZZ_Miyabi_Hair_Outline`<br>`MI_ZZZ_Miyabi_Weapon_Outline` |
| **Lycaon（莱卡恩）** | `/Game/Animation/Lycaon/Materials/` | `MI_ZZZ_Lycaon_Body1`<br>`MI_ZZZ_Lycaon_Body2`<br>`MI_ZZZ_Lycaon_Face`<br>`MI_ZZZ_Lycaon_Weapon` | `MI_ZZZ_Lycaon_Body1_Outline`<br>`MI_ZZZ_Lycaon_Body2_Outline`<br>`MI_ZZZ_Lycaon_Face_Outline`<br>`MI_ZZZ_Lycaon_Weapon_Outline` |
| **Soukaku（苍角）** | `/Game/Animation/Soukaku/Materials/` | `MI_ZZZ_Soukaku_Body1`<br>`MI_ZZZ_Soukaku_Body2`<br>`MI_ZZZ_Soukaku_Face`<br>`MI_ZZZ_Soukaku_Weapon` | `MI_ZZZ_Soukaku_Body1_Outline`<br>`MI_ZZZ_Soukaku_Body2_Outline`<br>`MI_ZZZ_Soukaku_Face_Outline`<br>`MI_ZZZ_Soukaku_Weapon_Outline` |

> 关键贴图校验记录：`MI_ZZZ_Miyabi_Hair` 已完整绑定 `T_Miyabi_Hair_SpecMask_UE`、`T_Miyabi_Hair_Mask2`、`T_Miyabi_Hair_MatCap` 等全部 6 张贴图（`null_params = []`）。

### 2.4 贴图规范与几何法线标准

路径：`/Game/Animation/{Miyabi,Lycaon,Soukaku}/Textures/`

| 贴图类型 | `sRGB` | `CompressionSettings` | 关键说明 |
| :--- | :---: | :--- | :--- |
| `*_D`（BaseColor） | `True` | `TC_Default` | 固有色 |
| `*_N`（法线） | `False` | `TC_Normalmap` | **全部 9 张法线贴图均为 `flip_green_channel = False`（DirectX `-Y`）** |
| `*_ORM` | `False` | `TC_Masks` | `R = AO`, `G = Roughness`, `B = Metallic` |
| `*_Mask2` | `False` | `TC_Masks` | 二次元材质 ID / 高光 / 特殊遮罩 |
| 增量渲染贴图 | — | — | `T_{Miyabi,Lycaon,Soukaku}_Face_Lightmap_Clean`、`T_{Miyabi,Lycaon,Soukaku}_Face_Mask`（已由 `TC_VECTOR_DISPLACEMENTMAP` 优化为 **`TC_Masks`**, `SRGB=False`，3 张合计省 `~12 MB`）、`T_{Miyabi,Lycaon,Soukaku}_Ramp`（`T_Lycaon_Ramp` 已由 `TC_EDITOR_ICON` 修正为 `TC_Default`）、`T_Miyabi_Hair_MatCap`、`T_Miyabi_Hair_SpecMask`、`T_Miyabi_Hair_SpecMask_UE` |

**骨骼网格（`SK_{Miyabi,Lycaon,Soukaku}_Full`）**：
- 采用 UE 原生 **Z-Up 厘米制**，`Root` 参考姿势严格为 `(0,0,0) / (0,0,0) / (1,1,1)`。
- 源 FBX 已修正 `LayerElementBinormal` 符号，以 `recompute_normals=false`、`recompute_tangents=false`（`FBXNIM_IMPORT_NORMALS_AND_TANGENTS`）原位升级，保留全部原有 Skeleton Socket。
- `UV1` 存储八面体编码平滑法线，供 `MF_ZZZ_DecodeSmoothNormalUV1` 解码用于无断裂描边。
- **已知源资产瑕疵**：星见雅 `T_Miyabi_Body_N` 局部 UV 岛存在源贴图混装 DX / OpenGL 法线方向的现象，经确认保持原贴图不修改。

### 2.5 渲染驱动与展示控制器蓝图（`/Game/Characters/BluePrint/`，共 10 个）

| 蓝图 | 职责 |
| :--- | :--- |
| `BP_ZZZLightDriver` | 核心主光与实时阴影捕获驱动器（含 `DirectionalLight`、`ShadowCapture`、`ShadowCapture_Far`、`EnvCubeCapture`、`ZZZEditorLightTick`），向外暴露 `MainLightColor`、`MainLightIntensity`，并在 `ZZZ|Environment` 暴露 `bLinkEnvToMainLight`（`True`）、`EnvMainLightIntensityWeight`（`0.8`）、`EnvMinIntensityScale`（`0.15`）、`EnvMainLightColorWeight`（`0.45`）用于在 `UpdateEnvGI` 中按权重缩放 `EnvIntensity` / `EnvSpecIntensity` 并调制 `EnvTint`（零额外 RenderTarget 开销，默认值下保持 1.0 倍无偏移） |
| `BP_ZZZLightingVolume` | 区域光照体积 |
| `AC_ZZZHeadDriver` | 面部朝向驱动组件，向材质同步头部 Forward/Right 向量以驱动面部 SDF 阴影 |
| `AC_ZZZShadowTarget` | 阴影捕获目标标记组件 |
| `AC_ZZZEditorLightTick` | 编辑器态光照实时刷新组件 |
| `BP_ZZZCharacterBase` | 场景静态展示角色基类（挂载 `SkeletalMeshComponent0` + `ZZZHeadDriver`） |
| `GM_ZZZRenderTest` | 渲染测试关卡专用 GameMode（`DefaultPawn = BP_ZZZThirdPerson`，`PlayerController = PC_ZZZRenderInspect`） |
| `PC_ZZZRenderInspect` | 展示用 PlayerController（挂载 `AC_RenderInspectCamera`，加载 `IMC_Default` 与 `IMC_MouseLook`） |
| `AC_RenderInspectCamera` | 检视镜头组件：滚轮缩放（`ZoomStepRatio=0.12`）、中键拖拽平移、`R` 键重置视角（`bResetRotationOnR=True`、`DefaultControlRot=(pitch:-10,yaw:0,roll:0)`） |
| `BP_ZZZThirdPerson` | 展示用可操控角色蓝图，支持 3 角色实时切换与基础移动状态机（`CameraBoom`: `TargetArmLength=400`, `RelativeLocation=(0,0,8.492)`, `bUsePawnControlRotation=True`） |

### 2.6 独立渲染测试关卡（`/Game/Maps/ZZZRenderTest/L_ZZZRenderTest.umap`）

- `WorldSettings.DefaultGameMode` = `GM_ZZZRenderTest_C`
- 核心 Actor 与 Outliner 分组：
  - `Lighting/`：`Env_SkyLight`（`SkyLight`, `intensity=0.6`, `real_time_capture=True`）、`Env_SkyAtmosphere`、`Env_HeightFog`、`PP_Global`（`Unbound=True`, `AEM_MANUAL`, `Min/Max/Bias=0.0`, `ApplyPhysicalCameraExposure=False`）、`BP_ZZZLightDriver`（`loc=(0,0,220)`, `rot=(Pitch=-30, Yaw=-156, Roll=0)`）
  - `Environment/`：地面静态网格（`StaticMeshActor_0`）
  - `Gameplay/`：`PlayerStart_Main`（`loc=(0,200,92)`, `rot=(Pitch=0, Yaw=90, Roll=0)`）
  - `Characters/`：`Char_Miyabi`（`loc=(0,0,0)`）、`Char_Soukaku`（`loc=(-201.292,-10,0)`）、`Char_Lycaon`（`loc=(200,0,0)`），均为 `BP_ZZZCharacterBase_C`

---

## 3. `BP_ZZZThirdPerson` 关键蓝图逻辑

### 3.1 角色切换（零干扰绕开 `IMC_Default` 键位变动）

- 原因：协作者在 `Content/Input/IMC_Default.uasset` 中移除了 `IA_Jump` / `SpaceBar` 绑定（改为战斗用 `IA_Dodge` / `IA_NormalAttack`）。
- 处理：不改动对方的 `IMC_Default`，在 `BP_ZZZThirdPerson:EventGraph` 中新增原生键盘事件节点 `输入|KeyboardEvents|空格键`（`K2Node_InputKey_0`），将其 `Pressed` 连接到 `SwitchToNextCharacter`（`K2Node_CallFunction_60.execute`），同时保留原有 `IA_Jump` 与 `Touch Jump Start` 连接。
- 切换顺序：`CurrentCharIndex = (CurrentCharIndex + 1) % 3` → `ApplyCharacterPreset`（`0 = Soukaku`、`1 = Miyabi`、`2 = Lycaon`）。

### 3.2 垂直镜头灵敏度减半

- 位置：`BP_ZZZThirdPerson:Aim` 函数。
- 链路：`Y Axis` → `K2Node_Knot_7` → `K2Node_Knot_5` → `K2Node_PromotableOperator_0`（双精度 `float*float`，`B = 0.5`）→ `AddControllerPitchInput.Val`（`K2Node_CallFunction_18`）。
- `X Axis` 直接连 `AddControllerYawInput.Val`（`K2Node_CallFunction_19`），水平灵敏度保持不变。

### 3.3 展示动画防跳动（`force_root_lock = True`）

以下 **20 条** `BP_ZZZThirdPerson` 引用的展示动画均已设置 `force_root_lock = True`，**原有 `enable_root_motion` 标志原样保留**（其中 `A_Miyabi_Run_End` 和 `A_Miyabi_Run_Start_End` 仍为 `True`，其余为 `False`）：

- **Lycaon（6）**：`A_Lycaon_A_Idle_B`、`A_Lycaon_C_Run_A_Start`、`A_Lycaon_C_Run_B_Loop`、`A_Lycaon_C_Run_C_End`、`A_Lycaon_Run_TurnBack`、`A_Lycaon_SwitchIn_Normal`
- **Miyabi（7）**：`A_Miyabi_Idle`、`A_Miyabi_Run`、`A_Miyabi_Run_End`（RM=True）、`A_Miyabi_Run_Start`、`A_Miyabi_Run_Start_End`（RM=True）、`A_Miyabi_SwitchIn_Normal`、`A_Miyabi_TurnBack`
- **Soukaku（7）**：`A_Soukaku_B_Idle_A`、`A_Soukaku_CRun_End`、`A_Soukaku_CRun_End_B`、`A_Soukaku_CRun_Loop`、`A_Soukaku_CRun_Start`、`A_Soukaku_CRun_TurnBack`、`A_Soukaku_SwitchIn_Normal`

---

## 4. 已知坑点与 AI 运维指南

1. **`unreal.Rotator` 参数顺序陷阱**
   - UE Python 中 `unreal.Rotator(roll, pitch, yaw)` **不是** `(pitch, yaw, roll)`。
   - 此前生成关卡时传参错位曾导致 `PlayerStart_1` 变成 `Pitch=90`（默认仰头看天）与 `BP_ZZZLightDriver_C_0` 旋转错位，现已通过 MCP `ActorTools.set_actor_transform` 修正。后续涉及旋转务必显式指定字段名或使用 JSON `{"pitch": ..., "yaw": ..., "roll": ...}`。

2. **`M_ZZZ_Universal` 打开材质编辑器崩溃与子图恢复（已彻底修复）**
   - 原症状：双击打开 `M_ZZZ_Universal` 报 `Fatal error: Cast of nullptr to MaterialGraphNode failed`。
   - 根因：历史版本从 `MaterialExpressionComposite` 引出并残留了多条顶层节点直连子图内部节点的非法跨子图连线，导致重建材质图时内部节点找不到对应 `MaterialGraphNode`（空指针）。
   - 最终解决状态：从 `Auto1` 备份恢复保留 **19 个折叠子图 / 38 个 `PinBase`**，定向剥离并替换 14 条非法跨子图直连（使 `MF_ZZZ_RimShadowGate` 与 `MF_ZZZ_AdditionalLights` 统一使用顶层 `WorldPosition`、`CameraVectorWS`、直连顶层 `Roughness` 及 `MPC`/`RT` 参数），随后通过 `unreal-mcp` 无损补回顶层额外光与低亮度响应节点。
   - 操作红线：后续修改 `M_ZZZ_Universal` 时**严禁创建从顶层直连进 `Composite_*` 内部节点（或反向）的连线**，所有新增逻辑必须保持在顶层与顶层节点之间，或通过 `PinBase` 合法进出子图。

3. **蓝图新增可编辑变量同步进已加载关卡实例的坑点**
   - 通过脚本给已有蓝图（如 `BP_ZZZLightDriver`）新增属性后，若先编译再设置 CDO 默认值，**当前编辑器已加载关卡中的现存实例**可能保留首次编译时写入的零值（`false` / `0`）。需对该实例执行 `Reset to Default`（或 MCP `ObjectTools.reset_properties`）清理覆盖，未加载的关卡（硬盘无该字段）在下次打开时会自动继承 CDO 默认值。

4. **UE 5.8 Headless (`UnrealEditor-Cmd.exe`) 自动化规范**
   - 不要加 `-NullRHI`（材质/贴图/渲染相关操作需要真实 RHI）。
   - `-ExecutePythonScript` 传入路径必须使用正斜杠 `/`。
   - UE 5.8 退出清理阶段插件偶发 `EXCEPTION_ACCESS_VIOLATION` 返回码 `1`，不要仅凭退出码判断失败，应以脚本输出 JSON 报告 + 独立 T3D/二进制校验为准。
   - 绝不强杀用户正在运行的 `UnrealEditor.exe` 进程。

5. **旧路径断链校验命令（必做回归）**
   - 二进制扫描 `Content/Characters/**`、`Content/Maps/ZZZRenderTest/L_ZZZRenderTest.umap`、`Content/Animation/*/Materials/MI_ZZZ_*.uasset` 中是否存在 `/Game/Characters/(Miyabi|Lycaon|Soukaku)/`，结果必须为 **0**。
