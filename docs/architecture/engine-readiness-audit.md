# Fate Engine 实际完成度、编辑器路线与分支合并审计

核对日期为 2026-12-14，工作区为 Fate-Engine-native-runtime。本文按源码、远端 API 和本次会话中的执行记录评估。独立 Demo 的内容制作与发行继续暂缓。本次工作只审计和修正文档。

## 结论

当前成果是可独立启动的原生运行时原型，以及能查看项目并启动运行时的桌面工具。通用开源基础库已有实际调用，但尚未组成开发者能独立制作游戏的完整引擎。当前项目查看器也没有达到场景编辑器的功能要求。

此前报告的三个问题需要纠正。

1. 把“锁定依赖、链接成功、测试通过”概括为“骨架接入完成”，掩盖了动画、导航和音频仍缺少场景消费者。
2. 将有菜单和面板的项目查看器描述为工程编辑器，缺少了创建与修改场景、保存、撤销、拾取、变换操作和运行时同步。
3. 技术栈图把计划中的 Render Graph、Lighting 与交互音连到了正常帧循环，看起来像已经落地。实际通道需要逐项验收。

这些问题来自实现范围和报告准确性。开源库能够减少底层工作，不能自动提供项目模型、资产管线、编辑器和游戏制作闭环。

## 一、当前证据分为三份状态

| 状态 | 核对结果 | 能证明什么 |
| --- | --- | --- |
| 远端 master | f5e5a06062502c42446c2418e387fbd51052df3d | 既有引擎方向文档和旧工程 |
| 远端 Native 集成分支 | af6e27ee35a1033ac44c1be95f9bba4a634b17b3 | 已提交的 SDL3/bgfx bootstrap、Shader 编译和迁移清单 |
| 本地工作区与本地应用 | 本文写入前 Git status 有 98 条记录，含 47 条修改、45 条未跟踪及 6 条暂存移动。未跟踪目录项并不等于单文件数量 | 新子系统、Native 项目加载、共享 Shader 目录和新版项目查看器多数在此，尚未提交或推送 |

远端 CI 的成功不能覆盖本地未提交源码。本机已有包的运行结果，也不能覆盖后来修改的全部源码。

本次会话已有的本机执行记录包括旧 Runtime 包的 132 帧 Metal 冒烟、Rust 27 项原有测试含 30 秒稳定性测试、编辑器构建，以及工程工作区的项目读取、实体属性选择、Native 启停和日志查看。证据边界与具体记录见 [接入记录](native-room-acceptance.md)。

## 二、开源骨架实际接到了哪里

| 模块 | 当前接入 | 场景制作所缺 | 源码位置 |
| --- | --- | --- | --- |
| SDL3 | 窗口、键鼠事件、原生句柄、Rust 子进程通道 | 完整编辑器焦点、输入映射、手柄验收 | native_window.cpp、native_session.cpp |
| bgfx | macOS Metal 初始化、静态几何绘制、描边、GPU 读回 | 正式材质、纹理、蒙皮、编辑器离屏视口、可配置渲染路径 | scene_renderer.cpp |
| Flecs | Physics 与 Present 两个系统阶段调度 | 实体身份、组件注册、反射、序列化、编辑器选中实体到 Runtime 的映射 | native_session.cpp |
| Jolt | 固定步长、GLB 静态碰撞、门碰撞、角色胶囊、相机射线 | 编辑器创建与修改碰撞、更多场景回归、一般实体绑定 | physics_world.cpp |
| ozz-animation | 双轨采样、混合、局部到模型空间测试 | 角色导入、动画资源、状态切换、蒙皮与正常帧循环消费者 | animation_pose.cpp、animation_smoke.cpp |
| Recast / Detour | 冒烟中烘焙测试几何和查询绕障路径 | 正式导航资产、场景 NPC、移动控制与动态障碍策略 | navigation_mesh.cpp |
| miniaudio | 正常启动播放设备，冒烟验证离线 PCM 混音 | 资产音源、脚步、门交互音、空间参数与生命周期 | audio_engine.cpp |
| cgltf | 自包含 GLB 三角面、索引、节点层级变换 | 材质纹理、skinning、动画、资源缓存与重新导入 | scene_geometry.cpp |
| Dear ImGui | 没有接入依赖锁和构建 | 固定版本、SDL3 平台后端、bgfx 绘制后端、docking、编辑器控件 | 当前仅有文档候选 |
| RmlUi / Nuklear | 没有接入 | 按后续游戏 UI 的实际需求选一个方案 | 无实际目标 |
| Fate Render Graph | 设计文档，当前渲染器直接组织通道 | 资源声明、依赖验证、编译与执行、诊断 | docs/RenderGraph.md |
| Fate Asset Runtime | Recipe、直接本地 Brick、manifest/GLB 摘要和指定兼容声明 | 依赖闭包、导入与 Cook、缓存、材料绑定、通用实例化 | native_project.cpp |
| Fate World Kernel | 独立 Rust 门规则、事件、门状态快照和恢复 | 完整角色与世界状态、通用命令、快照版本及场景身份 | world_kernel.cpp、fate_world_kernel.rs |
| Fate NPR | Ramp 和代理体描边进入 Metal 路径 | 真实角色的 Face/Hair/Eye、材质语义、艺术光照、视觉稳定性 | native/shaders、style/rendering/anime |
| 当前编辑器 | Tauri/React 项目读取、只读层级和属性、Native 启停日志 | 真实场景编辑、嵌入视口、保存、撤销、变换、资产拖入、Play 状态隔离 | NativeWorkspace.tsx、native_runtime.rs |

Lua/sol2、AngelScript、Wren、ENet、GameNetworkingSockets、Box2D、Rapier、Assimp 等没有成为当前 Native 目标依赖。用户列出的同类库是候选集合，无需全部叠加。当前已有 Jolt 与 cgltf，新增另一套物理或导入器要有具体使用需求。

Flecs、Jolt 等版本和提交在 [依赖锁](../../native/dependencies.lock.json) 中。原生许可证预检检查的是声明和来源，不能证明功能完整或性能达标。

## 三、Tauri、React 和原生编辑器的判断

Tauri 使用 Rust Core 与系统 WebView 进程，前端 HTML/CSS/JavaScript 通过 IPC 与后端交互。这个机制适合项目管理、配置、目录和发布工具。把它用于实时 3D 场景编辑，需要额外解决 GPU 图像共享或窗口嵌入、缩放、输入焦点、拾取、拖放、跨进程状态与同步。当前仓库尚未解决这些问题。

不能从当前粗糙界面推导出“业界不用 Tauri/React”，也不能宣称其必然帧率低。本项目没有做过可比较的延迟、显存或复杂场景性能基准。当前无法编辑场景的直接原因，是相关能力未实现。

针对本项目 C++20、SDL3、bgfx 的实际基础，建议下一阶段采用以下路线。

- 原生场景编辑器采用 SDL3 + bgfx + Dear ImGui docking，直接显示 bgfx 离屏场景纹理。
- 使用同一套场景、组件和资产模型支撑 Editor 与 Runtime。选中、Inspector、Gizmo 和保存通过编辑命令修改模型。
- Tauri/React 暂作已有项目工具，停止为其继续堆叠新的核心 3D 编辑功能。先交付原生编辑器的最小编辑闭环，再处理旧工具归档。
- 游戏内 UI 另行按需求选择。Dear ImGui 首先承担开发工具，不自动提供正式游戏 HUD 的设计与资源体系。
- 如果后续面向大量复杂桌面文档、无障碍和系统控件需求，可另行评估 Qt。当前缺少这项选型所需的需求和测量，不再同时建设第二套主编辑器。

这是一项有源码依据的新建议，尚未实施。Dear ImGui 提供绘制数据、输入交互和 docking 能力，实体反射、Gizmo、Undo/Redo、项目存储和资产系统仍由 Fate 集成。换库本身没有完成这些功能。

官方依据见 [Tauri 进程模型](https://v2.tauri.app/concept/process-model/) 与 [Dear ImGui 上游](https://github.com/ocornut/imgui)。前者说明 WebView/IPC 架构，后者说明 C++ GUI 的定位。上述项目路线是本次工程判断。

## 四、距离可以做 Demo 的引擎还缺多少

先固定验收目标。目标是单机 macOS、一个可编辑房间、一个带动画角色、一扇可交互门、必要场景音效、最小 NPR、存读档和可独立构建。开发者可以在编辑器修改场景、保存、运行、退出后再打开同一项目。其他平台发行、联网、大模型、开放世界和大型内容库不进入这次估算。

| 工作包 | 必须交付 | 验收方式 | 粗估工程人日 |
| --- | --- | --- | --- |
| A 可复现集成基线 | 整理本地改动、精确依赖、统一构建入口和 CI 触发 | 干净 checkout 构建，不依赖旧本机包，错误使构建失败 | 3–5 |
| B 原生编辑器底座 | ImGui docking、SDL3 输入、bgfx 后端、离屏视口、焦点与缩放 | 调整面板与窗口后画面和输入正常，无静态截图代替视口 | 6–10 |
| C 场景与编辑命令 | 实体/组件权威、反射、选择、变换、Inspector、保存、Undo/Redo、Play 隔离 | 新建两个实体，移动并撤销，保存重开，Play 后编辑状态可恢复 | 7–12 |
| D 角色和资产管线 | 一套合法角色、材质纹理、骨架、ozz 动画与蒙皮 | 同一资产导入、运行、重新导入，移动和跳跃切换动画 | 6–10 |
| E 可玩的世界闭环 | 触发、门、完整玩家与门状态保存、场景音源、NPR 材质 | 玩家实际操作并跨进程恢复同一状态，音画跟随事件 | 5–9 |
| F 构建和验收 | 项目打包、资源闭包、日志、GPU/输入/存档与性能记录 | 移到干净目录独立启动，按固定用例重现，无开发路径泄漏 | 4–7 |

上述合计 31–53 工程人日。再留约 25% 的集成和平台问题余量，约 39–66 工程人日。按一名熟悉 C++/图形工具链的工程师全职投入，是约 8–14 工作周的规划量级。此数为低置信度的工作分解估算，未计角色原创美术制作和新需求，不能当成已经验证的完成日期。B 与 C 完成一次原生编辑闭环后应重新估算。

如果只手工改 JSON 并做固定灰盒试玩，可以跳过大部分编辑器建设，所需工作量会明显下降。但那项交付无法证明引擎支持开发者制作 Demo，因此不作为当前目标的完成条件。

最需要先消除的不确定性是原生 GUI 与 bgfx 的实际后端适配、角色素材与导入链、场景数据的唯一权威。导航 NPC、脚本和网络可按首个 Demo 的玩法选配，完整 Render Graph 的高级资源优化也无需一次全部实现。最小通道职责和可诊断执行顺序需要先明确。

独立 Demo 制作仍暂缓。本表描述恢复制作前的引擎建设计划。

## 五、远端分支现在能否都合并

### 实时核对结果

| 远端分支 / PR | Head | 当前事实 | 建议 |
| --- | --- | --- | --- |
| master | f5e5a06 | 当前远端主线 | 保留基线 |
| feat/anime-npr-ramp，PR #94 | 3582e63 | Draft，可合并，19 提交、137 文件；NPR 算术与契约 workflow 成功 | 已完整包含在 #95 的提交历史里，不必再独立重复合入 |
| feat/native-runtime-demo，PR #95 | af6e27e | Draft，可合并，58 提交、154 文件；NPR workflow 与 Native bootstrap 三平台构建成功 | 可以作为唯一集成入口，但应先提交本地成果并验证新的提交 |

来源为 [远端分支列表](https://api.github.com/repos/LuoShenKui/Fate-Engine/branches?per_page=100)、[PR #94](https://github.com/LuoShenKui/Fate-Engine/pull/94)、[PR #95](https://github.com/LuoShenKui/Fate-Engine/pull/95) 和 [Native CI run](https://github.com/LuoShenKui/Fate-Engine/actions/runs/49188392013)。NPR run 分别为 49017893988、49188392005。

本地 git merge-base 已确认 f5e5a06 和 3582e63 都是 af6e27e 的祖先。当前远端只有以上三个分支，本地显示的 docs 分支属于旧 remote-tracking 引用，不应当作仍存在的远端分支。

### 合并结论

Git 层面两个 PR 都 clean，可以做合并操作。按“把目前全部成果整合进主线”的目标，目前不能直接把远端现状一键全合并后宣布迁移完成，因为新版 Native/Editor 核心成果尚在本地工作区。

推荐只更新并合并 #95 一次。NPR #94 的提交已经被 #95 包含。#95 合并完成后，核对内容和 GitHub 对 #94 的状态，再关闭仍未自动结束的重复 PR。无需为了这项收敛继续长期保留两条研发线。

本次请求是在询问合并状态与要求写文档，没有执行远端合并、关闭 PR、删除分支或推送本地成果。

### 合并前的具体工作

1. 按迁移、Native 接入、共享 NPR、编辑器、文档拆分现有未提交修改。逐项确认未跟踪源码、fixtures 和共享 HLSL 纳入提交，排除 rustc 本机缓存。
2. 从新提交干净构建并运行现有必需检查。三平台 CI 只报告各自实际完成的范围，macOS 执行现有 Metal 用例。
3. Native workflow 的 paths 需要覆盖 runtime/door_core、style/rendering/anime 和共享 profile。当前本地 workflow 没有覆盖这些路径，相关修改可能漏触发。
4. 修正 PR #95 的名称、范围和说明，将独立 Demo 暂缓写清楚。将本地编辑器证据绑定新提交，不沿用旧 head 的成功记录。
5. 审查完新提交后解除 Draft 并合并 #95。此合并可以交付研发基线，无需等完整引擎建成，但必须如实写明未完成的功能。

## 六、接下来优先做什么

先完成 A，再用 B 与 C 验证“打开项目 → 原生视口 → 选择实体 → 修改变换 → 撤销 → 保存 → 重开 → 运行”的完整路径。这个路径成立后再接 D、E、F。

每一项对外状态分别记录依赖锁定、构建、正常运行调用和功能验收。不得把空目录、只读 JSON 面板、旧包、CPU Shader 算术或初始化设备当作对应完整子系统的完成证据。
