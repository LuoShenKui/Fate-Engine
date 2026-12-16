# Native 云端构建记录

基线：研发分支 `ff149483a77b5e975e4367cf25f1e10c79822756`，不使用开发者 Mac、既有本机可执行包或未提交文件。独立 Demo 暂缓。

| 检查 | 证据 | 结论 |
| --- | --- | --- |
| Native 合规入口 | 旧版本在只有 Native 锁和合规政策的工作目录中失败；`caa0932` 修复后，入口回归 4/4；全量合规的结果与旧版完全一致 | 修复仅限 Native 模式；不宣称全量依赖合规通过 |
| 远端基线构建 | [GitHub Actions 49582470435](https://github.com/LuoShenKui/Fate-Engine/actions/runs/49582470435) | Windows、Linux 停于 Recast 的旧 CMake policy；macOS 被取消 |
| Recast/Detour | 同一锁定源码在 Linux / CMake 4.5.1 上默认配置复现失败；应用 `503cd10` 中与正式 CMake 相同的局部 policy 后，配置、Recast 和 Detour 静态库编译均通过 | 已确认局部修复，无全局 policy 放宽、无依赖升级；非整引擎验收 |
| Linux 运行入口 | 云端 `8adeb58`，工作区私有 sysroot、动态 X11、Rust 1.94.1；Release 主程序链接完成，CTest 4/4：GLB 导入、项目加载、World Kernel 联动、跨进程磁盘存档 | Linux 无界面基线通过；非全新机器复现，不覆盖实时视口、视觉、Windows 或 macOS |
| World Kernel 门模块 | Linux 从锁文件编译并运行 `cargo test --locked --manifest-path runtime/door_core/Cargo.toml`，再显式运行被忽略的门模块 soak | 常规 26 项及独立 30 秒 soak 通过；不等于 C++ 宿主通过 |

原生编辑验收标准保持不变：真实视口、选择实体、修改与撤销、保存、重开、运行并保住编辑状态。构建和功能证据分开，不用灰盒或旧 Tauri 项目查看器替代。

## 原生场景编辑命令：`9a785a2`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交于云端研发分支 | 编辑与运行复用 `LoadNativeProject` 及 Recipe 步骤，不新增场景格式；现有 v1 只接受门 Brick 的位移编辑 |
| 编译 | Linux Release 通过 | `fate_native_room` 与 `fate_native_editor_test` 均重新链接；未推送远端，未测其他平台 |
| 功能 | CTest 5/5 | 原有 4 项通过；新用例用真实项目装载入口，核验同类实例独立编辑、越界和非有限坐标拒绝、撤销重做分支、Play 数据副本隔离。同类双实例在测试内构造；没有启动 Play 运行时 |
| 交互与视觉 | 未验收 | 尚无界面、保存与重开、实际 Play 或视觉证据。下步接同一 Recipe 的持久化，再接原生视口 |

## 原生场景存储：`177c041`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交 | 打开时捕获 Project 与 Recipe 来源；保存仅更新变化的门位移。未改内容保留，无改动不重写；通过同文件系统暂存和替换提交。 |
| 编译 | 云端 Linux Release 通过 | 原生运行入口与两项编辑测试重新链接；Windows 与 macOS 未验证。 |
| 功能 | CTest 6/6 | 用隔离的真实项目副本测试无改动、位移、撤销保存、两编辑会话冲突、外部修改、写入占用；同一加载入口重开，两进程走通数据和无界面 World Kernel。 |
| 交互与视觉 | 未验收 | 无实时视口、UI Inspector 或实际 Play 流程。基线的几何 Shader 仍仅编 Metal，Linux 原生视口不能据此验收。 |

保存保护覆盖合作的编辑会话及保存前已发生的文件变更，不宣称对抗外部进程在检查与替换之间的竞争，不保证断电持久性。

## Linux Vulkan 视口前置：`631d4f3`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交 | 复用同一组几何及描边着色器，添加 Linux SPIR-V 生成及可选的 Vulkan 无窗口项目像素测试；原 Metal 编译探针保留 |
| 编译 | Linux CMake 生成和新入口 C++ 语法检查通过，完整编译进行中 | 固定版本 shaderc 的首次编译尚未生成四个着色器，也未重新链接整套运行时；不能沿用前一提交的 CTest 6/6 作为本提交结果 |
| 图形环境 | 软件 Vulkan 独立离屏读回通过 | 同一 bgfx、固定 Mesa Lavapipe，8×8 渲染目标读回 `158671ff` 与预期一致；只证明云端能执行 Vulkan 通道，不证明 Fate 场景或编辑器已经通过 |
| 功能与视觉 | 均待验收 | 后续必须实际读回当前 Fate 项目的像素；桌面窗口、编辑器视口交互、实际 Play 及美术仍分别待验收 |

云端 Xvfb 不能打开 X11 本机套接字；项目无窗口烟测使用 GPU API 自身的离屏目标，不依赖 Xvfb，不允许回落为 Noop。
