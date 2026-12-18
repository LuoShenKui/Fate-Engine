# Master 文件映射审计

> 状态：第一轮文件级盘点（路径分类 + 关键文件内容抽查），不是删除清单，也不是已完成的逐行代码审查。
>
> 审计基线：`master` @ `f5e5a06062502c42446c2418e387fbd51052df3d`。
>
> 完整文件清单：[`master-file-migration-map.csv`](./master-file-migration-map.csv)。该 CSV 为 master 上每个 Git Blob 提供路径、字节数、Blob SHA、所属模块、初步处理意见、目标架构位置和审计级别。

## 1. 审计原则

1. 不因技术栈调整而删除历史成果。
2. 先保留原始文件和 Git 历史，再做适配、重构或替换。
3. “替换实现”不等于“删除契约”；例如最小渲染探测代码需要被真正的 RHI 替换，但 Render Graph 设计与渲染配置契约仍有价值。
4. 任何自动分类都只是初判。CSV 中标记为“路径初判”的文件必须在后续内容审查中确认。
5. 空的 `.gitkeep` 只表示预留目录，不代表模块已经实现。
6. 代码是否保留，必须同时看调用关系、测试、协议兼容性、依赖、许可证和实际运行证据。

## 2. 本轮确认的仓库事实

- master 有 842 个 Git Blob，目录树完整且未截断。
- `systems/brick/packages/` 与旧 `packages/` 中对应的 134 个文件，Blob SHA 完全一致；它们是重复镜像，不是两套独立实现。
- `runtime/door_core` 已包含 World Core、Runtime Core、事件总线、协议、状态、快照/回放、NPC 意图/对话和校验代码；它不是完整的通用游戏帧循环，但也绝不是应删除的 Door Demo。
- `editor/app` 是已有的 Tauri + React + TypeScript 专业编辑器原型，包含 Composer、Graph、Asset Library、验证和 Unity 导出相关代码。
- `render/minimal_backend.cpp` 通过环境变量模拟 Vulkan 可用性；它不是实际 Vulkan、Metal 或 DirectX 后端。
- `CMakeLists.txt` 当前构建的是 Door Demo Core 和最小渲染探测目标，尚未构建独立游戏 Runtime。
- `unity/` 是现有宿主验证与导入器，不应进入未来 Native Runtime 的强制依赖链。
- 当前 CI workflow 只配置 `workflow_dispatch`，不能把分支 PR 上的一次成功检查误认为 master 已有持续自动 CI。
- `core/`、`world/`、`simulation/`、`narrative/`、`ai/`、`asset/` 中不少位置仍是空目录占位；需要保留目标结构，但不能计作已实现模块。

## 3. 关键模块处置决定

| 现有模块 | 处理决定 | Native 目标位置 | 说明 |
|---|---|---|---|
| `docs/Vision.md`、`docs/Architecture.md` | 保留并统一 | Canonical Architecture | 以完整独立游戏引擎为根定位 |
| `docs/Target.md`、`docs/FrameWork.md`、`docs/FirstStep.md` | 历史归档 | Design History | 保留决策过程，不能覆盖当前总纲 |
| Fate Asset Protocol / 3D / Humanoid 标准 | 保留并升级 | Asset & Interchange Standards | 是跨工具、跨宿主的长期资产 |
| Brick Contract / 42 个 Brick 包 | 保留并完善 | World Asset / Gameplay Components | 需补真实资源和 Runtime 执行验证 |
| 旧 `packages/` 镜像 | 过渡兼容后消除重复维护 | `systems/brick/packages/` | 先迁工具与测试路径，不能直接删 |
| Publisher / Lockfile / Validator | 保留并重构 | Asset Registry / Package Manager / Validator | 增加真实依赖闭包、签名/校验和来源治理 |
| Recipe / Composer | 保留并增强 | Project & World Assembly | 目前是规则/原型，不应宣传为通用 AI 自动装配 |
| Tauri Editor | 保留 | Fate Editor | 去除 Unity 专属耦合，连接 Native Runtime |
| Rust `door_core` | 保留并提炼 | Fate World Kernel | 管世界语义、命令/事件、状态、快照和回放；不承担实时渲染帧循环 |
| C++ Door Demo | 归档并抽取回归用例 | Native Runtime Tests | 保留早期行为契约，不作为新引擎架构 |
| `render/minimal_backend.*` | 替换实现 | Fate RHI / Render Graph | 当前为探测/模拟骨架，不能当成真实后端 |
| Unity Importer / DOTS Demo | 过渡保留 | Legacy Unity Adapter | Native Demo 达到独立运行前不删除 |
| NPR Unity Package | 保留于 NPR 分支，审核后整合 | Unity Adapter + Native NPR Port | Unity C# Binder 不能直接进入 Native Core；Shader/数学/Style Contract 可移植 |
| 测试、Fixtures、Perf 报告 | 保留并分层 | Native / Protocol / Adapter Tests | 历史证据应绑定提交 SHA 与测试环境 |
| 空目录占位 | 保留目录意图，逐步由真实实现替代 | 对应模块 | 不计为完成度 |

## 4. 必须解决的仓库结构问题

### 4.1 Brick 双目录

发布与脚手架、校验、回放、兼容矩阵和旧门 Demo 的默认包根已统一到 `systems/brick/packages/`。发布工具接受包名、规范路径和旧 `packages/<name>` 参数，均使用规范目录。旧清单中的 `packages/…#anchor` 由发布预检在规范目录中解析。新生成的清单和目录源 URI 指向规范目录。

根目录的 `packages/` 保留为兼容快照，供旧的显式 lockfile 路径和历史元数据引用。新增和更新包只写规范目录。移除旧快照前，需核对仓库外调用者和已发行包的引用。

### 4.2 Unity 导入器存在两处目录

Unity 工程从 `unity/Assets/FateUnityImporter/` 编译导入器。旧 `unity/FateUnityImporter/` 有 6 个文件，其中 1 个与当前宿主版本相同，另外 5 个存在内容差异。旧版本已按原字节迁至 `adapters/unity/archive/FateUnityImporter/`。仓库内唯一引用旧目录的白盒结构检查已改为验证实际宿主路径。

### 4.3 语言边界

- C++：Native 实时 Runtime、平台、ECS/物理/渲染适配。
- Rust：World Kernel、因果/命运/长期状态、快照/回放等确定性领域逻辑。
- TypeScript：Editor、Composer、项目工具。
- C#：仅保留 Unity 兼容宿主与历史验证；不作为 Native Runtime 的必需语言。

实时 ECS 和世界语义状态必须定义单一权威来源，禁止 C++ 与 Rust 各自维护互相竞争的完整世界副本。

### 4.4 现有依赖合规基线

首次把现有 `tools/check_dependency_compliance.py` 接入 Native CI 后，发现 master 的完整 Cargo + pnpm 检查本身并不干净：部分 pnpm lock 包缺少许可证元数据（`LICENSE_UNKNOWN`），并且 `@vitejs/plugin-react`、`vite` 等触发了现有 `patch_only` 升级策略告警。

这不是 Native 新依赖引入的失败。为避免掩盖历史问题，也避免让 Native N0 被旧元数据阻塞，本分支增加了 `--native-only` 模式，只对 `native/dependencies.lock.json` 中固定 Commit、SPDX 许可证和来源进行独立检查。完整 Cargo/pnpm 合规问题仍然保留为单独整改事项，不能通过关闭检查或随意放宽策略来消除。

## 5. 逐文件审查状态

CSV 中每个文件都已有一条映射记录。当前分为：

- **内容及用途已核对**：已明确保留位置和使用边界；生成物与待接入反例仍需在对应工具链验收。
- **已核对并运行**：已确认实际消费者，并运行了相应的回归入口。
- **内容已抽查**：关键文档、目录、协议、构建入口和核心实现已阅读。
- **路径初判**：根据路径、扩展名和模块归属给出初步建议，仍需读内容和检查调用关系。
- **待逐文件复核**：无法仅凭文件名安全判断。

本表的目标不是一次性给 842 个文件盖章，而是保证每个文件都有明确去向，并在迁移 PR 中逐步把初判升级为经过证据确认的最终决定。

## 6. 当前验收边界

- Brick 的默认入口和 Unity 旧导入器已迁移。根目录仍有 Brick 兼容快照，已验证 22 个分区、性能、回放、Schema 和旧门回归文件的实际消费者及运行结果，其余 33 条路径初判已完成用途核对。全表 842 条都有处置决定；Tauri 生成物仍需随桌面构建复核，3 个旧 Recipe v0 反例尚未接入自动回归。
- 全包发布缺少 7 个资源包的 payload：`door_lock_assets`、`gameplay_audio_assets`、`gameplay_fx_assets`、`loot_chest_assets`、`melee_enemy_assets`、`ranged_enemy_assets`、`realistic_humanoid_assets`。目录和 manifest 已有映射，实际资源需要补齐后才能发布。
- Native 开源骨架、Fate 特色、NPR 与 Demo 的执行顺序及验收见 [Native Runtime 方案](./native-runtime-demo.md)。
