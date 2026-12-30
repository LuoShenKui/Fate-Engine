# Original L04-on-V03 hair technical composition (not a production asset)

The existing layered side/back L04 source was artist-editable and passed
a scoped Blender structural contact proof; its actual visual review was
still **rejected**. This work verifies a separate native integration only.
It is not permission to present L04 as approved art, to sign a public
asset, or to replace the default original character. Earlier B05/B25,
V02, V03, and L04 resources remain unchanged.

## Explicit semantic graph and source correspondence

Run `review_original_hair_l04_composition.py review` with exact independently
reviewed V03 source directory, original corrected B05 source GLB, exact
L04 study directory and pinned V03 study/contact/UV receipt digests:
```sh
python3 native/authoring/character/review_original_hair_l04_composition.py review \
 --bound V03_COMPOSED_SOURCE --bound-receipt-sha256 V03_RECEIPT_SHA \
 --legacy EXACT_B05_CORRECTED.glb --study L04_PRIVATE_STUDY \
 --study-sha256 STUDY_RECEIPT_SHA --contact-sha256 CONTACT_RECEIPT_SHA \
 --uv-sha256 SOURCE_UV_RECEIPT_SHA --review-file FRESH_REVIEW.json
```
Inspect digest, repeat `apply` with explicit approval SHA and a new output.
The isolated V03 source has actual full head v3 authored expression
binds, corrected apparel and new body. Verify exact old 15 hair streams
against original corrected B05, all independent L04 non-target streams
against its own prior source, same 38-joint named rest and inverse bind
palette, original HairBase material/image/sampler, actual UV0 source
stream and exact Head/Neck/Chest normalized weights. Retire precisely
11 BackLock and four SideLock owners; compact nodes/meshes with explicit
survivor mapping, adjust only owning graph, skin joints and scene roots.
No orphan old meshes or stale numeric hair metadata; unknown extensions
and mesh owner layouts reject. The v3 expression extension uses semantic
mesh-owner names, not old indices. Preserve all 38 retained mesh
metadata and actual stream data, every original material/image/texture
and old BIN prefix, exact original V03 physical collision region.
53→39 meshes, 92→78 nodes, 3,938 split vertices / 7,104 L04 triangles.
Art and production admission remain explicitly false.

Exact immutable owner resources: corrected B05 GLB
0e558d86b370ca0ccd24c6134d7b1ef6d20b6da5e738c7ccdc0ea853ee8c71a5,
reviewed V03 source a304f8d893ac43241d1d33285f2e46c66343894e10307f998074c9a1fbae7015,
L04 study a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a,
study receipt 2a9dfa2d3b1242758ef878a7f5d825632215ef34985af36e9e5d018b482625f7,
contact ed68fccdc53d17be94dbe5ea6ce126b05e9493cbe848d17f948dabc0b6821a9e,
UV receipt 0c1a9091e4d71e17b96539581d4964497453b32590f2e28dfab3fb6118c765bf.
New exact composed GLB
61cfcace6137ef3c208487ca94add04c5114dc686724ce4a9994a062dbf54b96,
approved composition receipt
865387c38f66bef3f177208d6a431998093b3dfa8dbc8b1559704d6b70303f9f.
Existing original DCC stage and explicit native review/Cook independently
loaded new GLB d9ffafc2bccbbeaabd8f2db6015df88f968be85006e4082b4603b15d365520ea,
46-file closure e920ea956eee0ace619c801ffbbca236675783396092d112000bc2b5bc487868,
Cook receipt 2068559657d3378eadb48fb06d359cefe37b9e3ee0a2319ff952e2f53049582b.
Source receipts alone explicitly indicate no native Cook/physical claim.

## Separate L04 same-rest native original Move transactions

The old exact original, V02 and V03 modes remain separate. Use
`fate_native_reviewed_original_move review-hair-l04-v03` /
`apply-hair-l04-v03` with the same argument shape as the V03 explicit
diagnostic (actual original artist B25 rig, L04 composition receipt +
hash, native Cook receipt + hash). Validate true native closure,
original named rest hierarchy, actual new HairBase role/triangles,
actual 1792 native semantic body collision triangles, absent retired
names and absent authored numeric VRM spring metadata. The historical
original GLB does **not** have authored VRM spring groups; the actual
new shell is weighted to Head/Neck/Chest, not a simulated spring system.
Do not claim spring simulation. Existing Ozz and original protected
leg pose transaction replays independently. No automatic signing of
source art/production asset admission.

Actual separately reviewed V1 Move 7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48
closure 5d67968f16439f20e35955580f124beda763f1cbd988cdb25c919266bd6b8767;
V2 Move 4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a
closure c02f6a53d79ec1b05b0e3cf1e8a96f1ae38ff911da265dba62e6961d6ed55625.
Both existing native descriptor transaction and cold loads PASS.
Actual original 3×168 logical /336 Jolt tick original physical gates
passed; exact corresponding V03 CPU physical summaries, 34 publications,
4.125m root, 83 support applications, no pin/minclear residual;
base/V1 cage .143285871 map .157436609; V2 cage .143285275 map .157437027.

## Actual independent native Ozz shell and existing art integrity proof

Build opt-in CMake target `fate_native_original_hair_l04_pose_dump`
with `FATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT=ON`. For each actual
matching original/V1/V2 prior cooked V03 and candidate L04 Project:
```sh
fate_native_original_hair_l04_pose_dump PRIOR_V03_PROJECT L04_PROJECT EXACT_L04_SOURCE.glb FRESH_POSE.json
blender -b --disable-autoexec --threads 1 --python-exit-code 2 \
 --python native/authoring/character/audit_native_hair_l04_pose.py -- \
 FRESH_POSE.json EXACT_ROOT_MAP.json EXACT_ROOT_MAP_SHA FRESH_CONTACT.json
python3 native/authoring/character/verify_hair_l04_preserved_native_body.py \
 PRIOR_V03_NATIVE_SKIN_DUMP.json FRESH_POSE.json FRESH_BODY_PRESERVATION.json
```
Native check independently loads both actual projects and source L04 GLB,
checks prior/current signed Move hash, exact original named rest hierarchy,
retained all mesh semantic triangle corners, original material/image/
outline and hair settings; checks exact actual source→Cook L04 skin
position/normal/UV/index stream (3,938 vertices, 7,104 triangles), and
all 41,376 actual mixed blink/smile native vertex samples per clip.
No original authored VRM spring extension introduced or discarded.

The actual native Ozz / SkinPosition dump has 33 phases (real 17 keys
+16 midpoints) per clip, actual skinned positions of every loaded mesh,
actual world matrices and inverse binds. Blender uses only independent
BVH/vector math, never Blender pose evaluation. Pin exact separately
authored source root map
fa058038cde2a308c640cbef4bc172ab2f43f76bf0cc92ed6968ce79e7d10bc3,
which binds 53 original source roots to 59 exact seam-split exported
vertices, 3,554→3,938 actual source equivalence, no arbitrary broad
spatial adjacency exemption. Actual root map proven against source
UV/oriented triangle digest. Compare new hair against **all 38**
retained meshes. Only original cap contacts within the reviewed
Head-local root neighborhood .05m are exempt; no fringe/other mesh
exception. Root gap ≤2.5mm, nonadjacent self/lower cap/cross mesh raw
pairs zero, min area ratio ≥.15 and transported orientation >.15
are unchanged strict source contact thresholds.

Actual native 99/99 pure Ozz hair phases PASS; maximum 495 cap-root
intentional overlaps as original source, zero self/other/cap-lower.
Min area baseline/V1/V2 .9997705/.9086876/.7997368;
min transported orientation .9999998/.9979876/.98333977;
maximum root gap 2.2610564mm. Actual receipts:
a6f22a07de338ce4f482380c62079cf009cd00fe6ff599cb38081226b0c97ae4,
5b8e9f1931fe88c13f3997435067e21455764a572485a35997160f61bac0b2b0,
8f0d77e7a1344f2b75e310c152d180a43729ad4fe90a6deec31e6f1540111959.
Actual matched native V03 body rest triangles/poses exact, each 254,298
samples (762,894 total), separately verified preservation of prior body
strict geometry proof. Preservation receipts ab1c9a6c492715be9e428f4af6fe889ce8ee9999362312f119666752a560b73b,
54ba8e091578b805baf72f4df0eb8d594ef3d3ebe28bab3739c011db98023c9b,
23c166214bcc15e4e2571870a24f4d75fe95dac9eb8a4920195ef8ab914137ea.

Twelve negative checks reject wrong V03/study/contact/UV hashes,
stale approval, occupied output, L04 through old V02/V03 routes,
rehashed altered body collision/expression/retired owner/visual claims.
Private input files unchanged. No full final submitted-pose skin, hair
simulation, product visual acceptance or hardware performance inferred.
