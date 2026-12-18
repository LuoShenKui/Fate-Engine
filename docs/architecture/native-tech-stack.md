# Fate Native 技术栈与模块边界

当前建设范围是独立 Native Runtime 与编辑器。独立 Demo 的场景、美术和发行验收已暂缓。完整引擎的远期范围见 [Architecture](../Architecture.md)，本页只描述这条路径。基线、版本和验收分别查 [迁移清单](master-file-migration-map.md)、[依赖锁](../../native/dependencies.lock.json) 和 [接入记录](native-room-acceptance.md)。

## 当前已实现的执行路径

完整能力审计、编辑器 GUI 路线、剩余工作量和远端合并建议见 [引擎实际完成度审计](engine-readiness-audit.md)。下图只列正常运行的当前调用，测试与目标能力见后文表格。

```text
Tauri / React 项目查看器
    ├── 读取 Project / Recipe / Lock / Manifest / Ramp JSON
    └── 启停独立 Native 进程，读取日志
                  │
C++ Native Runtime
    ├── 项目加载 → 摘要校验 → 静态 GLB 几何
    ├── SDL3 输入 → Jolt 角色与碰撞 → 第三人称相机
    ├── Flecs 帧调度 → bgfx 绘制 / Ramp / 代理体描边 → Metal
    ├── 门命令 ⇄ Rust World Kernel → 门状态与快照
    └── miniaudio 默认设备初始化

仅冒烟执行的能力
    ozz 姿势采样与混合 / Recast 烘焙与 Detour 查询 / 离线音频混音

尚未实现
    Dear ImGui 原生编辑器 / 通用 Fate Render Graph
    带动画蒙皮角色 / 场景音源 / NPC 导航 / 可编辑场景闭环
```

## 基础设施用哪些开源组件

| 职责 | 依赖与版本 | 对应实现与边界 |
| --- | --- | --- |
| 平台、事件和进程 | SDL3 3.4.22，Zlib | `native_window.cpp`、`native_session.cpp`、`world_kernel.cpp`。窗口句柄交给 bgfx，物理和音频有各自的驱动 |
| 实时 ECS | Flecs 4.1.6，MIT | `native_session.cpp`。帧阶段调度，游戏实体组件待扩展，不负责存档协议 |
| 物理与相机遮挡 | Jolt 5.7.0，MIT | `physics_world.cpp`。1/60 秒步长，每帧最多追赶四步。GLB 静态网格、门体和虚拟胶囊角色 |
| 动画 | ozz-animation 0.17.0，MIT | `animation_pose.cpp`。采样、混合、局部到模型空间。当前已验证双轨采样和混合，角色资产及蒙皮待接入 |
| 导航 | Recast Navigation 1.6.0，Zlib | `navigation_mesh.cpp`。回归从场景三角面生成导航网格并查询路径，场景 NPC 待接入 |
| 音频 | miniaudio 0.11.26，Unlicense 选项 | `audio_engine.cpp`。正常启动打开设备，回归验证离线混音，场景音源待接入 |
| 图形后端 | bgfx `61b4c8b`、bx `65b866c`、bimg `8ac8ecf`，BSD-2-Clause | `scene_renderer.cpp`。macOS 使用 Metal，锁定的 bgfx.cmake `9784f15` 和 shaderc 只参与构建 |
| 资产解码 | cgltf 1.15、PicoSHA2 1.0.1、nlohmann JSON 3.11.3，均为 MIT | `scene_geometry.cpp`、`native_project.cpp`。JSON 头文件来自同一份锁定 ozz 源码 |
| 构建与编辑器 | CMake 3.30+、C++20、Rust 2024、Tauri 2、React 18、TypeScript 5、Vite 6 | Native 入口在 `native/CMakeLists.txt`，Editor 在 `editor/app`，Rust 依赖各自使用 Cargo.lock |

依赖复核使用仓库根目录下的 `python3 tools/check_dependency_compliance.py --native-only`。工具核对 Native 组件的来源、固定提交和许可证声明。它不能代替构建脚本审查、漏洞扫描或全仓依赖检查。源码更新要同时核对锁、实际构建输入和分发包 Notices。Windows D3D12 和 Linux X11/Vulkan 目前只有启动层目标。完整场景的 shader 工具链及设备验收仅针对 macOS。

## Fate 自己维护什么

- **Asset Runtime** 负责项目格式、包选择、兼容性、摘要与场景组装。规范包位于 `systems/brick/packages/`。当前接入 `fate.door.basic`。本地目录锁的 checksum 固定 manifest 原始字节，资产摘要固定 GLB。首版只加载指定的直接依赖。
- **World Kernel** 复用 `runtime/door_core` 的规则，使用独立 Rust 进程与逐行 JSON 消息。门锁与开关由 Rust 决定。Jolt 拥有即时位置与碰撞，角色位置存档尚未实现。门板和碰撞体都从一个铰链姿态计算。
- **Render Graph** 是后续 Fate 自研模块。当前渲染器直接组织绘制、描边和读回，尚未实现通用资源 DAG。目标见 [Render Graph](../RenderGraph.md)。
- **Anime NPR** 读取共享风格参数，编译 PR #94 的纯数学 HLSL。历史 C# Binder、URP 和采集工程仅留档，不进入当前构建。场景运行时无需 Unity 或 Unreal。

## 维护入口

| 需要更改 | 首先查看 |
| --- | --- |
| 场景、角色出生点、触发区、门 | [运行时测试项目](../../native/fixtures/navigation.project.json) 及同目录 Recipe |
| 操作、相机与物理 | [帧循环](../../native/src/native_session.cpp)、[相机](../../native/src/player_camera.cpp)、[物理](../../native/src/physics_world.cpp) |
| 门规则、触发与快照 | [Rust 会话](../../runtime/door_core/src/bin/fate_world_kernel.rs)、[Brick](../../runtime/door_core/src/runtime.rs) |
| 风格、通道与图形后端 | [共享风格](../../style/profiles/anime/)、[原生着色器](../../native/shaders/)、[渲染器](../../native/src/scene_renderer.cpp) |
| 编辑器和独立包 | [桌面端](../../editor/app/src-tauri/src/)、[构建与打包](../../native/README.md) |


## 编辑器 GUI 的实际状态

主编辑器使用 Tauri 2 和 React 18。Dear ImGui、RmlUi、Nuklear 均未加入当前依赖锁及构建，先前表格中的 Dear ImGui 属于候选计划。

当前默认布局包含菜单栏、运行工具栏、左侧层级树、中央场景区域、右侧属性面板、底部资源浏览器与控制台。项目读取通过 native_project 加载真实项目、Recipe、Brick Lock、Asset Manifest 和 Anime Profile。层级筛选、实体选择、JSON 属性查看、运行、停止和重启已接通。属性目前只读，中央区域未嵌入 3D 画面，Native 运行时使用独立窗口。通用停靠布局与 Dear ImGui 运行时调试面板尚未实现。


## 编辑器下一阶段建议

当前 Tauri/React 工作区是项目查看与运行工具。建议 SDL3 + bgfx + Dear ImGui docking 承担后续原生场景编辑，现有 Tauri 暂留项目工具。本建议尚未实施，当前仍未接入 Dear ImGui。选型依据、成本和验收见 [完整审计](engine-readiness-audit.md)。
