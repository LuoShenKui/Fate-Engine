# Native static placement: first Recipe slice

The existing native Project descriptor still selects the base environment.
Recipe v1 optionally stores `static_instances`; it remains the source of truth
for placements, not the editor viewport or a second scene format.

```json
{
  "id": "lamppost-1",
  "asset_manifest": "props/lamppost.asset.json",
  "runtime_sha256": "<exact SHA-256 from the chosen Scene Asset revision>",
  "position_meters": [2.5, 0, -4]
}
```

The manifest path is relative to the project descriptor. Both the manifest
and the referenced GLB must resolve inside the project; one manifest may back
multiple independent instance IDs. The optional array is absent in old
Recipes, which retain their existing save identity. When present, instance ID,
revision, translation, yaw and scale contribute to the runtime layout identity so a save
cannot silently load against moved collision geometry. File reads go through
the same dependency recorder as the base scene.

By default the prop mesh participates in rendering, Jolt collision and Recast
navigation. Select **Collision → Visual only** on a prop to keep its rendered
and selectable geometry but exclude it from physics and navigation. Save
writes `"collision_mode": "visual_only"` to that placement; absent or
`"mesh"` uses the default. Undo/Redo and Duplicate preserve the setting.
Switching mode invalidates prior runtime checkpoints for that scene. Moving,
rotating and scaling a visual-only instance do not change its collision
identity. The base environment, doors and other props retain their own rules.

For furniture whose decorative mesh should not dictate its collision, open
**Collision → Box proxy**, set the local center and half sizes in metres,
then **Apply Box Proxy**. The selected box wireframe follows the placement's yaw
and uniform scale. Rendering and picking still use the original mesh. Save
writes `"collision_mode": "box"` with `collision_box.center_meters` and
`collision_box.half_extents_meters`. Jolt and Recast use the same box triangles;
the center and dimensions are part of checkpoint identity. Select **Mesh**
or **Visual only** to remove the proxy. This is one box per static prop, not
a dynamic rigid body. **Fit Box to Mesh** fills the uncommitted draft from
the bounds of the asset's referenced local triangles. Planar meshes get a
minimum thickness; the fit button is disabled if the bounds exceed the
supported box limits. **Apply Box Proxy** still commits the edit.

In an open native project with its base environment bound, use
**Place Static Asset → Browse Scene Assets**, choose a cooked Scene Asset
manifest already inside the project, enter XYZ in meters, then select
**Add Placement**. Repeated placements get stable instance IDs. Undo and Redo
re-project the current Recipe without writing it. Save verifies the asset
revision again before publishing the Recipe. The editor avoids displaying
stale geometry if the viewport cannot rebuild; use Retry viewport or Undo.

Select a rigid prop in the **Scene Hierarchy** or by clicking its geometry in
the viewport. Use **Apply Transform** for XYZ, yaw and uniform scale. For
direct placement, drag the red X or blue Z handle: the marker previews the
target position, and releasing commits one move. Escape or leaving the
viewport cancels without an edit. The mesh remains at its committed position
during the drag; use the numeric inspector for Y.

**Duplicate Instance** copies the applied transform and pinned asset revision
to a new instance one metre along world X, without copying files. An
unapplied inspector draft is not part of the copy. **Remove Instance** only
removes that placement, not the asset. These actions share Undo/Redo and
Save. **Base Color → Apply Color** stores an optional opaque linear RGB
override for the one selected instance; **Use Default** restores source colors.
The base environment and placed GLB primitives with an opaque, untextured
metallic-roughness base color use their authored linear RGB in the existing
scene ramp. The instance override takes precedence across its primitive
ranges without changing source assets, physics or navigation. Unhandled
materials continue to use the scene fallback. The first textured path only
uses an opaque material's embedded PNG or JPEG base color with valid UV0,
RGB factor, and declared repeat/clamp/mirror wrapping. It samples sRGB into
the same scene ramp and does not change picking, Jolt or Recast. An explicit
instance color override is solid by design; clearing it restores the source
texture. External URIs are never opened. UV transforms, additional material
maps, alpha materials and texture mipmaps are outside this first slice.

Play snapshots copy the geometry so the editable scene is not changed by
runtime writes. The editor export uses the existing native staging CLI. Running a UI test against a virtual
desktop is not artistic or real-hardware acceptance.

Regression checks:

- `fate_native_editor_empty_project`: editor and runtime reopen the same placements;
  Undo/Redo restore geometry; rejected assets and saves do not change data.
- `fate_native_static_placement_bundle`: builds and relocates a native bundle
  with two instances of a secondary asset, checks layout identity, and rejects
  a bundle whose secondary payload is missing.

## Test a scene without a door

A bound scene can enter **Play** without a door Brick. The native runtime
runs a copy of the current editor Recipe and starts a World Kernel with zero
door entities when applicable. The editor Play window can return with
**Escape** or by closing it; neither writes a Recipe or a standalone World
save. Editor-only selection and Undo history remain in the editor session.

The cloud Linux `fate_native_vulkan_editor_doorless_play` regression stages
a real GLB with a player and no Bricks, renders before and after an unsaved
static move, verifies a GPU readback difference, and checks the saved Recipe
and edit history. The existing door-specific smoke tests remain separate.
## Export and verify a scene without a door

Stage the **saved** Project with `native/stage_native_project.py --verify`.
It packages the exact dependency closure and starts the relocated runtime
and its Rust World Kernel before publishing. No placeholder Brick is added.
The exported application starts normally; `--check-bundle` validates the
file closure and exercises a recipe-bound empty-door snapshot/restore.
`--check-save PROJECT.json SNAPSHOT.json` also starts a fresh Rust process
and checks the saved layout identity, including placed props.

On a Vulkan build, `--smoke-bundle-headless --receipt NEW_FILE.json` additionally
reads back eight frames of actual runtime viewport output for a doorless
scene. This is a graphics smoke check, not a desktop or art acceptance.
The authored door fixture keeps its existing door interaction, collision,
and presentation assertions.

In the original editor choose **Export Project → Build Standalone** after
saving. The Project root defaults to the Project folder; for legacy projects
with shared assets, choose the enclosing directory that contains every
referenced file. Choose a new output directory; an existing directory is
never replaced. Exports capture the exact Project and Recipe bytes of the
saved edit session, not preview changes. If another process changed those
files, reload and review before exporting. The staging worker runs out of
process, checks asset redistribution and dependency closure, and validates
the staged runtime before publishing a package. This editor tool requires
Python 3.11+ on PATH and a matching packaged worker beside the editor build;
the exported game does not need Python.

`fate_native_doorless_bundle` and `fate_native_vulkan_doorless_bundle` exercise
a staged scene with a player and a revision-pinned prop. They delete the source,
rename the bundle, check world save reproduction, and make sure missing or
modified prop bytes are rejected before the kernel starts.

## New projects inherit the existing Fate style profiles

**New Project** copies the engine's canonical Classic Cel, Bishoujo and
Volumetric Anime preset and ramp bytes into the project's own `fidelity`
directory. Classic Cel is the initial default. An empty project still
contains no environment, character or gameplay data. Profiles remain
available after importing an environment and can be selected as the project
default without editing JSON. The runtime verifies their digests and the
ordinary bundle dependency recorder includes all six files; there is no
runtime dependency on an engine source checkout.

## Scene light versus character light

With a Fidelity profile and a bound environment, open **Scene key light**.
Azimuth and elevation preview the environment direction in edit and Play.
**Apply scene light** creates one undoable Recipe edit for the active profile;
**Save** persists it. **Discard scene preview** leaves the authored value;
**Restore preset light** removes its Recipe override. Neither control edits
signed Fidelity assets or changes the selected project default.

The scene uses its Recipe override; characters keep their own direction,
or the signed profile's original direction if they had no actor light.
Switching profiles discards both transient previews. This is a directional
scene control, not a complete local-light system or a time-of-day workflow.

### Import an uncooked static prop

In a saved Project with a bound environment, open **Place Static Asset → Import Prop GLB**.
Select a self-contained static GLB (up to 64 MiB) and enter the asset provenance,
license and position. **Import and Place** snapshots the exact source bytes and
verified metadata in a project-relative `prop-<sha256>/` Scene Asset. The placement
is one undoable Recipe edit; use **Save** to persist it. Undo removes the placement
but retains the verified asset for **Browse Scene Assets** and for redo. An import
with the same bytes never overwrites the first manifest or license; use the saved
asset to place another copy. Invalid files leave the Recipe and asset set unchanged.
Only referenced assets are included in a standalone package.

### Same-project regression

With the pinned CC0 avatar and Walk supplied to the existing Linux Vulkan test
configuration, `fate_native_vulkan_editor_project_workflow` starts at the
editor's New Project service, imports the environment and a raw prop, then
imports an avatar, binds it to the authored spawn, sets a three-clip locomotion
profile, and authors a prop tint and independent scene light. The test verifies
dirty export refusal, Play snapshot isolation, saved reopen, and standalone
startup after removing both the original input copies and source Project. The
idle/air inputs are held diagnostic poses derived from the pinned Walk. This
checks the composition of production editor services and an actual portable
runtime, not mouse input, shipping animation or visual sign-off.
