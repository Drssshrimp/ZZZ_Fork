# 角色渲染系统待办清单（Demo 级，按执行顺序）

> 定位：本渲染仅作 Demo，**不追求全系统联动的完整度**。原则是：先查清问题、能靠"调颜色"绕开的就绕开、只适配改动成本低的地方，之后再做性能优化。
> 相关文档：[QuickStart_Guide.md](./QuickStart_Guide.md)、[AI_Technical_Reference.md](./AI_Technical_Reference.md)、[Performance_Analysis.md](./Performance_Analysis.md)

## 已知问题（测试反馈）

| # | 现象 | 触发条件 | 处理状态 / 策略 |
| :-: | :--- | :--- | :--- |
| A | **IBL（环境反射/补光）不响应** | 调低光源/环境亮度时 | **已修复**：在 `BP_ZZZLightDriver:UpdateEnvGI` 默认开启 `bLinkEnvToMainLight`，零额外捕获开销随主光强度/颜色联动 |
| B | 部分高光 / MatCap / 边缘光不响应 | 同上 | **已修复**：定位并修复 `M_ZZZ_Universal`（4 处）与 `M_ZZZ_Hair`（1 处）对 `MainLightIntensity` / `MainLightColor` 的响应 |
| C | 角色光照与 UE 大气系统（`SkyAtmosphere` / `SkyLight`）不联动 | 调整大气/天空时 | **已规避（不做深度联动）**：维持"调颜色/调 `BP_ZZZLightDriver` 参数而非依赖大气实时驱动"的使用规范 |

> 以下记录阶段 1 的实测结论与阶段 2 的落地状态；阶段 1 实机验收已完成，阶段 2 实机确认与阶段 3 性能优化保持未勾选。

---

## 阶段 1：问题调试（已完成根因定位）

### 1.1 复现与基线记录
- [x] 在 `L_ZZZRenderTest`（`/Game/Maps/ZZZRenderTest/L_ZZZRenderTest`）以 PIE Simulate 验证基线：`MainLightIntensity = 1.0, MainLightColor = (1,1,1,1)` 对比 `MainLightIntensity = 0.2, MainLightColor = (0.35, 0.55, 1.0, 1.0)`。
- [x] 核对曝光配置：`PP_Global` 已设为手动 `EV100=0.0`，排除了自动曝光抵消亮度变化的干扰。
- [x] 在 `BasicLevel` 下额外运行一次完整战斗场景 Play 验收（含低亮度与蓝/暖色氛围切换）。

### 1.2 IBL 不响应（问题 A，已定位根因）
- [x] 核对数据链：`BP_ZZZLightDriver` 的 `EnvCubeCapture` → `RTC_CharEnvCube` + `UpdateEnvGI` 写入 `MPC_ZZZGlobal`（`EnvIntensity` / `EnvSpecIntensity` / `EnvTint`）→ `MF_ZZZ_SampleEnvCube` / `MF_ZZZ_EnvGI`。
- [x] **结论**：并非 `EnvCubeCapture` 捕获时机或 `SkyLight` 关闭实时捕获所致，真实原因是 `UpdateEnvGI` 仅读取 `DefaultEnv*` 与 `LightingVolume`，**完全未乘入 `MainLightIntensity` 与 `MainLightColor`**。
- [x] **最小改动方案（零额外 RenderTarget 开销）**：在 `BP_ZZZLightDriver` 新增 `bLinkEnvToMainLight` 等 4 个参数，在 `UpdateEnvGI` 写 `MPC_ZZZGlobal` 前按权重与保底系数缩放 `EnvIntensity` / `EnvSpecIntensity` 并柔和染色 `EnvTint`（默认 `1.0` 白光时系数严格为 `1.0`，画面零偏差）。

### 1.3 高光不响应（问题 B，已定位并补齐 5 处）
- [x] 核对 `M_ZZZ_Universal`、`M_ZZZ_Hair`、`M_ZZZ_Face`、`MF_ZZZ_RimAndFresnelV2`、`MF_ZZZ_RimShadowGate`：
  1. `M_ZZZ_Universal` 非金属高光 `Multiply_6.A` 原仅接 `ComponentMask_1`（只有 `MainLightColor` 没有强度）→ 改接顶层现成 `Multiply_4`（`MainLightColor * MainLightIntensity`）。
  2. `M_ZZZ_Universal` 金属高光 `Multiply_52.B` 原未乘强度 → 插入 `Multiply_48` 乘入 `MainLightIntensity`。
  3. `M_ZZZ_Universal` 金属 MatCap 底色 `LinearInterpolate_6.A` 原硬编码 `ConstA=1.0` → 改接 `Max(0.15, Lerp(1.0, MainLightIntensity, 0.75))`。
  4. `M_ZZZ_Universal` 边缘光 `Add_18.B` 原直连 `Multiply_43` → 乘以 `Max(0.2, MainLightIntensity) * Lerp(1.0, MainLightColor.RGB, 0.5)`。
  5. `M_ZZZ_Hair` 金属高光 `Multiply_16.B` 原未乘强度 → 插入 `Multiply_30` 乘入 `MainLightIntensity`（与非金属高光对齐）。

### 1.4 与大气系统不联动（问题 C）
- [x] 明确不实现大气实时联动，在 `QuickStart_Guide.md` 写明规范：调整氛围优先在 `BP_ZZZLightDriver` 调整 `MainLightColor` 与 `MainLightIntensity`（`SkyAtmosphere` / `SkyLight` 不驱动角色着色）。
- [x] 在 `BasicLevel` 与 `L_ZZZRenderTest` 下由开发者实机主观验收"仅调颜色 / 联动降亮度"的最终观感。

---

## 阶段 2：低成本适配（主体已完成，待实机最终验收）

- [x] 落地 `BP_ZZZLightDriver:UpdateEnvGI` 的 IBL 联动逻辑，并在 `ZZZ|Environment` 暴露可编辑参数：`bLinkEnvToMainLight=True`、`EnvMainLightIntensityWeight=0.8`、`EnvMinIntensityScale=0.15`、`EnvMainLightColorWeight=0.45`。
- [x] 落地 `M_ZZZ_Universal`（严格在顶层节点编辑，未触碰 19 个 `Composite` 子图）与 `M_ZZZ_Hair` 共 5 处高光/MatCap/Rim 响应修复并重编译保存。
- [x] 在 `L_ZZZRenderTest` 完成 `PlayMode_Simulate` 视觉对比测试（`1.0 白光` 零偏差、`0.2 蓝光` 角色明显随主光降暗偏冷），测试后已将 `BP_ZZZLightDriver_C_0` 恢复为 `1.0` 纯白光并对新增字段执行 `Reset to Default`。
- [x] 回归确认：核心战斗边界资产零改动；`M_ZZZ_Universal` 可正常打开材质编辑器无崩溃；旧路径 `/Game/Characters/(Miyabi|Lycaon|Soukaku)/` 扫描结果为 `0`；日志无 Error/Fatal。
- [x] 已保存 [L_ZZZRenderTest.umap](../../Content/Maps/ZZZRenderTest/L_ZZZRenderTest.umap)（`BP_ZZZLightDriver_C_0` 已 `Reset to Default` 并恢复 `1.0` 纯白光）。
- [ ] 在 `BasicLevel` 实机 Play 体验确认低亮度与仅调色表现。

---

## 阶段 3：性能优化（适配完成后再做，避免反复返工）

> 详细数据与依据见 [Performance_Analysis.md](./Performance_Analysis.md)。每完成一项都用 `stat unit` / `stat gpu` 复测并记录数据。

### P0
- [ ] `BP_ZZZLightDriver` 的 `ShadowCapture` / `ShadowCapture_Far` 改为 `PRM_UseShowOnlyList`（只捕获角色及必要物体），设置 `MaxViewDistanceOverride`，评估 `ShadowCapture_Far` 隔帧或按需更新（目标：把 `CallCount = 3` 的重复场景渲染降下来）。
- [ ] 与团队确认后评估项目级光追（`r.RayTracing`）：本渲染不使用光追，评估关闭以消除每帧约 `39,117` 动态顶点的加速结构更新（**涉及 `Config/DefaultEngine.ini`，需先征得协作者同意**）。
- [ ] 评估 TSR 降档或换抗锯齿方案（实测 `TSR ≈ 2.24 ms`，为单项最大 Pass），需结合画质接受度决定。

### P1
- [ ] `M_ZZZ_Outline` 评估由 `Translucent + TwoSided` 改为 `Opaque` 背面剔除；中远距离关闭描边 Overlay。
- [ ] 精简 `M_ZZZ_Universal`（`1,620 PS`）与 `M_ZZZ_Hair`（`1,501 PS`）：清理 Debug 分支与重复 MPC 读取，用 Static Switch 裁剪不需要的特性。

### P2
- [ ] `*_ORM` / `*_Mask2` 视画质需求降至 `1024²`。
- [ ] 为三个 `SK_*_Full` 生成 LOD1 / LOD2。
- [ ] 排查场景 `Lights in scene = 14` 的来源，移除多余光源。

---

## 阶段 4：收尾

- [ ] 复测阶段 3 性能优化项，并把优化前后数据补充进 `Performance_Analysis.md`。
- [x] 把"已知限制"（大气/SkyLight 不主动驱动角色）、IBL 联动参数说明与调参规范补进 `QuickStart_Guide.md`。
- [x] 同步更新 `AI_Technical_Reference.md`（修正子图恢复状态、额外光、IBL 与高光联动细节、真实测试关卡路径 `/Game/Maps/ZZZRenderTest/L_ZZZRenderTest.umap`，以及"后续仅在 `ZZZ_Fork` 工作、不再回 `T1`"的主工作区约定）。
- [x] 确认不再回同步 `T1`，并将本轮渲染资产（含用户保存的材质实例与 `L_ZZZRenderTest`）与本地文档一并 `commit` & `push` 到 `origin/CharacterRendering`（如要合入 `main` 可基于 `CharacterRendering` 新建 PR）。
