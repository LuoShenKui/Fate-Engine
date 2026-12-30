# Explicit original Body-v02 topology diagnostic (not production admission)

Independent artist Body-v02 support loops are a new body version, never
an implicit old signed asset/identity rebind. The previous original
B05/B25 source and full-head+apparel v3 diagnostics are unchanged.
The source artist's scoped arm/self/contact proof explicitly reports
`global_all_body_orientation_pass=false` due to inherited nonarm
orientation defects. We keep that fact, even after native Cook and
functional cloth gates pass. No global skin, art or product approval.

## Independent mapped Blender export

`export_reviewed_original_body_v02.py` opens the actual original B05
editable source and loads only the owner-private Body-v02 study object.
It requires the explicit SHA-256s of study, topology map and source
receipt. It independently regenerates canonical original and candidate
positions, polygons, face-corner UVs, all identity keys, semantic
weight row digests and named rest signature. It checks old source
vertices and original three identity endpoint coordinates exactly,
224 authorized midpoint vertices/identity coordinates exactly, all
480 explicit changed/new weights, 224 split face ownerships and
every original UV corner/interpolation. No assumed old runtime index
is used. It checks 8,820 unaffected loop normals within original
strict float agreement and explicitly records 416 support-adjacent
normal corners and maximum .01048 vector difference. It transfers
only the original B05 body material role to the separately reviewed
body, explicitly binds exact same named rest armature and exports
actual GLB with that one body. The original material/image is retained
from the original body, not the private neutral study clay.

```sh
blender -b PRIVATE_B05.blend --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/export_reviewed_original_body_v02.py -- \
  STUDY.blend MAP.json ARTIST_RECEIPT.json STUDY_SHA MAP_SHA ARTIST_RECEIPT_SHA NEW_EXPORT
blender -b NEW_EXPORT/body-v02-export-source.blend --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/verify_original_body_v02_export.py -- \
  NEW_EXPORT MAP.json NEW_EXPORT/body-export-receipt.json NEW_EXPORT_CORRESPONDENCE.json
```

The independent actual export verifier matches source triangle corners
including split seam/flat-normal vertices, exact positions/UV, named
bone weights, actual original Blender glTF normal round-to-four-decimals
and renormalize convention, and exact position-only identity endpoint
deltas. It does not silently accept a raw normal quantization mismatch;
it compares the exact expected encoded value. Real source 2,708
vertices → 7,418 actual runtime vertices, 5,412 triangles, 2,692 split
source vertices; maximum weight/encoded normal/identity delta error
were each zero. Raw source→glTF normal rounding delta up to
8.083e-5, explicitly measured.

## Explicit same full-head+apparel diagnostic composition

```sh
python3 native/authoring/character/review_original_body_v02_composition.py review \
  --bound REVIEWED_FULL_HEAD_APPAREL --bound-receipt-sha256 BOUND_RECEIPT_SHA \
  --export NEW_EXPORT --export-receipt-sha256 EXPORT_RECEIPT_SHA \
  --correspondence NEW_EXPORT_CORRESPONDENCE.json --correspondence-sha256 CORRESPONDENCE_SHA \
  --physical-template EXACT_RECOVERED_B25_ROOT --review-file NEW_BODY_REVIEW.json
```

Inspect the diagnostic receipt and repeat with `apply`, an explicit
`--approve-review-sha256` and fresh `--output`. This is a limited
approval of a private **diagnostic**, not a global skin sign-off.
It requires exact previously verified full-head+apparel GLB, actual
source/export digests, original body material/image/texture/sampler
agreement, original skeleton/name/rest/inverse palette and exact
three static identity endpoint streams. Only body primitive attributes,
indices and identity targets are appended/repointed; all old
non-body metadata and original BIN prefix remain byte-exact.

Physical B25 contact uses named semantic body slot, original rig bones,
UV0 body mask and numeric bounds; this particular historical profile
has no explicit authored cage or old numeric ownership table. We do
not copy a numeric collision index list. We independently reselect
actual collision triangles in both source primitives using the exact
historical bounds, comparing all 1,280 collision triangle ordered
corners (positions/UV/normals/skin/identity deltas) exactly across the
new topology. Any changed physical region or custom old cage/link is
rejected by this **V02** admission path; new lower-body versions need
their own explicit collision recook and strict contact review, not an
exception to this proof. The existing original Project stage and
explicit reviewed physical Cook then rederive body/skirt shared
stream and actual indices from the new source, using unchanged semantic
cloth fields. No old signed identity file is copied onto the new runtime.

## Same-rest original Move diagnostics, not forged artist receipt

Normal `fate_native_reviewed_original_move review/apply` still require
the exact original artist GLB SHA. Changed body is rejected. An explicit
new-body **diagnostic only** alternative accepts an extra actual
original rig GLB and pinned Body-v02 composition/native Cook receipts:

```sh
fate_native_reviewed_original_move review-body NEW_COOKED_PROJECT \
  ORIGINAL_ARTIST_MOVE.json ORIGINAL_ARTIST_RECEIPT.json ARTIST_RECEIPT_SHA \
  ORIGINAL_ARTIST_B25.glb BODY_COMPOSITION_RECEIPT.json BODY_RECEIPT_SHA \
  BODY_NATIVE_COOK_RECEIPT.json COOK_RECEIPT_SHA
```

Inspect the fresh review, use `apply-body` with same inputs plus
new approval SHA and fresh diagnostic directory. Existing native
Move guard and verified descriptor transaction are used; the original
artist receipt is never rewritten. Native loads the actual original
artist GLB and verifies joint palette names/order/parent chain/local
and world rest/inverse bind matrices against exact newly cooked body
closure and previously reviewed composition. It checks all original
protected leg world poses, other descriptors/dependencies and native
motion variation. New body receipt explicitly remains global skin
unadmitted. Production acceptance is not inferred from same rest rig.

## Actual independent evidence (scope-separated)

Actual Body-v02 exported GLB
`bae8250c3a07e3fabf84ebe815581a214a43c9af42ba04b02070bd7a9d1d8bf5`;
composed full-head+apparel+body GLB
`c7131812a55e77cdc294769d6839ae37c6c4241c6e3998f82b261348111859fc`.
Reviewed private composition receipt
`ba8efb29942b7f1e0f22fa84ea6b781de21fa2010819c3c81e17595a29df34af`.
Existing original physical Cook/cold loaded new GLB
`5135543191d46442080a58887dc905048df20a166ada883c196fec5be8bb6802`,
46-file closure
`23ac7f7e00d7ca95df26629f24c6b207c39d278c03cb8cc258319e3a17def083`,
native Cook receipt
`90b4a818745182ab3ea7592895be797979b51209eb3b0b7410af52212c966f19`.
Exact native existing Creator body layout and 3 controls at 0/.5/1
were compared against original full-head/apparel editable baseline:
both accepted all nine, changed outcome zero. This is not full
pose-time skin clearance.

Two separately reviewed unchanged original artist Move receipts
were bound on the new exact same-rest body via new explicit approvals:
V1 `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`,
new Project `15ea1258f77f77c9ee996c8f04e1997355fa2b0f183b42746859a3f4ee071810`,
closure `1a250aae478ff52a27795d11406f1f4902ee4be9e8d2ee84c700572949ce0f8f`;
V2 `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`,
new Project `b9de438cda2c038d7ad2bc05a998bdcb293b7e02c24ef52069b2696bd1432d01`,
closure `a9e7994a69c6f660cdf66a7ba5b951da0e2bb86bf157f0e2a2183343594c24b2`.
All three diagnostic headless native original physical tests passed
168/336 ticks, 34 publications, 4.125m root, support applied 83,
zero pin/residual, cage about .14332 and map .15836. V2 had different
actual cloth trace (expected), neither physical checks nor the
same-rest proof imply artistic/whole-skin acceptance. Strict independent
all-body native skin audit remains the admission gate; original inherited
pelvis artifact is expressly not approved.

`native_original_body_v02_endpoint_test.cpp` is opt-in with exact
baseline and diagnostic editable Projects. The companion
`native_original_body_v02_diagnostic_test.py` tests approved composition
and independent wrong-source/collision/Move receipt and approval rejection.
