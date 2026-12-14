# Fate Native Runtime Demo — Vertical Slice

> 状态：研发目标与验收契约（不是已实现功能）。
>
> 目标：在不启动 Unity 或 Unreal 的情况下，使用 Fate 自己的 Editor/项目格式/Native Runtime，加载并运行一个可交互的 3D 小场景。
>
> 首个 Demo 名称：**Fate Native Room**。

## 1. 为什么先做垂直切片

不先实现一整套引擎，再最后尝试拼起来。选择一个小而完整的场景，逼出真实引擎需要的接口和系统。

Native Room 是引擎技术验证 Demo，不等同于商业 Starter Project。商业 Starter Project 仍需在其后达到完整 Gameplay Loop、UI、音频、动画、存档、Build/Packaging 和可继续开发的标准。

## 2. 场景范围

第一版使用灰盒/程序化几何，避免等待尚未具备的商业资产：

- 一个室内房间：地面、墙体、门洞、基础灯光。
- 一个玩家角色：第一版可用 Capsule/占位模型，具备第三人称移动、转向、跳跃和相机控制。
- 一扇门：使用现有 `fate.door.basic` Brick 契约，支持靠近提示、交互、开/关、锁定/拒绝。
- 一个触发区域：进入后发布标准事件。
- 一份 Fate Recipe + Brick Lockfile + Asset Manifest。
- 一份可保存和重新加载的 World Snapshot。
- 一套最小 NPR 风格：Ramp/Cel 阴影；轮廓可作为后续小版本，不阻断首个窗口与交互闭环。

灰盒不是最终美术质量。后续用符合 Fate Humanoid Standard 的真实角色和场景资产替换，不改变世界/交互协议。

## 3. Native Runtime 技术边界

### 第一批必须进入垂直切片的基础设施

| 责任 | 组件/方案 | 说明 |
|---|---|---|
| 窗口、键鼠、手柄 | SDL3 | 平台和输入，不承担 Fate Renderer |
| 实时实体/组件 | Flecs | 仅管理 Native Runtime 实时实体 |
| 物理/碰撞/角色控制 | Jolt Physics | Fate Physics Adapter 统一接口 |
| 渲染后端 | bgfx 为首选验证对象，SDL3 GPU API 为对照；Diligent Metal 后端因商业许可暂不采用 | 不在对照结束前把候选写死为正式依赖 |
| glTF/GLB 运行时读取 | cgltf | 统一导入 Fate Asset Runtime |
| 开发调试 UI | Dear ImGui | 仅用于内部 Debug/Profiler 面板，不替代 Tauri Editor |
| 性能分析 | Tracy | CPU/线程/帧时间分析 |

### 第二批按真实场景需求接入

| 组件 | 接入条件 |
|---|---|
| ozz-animation | 引入第一份真实、符合 Fate Humanoid Standard 的 Rigged Character 后，完成 Skeleton/Clip/Blend 验收 |
| Recast & Detour | 场景加入需要自主导航的 NPC 后，验证 NavMesh 烘焙、寻路和动态障碍 |
| miniaudio | 门/脚步/环境声进入场景后，完成混音、空间衰减和设备切换 |
| Assimp | 离线导入 FBX/OBJ 等非 glTF 来源资产时接入；运行时优先使用 Fate Cooked Asset/GLB |
| meshoptimizer | 资产 Cook Pipeline 加入 Mesh 优化和 LOD 阶段时接入 |
| KTX2 / Basis Universal | 纹理 Cook Pipeline 和目标 GPU 格式策略确定后接入 |
| ONNX Runtime | Native Demo 主闭环稳定后，单独验证异步小模型推理，不进入游戏帧循环 |

所有依赖必须记录：精确版本/Commit、许可证 SPDX ID、来源、构建选项、平台覆盖、更新策略和漏洞处理责任。现有许可证策略须先扩充并通过 SPDX 表达式校验，不能因组件“开源”就跳过许可证审查。RHI 选型记录见 [native-rhi-selection.md](./native-rhi-selection.md)。

## 4. Runtime 与 World Kernel 分工

- **C++ Native Runtime**：SDL3 主循环、Flecs 实时实体、Jolt 物理、渲染提交、输入、资源句柄和帧级调度。
- **Rust World Kernel**：世界语义实体、命令/事件、规则校验、长期状态、快照/回放、因果与命运。
- **唯一权威原则**：同一状态只能有一个权威所有者。实时 Transform/碰撞状态归 Native Runtime；持久世界事实和规则结果归 World Kernel。两边通过版本化命令/事件协议同步，不能复制两套互相竞争的 ECS。
- 第一版优先采用明确、可测试的 JSON/二进制消息边界；是否使用 C ABI、sidecar 或进程内桥接，先用延迟、可靠性、内存所有权和崩溃隔离实验决定。禁止未经审计把 Rust/C++ 对象指针跨 FFI 边界传递。

## 5. 与现有资产的映射

| 现有资产 | Native Demo 用法 |
|---|---|
| Fate Asset Protocol | 项目/资产身份、版本、来源和许可 |
| Fate 3D Asset Standard | GLB 坐标、单位、Pivot、Bounds、材质语义 |
| Fate Humanoid Standard | 第二阶段真实角色与动画验收 |
| Brick Contract | Door、TriggerZone 的交互/状态/验证契约 |
| `systems/brick/packages/door` | Demo 门资产/逻辑包来源 |
| Brick Lockfile | 锁定 Demo 依赖版本和摘要 |
| Recipe / Composer | 作为场景描述与可重复组装输入 |
| Validator / Publisher | 加载前校验、依赖闭包和资源完整性 |
| Rust `door_core` | 复用现有 Door/World 命令事件、状态、快照与回放能力；先补足通用接口 |
| C++ Door Demo | 作为早期行为参考和回归样例，不作为新 Runtime 主体 |
| Tauri Editor | 最终负责创建/打开项目、检查 Recipe/Asset、启动 Native Runtime |
| Unity NPR PR #94 | Unity Adapter 与视觉参考；可移植的数学/Style/Shader 逻辑单独移植，不把 Unity API 带入 Native Core |

## 6. 里程碑与验收

### N0 — Native Window & Build

- CMake/Ninja 可构建 Native Runtime。
- SDL3 创建窗口，处理窗口关闭、键盘、鼠标和 DPI/尺寸变化。
- 选择的后端在目标开发机真实初始化 GPU；禁止“模拟 Vulkan 可用”替代实际初始化。
- CI 在至少一个桌面平台执行真实构建和启动烟测。

### N1-A — Shader Compiler Bootstrap

- 使用仓库锁定的 bgfx/bgfx.cmake 源码构建上游 `shaderc`，不复制或重写第三方编译器。
- macOS CI 使用 Metal profile 编译一组最小 Fate Cel/Ramp 顶点与片元 Shader，生成可验证的 bgfx shader 二进制。
- Shader 编译失败必须使 CI 失败；不能只验证 shaderc 可执行文件存在。
- 本阶段只证明 Shader 源码、varying 定义、bgfx 预处理和 Metal 编译链成立；不宣称运行时已加载 Shader 或完成视觉验收。
- Windows DXIL 与 Linux SPIR-V 编译链分别完成工具链、许可证、运行时/再分发审查后再启用。

### N1 — Scene & Asset

- 加载版本化 Fate Demo Project、Recipe、Lockfile。
- 从 GLB 或程序化几何创建地面、墙、门和玩家。
- 对缺失资产、版本不兼容、许可证缺失给出可定位错误。
- 相同 Recipe + Seed + Lockfile 产生一致的场景结构摘要。

### N2 — Player & Physics

- WASD/手柄移动、跳跃、相机旋转。
- Jolt 碰撞和角色移动；角色不能穿墙或穿门。
- 固定/半固定时间步，帧率变化不造成物理爆炸。
- Tracy 能看到主循环、物理和渲染耗时。

### N3 — Brick Interaction & World State

- 玩家进入门的交互范围出现提示。
- 按 E 触发标准 Interact 命令。
- 未锁门打开/关闭；锁门返回 OnDenied。
- 交互事件进入统一事件记录。
- 保存、退出、重新加载后门状态一致。
- 重放同一输入/Seed 得到一致的门状态和世界摘要。

### N4 — Fate NPR & Presentation

- Native Renderer 实现最小 Ramp/Cel 光照。
- 同一场景可切换基础 PBR 与 NPR Track（先保证 NPR 验收质量）。
- 轮廓、面部/头发特殊处理逐项移植并有图像回归证据。
- 与 Unity NPR 结果进行定性/定量对照；不能宣称像素一致，除非验证通过。

### N5 — Editor Launch & Packaging

- Tauri Editor 能打开 Demo Project、显示资产/Recipe/校验结果。
- 点击 Run 启动独立 Native Runtime，不启动 Unity/Unreal。
- 能停止/重启 Runtime，读取日志和验证报告。
- 构建一个可分发的独立 Demo 包。

## 7. 首个 Demo 的完成定义

以下条件全部通过才算 Native Room 完成：

1. 干净环境可构建，依赖版本可复现。
2. 不安装、不启动 Unity/Unreal 也能运行。
3. 能从 Fate 项目文件加载场景。
4. 玩家移动、相机、碰撞、门交互真实可用。
5. Brick/Recipe/Lockfile/Asset Manifest 的校验路径真实执行。
6. 状态可保存、加载、回放。
7. 有真实 GPU 渲染，不是占位后端或截图演示。
8. 有自动化测试、运行录屏/截图、性能报告和构建产物。
9. 所有失败均有报告；不以跳过测试、放宽阈值或模拟成功作为验收。

## 8. 不纳入首个垂直切片的内容

- 完整开放世界和大规模 NPC 人群。
- 完整 AI Game Assembly。
- 完整 NPC LLM 推理。
- 多人网络。
- 完整商业级角色动画库。
- 所有 NPR 风格。
- 所有桌面和主机平台一次性支持。

这些能力应由首个 Demo 反向推动架构，不应阻塞最小闭环。
