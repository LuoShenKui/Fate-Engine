# Native Runtime 与编辑器接入记录

独立 Demo 制作和发行验收按当前指示暂缓。当前交付重点是可独立构建的 Runtime、直接运行 Native 项目的编辑器、源码依赖边界与技术栈。

## 已核对

- master 基线 f5e5a06 的 842 条文件映射及 NPR 3582e63 的 137 条文件映射与 Git 对象匹配。
- Native 着色器的共享实现位于 style/rendering/anime，CMake 和源码分发无需 Unity 目录。
- 编辑器默认入口 NativeWorkspace 调用 Tauri 的 native_start、native_stop、native_status。运行参数通过独立参数传递，不通过 shell。
- 配置的路径保存在本机 localStorage。运行日志在 Tauri 应用日志目录。进程退出会被状态查询回收，编辑器退出会清理运行时子进程。
- 本轮 TypeScript 检查、Vite 构建和 Tauri Rust 桌面构建通过。
- 旧预览包的 132 帧 Metal 验证通过。该证据对应旧包，不能证明本轮新源码已通过图形验收。
- Rust 原有 27 项测试含 30 秒稳定性验证通过。编辑器原有 5 项 Rust 测试通过。
- 新编辑器 .app 已通过桌面点击验证。启动进程 7111，重启后进程 7117，停止后状态恢复。界面读取到项目、Metal 和 miniaudio 日志。该操作使用已有 Native 可执行文件，新的共享 Shader 路径仍需完整重编译。

## 仍需建设

Fate Render Graph 的资源 DAG、角色资产及蒙皮、场景 NPC 导航、场景音源、完整资产传递依赖和跨平台场景着色器仍待实现。当前接入程度见技术栈文档。

历史资产发布预检发现 8 个包合计缺少 25 个声明文件。发布器会在写公告或分发物前阻断，原始内容留档。新运行时测试项目不依赖这些资源。

## 历史文件

unity、adapters/unity 与旧编辑器导出源码保留历史记录，不属于当前构建的运行依赖。没有继续维护 Unity 兼容目标。旧预览包暂存，当前不会重新制作或发行独立 Demo。


## 工程编辑器界面复验

本轮全量 TypeScript 检查、Vite 生产构建及 Tauri .app 调试构建通过。桌面加载 navigation.project.json 后显示 Player 和 door 两个实体，选择 Door 可读取 locked=true 与 position_meters=[4.5,0,2.4]。资源浏览器显示 Project、Brick Lock、Asset Manifest 和 Anime Ramp。工具栏启动 Native 进程 8334，停止后恢复编辑模式，控制台显示 Metal 及 miniaudio 日志。

此验证使用已有 Runtime 可执行文件。GUI 为 Tauri + React，未接入 Dear ImGui。属性只读和独立游戏窗口仍是当前实现边界。
