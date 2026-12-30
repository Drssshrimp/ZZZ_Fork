# 《绝区零》角色卡通渲染系统 — 性能基线与瓶颈分析报告

> 本文档汇总 `ZZZ_Fork`（`CharacterRendering` 分支）在 `BasicLevel` 战斗测试场景下的**实机 PIE 性能数据**与**静态着色器 / 资产开销拆解**，记录本次已执行的快速优化项，并给出后续针对性深度优化的 P0 / P1 / P2 路线图。

---

## 一、实机性能基线（优化前，`BasicLevel` PIE 实测）

数据来源：用户在 `BasicLevel` 按 Play 后截取的 `stat unit`、`stat scenerendering`、`stat gpu` 实测画面。

### 1. `stat unit`（帧率与显存）

| 指标 | 实测值 | 备注 |
| :--- | :---: | :--- |
| **Frame** | **16.67 ms** | 60 fps 锁定上限 |
| **Game** | **6.27 ms** | 主线程逻辑（含蓝图/动画/物理） |
| **Draw / RHIT** | `0.00 ms` / `0.09 ms` | 当前未形成 CPU 渲染线程瓶颈 |
| **GPU Time** | **10.81 ms** | 当前约占 60 fps 预算（16.67 ms）的 **65%** |
| **Input** | `36.21 ms` | 编辑器 PIE 采样延迟参考 |
| **Mem** | `6.64 GB` | 进程内存 |
| **VRam** | **`5.63 GB / 6.45 GB`（87%）** | **显存余量偏紧（含编辑器本身占用）** |
| **RenderRes** | **`60.3% (1538 × 887)`** | TSR 动态降分辨率输出 |
| **Draws / Prims** | `279` / `290.9K` | 含编辑器与双 Capture 重绘 |

### 2. `stat gpu`（GPU 队列耗时 Top 项，`Queue Total: Avg 9.24 ms / Max 9.96 ms`）

| 渲染 Pass | Avg (ms) | Max (ms) | Min (ms) | 说明与诊断 |
| :--- | :---: | :---: | :---: | :--- |
| **Postprocessing** | **2.74** | 2.74 | 2.72 | 后处理总开销（**占 GPU 总耗时 29.7%**） |
| └─ **TemporalSuperResolution (TSR)** | **2.24** | 2.25 | 2.23 | 单项最大 Pass！占 GPU 总耗时 **24.2%** |
| **RenderDeferredLighting** | **1.19** | 1.25 | 1.17 | 延迟光照与阴影（Wait Avg `1.18 ms`） |
| **VolumetricCloud** | **1.06** | 1.27 | 0.88 | **测试场景无意义高开销**（占 11.5%） |
| **Slate UI** | `1.02` | 1.04 | 1.00 | 编辑器 UI / 统计叠层开销（打包后会消失） |
| **Basepass** | `0.85` | 0.86 | 0.84 | 当前场景物体少，随角色/场景增多会显著上涨 |
| **Lights** | `0.55` | 0.59 | 0.54 | 灯光着色 |
| **Shadow Projection** | `0.46` | 0.49 | 0.44 | 阴影投射 |
| **Shadow Depths** | `0.32` | 0.54 | 0.28 | 阴影深度 |
| **LumenReflections** | **`0.31`** | 0.32 | 0.28 | 二次元材质不依赖 Lumen 反射 |
| **MotionBlur** | **`0.13`** | 0.14 | 0.13 | 卡通画风通常不需要动态模糊 |
| **Render Velocities** | `0.13` | 0.42 | 0.12 | TSR / MotionBlur 依赖的速度缓冲 |
| **CaptureConvolveSkyEnvMap** | **`0.10`** | 0.60 | 0.01 | `SkyLight` 开启 `bRealTimeCapture` 的每帧卷积峰值 |
| **VirtualTextureUpdate** | `0.10` | 0.11 | 0.08 | 虚拟纹理更新 |

### 3. `stat scenerendering`（关键异常信号）

| 计数器 | 实测值 | 问题诊断 |
| :--- | :---: | :--- |
| `InitViews` / `Base pass drawing` / `Depth drawing` / `Translucency drawing` | **CallCount = `3`** | **1 个主相机 + 2 个 `SceneCapture2D` 每帧全场景重跑 3 次！** |
| **`Ray tracing dynamic update primitives`** | **`39,117`** | 等于整只星见雅的动态蒙皮顶点数（`4.00 MB` 动态顶点缓冲每帧更新 BLAS） |
| `Mesh draw calls` | `Avg 59.48 / Max 106` | 单角色场景已达百级 DrawCall |
| **`Lights in scene`** | **`14`** | 需排查是否包含测试多余光源或反射/阴影辅助灯 |

---

## 二、静态着色器与资产预算拆解

### 1. 主材质编译统计（UE 5.8 `MaterialEditingLibrary.get_statistics`）

| 主材质 | PS 指令 | VS 指令 | Samplers | PS 纹理采样 | 混合模式 / 双面 | 表达式数 |
| :--- | :---: | :---: | :---: | :---: | :--- | :---: |
| **`M_ZZZ_Universal`** | **1,620** | 367 | 10 | 6 | `Opaque` / 单面 | 360（14 MF / 1 HLSL） |
| **`M_ZZZ_Hair`** | **1,501** | 367 | **12** | **8** | `Opaque` / 单面 | 248（9 MF / 1 HLSL） |
| **`M_ZZZ_Face`** | 1,290 | 367 | 7 | 1 | `Opaque` / 单面 | 171（13 MF / 2 HLSL） |
| **`M_ZZZ_Outline`** | 328 | **611** | 6 | 0 | **`Translucent` / 双面** | 66（2 MF / 5 HLSL） |

### 2. 实时渲染捕获与 RenderTarget（`BP_ZZZLightDriver`）

| 捕获组件 | RenderTarget 规格 | 估算显存 | 更新策略 | 渲染模式 |
| :--- | :--- | :---: | :--- | :--- |
| **`ShadowCapture`** | `2048 × 2048 RTF_R32f` | 16.0 MB | **`bCaptureEveryFrame = true`** | `PRM_LegacySceneCapture`（`MaxViewDistance = -1`） |
| **`ShadowCapture_Far`** | `1024 × 1024 RTF_R32f` | 4.0 MB | **`bCaptureEveryFrame = true`** | `PRM_LegacySceneCapture`（`MaxViewDistance = -1`） |
| **`EnvCubeCapture`** | `128 × 128 × 6 HDR` | ~0.75 MB | `bCaptureEveryFrame = false`（按需） | `PRM_LegacySceneCapture`（`MaxViewDistance = 6000`） |

### 3. 角色几何 / DrawCall / 贴图显存预算（含 Mipmap）

- **骨骼网格**：单角色 `39,109 ~ 48,114` 顶点、`226 ~ 281` 骨骼、`40 ~ 43` MorphTarget、**4 主材质槽 + 4 `OverlayMaterial` 描边槽 = 单角色 8 DrawCalls**，当前无 LOD1 / LOD2。
- **贴图显存（优化前保守估算）**：
  - `Miyabi`（21 张）：`~81.53 MB`
  - `Soukaku`（17 张）：`~76.02 MB`
  - `Lycaon`（19 张）：`~76.36 MB`
  - 三角色合计 **`~233.91 MB`** + RenderTarget **`~20.75 MB`** ≈ **`~255 MB`**

---

## 三、本次已完成的快速优化（低风险、立竿见影）

| 优化项 | 修改文件 | 改动内容 | 预期收益 |
| :--- | :--- | :--- | :--- |
| **补齐面部驱动** | `Content/Blueprints/Characters/BP_Miyabi.uasset` | 添加 `AC_ZZZHeadDriver`（`ZZZHeadDriver`）组件并编译保存 | 修复战斗中面部 SDF 阴影随头转动错误的问题 |
| **移除体积云** | `Content/BasicLevel.umap` | 移除 `VolumetricCloud_0` | **预计节省 `~1.06 ms` GPU（Avg）** |
| **关闭动态模糊与 Lumen** | `Content/BasicLevel.umap`（`PP_Global`） | 覆盖 `MotionBlurAmount = 0.0`、`ReflectionMethod = None`、`DynamicGlobalIlluminationMethod = None` | **预计节省 `~0.44+ ms` GPU**，更契合二次元画风 |
| **关闭天空实时卷积** | `Content/BasicLevel.umap`（`SkyLight_0`） | `bRealTimeCapture = false`（保持 `Intensity = 0.6`） | **预计节省 `~0.10 ms`（峰值 `0.60 ms`）** |
| **压缩面部遮罩贴图** | 3 张 `T_*_Face_Mask.uasset` | `TC_VECTOR_DISPLACEMENTMAP` → **`TC_Masks`（BC7，`SRGB=false`）** | **显存立省 `~12 MB`（16 MB → ~4 MB）** |
| **修正 Ramp 压缩格式** | `T_Lycaon_Ramp.uasset` | `TC_EDITOR_ICON` → **`TC_Default`** | 与星见雅/苍角 Ramp 保持一致 |

> 以上 GPU 毫秒级收益合计预计 **`~1.6 ms+`**（占当前 9.24 ms 渲染队列约 **17%**），且不改动 `Config/DefaultEngine.ini`。建议重新在 `BasicLevel` 按 Play 复测 `stat gpu` 验证实际收益。

---

## 四、后续针对性深度优化路线图（按优先级）

### P0（最大收益项）
1. **优化 `BP_ZZZLightDriver` 双 `SceneCapture2D`（解决 CallCount = 3 的根本问题）**
   - 将 `ShadowCapture` 与 `ShadowCapture_Far` 的 `PrimitiveRenderMode` 从 `PRM_LegacySceneCapture` 改为 `PRM_UseShowOnlyList`（只捕获角色与需要投影的关键物体）；
   - 设置合理的 `MaxViewDistanceOverride`（例如近景 `1500~2500`，远景 `4000~6000`）；
   - 评估将 `ShadowCapture_Far` 改为隔帧/按需更新，或仅在主光角度变化时触发。
2. **评估关闭项目级硬件光追与调整 TSR（需团队确认 `Config/DefaultEngine.ini`）**
   - 截图显示 **`r.RayTracing=True` 导致 39,117 个动态蒙皮顶点数每帧更新加速结构**，但本项目为卡通渲染且并不使用光追反射/阴影，关闭光追可同时降低 CPU/GPU 开销与显存占用；
   - **TSR 单项占 `2.24 ms`（24.2%）**，后续可根据画质接受度评估降档 `r.TSR.*`、切换 TAA，或关闭不必要的动态分辨率。

### P1（着色器与 Overdraw 优化）
3. **改造 `M_ZZZ_Outline` 描边管线**
   - 当前为 `BLEND_TRANSLUCENT` + `TwoSided = true`，失去 Early-Z 裁剪、产生半透明排序开销，且每帧全顶点重蒙皮（`611 VS` 指令）。
   - 建议评估改为 **`Opaque` 背面剔除（只渲染背面挤出）**，并在中远距离或 LOD1+ 上关闭描边 `OverlayMaterial`。
4. **精简 `M_ZZZ_Universal`（1,620 PS）与 `M_ZZZ_Hair`（1,501 PS）**
   - 审视未使用的 Debug 分支与重复 MPC 读取，合理使用 Static Switch 裁剪战斗态用不到的特性，降低多角色/多怪同屏时的像素带宽与 ALU 压力。

### P2（显存、几何与场景排查）
5. **贴图分级与 LOD**
   - 视画质需求将 `*_ORM` / `*_Mask2` 从 `2048²` 降至 `1024²`，可再省约一半角色贴图显存；
   - 为 `SK_Miyabi_Full` / `SK_Soukaku_Full` / `SK_Lycaon_Full` 生成 `LOD1` / `LOD2`，控制远景顶点数与蒙皮成本。
6. **排查场景 `Lights in scene = 14` 来源**
   - 检查 `BasicLevel` 或蓝图动态生成的辅助灯，确保无多余投影光源。
