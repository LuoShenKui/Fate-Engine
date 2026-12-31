# Existing original Fate eye rig: inspected, no independent gaze admission

**Status:** read-only actual GLB/VRM inventory, not a new gaze implementation or art approval. The current original 38-joint contract cannot provide independent eye-joint gaze. Keep all current production clips, shapes, materials and renderer unchanged.

The [reproducible inspector](../../native/authoring/character/audit_existing_eye_rig.py) reads bounded embedded GLB/VRM chunks, actual skin joint tables, and actual dense JOINTS_0/WEIGHTS_0 and POSITION accessors for the original eye and lid roles. The [actual sanitized receipt](evidence/restart-2026-12-31/original-eye-rig-inventory.json) contains the complete original named joint inventory and per-role counts (no path, mesh coordinates or private reference image).

| Explicit local input | SHA-256 | Unique joint nodes | Named eye joints |
|---|---|---:|---|
| Original template | `0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74` | 38 | none |
| Original studio-bound | `efe816e132855ee80ce4a01ae999c9d661efa186e43d1c2da18021e6c293219f` | 38 | none |
| Original Body-v03 cooked physical character | `dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9` | 38 | none |
| Pinned Shino compatibility/reference VRM only | `1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5` | 148 | J_Adj_L/R_FaceEyeSet, J_Adj_L/R_FaceEye |

All three original inputs contain `Fate_Eye_Surface_L` and `Fate_Eye_Surface_R` as **nonjoint mesh nodes**, each 79 vertices, every nonzero influence rigidly owned by `Fate_Head`, exact weight sums, zero morph targets. The cooked input additionally has four eye lid skin mesh nodes (Upper/Lower, L/R), each 174 vertices, all rigid Head, exactly one authored `FATE_EXP_Blink` target. These genuine expressions are not eye-joint rotation. The reference VRM has named eye joints but its presence neither grants permission to change the original rig nor proves useful gaze ranges on our new original art.

The historical [neutral anatomy benchmark](evidence/vroid-fate-neutral-anatomy.json) lists `Fate_Eye_L/R` in its desired landmark map from [measure_vroid_fate_neutral.py](../../native/authoring/character/measure_vroid_fate_neutral.py#L118). Its measured `leftEye__rightEye` is correctly null. The map names were lookup expectations, **not actual observed joint names**; this inventory resolves that limitation without rewriting the historical receipt.

## Reproduce without mutating files

Use the exact authorized local asset bytes listed above:

```sh
python3 native/authoring/character/audit_existing_eye_rig.py \
  --template "$ORIGINAL_TEMPLATE" --studio "$ORIGINAL_STUDIO_BOUND" \
  --cooked "$ORIGINAL_V03_COOKED" --reference "$PINNED_REFERENCE_VRM" \
  > eye-rig-inventory.json
sha256sum eye-rig-inventory.json
```

Actual CPU runs: twice EXIT 0, byte-identical receipt SHA `e46712d3ef0a390fc54e026df84bd8b137b5a32dd970cc42db31023640dc0ed9`. Supplying the reference VRM in the original template slot instead EXIT 1, `required original eye surface absent`; negative log SHA `8d2b19ac1880f637a940de2dd795e61197e280759c3c005f3d7f1f2900475c00`. This is a fixed-baseline inventory, not a generic rejection of eye joints on future assets.

## New artist eye-joint admission, if required

1. Start with accepted source orbital/eyeball/iris/lid geometry. Author two explicit named eye joints, each a child of the reviewed head rig, with real eye centers, neutral pose, forward/up axes, anatomical yaw/pitch and any vergence limits. Keep separate named eye, eyelid, ink and hair roles, owned neutral skin weights, and exact actual source/export bind-local/world and inverse binds. A mesh node or head rotation is not a substitute.
2. The existing [primary revision gate](../../native/src/native_primary_character_revision.cpp#L113) checks the exact palette order, inverse binds and full named ancestor bind matrices. A real added joint changes that contract; use a new versioned rig admission with explicit new palette and reviewed neutral-default tracks for existing Ozz clips. Verify neutral old motion on all preserved named joints and existing physical/support semantics, never loosen the old compatible replacement path.
3. Preserve separately authored expression and camera correction ownership: no gaze target aliases reserved `FATE_EXP_` or identity Morphs. Validate actual new blink/smile/eye bounds across every supported gaze endpoint, mixed eye/head pose, close/user-facing camera and free 360/stereo angles; test pupil/iris-lid containment, no penetration, ink stability and no unwanted face/body/head movement.
4. Add a read-only opt-in authoring preview only after actual source rig and limits exist, then independent world-to-local gaze math/neutral restoration, actual Ozz/skin and GPU/visual proof. Absent opt-in, old motion/posed output stays exact; no write-back to physics or world facts, no signed/default change without separate review.

Related: [Connected artist admission contract](connected-artist-native-admission.md). No generic eye-gaze runtime has been implemented or accepted here.
