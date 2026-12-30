# Fate Technical Art Authoring 0.1.0
One **local Blender 4.3+ extension** wrapping the original Fate Studio and Artist Pigment add-ons. Source files are byte-identical to published Fate Engine branch checkpoint e8a5c2d; the extension adds a unified manual readiness dashboard. Original MPL-2.0 license retained. No network service, no automatic installation, no private assets, no runtime sign/Cook/bind and no production character.

## 安装与使用
1. 下载 `fate_authoring-0.1.0.zip`，无需解压。Blender 4.3 或更高版本：Preferences → Get Extensions 的下拉菜单 → **Install from Disk**，选择 ZIP 后启用。若之前已安装独立的 Fate Technical Art Studio / Fate Artist Pigment 两个插件，先禁用它们；合并扩展会拒绝冲突的重复注册，不改动已有插件或美术数据。
2. 在 3D View 按 N 打开侧栏，选择 **Fate Art**（几何工作台）或 **Fate Pigment**（贴图工作台）。两处顶部的 **Fate Authoring Readiness** 面板提供同一份手动刷新状态。点击 Refresh authoring readiness；不要将快照当实时验收。
3. 建议先打开配套 `Fate-authoring-portable-sample.blend`。它是两个简单测试球及三个原始模拟贴图的**非角色美术样例**，有 3 个正交相机、21 个标志点、实际 B04 骨骼静止矩阵、明确角色、UVMap、一个显式 blink 测试绑定和已审核的模拟贴图。它不是可用于游戏的人物。无需外部贴图目录即可打开；仅明确批准的模拟贴图被打包，没有参考图或私密路径。
4. 新项目使用自己保存的原始 Blender 美术母模（不使用示例球体作为角色），Fate Art 初始化正交相机、导入授权本地参考、调整标志点、雕刻和重拓扑。几何体和中性表情外形应先通过人工视觉审查，之后才标记稳定 Fate 节点、canonical role 及动态形变绑定。
5. 使用实际 Fate 模板的 Fate_Head 静止矩阵；创作场景世界须与模板 armature-local meters 一致。几何源/映射导出由原 Studio 操作完成，贴图不得混在几何源里。制作贴图时在 Fate Pigment 选定原始角色和明确 UV，创建原始画布或注册授权本地 PNG、显式确认原创/许可和当前像素/UV 审查，独立预览和导出草稿。
6. Readiness 中 **SOURCE_PREFLIGHT_PASS** 只表示当前几何源、静止骨骼帧、显式角色/表达检查通过；**DRAFT_PREFLIGHT_PASS** 只表示当前已注册贴图草稿通过审核/隐私/UV 检查。任一项可独立 BLOCKED；改动后刷新。界面列出角色、稳定节点、UV 层、显式表达计数、当前审核的贴图语义和问题。不需等待签名或运行时结果即可继续艺术创作。
7. 后续现有 Fate binder/Cook、贴图语义组装、签名材质和运行时组合验收必须单独执行。界面始终明确“Art approval: human review required / Runtime binding/signing: NOT VERIFIED / Product acceptance: NOT CLAIMED”。

## Stable project workflow
Keep the original artist-owned .blend and source texture files in durable project storage. Use exact tagged source mesh names, stable node names and UV; save local editable source regularly. Local references remain local guides, never packed implicitly in the clean geometry or draft pigment bundle. If a reference is part of a working .blend, do not publish that workfile blindly. The pigment workflow only blocks exact known guide bytes/decoded pixels, not transformed derivatives; explicit artist rights attestation and review are still required. Separate artist visual approval, editable source, geometry preflight, raw map review, actual runtime Cook/material signing, and product approval.

## Technical proof and limitations
Extension source uses Blender's built-in extension manifest and no network permissions. Actual CLI build/validate/install-file into an isolated cloud local repository, real registration and two disable/re-enable cycles, persistent sources and reviewed map entries tested. Cold reopen of the portable mock sample and refreshed status are separate checks. Source and map preflights are the original published validators; the readiness panel runs these on explicit refresh and stores a dated snapshot, but does not publish/export/sign. Desktop human usability and actual game art/runtime performance remain unverified.
