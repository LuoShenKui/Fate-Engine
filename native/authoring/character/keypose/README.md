# Fate Original Key Pose Authoring (Blender 4.3, unsigned)

A bounded animator workbench for the **existing** Fate skeleton. This is not a replacement motion system or a production clip. The proven configuration uses the owner-original B05 working rig and exact native B25 GLB rest hierarchy (all 38 joints; maximum nonroot local rest matrix difference 2.38e-7), plus its original Move v1 rotation JSON. The neutral preview copies 49 rigged B05 mesh objects, not B25's physical garment solver. No source file, source mesh, action or materials are changed. No reference art or source image is copied into the draft.

## Workflow

1. Install/enable `fate_keypose_authoring.py` as a local Blender addon; open an authorized original working rig `.blend`, select `Fate_HeadRig_v01` in Object Mode.
2. In View3D sidebar → **Fate Motion**, select exact original native GLB and original Move motion JSON. Create the independent draft. The current contract accepts a shared original 24Hz key grid, integer 12Hz terminal exposure, at most 10 seconds, and the existing original bone rotation whitelist.
3. Step between integer 12fps exposures. Select a spine/chest/head, upper arm, elbow or supported finger group, select local axis and rotate/key. Alternatively select supported bones and use native Pose Mode then **Commit selected**. Wrist (`Fate_Hand.L/R`), neck, root, pelvis, Thumb2, feet/shins/thighs, arbitrary translation and scale cannot be authored on this route. The wrist follows its arm chain. No IK or squash/stretch pose-scale profile is generated; existing native pose-scale branch naming is not this original skeleton's contract.
4. Explicitly copy first offsets to terminal exposure to close authored loop without moving the source key clock. Choose a fresh local output folder for actual same-camera neutral baseline/authored front/quarter/profile PNGs at the current exposure; use a separate fresh folder for the unsigned draft export.
5. A draft export includes exact original baseline bytes, candidate rotation JSON, compressed editable scene library and receipt. The 12fps workbench is an exposure editor, **not 12Hz game playback**: offsets interpolate at odd original 24Hz keys, protected tracks and clock are exact, unchanged tracks are retained. Ozz game sampling, logical control and physical cloth rates remain untouched. Open the `.blend` standalone by choosing the Fate draft scene if Blender loads a blank default scene.
6. Run existing `native_original_motion_guard_proof` with the baseline and candidate as two arguments. Only subsequent native staging/signing, actual game/cloth/contact tests and artist review can establish integration and visual acceptance. This tool does none of those.

## Reproduction

With authorized original inputs, run:

```sh
blender -b ORIGINAL.blend --python-exit-code 1 --python test_keypose_authoring.py -- ORIGINAL.glb BASELINE.motion.json NEW_OUTPUT
native_original_motion_guard_proof NEW_OUTPUT/motion-draft/baseline.motion.json NEW_OUTPUT/motion-draft/candidate.motion.json
blender -b NEW_OUTPUT/motion-draft/editable-keypose-draft.blend --python-exit-code 1 --python test_reopen_keypose_authoring.py -- CANDIDATE_SHA256 NEW_REOPEN_RECEIPT.json
```

The proof receipts here capture actual Blender 4.3.2 and the existing C++ guard on original authorized inputs, not synthetic rendering. Editable original assets, motion and renders are retained in controlled storage only, and are not included in this source-only handoff. Actual example arm rotations move left/right hand landmarks by 12.86 / 8.16 cm while protected foot positions stay exactly equal at comparison exposure. This verifies artist controls/Same-camera inspection, not movement quality. Existing C++ guard passed with nine negative controls; standalone reopen exactly reproduced the exported candidate digest. Exporter receipt remains correctly unsigned and does not certify native checks; separate guard receipt records only guard validation. Linux tested; Mac/Windows addon lifecycle, signed motion activation, full game and physical acceptance remain open.
