# Native 云端构建记录

基线：研发分支 `ff149483a77b5e975e4367cf25f1e10c79822756`，不使用开发者 Mac、既有本机可执行包或未提交文件。独立 Demo 暂缓。

| 检查 | 证据 | 结论 |
| --- | --- | --- |
| Native 合规入口 | 旧版本在只有 Native 锁和合规政策的工作目录中失败；`caa0932` 修复后，入口回归 4/4；全量合规的结果与旧版完全一致 | 修复仅限 Native 模式；不宣称全量依赖合规通过 |
| 远端基线构建 | [GitHub Actions 49582470435](https://github.com/LuoShenKui/Fate-Engine/actions/runs/49582470435) | Windows、Linux 停于 Recast 的旧 CMake policy；macOS 被取消 |
| Recast/Detour | 同一锁定源码在 Linux / CMake 4.5.1 上默认配置复现失败；应用 `503cd10` 中与正式 CMake 相同的局部 policy 后，配置、Recast 和 Detour 静态库编译均通过 | 已确认局部修复，无全局 policy 放宽、无依赖升级；非整引擎验收 |
| Linux 运行入口 | 工作区私有 sysroot 补齐 X11 开发包后，SDL 检出动态 X11，使用 Rust 1.94.1、Release | 完整链接和 CTest 需在成功退出后另记，不能用上面的组件编译替代 |
| World Kernel 门模块 | Linux 从锁文件编译并运行 `cargo test --locked --manifest-path runtime/door_core/Cargo.toml`，再显式运行被忽略的门模块 soak | 常规 26 项及独立 30 秒 soak 通过；不等于 C++ 宿主通过 |

原生编辑验收标准保持不变：真实视口、选择实体、修改与撤销、保存、重开、运行并保住编辑状态。构建和功能证据分开，不用灰盒或旧 Tauri 项目查看器替代。
