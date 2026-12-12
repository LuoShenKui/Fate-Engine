# 原始需求、决策与模块依赖

版本 1。上位来源：[Anime PRD](../AnimeRenderStylePRD.md)、[Render Tracks](../RenderTracks.md)、[Render Graph](../RenderGraph.md)、[语义材质](../../style/rendering/semantic_materials/README.md)；交接基线 `706b2a4271d3bbd1516756e11362e41e7fac2e50`。这份索引保留需求，不替换原设计。

| ID | 不变要求 | 关联模块 / 证据 |
| --- | --- | --- |
| R01 | 原仓库和架构；Unity URP 为首个适配器，C#/HLSL/ShaderLab；Rust 世界、C++17 原生、编辑器分层不变。NPR 与 PBR 平行，不以 PBR 最终颜色作为 NPR 必需输入。 | M01–M12 / H01–H03 |
| R02 | 统一配置组合经典赛璐璐、精细美少女、立体日漫；新增配置不复制核心 Shader。显式语义、版本、能力、诊断和降级。覆盖顺序：引擎→项目→场景→角色/材质→表现/相机。 | M01–M06、M11 / V01–V04、V07、V09、V10 |
| R03 | 外轮廓与内线可独立；脸/眼/发有独立艺术规则；服饰和复杂饰品在动作、不同镜头与距离下保持可读。 | M03–M06、M11 / V02–V04、V08 |
| R04 | 动画时钟与世界 tick 分开；镜头修形、IK/接触、抽帧与符号化 VFX 可复现；视觉结果不写回世界事实、共享骨骼或物理。 | M07–M08 / V05、V06、V08 |
| R05 | 角色、物件、环境、灯光、透明和效果在同一场景中遮挡与合成正确；跨轨使用显式 Bridge。 | M06、M08–M11 / V07–V10 |
| R06 | 分别记录源码、编译、功能、视觉，不以 CPU 算术推断 GPU 或美术结果。许可证来源、设备、性能和证据可追溯；严重产品缺陷阻止验收。 | M12 / H01–H03、V01–V10 |

## 模块和依赖

依赖只描述最小数据/验收顺序，不在运行时反向绑定宿主。

| ID | 模块 | 先决输入 | 阶段 |
| --- | --- | --- | --- |
| M01 | StyleRegistry | 已有 Render Track & profile 契约 | G1 → G5 |
| M02 | SurfaceRamp | M01、M03 | G1 |
| M03 | SemanticMaterials | 语义材质契约 | G1 |
| M04 | Outline | M02、M03；宿主颜色与深度 | G2 |
| M05 | Face/Eye/Hair | M02、M03、M11；头基向量、UV、切线 | G2 |
| M06 | ArtisticLight | M03；M02/M04/M05 消费方向及响应值 | G2 |
| M07 | ShotDeform | M03、M11；基础姿态、镜头、附件锚点 | G3 |
| M08 | Animation/FX | M07；世界事件只读，表现时钟独立 | G3 |
| M09 | Environment | M01–M03、M06、M11 | G4 |
| M10 | Compositor | M04、M06、M08、M09；Pass 资源声明 | G4 |
| M11 | AssetAdapter | M03；资产规范、授权及导入诊断 | G1–G4 |
| M12 | TestHarness | 贯穿全部模块；首先建立宿主证明 | G0–G6 |

## 本轮的技术决策

- 2026-12-12 起，正式宿主验收以 Unity 6000.4.2f1（7a4c1aeef971）/ URP 17.4.0 / Test Framework 1.6.0 为目标。原 Unity 6000.0.0f1 仅为历史基线。原 `unity/` 宿主保持；URP 与日漫适配器在隔离副本接入，6000.4 走原生 Render Graph，旧版适配器兼容路径不计入本轮结果。
- URP 17 描边使用现有 Shader pass 的渲染器列表、活跃颜色和只读深度。保留 URP 14/Compatibility Mode 的执行路径；两条路径分别验收。Unity 宿主 Render Graph 不代表已实现 Fate 跨宿主 Render Graph。
- 房间配置沿用 Fidelity Profile；暂不把跨厂商同场混用作为基础验收前提，也不架构性禁止未来做合成桥。
