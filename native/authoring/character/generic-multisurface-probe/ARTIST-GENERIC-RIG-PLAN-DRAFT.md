# Generic rig Plan Draft (Blender selection authoring)

This is an additive transient panel, not a new rig, asset format or native
admission route. It addresses the missing artist-facing creation of the
existing `fate.artist.generic-deform-rig.v2` plan. Existing head Studio,
neutral/texture/pose handoffs, native Creator and signed product stay intact.
Initial scope is the existing ordinary **untextured four-owner V2** handoff:
one independent neutral deform rig with 2–8 identity meshes, exact per-owner
ordinary LBS, distinct simple opaque materials and UV0. It does not qualify
the currently unrigged adult anatomy or add animation/morph/texture support.

In Blender 4.3, open a saved previously prepared neutral deform source,
disable automatic script execution, and load the trusted external script without embedding a Text datablock:

    blender --disable-autoexec /absolute/saved-source.blend --python /absolute/repo/native/authoring/character/generic-multisurface-probe/blender_generic_rig_plan_draft.py

Alternatively import the trusted module and call register() from the Python
Console; do not add embedded script data. In the 3D View Fate Art sidebar:

1. Select the actual armature in Object Mode and Begin with an explicit
   stable rig ID. The panel lists actual bone names and parents.
2. Select an actual bone on that rig (Object or Pose Mode), Assign selected
   bone ID, repeating for every bone. IDs are explicit, not anatomical
   guesses or newly inserted custom properties. Assignment order determines
   the ordered plan rows. Restart the transient draft to revise existing IDs.
3. Select a branch root, Review complete selected branch. Its actual complete
   descendants are listed as stable IDs for confirmation. Explicitly choose
   group ID and opaque kind. Reject branch overlap or stale preview.
4. In Object Mode select each actual mesh, Review selected surface owner.
   Explicitly accept the actual bound vertex-group domain shown, actual
   material, stable owner/node IDs and role. Optional exclusive rigid bone ID
   must be the exact sole allowed ID. This panel does not edit weights or
   infer roles from names. The existing full capture checks actual weights
   and exclusive unit ownership. Declare all surfaces.
5. In neutral Object Mode, Validate live and write new plan draft. Choose
   a fresh absolute private sibling folder (outside the source directory).
   The existing plan validator, complete actual ancestry and full existing
   Blender source capture must pass. A draft writes only plan.json and
   draft-receipt.json. It does not save the .blend, mark it stageable, export
   geometry or claim current unsaved source equals the disk file. The draft
   lives in transient process state only and is discarded when another file
   opens. The receipt binds the actual live witness/map to the saved-file
   bytes observed at Begin; it is explicitly NOT a verified saved source.

Independently recapture the exact saved source before handoff:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python /absolute/repo/native/authoring/character/generic-multisurface-probe/blender_generic_rig_plan_draft.py -- verify-saved BLEND SOURCE_SHA DRAFT_DIR DRAFT_RECEIPT_SHA FRESH_REVIEW_DIR

This exact independent actual saved-source capture must equal both live
draft hashes. It produces only a separate local review receipt, not
production approval. Then use existing blender_generic_multisurface_handoff_v2.py
stage and cold with the exact plan/source digests; compare stage witness and
map to the reviewed draft. No source overwrite, automatic save, stage,
sign, rig, geometry, materials, export behavior or production claim.
Trusted, quiescent, canonical owner-local files only.

Actual test planned (source-only until independently authorized):

    python3 -B run_blender_generic_rig_plan_draft.py /absolute/blender /fresh/private-test-root

Reuses the unchanged existing actual four-owner fixture creator. Actual
headless Blender selects the saved real rig/active bones/meshes, invokes
registered selection operators and writes existing schema bytes exactly
equal to the independently specified fixture plan. Wrong active mesh,
incomplete branch/IDs, actual separate foreign weight source and wrong
saved-source digest must refuse. Fresh independent saved-file capture and
actual existing stock export/cold must match the live witness/map, exact
source unchanged. No generated character art or GUI event/visual claim.
