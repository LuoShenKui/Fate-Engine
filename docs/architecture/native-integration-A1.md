# Native 集成 A1 记录

日期为 2026-12-15。工作树为 Fate-Engine-native-runtime，HEAD 为 af6e27e。独立 Demo 和内容制作继续暂停。本批只修复 Native workflow 的依赖触发并建立隔离构建证据。

## 修改

- push 与 pull_request 同时覆盖 native、runtime/door_core、style/rendering/anime、style/profiles、systems/brick/packages、依赖政策及对应回归测试。
- 构建前运行 tools/tests/test_native_workflow_inputs.py。测试从 CMake 本地引用、Cargo 源树与项目 fixture 引用提取输入，核对两类事件的路径覆盖。
- 保留原 workflow 的分支、平台矩阵和已有 CTest 步骤。没有改动功能代码、暂存文件或旧 Tauri 工具。

## 验证

定向 unittest 三项通过。另做四次删除关键过滤项的变异验证，分别去掉 Rust、共享 HLSL、共享 profile、Brick 过滤后，依赖覆盖测试均失败。Native 依赖政策检查通过。

源码快照记录了本地未提交与未跟踪文件的实际字节，清单位于 [source-manifest.json](../../artifacts/native-A1/source-manifest.json)。清单本身的 SHA-256 为 4b6f49f03fcac7f2ca5a4f3933b33db3abfc5490533f292c0c3a8f8a220be408。不能仅用 HEAD 标识这份输入。

隔离目录为 /private/tmp/fate-native-A1。当前源码使用固定版本的十二份依赖源码归档，归档提交和 SHA-256 见 [dependencies.json](../../artifacts/native-A1/dependencies.json)。没有使用旧包或旧对象文件。CMake 通过 FetchContent 源目录覆盖和 FULLY_DISCONNECTED 配置使用这些源码，配置通过。本记录尚未验证直接联网拉取 Git 的干净构建。

首轮实际编译失败于 Rust serde_derive 的 dylib 加载，报 mis-aligned LINKEDIT string pool。移除最低 macOS 环境变量并显式使用本机 27.0 链接目标重试后，相同错误仍出现。环境为 macOS 27.0.1、Apple clang 21.0.0、rustc 1.94.1。完整 Native 链接、CTest 及 GPU 执行均未完成，不能标记构建通过。

快照额外包含编辑器 package.json 与 pnpm-lock.yaml，因为当前 dependency checker 即使使用 --native-only 仍读取它们的升级元数据。该行为留待后续小批修复。

## 后续入口

先在隔离目录检查 build-host.log 的 Rust 过程宏动态库错误，复核本机 linker 与 rustc 的兼容性。不要复用旧 Runtime 二进制替代此构建。解决后从 run_build.py 或 retry_build.py 的明确命令继续，完成链接和 CTest，再验证 Metal。根据最终工具链和源码重新记录 manifest 与环境。

[本批增量补丁](../../artifacts/native-A1/A1-only.patch) 基于修改前的脏 workflow，保留了此前已有变更。相关命令、两轮日志和环境均在 artifacts/native-A1。脚本内临时路径反映本机执行位置，迁移环境时需要调整。没有 stage、stash、reset、推送、解除 Draft 或合并。
