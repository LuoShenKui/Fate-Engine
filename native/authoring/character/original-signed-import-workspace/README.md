# Original signed GLB editable artist workspace (private draft)
This tooling prepares a separate local Blender edit copy of the already approved input bytes, not an exportable role or art sign-off. The current verified original Fate-native signed source is pinned f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1. It is the genuine current original face, not the six-vertex technical head bridge fixture, not reconstructed anatomy and not VRoid.

## Source hardening (not yet Blender-executed)

The historical actual-import-workspace-aggregate.json is the exact prior
actual receipt, and its source hashes refer to the **earlier** scripts preserved exactly as non-executable `historical-source/*.py.txt`
in this report (not tools to run), from the original source-only proof
archive SHA-256
`b08e75f75beb0df0958a5b7961ec9937b759961342eab249fc4a3c74ced1b7f2`.
Do not relabel the historical create/cold pass as execution of this hardened
source. The current source changes only the invocation and filesystem gates;
art/mapping verification is retained.

Both CLI entry points now require actual bpy.app.background, explicit
--factory-startup and --disable-autoexec, no loaded file, actual automatic script execution disabled, the exact single
documented CLI prefix (no conflicting/additional flags, file loads or prior
scripts), and corroborated pristine factory object/collection inventory,
plus the exact known original digest/bytes. Actual Blender 4.3.2 factory startup
reports is_dirty=True even for the initial Cube/Camera/Light scene; that
flag is tolerated only after all strict invocation and factory-identity checks.
The first hardened actual create refused before save; this fix is source-only
pending actual fresh create/cold and specific refusal checks. These are
specialized local technical verification tools, not a general Blender
UI importer. Only after these checks and input/output preflight do create
and the stand-alone diagnostic reset to an explicitly empty factory scene.
Cold opens only the exact recorded private workfile, with scripts disabled,
regular canonical non-symlink input/receipt/workfile and a new exclusive
cold receipt; no existing receipt overwrite. Create uses a fresh canonical
parent/output, exclusive create receipt. A typo cannot route to cold.

Use Blender 4.3.2 fresh factory startup, no automatic scripts, separate
create and cold processes, and absolute local paths:
```sh
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python diagnose_corner_bijection.py -- verify-import /ABSOLUTE/INPUT.glb INPUT_SHA256
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_original_art_workspace.py -- create /ABSOLUTE/INPUT.glb INPUT_SHA256 /ABSOLUTE/NEW_PRIVATE_DIRECTORY
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_original_art_workspace.py -- cold /ABSOLUTE/INPUT.glb INPUT_SHA256 /ABSOLUTE/PRIVATE_DIRECTORY
```
The workspace importer is restricted to the known original 2,502-vertex head and named armature; it is not a general untrusted-glTF importer. Exact source revision remains immutable. The helper independently proves every actual referenced oriented triangle occurrence by unique cyclic corner correspondence; no reversed winding or ambiguous ownership. Position, UV, named positive weights, morph deltas and material ownership are checked against independently decoded raw GLB. The permitted float conversion error is at most 1 micrometre per position/vector and 1e-6 UV/weight, with observed maxima reported. Unreferenced accessor rows are not rendered source topology and are not expected as editable Blender vertices. The source contains 31,400 accessor rows and 22,178 actually referenced; the editable copy contains exactly 22,178 vertices and 30,504 triangles, 53 meshes, 38 named bones, eight actual named blink targets. The active full head retains 2,502 referenced vertices, 4,952 triangles. No original signed head identity keys are invented.

The imported geometry, material slot ownership, UV/weights/shape coordinates, rig parent/rest matrices and actual scene transforms are unchanged through collection organization and independent cold reopen. The file has explicit editable head, eye/features, hair, neck/body/apparel and rig groups, empty uncalibrated guide collection and three uncalibrated review cameras; no private reference images or copied VRoid/CC0 mesh. Imported glTF material interpretation is not native NPR visual parity. The known Blender import visual custom-bone helper is disabled; actual diagnostic established it was not a signed GLB mesh. No valid stage frame, no staged art role or signed output. Do not set stage tags or export the draft.

Next artist work: actual original connected orbital/cheek plus oral/nasal plane and neck attachment retopology on separate creative source, with neutral clay front/quarter/profile visual STOP before new pigment/eyes/hair. Real manual Blender sculpt authoring and original reference comparison are necessary; the existing code-only procedural cages were visually rejected. This workfile creates a faithful editing starting point, not a beautiful face, automatic sculpt, physical or product acceptance.

## Next actual security/authoring regression (pending)

Run the exact hardened create and independent cold once on the allowed
source, in separate fresh background processes, under the unchanged
corner/weight/morph/UV/mesh inventory gates. Negative cases must refuse
before scene reset/open or output publication: non-background entry,
loaded or dirty scene, omitted safe startup flag, unknown mode, wrong
caller pin even if matching some other GLB, tampered allowed source,
nonregular/symlink source/parent/workfile/receipt, occupied create output
and occupied cold receipt (including dangling symlinks). Verify original
source and any preexisting file receipts unchanged. No claims of new
actual execution until receipts are obtained.
