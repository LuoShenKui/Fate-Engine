# TriggerZone authoring in Fate native editor

The editor extends the existing signed Brick/Recipe workflow, using the
runtime TriggerZone primitive and existing Ozz/Jolt/Rust game path. It does
not add new scripting, collider geometry or a second scene renderer.

For an existing Project without the TriggerZone package, select **Install
TriggerZone Brick** in Scene Hierarchy. This explicit package installation
requires a clean saved editor session. The embedded manifest is the exact
canonical `systems/brick/packages/trigger_zone/manifest.json` bytes and
configure-time SHA-256, not a regenerated descriptor. The editor publishes
a project-local immutable manifest and same-directory lock revision, so
existing URI resolution is unchanged. It validates and atomically adopts
the new Project descriptor through the existing transaction/preflight.
Neither the previous lock nor Recipe is overwritten. Existing locked
TriggerZone packages are never silently replaced, and a missing, malformed,
occupied or out-of-project lock fails closed. Successfully installed package
revisions remain installed independently of Recipe undo history.

With a scene and authored player spawn, **Add TriggerZone** creates an
Inspector draft with a suggested unique ID, center and half-extents. No
Recipe mutation or disk write occurs until **Apply trigger draft**. Further
edits use the same inspector to change ID, center, half extents and enabled
state. Apply serializes the current staged Brick steps and validates them
against the existing signed loader. Duplicate/invalid IDs, out-of-range
meters, missing lock/manifest and invalid player binding fail before
changing the live Recipe. Revert/Cancel only changes the draft. The
hierarchy lists each committed zone by identity; the normal scene viewport
shows its authored AABB wireframe as an editor-only overlay. No runtime
collision or camera behavior changes.

Add/modify/remove are ordinary Recipe history operations. Undo/Redo restores
both the exact typed Brick and its associated serialized source step,
including middle removals, without shifting metadata to another Brick.
Save validates changed Brick steps again against current signed dependencies
before the existing atomic Recipe write. Cold reload, Play and the existing
EditorExport use the saved Recipe and exact shipping-only player. Installing
a package is separate from staging a Recipe instance; no package write
occurs when editing instance parameters.

CPU regression proves legacy lock/door preservation, clean explicit
installation, rejected dirty/occupied/malformed/preflight cases without
leaking staged revisions, duplicate or invalid trigger rejection, history,
tampered manifest rejection at Save, and cold reopen. A native SDL/ImGui
offscreen workspace test drives the same visible controls and existing
EditorExport. It verifies the resulting exact shipping-player package
after relocation, including live enter/leave events in the existing scene.
These are separate from artistic acceptance and platform performance.
