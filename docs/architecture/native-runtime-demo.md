> 当前范围调整：独立 Demo 制作与验收暂缓。本文件保留场景计划，当前进度以 [接入记录](native-room-acceptance.md) 和 [技术栈](native-tech-stack.md) 为准。

# Fate Native Runtime Demo — Vertical Slice

> 状态：研发目标与验收契约（不是已实现功能）。
>
> 目标：在不启动 Unity 或 Unreal 的情况下，使用 Fate 自己的 Editor/项目格式/Native Runtime，加载并运行一个可交互的 3D 小场景。
>
> 首个 Demo 名称：**Fate Native Room**。

## 1. 实施顺序

1. **迁移与开源骨架。** 完成现有文件的去向和消费者核对，验证包路径、旧数据、协议、测试及构建入口。Native 基础设施使用锁定版本的开源组件，逐项验证构建和实际调用。
2. **接入 Fate 特色。** 用 Fate Asset Runtime 加载并校验 Recipe、Brick、Lockfile 与 Asset Manifest。Render Graph 管理渲染通道，World Kernel 保持命令、规则、状态和回放的权威。
3. **集成 NPR。** 将已审查的 NPR 契约和算法接到 Native Render Graph，使用原生 GPU 结果完成视觉验收。Unity 适配器用于历史宿主和对照。
4. **制作和验收 Demo。** 在以上依赖明确后，完成可独立运行的房间、编辑器启动和分发包。前几阶段可用最小测试程序验证组件。

本分支已经有 SDL3 + bgfx 的构建入口及 macOS Metal shader 编译链。原生帧循环通过 Flecs 调度 PostFrame 图形提交，macOS ARM64 已验证 Metal 启动。Flecs 的 OnUpdate 阶段推进 Jolt 的 60 Hz 刚体模拟。NPR 源文件此前已通过 `e75b3c8` 进入研发分支。第三阶段的首条原生 Ramp 链路已复用共享配置和 Unity 适配器的 FateRamp 算法，Metal 像素验收覆盖两个色阶，以及同一光照下门板描边的关闭与开启。门板和角色占位体复用 FateOutline 的像素宽度算法，真实角色描边仍待验收。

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

| 长期子系统 | 依赖边界 | 当前落地 |
|---|---|---|
| 平台 | SDL3 | 已接入窗口和原生窗口句柄，版本已锁定 |
| RHI | bgfx，保留其他 RHI 的验证空间 | 已接入 bgfx，版本已锁定。Metal shader 编译链已有源码及构建定义 |
| ECS | Flecs | 已锁定 v4.1.6，链接静态库并接入帧调度；实时实体/组件在后续功能中建立 |
| 物理 | Jolt Physics | 已接入 60 Hz 固定步长和刚体碰撞烟测，角色控制器待接入 |
| 动画 | ozz-animation | 已验证双轨采样、权重混合与父子骨骼矩阵；角色资产和蒙皮待接入 |
| 导航 | Recast & Detour | 三角面烘焙、绕障寻路与网格外终点拒绝已在 macOS 验证，场景和 NPC 待接入 |
| 音频 | miniaudio | 已验证 macOS 默认播放设备启动和离线立体声混音；场景音源与空间衰减待接入 |
| Render Graph | Fate 管理渲染通道和资源 | 原生执行路径待实现 |
| Asset Runtime | Fate 管理资产协议和加载链路，用 cgltf 解析 GLB | 已验证嵌入缓冲区、索引、节点层级和实例坐标，并将磁盘 GLB 接入 Recast 和 Metal 几何绘制；运行时已从项目描述联动 Recipe、本地目录锁、Brick 和 Asset Manifest，支持校验摘要后绘制 GLB；待接入归档包、传递依赖、材质和蒙皮 |

### 第一批必须进入垂直切片的基础设施

| 责任 | 组件/方案 | 说明 |
|---|---|---|
| 窗口、键鼠、手柄 | SDL3 | 平台和输入，不承担 Fate Renderer |
| 实时实体/组件 | Flecs | 仅管理 Native Runtime 实时实体 |
| 物理/碰撞/角色控制 | Jolt Physics | Fate Physics Adapter 统一接口 |
| 渲染后端 | bgfx 为首选验证对象，SDL3 GPU API 为对照；Diligent Metal 后端因商业许可暂不采用 | 不在对照结束前把候选写死为正式依赖 |
| glTF/GLB 运行时读取 | cgltf | 统一导入 Fate Asset Runtime |
| 开发调试 UI 候选，尚未接入 | Dear ImGui | 计划用于内部 Debug/Profiler 面板；当前主编辑器已使用 Tauri + React |
| 性能分析 | Tracy | CPU/线程/帧时间分析 |

### 第二批按真实场景需求接入

| 组件 | 接入条件 |
|---|---|
| ozz-animation 角色动画 | 使用符合 Fate Humanoid Standard 的真实角色，验证骨骼、动画资产与 GPU 蒙皮 |
| Recast & Detour 场景导航 | 场景加入自主导航 NPC 后，使用场景资产烘焙并验证动态障碍 |
| miniaudio 场景音频 | 门、脚步和环境音源进入场景后，验证空间衰减和设备切换 |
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

首个门交互已使用随程序构建的 Rust 子进程与逐行 JSON 消息。Rust 持有门状态，Native 发送输入并接收结果。已验证锁门拒绝、开关、内存快照恢复、恢复后重放同一命令，以及磁盘快照跨进程恢复。Recipe 的门铰链位置和 Rust 门状态共同驱动 Metal 门板与 Jolt 碰撞体，并已用像素读回和通道射线验证。Recipe 也可设置原生角色出生点，胶囊角色在实际 GLB 碰撞网格上移动和跳跃，门交互由 Rust 根据角色距离与锁定状态判定。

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

- WASD/手柄移动、跳跃、相机旋转。已接入 WASD、跳跃、第三人称跟随与鼠标环绕，并用 Metal 读回确认跟随画面中有角色。手柄仍待验收。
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

当前已有 macOS ARM64 本地预览包，可从独立目录经 LaunchServices 启动，已验证解包后使用内置项目执行完整烟测并跨进程恢复磁盘快照。该预览使用临时签名，最低 macOS 版本由实际构建记录。面部与头发着色、真实角色、人工试玩、编辑器一键运行及其他平台发行仍按本节验收。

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
