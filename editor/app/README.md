# Fate 原生编辑器

默认入口 NativeWorkspace 采用工程软件布局，通过 Tauri 读取项目文档并管理独立 Native Runtime 进程。菜单、工具栏、层级树、属性面板、项目资源与控制台都位于同一工作区。属性当前只读，3D 渲染使用独立 Native 窗口。

1. 按 native/README.md 构建 fate_native_room，Rust World Kernel 随目标构建。
2. 在 editor/app 运行 pnpm install --frozen-lockfile，再运行 pnpm run tauri:dev。
3. 在工作区填写 Runtime 可执行文件与 Fate 项目 JSON 的绝对路径。
4. 点击运行、停止或重新启动，查看实时状态及最近运行日志。

macOS 本地调试应用位于仓库 build/editor-native/Fate Editor.app。当前界面以独立窗口运行项目，未将 GPU 画面嵌入编辑器。日志保存在 Tauri 应用日志目录，配置保存在本机。

旧 Composer、Unity 导出与白盒界面源码保留为迁移历史，未被默认入口导入。当前不维护 Unity 兼容目标。独立 Demo 制作暂缓。架构与技术栈见 docs/architecture/native-tech-stack.md。
