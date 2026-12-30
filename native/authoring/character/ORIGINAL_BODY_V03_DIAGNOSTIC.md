# Original Body-v03 lower-body explicit technical admission

This is a **separate private diagnostic**, not a replacement for the
previously signed original model, and never a visual/art/product approval.
Body-v02 eliminated arm skin inversions/crossings but retained inherited
pelvis inversions. Body-v03 deliberately changes proximal hip support
topology and weights; therefore the earlier V02 unchanged-collision-region
admission must reject it. Do not reuse a numeric old collision table or
old cage on this new body.

## Source lineage and actual Blender export

The exact source owner B05 (2,484 vertices), independently reviewed
Body-v02 (2,708 vertices) and Body-v03 (2,964 vertices) are hashed and
loaded. The V03 authoring path independently replays V02 source proof,
then verifies exact V02→V03 map, 256 hip subdivisions, 384 changed/new
weight rows, 192 split source polygon owners, complete V02→B05 face
ownership, all 480 composed B05 barycentric new vertex mappings, 864
combined old/new changed weights, exact named rig rest, all original
static identity coordinates and interpolated endpoints, exact per-corner
UV, max-four normalized deform weights, untouched old non-hip weights,
shared crotch vertex weights and 9,812 unrelated corner normals.
Artist receipt requirements distinguish all-body Blender orientation and
strict skin source checks from any runtime success. The original
private study's clay is never exported into the runtime: preserve the
exact original B05 body material and named rig.

```sh
blender -b PRIVATE_B05.blend --disable-autoexec --python-exit-code 2 \
 --python native/authoring/character/export_reviewed_original_body_v03.py -- \
 V03.blend V03_MAP.json V03_RECEIPT.json V03_BLEND_SHA V03_MAP_SHA V03_RECEIPT_SHA NEW_EXPORT \
 V02.blend V02_MAP.json V02_RECEIPT.json V02_BLEND_SHA V02_MAP_SHA V02_RECEIPT_SHA
blender -b NEW_EXPORT/body-v03-export-source.blend --disable-autoexec --python-exit-code 2 \
 --python native/authoring/character/verify_original_body_v03_export.py -- \
 NEW_EXPORT V03_MAP.json NEW_EXPORT/body-export-receipt.json NEW_CORRESPONDENCE.json
```

Actual independent source replay hashes:
V03 study e9393266f429a4617e7b03f110334c4a3e757917610a795de720b8c29f4ddbb6,
V03 map ad441694d7066005ae7599b58573dad8c748e79ca6c87f494496f4f84cc2e799,
V03 artist receipt daa0a175e9198871ad9355c69971b8d847774911bfc5bbe621c28f4a046d28be.
Exact predecessor V02 replay map 541f994194779e24f6c3dac3b886a8364c58c70bb6d944656e0858851d505d93
identifies a separately rebuilt source binary with the same verified canonical
source streams as prior signed V02 diagnostic; no old binary equality is asserted.
Private source and original owner assets are not redistributed.

Actual Blender export GLB bf21b1f37986a00c4dcc8c76a67935fdc67ee069f4b92012d9ac06c54eef355f,
7,706 runtime split vertices, 5,924 triangles, 2,724 split source vertices,
exact source position/UV triangles, max semantic weight error 0,
encoded normal error 0, identity endpoint delta error 0; normal encoding
raw quantization delta 8.083e-5 explicitly retained.

## New collision-region review and native recook

Use the previous full-head+corrected-apparel source, not an old numeric
skin table. Run the original Body-v02 review/apply argument shape with
`review_original_body_v03_composition.py`, exact V03 export, actual
correspondence and historical recovered B25 template; inspect the
generated review digest and explicitly approve fresh isolated output.
The old V02 script continues to fail any changed collision-region set.
The new V03 route requires explicit chained source proof and genuinely
changed physical region. It selects actual collision triangles by
unchanged original semantic bounds, hashes old/new complete ordered
corner sets (position, UV, normal, skin, original three static
identity deltas) and records separate counts 1,280 → 1,792. Historical
original material profile and original body texture/sampler exact;
historical auto-cage has no authored numeric cage or under-layer list.
No original source or run asset is overwritten. The V03 preflight
binds only the changed body accessors and retains old metadata/BIN
prefix and all non-body streams including original full-head v3
expressions and corrected collar/bow.

Composed GLB a304f8d893ac43241d1d33285f2e46c66343894e10307f998074c9a1fbae7015,
receipt 7a94215a94dbca60145d1eb2edb9fa29027d39e6bff73c65be520257880f91f0,
explicit private diagnostic approval e77f94c9189e7be4e0015088ca2fa1becef6d7a86ed3c6c31e077fe7140423da.
Existing original `stage_original_dcc_physical_source.py` and actual
`fate_native_dcc_reviewed_cook review/cook` rebuild the existing shared
body/garment stream and use the actual semantic contact selection.
New cooked GLB dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9,
46-file closure 5b485b3bc4353c6f721c0c964769c5f2d247f10f9f0a995502df69187381c163,
native Cook receipt 5ba55b41f607c365750959b9336819b9cbad497aa97dfad20215b8d34deed329.
Actual native identity test accepts all original three controls at 0/.5/1
both original and new editable Project, 9/9, zero changed outcomes.

`native_original_body_v03_contact_test.cpp` independently loads real
prior V02 and new cooked V03 and selections from actual positions and
named skin/garment slots; asserts exact native body and garment index
vectors, 1,280→1,792 body triangles, all 1,120 old skirt triangle
semantic corners exact despite new offsets, exact original mask bytes
and UV0/cutoffs, named pelvis/thigh/waist guides and physical controls,
no custom old cage/under-layer. It is opt-in via
`FATE_NATIVE_TEST_ORIGINAL_BODY_V03_BASELINE_PROJECT` and
`FATE_NATIVE_TEST_ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT`.

## Separate same-rest reviewed motion variants

Use explicit `review-body-v03` / `apply-body-v03` (same parameter shape
as prior Body-v02; distinct command deliberately). Native motion
guard keeps original artist rig hash/receipt, exact named rest palette,
actual Cook closure and verified new 1,792 native body indices; original
V02 route rejects V03 and V03 route rejects V02. Existing descriptor
transaction and native Move/Ozz protected leg phases remain unchanged.
New approvals are strictly for separate diagnostics; no automatic signing
of source art or production asset admission. Native compatibility
receipt still explicitly says global skin unadmitted even though
independent geometry check may subsequently pass.

Actual unchanged V1 Move 7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48
closure c67ac37c352f750dc047eb8f2195215eba748879de8f47edc73bbc8b1467a2d6;
actual V2 Move 4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a
closure e9c741188b58a022c0f3727f61fea53e96bee816fff811d54f1f63e49a2f837f.
Actual cold native descriptors and protected leg Ozz poses passed.
Independent absolute native 33-phase BVH skin audit for each clip,
99 total, **all passed** with zero all-body raw pairs, confirmed
crossings, inversions, low-area, invalid or degenerate triangles.
Independent QA receipt f048a950c4a0cc2c47dbc5dc9cfd8c31a95f44a100136b0eae04b522ee4488df.
All 3 actual native original physical cloth tests passed 336 ticks,
34 pose publications, root 4.125m, support83, zero pin/min-clearance
residual; original and V1 cage .143285871 map .157436609, V2
cage .143285275 map .157437027. This is physical/skeletal diagnostic
evidence, not an approved stylized run or product.

The actual negative companion `native_original_body_v03_diagnostic_test.py`
checked nine rejections: wrong old V02 geometry path, wrong correspondence
digest, stale approval, occupied output, wrong native motion versions
in both directions, rehashed altered contact count, rehashed missing
native collision reselection, rehashed missing source lineage. Inputs
remained immutable. Actual raw Vulkan orbit/sole/gait and aesthetic review
are separate tests; do not infer those successes from these CPU receipts.

### Subsequent strict native orbit evidence

All three actual offscreen software Vulkan 168/336 runtime and existing
strict orbit verifier runs exited zero. Each 385.0276-degree camera
sweep had 77 camera updates during held poses, 12 mono and 24 same
logical pose independent binocular captures, IPD .064m. Native strict
cloth remaining contacts and pin residual zero; sole core at most
.002000116m, edge .010000015m under unchanged verifier tolerance.
Actual baseline receipt
b7f6ad7c035e6da682618ce2bf174e215edf86f11ab635a95d3c80e735ba27d2,
V1 b57539617af3c0ab820437422948dd2d5d9fddaba4a5c392d2e0a9f35c926b85,
V2 9318cd6c281b4e3bac6829300f77be52356e9f1a539e1ca49d60a41bc04770a4.
Cage/mapped at most .143286/.157436; actual software Vulkan captures,
not 60 FPS hardware proof or artistic acceptance. Private raw images,
logs and receipts retained by the developer.
