# Fate Technical Art Authoring 0.9.0
One **local Blender 4.3+ extension** wrapping the original Fate Studio and Artist Pigment add-ons. Source files are byte-identical to published Fate Engine branch checkpoint e8a5c2d; the extension adds a unified manual readiness dashboard and explicit local geometry-only handoff. Original MPL-2.0 license retained. No network service, no automatic installation, no private assets, no runtime sign/Cook and no production character. The optional Handoff button runs only the existing local geometry bind tool on explicit request.

## 安装与使用
1. 下载 `fate_authoring-0.9.0.zip`，无需解压。Blender 4.3 或更高版本：Preferences → Get Extensions 的下拉菜单 → **Install from Disk**，选择 ZIP 后启用。若之前已安装独立的 Fate Technical Art Studio / Fate Artist Pigment / Fate Original Key Pose Authoring / Fate Artist Garment Studio / Fate Face Retopology Workbench / Fate Hair Plates / Fate Artist Eyelid Review 插件，先禁用它们；合并扩展会拒绝冲突的重复注册，不改动已有插件或美术数据。
2. 在 3D View 按 N 打开侧栏，选择 **Fate Art**（几何工作台）或 **Fate Pigment**（贴图工作台）。两处顶部的 **Fate Authoring Readiness** 面板提供同一份手动刷新状态。点击 Refresh authoring readiness；不要将快照当实时验收。
3. 建议先打开配套 `Fate-authoring-portable-sample.blend`。它是两个简单测试球及三个原始模拟贴图的**非角色美术样例**，有 3 个正交相机、21 个标志点、实际 B04 骨骼静止矩阵、明确角色、UVMap、一个显式 blink 测试绑定和已审核的模拟贴图。它不是可用于游戏的人物。无需外部贴图目录即可打开；仅明确批准的模拟贴图被打包，没有参考图或私密路径。
4. 新项目使用自己保存的原始 Blender 美术母模（不使用示例球体作为角色），Fate Art 初始化正交相机、导入授权本地参考、调整标志点、雕刻和重拓扑。几何体和中性表情外形应先通过人工视觉审查，之后才标记稳定 Fate 节点、canonical role 及动态形变绑定。
5. 使用实际 Fate 模板的 Fate_Head 静止矩阵；创作场景世界须与模板 armature-local meters 一致。几何源/映射导出由原 Studio 操作完成，贴图不得混在几何源里。制作贴图时在 Fate Pigment 选定原始角色和明确 UV，创建原始画布或注册授权本地 PNG、显式确认原创/许可和当前像素/UV 审查，独立预览和导出草稿。
6. Readiness 中 **SOURCE_PREFLIGHT_PASS** 只表示当前几何源、静止骨骼帧、显式角色/表达检查通过；**DRAFT_PREFLIGHT_PASS** 只表示当前已注册贴图草稿通过审核/隐私/UV 检查。任一项可独立 BLOCKED；改动后刷新。界面列出角色、稳定节点、UV 层、显式表达计数、当前审核的贴图语义和问题。不需等待签名或运行时结果即可继续艺术创作。
7. **Fate Handoff** 侧栏：选择本地可信 Fate 源码目录、原始 rig template .blend、干净 Studio 导出文件夹（source.blend、mapping.json、studio-receipt.json）、可选的已审核 pigment-manifest.json 和一个尚不存在的输出文件夹。先点击 Validate selected exact staged inputs 检查 SHA-256、模板匹配、源对象及角色和贴图文件。明确确认所选本地代码可信后，才点击 Run existing Fate geometry bind ONLY（再次确认）。
8. 后续 native review/Cook、贴图语义组装、签名材质和运行时组合验收必须单独执行。界面始终明确“Art approval: human review required / Runtime binding/signing: NOT VERIFIED / Product acceptance: NOT CLAIMED”。

## Stable project workflow
Keep the original artist-owned .blend and source texture files in durable project storage. Use exact tagged source mesh names, stable node names and UV; save local editable source regularly. Local references remain local guides, never packed implicitly in the clean geometry or draft pigment bundle. If a reference is part of a working .blend, do not publish that workfile blindly. The pigment workflow only blocks exact known guide bytes/decoded pixels, not transformed derivatives; explicit artist rights attestation and review are still required. Separate artist visual approval, editable source, geometry preflight, raw map review, actual runtime Cook/material signing, and product approval.

## Technical proof and limitations
Extension source uses Blender's built-in extension manifest and no network permissions. Actual CLI build/validate/install-file into an isolated cloud local repository, real registration and two disable/re-enable cycles, persistent sources and reviewed map entries tested. Cold reopen of the portable mock sample and refreshed status are separate checks. Source and map preflights are the original published validators; the readiness panel runs these on explicit refresh and stores a dated snapshot, but does not publish/export/sign. Desktop human usability and actual game art/runtime performance remain unverified.

## Explicit local Handoff (v0.2.0)
The artist selects the original approved .blend template and exact Studio clean export directory, optionally a reviewed raw pigment manifest from the same source nodes/roles. Output must be a new absent directory under an existing parent. **Validate** does not run tools or create output. It verifies template hash against Studio receipt, pure geometry source library metadata (explicit mapped objects, no images/rig/cameras), exact mapping/role/positive similarity, selected tool code digests and optional map SHA/declared reviewed metadata. Pigment paths must be exact portable registered filenames. This is staged-input validation, not UV0/pigment runtime binding.

Only deliberate trust of the selected local Fate checkout and pressing **Run existing Fate geometry bind ONLY** executes local code. Review the chosen checkout: the add-on does not sandbox trusted local Python against the operating system. Validation must still match all input/tool/output hashes when execution begins. The extension copies just explicit source/template/receipt and canonical workflow helper files into a unique temporary staging folder, then starts the same Blender executable with isolated child preferences, no autoexec, fixed runpy launcher/argv (no shell) and existing fate_artist_head_workflow.py bind subcommand. It does not invoke review, Cook, signature creation, shader conversion or native material assembly. No network operation or Mac auto-install.

Actual workflow/binder receipts and bound .blend/GLB digests must match the staged revision. If optional UV correspondence exists, the panel only reports literal verified/unverified/no-source-uv row counts from actual binder receipt and never claims raw pigment UV binding. On success output contains the original character.blend, character.glb, workflow.json, receipt.json plus artist-handoff.json and local bind log; optional reviewed-pigment-drafts/ contains only the selected manifest and declared map files byte-exact, unchanged and clearly **draft-only**. The panel displays a local status and can copy exact JSON for human review. On validation failure no output; on actual tool failure/cancel a unique local failure log is retained, never overwrite requested output. Final success uses atomic no-replace directory publish on supported platforms.

GUI operation runs a modal poll with Escape cancellation; cloud test uses the same process in background (synchronous wait). Linux CLI proof performed; desktop modal/Windows/macOS human interaction and device graphics remain unverified. For local failures revalidate and choose a fresh output. Native runtime review/Cook and artist approval must follow separate existing work.

## Fate Motion (v0.3.0)

In original Fate Blender rig, choose exact native rig GLB and original Move motion JSON, then create independent 12fps inspection draft. Select permitted bones or groups, rotate/key or commit a manual Pose Mode edit. Reset selected keys to original rotations at the current exposure; Undo last Fate edit restores only previously keyed values for that operation, at its original exposure, and refuses changed keys or uncommitted poses. Loop copy clears this single-step history. Wrist, root, pelvis, neck, legs and scale/location remain protected; supported fingers/thumb1 and torso/upper arm/elbow are editable. No source changes, signing, Cook, or physical/visual acceptance. The export keeps all original 24Hz native key times and exact protected leg rows. See standalone key-pose docs for details.

## Fate Garment (v0.4.0, local artist source only)

Create each independently authored panel as a flat XY mesh in real meters,
with no parent/modifiers and single-user data. Select it, choose a unique
Panel ID and click **Capture Flat Panel**. Flat and Arranged keys are
separate editable shape keys; choose Flat to edit pattern dimensions and
Arrange to place the 3D pieces around the original body. Apply object
scale first. Panel topology changes invalidate explicit paths; create a
new independent panel for new topology.

Select boundary edges in Edit mode and choose one endpoint vertex last
(active start). Record named seam side A and corresponding side B
explicitly. Ordered stable source vertex paths are recorded, no implicit
nearest weld or direction. Clear named side in Object mode to replace
its path. Equal vertex counts and paired edge metric mismatch ≤2mm,
matched structural pins (artist weight group FATE_GARMENT_PIN on panel),
no doubled boundary edge, and no initial body/nonseam self intersection
are required. Same-panel sleeve seams require distinct disjoint paths.
Intentional ease/gather seams not supported by this bounded matched seam
workflow.

Choose original evaluated body collider and select the artist panel
objects. Validate selected pattern without changes; Build Separate
Sewing Draft creates an independent Blender scene and exact collision
snapshot, never overwrites source objects. Explicit Run Bounded Sewing
Simulation executes Blender cloth sequentially 2–120 frames with finite
30N, body/self collisions and actual every-frame geometry/contact/strain
and final 2mm closure measurements. Draft cannot rerun stale cache;
rebuild new draft for new trial. Read-only local actual review can inspect
matching D2 pattern/receipt hash and show rejection, no source mutation.
Export Source Draft Manifest into new folder only, includes exact source
geometry/seam map and measured proof; no native cage, Cook, signature,
production art, dynamic acceptance or automatic weld. Single collider
proof does not certify hair/skirt/multi-pose/runtime; those are separate
Fate integration gates.

## Fate Retopo (v0.5.0, artist topology evidence only)

Optional artist mesh tool for explicit face/neck edge-cycle semantics
and landmarks and an actual source topology preflight; no automatic
character generation, binding, native Cook, signing or art approval.
Select an artist-created mesh in Edit Mode, select actual closed boundary
edge cycle, choose semantic role and Mark selected cycle. Re-select by
role to inspect the exact recorded edges. Mark explicit landmarks from
one actual selected vertex each. Audit in Object Mode checks labeled
eye apertures/orbital/nose/mouth/jaw/neck support cycles and explicit
landmark topology. Keep original artist topology and expression review
separate; raw unlabeled original meshes or benchmark reference assets
are not automatically admitted. Existing Garment/Art/Pigment/Motion/
Handoff modules are unaffected; no automatic binding or external asset
packing. The canonical module and exact standalone actual tests are
version checked at packaging.


## Fate Hair Plates (v0.6.0, secondary accents only)

**First sculpt and artist-approve one coherent original crown/temple/nape
volume.** Independent open curve plates are for secondary flow, silhouette
accent or paint-line authoring, NOT a replacement hair volume. An actual
original ten-guide bob trial was rejected visually (root arches and floating
segmented strips) and geometrically (folds and intersections). No character
art is bundled. The extension sidebar explicitly shows this limitation.

Open Fate Hair in the 3D sidebar. Use an explicit static neutral scalp/outer
mass mesh in metres; Add editable hair plate creates a new real Bezier guide
near the cursor (root width axis, per-knot radius/tilt, explicit width and
camber). Choose a role-marked material; select guides, build NEW preview,
audit exact source reconstruction, root spacing/UV/seam/material and source
overlaps, export a new review JSON only. Editing source or preview invalidates
the witness. No arbitrary contact exceptions, no native rig/physics/signing.
The synthetic two-strip sample is not hair art; see standalone Hair Plate
readme and rejected-original-bob evidence for actual technical limitations.

## Authored eyelid review (v0.6.0, source evidence only)

Under Fate Retopo, complete explicit artist topology/landmarks and a saved
source witness first. Choose two actual upper/lower closure pair vertices
at each ordinal from inner to outer, mark each pair independently for L/R.
Use artist-authored relative Blink shape key and separately authored explicit
closed eye proxy for each side; no inferred pairing or generated animation.
The canonical background saved-source review validates exact source/witness
SHA and nine sampled positions with strict geometry and proxy contact.
It does not assert projected iris/lid coverage, continuous animation,
rig binding, native export, signing or art. Standalone exact CLI command:

```sh
blender -b saved-artist-source.blend -t 1 --python-exit-code 9   --python fate_artist_eyelid_review.py -- witness.json EXACT_WITNESS_SHA   Artist_Blink Exact_Eye_L Exact_Eye_R NEW_receipt.json
```

The installed extension includes the exact published standalone Retopo,
Eyelid and Hair Plates source, with an explicit exact helper alias during
package import only (any pre-existing standalone module is restored).
No change to the prior Studio/Pigment/Motion/Garment/Retopo/Handoff/Readiness
module bytes, and prior 0.5 ZIP remains unchanged.


## Optional closed volume locks and curved eye patches (v0.7.0)

The existing extension includes the exact already-tested standalone source
modules `fate_hair_volume_lock.py` and `fate_artist_eye_patch.py`, with
their exact packaged HairPlate/Retopo helpers. **Both tools are off by
default.** In the Fate Hair sidebar's existing volume-first panel, click
**Enable closed volume lock review**; in the Fate Retopo sidebar's new
independent eye layers panel, click **Enable curved eye patch review**.
The same explicit choices are available in the extension Preferences.
Disabling a companion removes only this extension's registration, not
artist data. Save Blender user preferences if you want the explicit
choice persisted on another Blender start. A conflicting independently
registered standalone tool is refused without changing its ownership.
The existing base extension tools and old 0.6.0 ZIP remain unchanged.

Closed volume locks use actual manually edited wire sections, named
section groups `FateLockSection.000` (root) onward and precisely one
`FateLockSeam` vertex per ring, one distinct material with actual HairBase
or HairDetail role, plus an explicitly selected neutral scalp. The enabled
panel lets the artist tag the actual guide, build a fresh closed draft
and review its source/UV/root receipt. No automatic hairstyle or old mesh
template is supplied. See the canonical `hair-plate/CLOSED_VOLUME_LOCKS.md`.

Curved eye patches use actual manually authored two independently owned
sclera/iris disk meshes, marked outer rim/interior rows, existing editable
UV0, explicit material type (opaque sclera; opaque or actual packed RGBA
Blend iris) and an artist-selected world eye frame. The enabled panel
marks artist rows, tags explicit material roles, checks actual supported
layer depth/UV/geometry and optionally exports a new receipt. No sphere,
eye/face geometry generation, old index transfer or artistic approval.
See `ARTIST_EYE_PATCH.md` in the canonical source. The operation requires
explicit source mesh, frame, material and depth selection.

For local command/API users only the registration is toggled by:

```python
bpy.ops.fate_authoring.toggle_source_tool(tool="VOLUME_LOCK", enable=True)
bpy.ops.fate_authoring.toggle_source_tool(tool="EYE_PATCH", enable=True)
# Select the actual appropriate source and set canonical panel inputs.
# Explicitly call the existing operators when ready, e.g.:
# bpy.ops.fate_hair_volume.tag_guide()
# bpy.ops.fate_hair_volume.build_preview()
# bpy.ops.fate_hair_volume.review()
# bpy.ops.fate_eye_patch.mark_row()
# bpy.ops.fate_eye_patch.tag_material()
# bpy.ops.fate_eye_patch.review()
# bpy.ops.fate_eye_patch.export_review(filepath="/new/local/receipt.json")
```

Enabling either module never runs any of these artist operations, creates
any objects, changes a selected source mesh, imports textures or writes an
asset. Package contains source and manifest only, no prior visual reject,
private reference, synthetic fixture, actual character asset, automatic
signature or runtime admission. Artist ownership, actual geometry/UV
review, animation/contact, Native Project admission and product approval
remain separate.


## Optional selected scalp root witness (v0.8.0)

The local extension packages the exact already-tested, bounded-JSON
`fate_hair_root_witness.py` companion. This is an independent source
inspection only, not automatic anchoring or the full closed-lock audit.
All optional tools including it are off by default. Explicitly enable
**closed volume lock review** first in Fate Hair or Preferences; then
**Enable selected scalp root witness** in the same existing panel.
The root witness never activates its prerequisite automatically or
adopts independently installed standalone tools. Disable the root witness
first before disabling the closed volume prerequisite.

Select actual local static scalp and tagged artist wire guide in the
enabled root witness panel. Select one existing triangular scalp face,
place the 3D cursor strictly inside it and exit Edit Mode. Explicitly
capture a new JSON file (no overwrite) and later review that selected
file against the same exact sources. No implicit file reading/writing,
meshing, snapping, artist geometry/material/UV change, loft/non-root
admission, rig, native signing or art approval occurs on enable/disable.
See canonical `hair-plate/SELECTED_HAIR_ROOT_WITNESS.md` for exact source,
barycentric/root-normal/staleness and bounded-file contract.

```python
bpy.ops.fate_authoring.toggle_source_tool(tool="VOLUME_LOCK", enable=True)
bpy.ops.fate_authoring.toggle_source_tool(tool="ROOT_WITNESS", enable=True)
# Select actual artist inputs before explicitly invoking a source operation:
# bpy.ops.fate_hair_root.capture(filepath="/new/local/root-witness.json")
# bpy.ops.fate_hair_root.review(filepath="/chosen/local/root-witness.json")
bpy.ops.fate_authoring.toggle_source_tool(tool="ROOT_WITNESS", enable=False)
bpy.ops.fate_authoring.toggle_source_tool(tool="VOLUME_LOCK", enable=False)
```

Saved explicit opt-ins are restored in dependency order at the next Blender
start only when the saved state is consistent; malformed saved dependency
state refuses activation and rolls back this extension's own registrations
without silently activating the parent or rewriting preferences. Unloading
the extension removes its own dependents before prerequisites; independently
registered RNA owners are not adopted or removed. The prior 0.7.0 package and
all canonical source module bytes remain independent and unchanged.


## Optional artist EyeInk attachment (v0.9.0)

The extension packages the exact proven neutral
`fate_artist_eye_ink_attachment.py` module. All optional tools, including
EyeInk, start disabled. In the existing Fate Retopo **Independent eye layers
and ink** panel or extension Preferences, explicitly enable **artist eye-ink
attachment**. The canonical Retopo/Eyelid and EyePatch helper functions are
integrated by exact package identity. EyeInk uses only pure EyePatch UV
helpers, and does **not** require or automatically enable the optional curved
eye-patch module. EyeInk and EyePatch can be independently enabled/disabled.
The existing selected scalp root witness continues to require explicit
prior closed-volume opt-in; that dependency has not changed.

In the enabled EyeInk panel, choose the actual artist-created skin and
EyeInk strip source, actual upper rim/support/arc and selected exterior
band, then manually capture explicit selected triangle or directed upper
margin anchors for each actual strip vertex. Use the explicit source review,
new JSON export or separate nonexportable neutral preview operations only
when intended. See canonical `ARTIST_EYE_INK_ATTACHMENT.md` for the actual
dual raw-authored and rebuilt-preview geometry contract, exact pose/UV/source
witness and strict collision/ownership. Enabling the companion never
executes these actions, opens a witness, creates a source/preview mesh,
chooses or moves an attachment, edits any skin or texture, changes a
material, or writes a file. No alpha/art/pose/runtime acceptance is implied.

```python
bpy.ops.fate_authoring.toggle_source_tool(tool="EYE_INK", enable=True)
# Explicitly choose actual source inputs in the canonical EyeInk panel.
# Use the original capture/export/preview/review operators only on request.
# bpy.ops.fate_eyeink.review()
bpy.ops.fate_authoring.toggle_source_tool(tool="EYE_INK", enable=False)
```

Full/partial standalone RNA conflicts are refused without adopting or
unregistering their existing registration. Add-on unload removes only
its own classes/Scene properties; saved explicit opt-ins restore on cold
startup. Old package 0.8, exact existing canonical modules and source
fixtures remain unchanged. No artist asset or prior visual rejection is
bundled.
