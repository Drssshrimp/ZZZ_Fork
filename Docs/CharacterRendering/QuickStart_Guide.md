# 《绝区零》角色卡通渲染系统 — 使用指南与场景搭建手册

> 面向项目队友与开发者：不需要专门学过渲染原理，也能快速理解**光照是怎么驱动的、关联了哪些蓝图和文件、搭新场景时要做什么和不要做什么**。
> 如需 AI / TA 级完整参数、表达式统计与脚本坑点，请查阅 [`AI_Technical_Reference.md`](./AI_Technical_Reference.md)；如需实机性能基线、已做优化与后续瓶颈分析，请查阅 [`Performance_Analysis.md`](./Performance_Analysis.md)。

---

## 一、快速试玩（测试场景）

1. 使用 **Unreal Engine 5.8+** 打开 `ZZZ_Fork.uproject`。
2. 打开独立渲染测试地图：**`/Game/Maps/ZZZRenderTest/L_ZZZRenderTest`**（`Content/Maps/ZZZRenderTest/L_ZZZRenderTest.umap`）。
3. 点击 **Play（运行）** 即可预览三位角色：**苍角（Soukaku）**、**星见雅（Miyabi）**、**冯·莱卡恩（Lycaon）**。

| 操作 | 按键 |
| :--- | :--- |
| 移动 | `W` `A` `S` `D` |
| 旋转镜头 | 鼠标移动（垂直灵敏度已减半，避免上下甩动过快） |
| 切换角色（循环） | **`Space`（空格键）** |
| 缩放距离 | **鼠标滚轮** |
| 平移视角 | **按住鼠标中键拖拽** |
| 重置镜头 | **`R`** |

> 说明：在 `L_ZZZRenderTest` 里空格键只用于切换展示角色（通过 `BP_ZZZThirdPerson` 内部直接监听 `SpaceBar` 实现），没有改动战斗用的 `Content/Input/IMC_Default.uasset`。

---

## 二、光照是如何驱动的？

这套卡通渲染**不是靠 UE 默认 PBR 灯光自己算出来的**，而是由一套轻量的驱动蓝图把主光、阴影和头部朝向写给材质：

### 1. 主光与全局阴影驱动链

```text
BP_ZZZLightDriver（场景里唯一的主光驱动器）
  ├── DirectionalLight         提供场景主平行光
  ├── ShadowCapture            实时捕获近景角色自阴影  ──> RT_CharShadowMap
  ├── ShadowCapture_Far        实时捕获远景场景阴影    ──> RT_SceneShadowMap
  ├── EnvCubeCapture           实时捕获环境反射立方体  ──> RTC_CharEnvCube
  └── AC_ZZZEditorLightTick    编辑器模式下也能实时刷新
            │
            ▼ 写入全局参数集合
      MPC_ZZZGlobal（主光方向 / 颜色 / 强度 / 阴影参数）
            │
            ▼ 所有角色材质统一读取
  M_ZZZ_Universal / M_ZZZ_Face / M_ZZZ_Hair / M_ZZZ_Outline
```

- 在 Outliner 选中 `BP_ZZZLightDriver` 后按 **`E`** 旋转，角色身上的明暗分界、阴影和高光就会实时联动。
- 在 Details 面板调整 **`MainLightIntensity`**（主光强度，默认 `1.0`）和 **`MainLightColor`**（主光颜色）。
- **IBL（环境反射/补光）自动联动**：`BP_ZZZLightDriver` 的 `ZZZ|Environment` 分组已默认开启 **`bLinkEnvToMainLight`**。调低 `MainLightIntensity` 或改变 `MainLightColor` 时，系统会按 `EnvMainLightIntensityWeight`（默认 `0.8`，保底比例 `EnvMinIntensityScale = 0.15`）缩放环境漫反射/高光强度，并按 `EnvMainLightColorWeight`（默认 `0.45`）柔和染色 `EnvTint`，同时角色高光、金属 MatCap 与边缘光也会联动变暗变色（默认值 `1.0` / 纯白下观感与原版完全一致）。
- **关于 UE 大气系统（已知限制）**：角色着色不主动读取 `SkyAtmosphere` 或 `SkyLight` 的实时亮度；因此调整白天/黄昏/夜晚氛围时，建议优先在 `BP_ZZZLightDriver` 调整 **`MainLightColor`** 与 **`MainLightIntensity`**，并按需微调 `DefaultEnv*` 参数。

### 2. 角色面部阴影驱动链

```text
角色蓝图上的 AC_ZZZHeadDriver 组件
  └── 每帧读取头部骨骼 Forward / Right 朝向
            │
            ▼ 写入面部材质参数
        M_ZZZ_Face 采样 T_*_Face_Lightmap_Clean（SDF 光照图）
            │
            ▼
   转头/转光时，脸部保持干净柔和的二次元阴影过渡，不出现脏黑块
```

### 3. 辅助组件与描边机制

- **`BP_ZZZLightingVolume`**：区域光照体积，用于局部环境光 / 色调覆盖。
- **`AC_ZZZShadowTarget`**：阴影捕获目标标记组件。
- **描边**：通过骨骼网格的 `OverlayMaterial` 绑定 `*_Outline` 实例（主材质 `M_ZZZ_Outline`），配合 `SK_*_Full` 模型 `UV1` 通道里的八面体平滑法线（`MF_ZZZ_DecodeSmoothNormalUV1`）做背面挤出，避免硬边处描边断开。

---

## 三、关联的蓝图与核心文件清单

| 分类 | 路径 / 资产名 | 作用说明 |
| :--- | :--- | :--- |
| **渲染驱动蓝图**<br>`/Game/Characters/BluePrint/` | `BP_ZZZLightDriver` | **必放**。主光 + 近/远阴影捕获 + 环境捕获驱动器 |
| | `AC_ZZZHeadDriver` | **推荐挂载**。驱动角色面部 SDF 阴影朝向 |
| | `AC_ZZZShadowTarget` | 阴影捕获目标标记组件 |
| | `AC_ZZZEditorLightTick` | 编辑器态实时刷新光照组件（已内置在 `BP_ZZZLightDriver`） |
| | `BP_ZZZLightingVolume` | 区域光照体积（按需放置） |
| | `BP_ZZZCharacterBase` | 场景静态展示角色基类 |
| **展示控制器蓝图**<br>`/Game/Characters/BluePrint/` | `GM_ZZZRenderTest` | 仅测试关卡用的 GameMode |
| | `PC_ZZZRenderInspect` | 展示用 PlayerController（挂载 `AC_RenderInspectCamera`） |
| | `AC_RenderInspectCamera` | 滚轮缩放、中键平移、`R` 键重置镜头组件 |
| | `BP_ZZZThirdPerson` | 展示用可操控角色（含 3 角色切换、垂直灵敏度 ×0.5） |
| **主材质与全局数据**<br>`/Game/Characters/Mat/` | `M_ZZZ_Universal` / `M_ZZZ_Face` / `M_ZZZ_Hair` / `M_ZZZ_Outline` | 4 个卡通渲染主材质（身体武器 / 脸 / 头发 / 描边） |
| | `Data/MPC_ZZZGlobal` | 全局光照与阴影参数集合 |
| | `Data/RT_CharShadowMap`、`Data/RT_SceneShadowMap`、`Data/RTC_CharEnvCube` | 实时阴影与环境反射 RenderTarget |
| | `Mat_Functions/MF_ZZZ_*`（21 个） | 描边、SDF 面部、平滑法线解码、Ramp、Rim、SSS 等公共函数 |
| | `BlackMask`、`WhiteMask`、`Data/T_ZZZ_Ramp_Placeholder` | 默认占位遮罩与 Ramp |
| **角色材质实例**<br>`/Game/Animation/<角色>/Materials/` | `MI_ZZZ_<角色>_*` 及对应 `*_Outline`（共 24 个） | 日常调色、高光、描边粗细**改这里** |
| **渲染测试地图** | `/Game/Maps/ZZZRenderTest/L_ZZZRenderTest.umap` | 独立展示关卡（与 `BasicLevel` 完全分离） |

---

## 四、搭建新场景（战斗关 / 正式关）实操清单

### 必须要做什么（Do）

1. **放且仅放 1 个 `BP_ZZZLightDriver`**：旋转它决定主光与阴影方向，在 Details 面板调 `MainLightIntensity` 与 `MainLightColor`。
2. **补齐基础环境光照**：放置 `SkyLight`（参考强度 `0.6`；静态光照环境建议**关闭 `Real Time Capture`** 以省每帧天空卷积开销）、`SkyAtmosphere`、`ExponentialHeightFog`。
3. **锁定曝光与关闭多余后期（非常重要）**：放置 `PostProcessVolume`，勾选 **`Infinite Extent (Unbound)`**，建议同时配置：
   - Exposure：`Metering Mode` = **`Manual`**，`Min/Max EV100 = 0.0`，`Exposure Compensation = 0.0`，关闭 `Apply Physical Camera Exposure`（防止自动曝光导致卡通画面忽明忽暗或泛白）；
   - Motion Blur：`Amount = 0.0`（关闭动态模糊，更符合二次元画风并节省 GPU）；
   - GI / Reflections：`Dynamic Global Illumination Method = None`、`Reflection Method = None`（卡通材质不依赖 Lumen 反射，可直接省去 Lumen 开销）。
4. **角色配置**：战斗角色蓝图直接使用已绑好 `MI_ZZZ_*` + `*_Outline` 的 `SK_*_Full` 骨骼网格，并挂载 **`AC_ZZZHeadDriver`** 组件（**`BP_Miyabi` 已挂载完毕**）以获得正确的面部 SDF 阴影。
5. **日常微调外观**：颜色、高光范围、描边粗细等参数一律通过各角色目录下的 **`MI_ZZZ_*` 材质实例** 调整。

### 不要做什么（Don't）

1. **不要**再额外部署普通 `DirectionalLight`：会和 `BP_ZZZLightDriver` 内部的平行光叠加冲突，导致光影方向分裂。
2. **不要**在同一个关卡放多个 `BP_ZZZLightDriver`：会互相抢写 `MPC_ZZZGlobal` 和阴影 RenderTarget。
3. **不要**放置不必要的 `VolumetricCloud`（体积云）等写实大气开销（`BasicLevel` 已移除，实测单此项占 `~1.06 ms` GPU）。
4. **不要**随意在主材质中跨折叠子图拉线或大幅改动主材质核心逻辑（`M_ZZZ_Universal` 已从备份恢复折叠子图结构并修复编辑器崩溃问题，日常调参改各角色 `MI_ZZZ_*` 实例即可）。
5. **不要**给任何 `*_N` 法线贴图勾选 **`Flip Green Channel`**：全部 9 张法线贴图已按 DirectX `-Y` 与修正后的 FBX Binormal 对齐（`Flip Green Channel = False`）；也不要改动 `*_ORM` / `*_Mask2` / `*_Face_Mask` 的 `sRGB = False` 和 `TC_Masks` 压缩设置。
6. **不要**移动或重命名 `/Game/Characters/Mat/**` 或 `/Game/Characters/BluePrint/**` 目录，否则全局材质与蓝图引用会断链。
7. **不要**覆盖或修改 `SK_*_Full_Skeleton` 骨骼文件（战斗用的 `Weapon_Base` / `Weapon_Tip` Socket 位于其中）。

---

## 五、与战斗系统的协作边界说明

- **核心战斗逻辑零改动**：`Source/**`、`Config/**`（含 `DefaultEngine.ini`）、`Content/BP_ZZZBasicGameMode.uasset`、`Content/GA/**`、`Content/Input/**`、`Content/TimelineRule/**`、`SK_*_Full_Skeleton`、`SK_*_Full_PhysicsAsset` 及 `Montage/**` 均未改动。
- **战斗测试场景与角色适配**：已在 `Content/BasicLevel.umap` 补齐 `PP_Global`（手动曝光 + 关闭动态模糊/Lumen）、移除 `VolumetricCloud_0`、校准 `SkyLight_0` 与 `BP_ZZZLightDriver` 旋转/色温，并已在 `BP_Miyabi` 上挂载 `AC_ZZZHeadDriver`（`ZZZHeadDriver`）组件。
- **动画 Root Lock**：展示控制器使用的 20 条移动/入场动画勾选了 `Force Root Lock`（防止原地播放时跳动），**原有的 `Enable Root Motion` 开关全部保持不变**，不影响战斗系统的 Root Motion 位移。
