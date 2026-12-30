# Original v3 artist-sewn anatomical source v1 (A04)

Separate source-only revision after A03 rejected overlapping sleeve
anatomy. No mathematical new head, no old contact gate relaxation, no
native/cooked/signature admission. Exact original full-head v3 source
GLB `b245adb770f17047e72b66af1ad2c122a69da2e6cfd36c6b6d37007b954ad8f4`.

Actual source inventory: head 2,502 unique vertices, neck sleeve128,
body6,982 UV-split→2,484 exact position-welded vertices, duplicate
original skin and genuine morph rows byte-equivalent. Source head
cut z1.451875 has exactly64 original boundary vertices (front .053m,
back −.041m); body top open ring z1.425 exactly48 source unique
vertices. The old independent lower head and body caps are removed;
actual face above its cut and body below its obsolete cap retain
original vertex topology, weights/morph endpoints and per-loop UVs.

The actual explicit artist local under-chin/neck bridge uses three
manually specified 16-landmark curves sampled to 64/64/48 control
loops and an explicit 64→48 zipper transition. This is a local artist
retopology of the source joint, not an independently generated head.
The true upper source cut and lower source ring are retained, explicit
ordered by actual original boundary-edge graph (not old numeric mesh
IDs). Top seam original Head1, bottom body seam original Neck1;
intermediate artist support weights and actual source morph deltas
interpolate explicit seam lineage. Genuine v3 head/mouth smile exists
unchanged above cut; source smile rows at cut are exactly zero, no new
neck dynamic target inferred. Original body identity upper seam only
actual Shoulder nonzero; new Neck semantic static channels explicitly
`FATE_ID_ChinLength`, `FATE_ID_BodyShoulder`, no implicit runtime binding.

One actual DCC continuous skin has per-face material roles and shared
seam vertices. Named semantic pieces retain original Head/Neck/Body
node names, one original material each, duplicate the canonical seam
only across named roles with exact explicit position/normal/skin/
all morph rows and source provenance map. Original closed physical
body mesh is retained separately as a reference, neither the new open
visible body nor old numeric garment contact indices are automatically
bound. Native original cooker currently derives skirt physical body
material-slot lower bounds and shares body/skirt stream; independent
versioned visible seam/physical binding review remains mandatory. Prior
V03/V04b dynamic approvals do not transfer.

```
blender -b -t 1 --python author_original_v3_sewn_anatomy.py -- "$V3" face_sewn_anatomy_v1.json "$SEWN"
blender -b -t 1 --python audit_original_v3_sewn_anatomy.py -- "$V3" "$SEWN" "$SEWN/pose-review.json"
```

## Actual source bake — topology first, poses/contact/visual pending

Actual Blender 4.3.2 built a continuous connected source 4,968 vertices,
9,884 triangles (464 new bridge triangles), edge manifold with opposite
orientation on shared edges and only two **original 26-vertex eye
aperture boundary loops**. Actual retained Head 4,504 source triangles,
removed old lower cap448; Body4,916 retained, obsolete upper cap48
removed. Source semantic pieces actual Head2,437v/4,760tri, Neck160v/
208tri, Body2,483v/4,916tri. Head↔Neck seam64 exact canonical rows;
Neck↔Body seam48. Every piece stores explicit source global vertex
lineage and exact canonical duplicated seam position, material-normal,
named weights and semantic morph values. Separate original closed
physical reference and retained visual-body source map recorded.

- Actual editable sewn source Blender SHA `4c8758fc2b569adfa98084e331612395d0fc4bdb6e835ae9bc573035da5df142`
- Actual source receipt SHA `b8a9afa1b022fb253cc1ef344db201ebb48f0405dd1c222425392b53fe527385`
- Separate exact physical reference receipt SHA `2cd0602c3ab8f1e42b3bc446aff1f56727c8ba195b237abed5d79b741c68df3d`

Independent source audit checks actual single vertex-link fans, face
uniqueness/nonzero area/connected orientation per continuous and named
pieces, exact retained source triangle/morph/UV lineage, actual DCC
semantic seam positions/weights/normal direction and actual posed
coincidence over 108 rig+identity/body cases and 15 real expression
states, strict bridge nonadjacent self/retained external contact and
bone-relative orientation. This is only the first actual source gate;
full 243 face identity/smile/blink +9 body +81 combined anatomy cases,
unchanged true eye coverage/depth and actual placed seam/pose evidence
remain mandatory before any new native admission. Actual DCC source
poses/visual are not accepted yet, no signing or production claim.

### Actual first 108+15 source pose audit — rejected (bridge area only)

Initial independent pre-pose audit stopped on exact decimal JSON versus
Blender IEEE f32 storage: actual head↔neck canonical vertex 4856 position
exact, authored Head .60 / Neck .40 stored as exact f32
.6000000238418579 / .4000000059604645. Actual duplicate semantic weights
exactly match each other and deterministic IEEE f32 serialization (no
numeric tolerance widened). Original initial failure and actual read-only
row diagnosis preserved. Rerun with exact f32 canonical encoding.

Independent actual Blender source audit verifies continuous and each
semantic piece connected and one vertex-link fan; no duplicate or zero
area; exact actual original two eye apertures and 64/48 semantic role
intersections from actual vertex attributes. Retained original rest
positions and UV corner rows error exactly 0; retained original posed
vertex lineage independently compared to actual hidden original source
objects under same rig and identity, max .438μm. Actual canonical
shared weights exact f32, stored DCC corner normal difference maximum
8.99e-5 vector units (Blender split-normal encoding; canonical intended
shared normal row explicit, later actual native float rows must match).
Actual original historical source blink projected coverage/depth PASS;
unchanged original DCC eye/lid/ink/MouthLine source Basis and true
expression endpoints correspond ≤.119μm. Actual seam coincidence
**exact 0m** across all 108 actual head/neck/chest identity/body poses
and 15 genuine original blink/smile states. Zero nonadjacent bridge
self, retained cross-role head/body, external old hair/collar/bow/vest
and unrelated same-role source pairs.

However **40 actual bridge area failures** in 8 `head_other` poses
combined with ChinLength=1 (5 triangles each). Actual minimum bridge
area ratio .085151 (<.15 gate); minimum blended-bone-relative orientation
.48416 (> .15 gate; no actual orientation reversal). Strict first sewn
source gate rejects, despite notable real topology/pose continuity.
Actual independent raw source audit SHA
`2dc5bb1f5e3727e17f5ba04596b15ad60b2e41c37d2ad459a2e0828042e45349`.
No extended pass, no native binding, no visual acceptance. The untouched
full 243 face +9 body +81 combined extra actual state gate is implemented
as explicit `--extended` only after first source passes; actual old
blink coverage/depth also checked in matched DCC neutral states. Source
must fix bridge compression coherently without lowering .15 gate.

### A05 separate deliberate support-band correction — source pending actual proof

Read-only actual A04 source diagnosis with `diagnose_original_v3_sewn_bridge_area.py`
localized all five compressed triangles (9593, 9595, 9596, 9597, 9598)
to the positive rear-lateral JawShoulder↔ChinNeckTurn bridge span,
source ordinals 22–26, rest vertical spacing about5mm. Actual shape-only
area ratios .830–.836, actual `head_other` pose-only .248–.286, combined
ChinLength+pose .085–.136. Old artist Head weight steep .86→.60 and
actual original ChinLength morph factor .86→.55 across this shortest
support span compress the sewn surface in the compound pose. No actual
self crossing or lost seam coincidence occurred, so change only the
coherent support band, not new geometry/rest face/neck attachment or
area threshold.

`face_sewn_anatomy_v2_support.json` is a separate source cage copy
(A04 SHA `78531e699de3acb1cb7fff3e4341f4d34de7d9d8bf341b35a4972939d8aae4e3`
unchanged). All artist rest landmark positions, loop counts, original
source boundary positions and original boundary semantic weights/morph
rows exact unchanged. Artist Head weight envelope from upper existing
Head1 to lower existing Neck1 becomes 1→.80→.64→.28→0 with corresponding
actual source head morph interpolation 1→.80→.64→.28→0, replacing
1→.86→.60→.20→0 weights and 1→.86→.55→.15→0 head morph. Existing body
morph interpolation unchanged. Both material-role semantic duplicate
rows still identical at actual f32; no special triangle exclusions, same
.15 minimum area/orientation gate. This is one deliberate artist band
support adjustment following actual compound area localization.

A05 source cage SHA `b773fd466a8d35d441153e216c430e809f5d6ad9852b02c8cfbf1fed8ee8`.
Actual bake, first108+15 source gate and (only if first passes) full
extended243+9+81 source gate still pending. Actual DCC profile/front/45
visual separate, no native or signature/default admission.

### A05 actual first independent source pose gate pass

One separate measured support-gradient revision on the exact same
artist rest landmarks. Actual A05 source topology still 4,968 vertices /
9,884 triangles, actual source retain/remove/global vertex lineage maps
and all canonical seam position/normal rows identical to A04. Named
semantic duplicate actual IEEE f32 weights/morph values correct.

All 108 actual rig+identity/body poses and 15 genuine original
expression states passed the unchanged first source audit. Exact actual
semantic seam coincidence 0m, retained original source posed lineage
maximum .438μm, retained original rest positions and UV source corner
rows error0. Actual stored DCC split normal encoding max delta 8.99e-5
(canonical intended shared normal exact), historical source blink
coverage/depth and original actual eye/lid/MouthLine correspondence
unchanged. Zero bridge nonadjacent self, retained cross-role head/body,
old external hair/collar/bow/vest, other same-role source pairs or
orientation/area failures. Actual minimum bridge area .244212 (A04
.085151) and minimum blended-bone-relative orientation .620079,
same .15 gate. No shape/control or triangle excluded.

- Actual A05 editable Blender SHA `ba233ff8cadde3d36efbdf9f6765cd08f17a8a9918b96fcf6587db844c8b4483`
- Actual A05 source receipt SHA `4d897ea12e29c236e8d66f48abf38c3c6175e11daed493f67393ad24269a73ee`
- Actual independent first source gate receipt SHA `a9c91abf5dac2c6c128ceebc692b07bff6c546d9dee0a534b52a8f1b5a11c907`

This is the first actual source pose/contact gate, not full extended
identity/expression or artist acceptance. Full actual extended243+9+81
still required before any new native source-admission review. A separate
actual same-scene DCC source vs sewn front/45°/profile review tool is
prepared, with original hair/clothing deliberately hidden for anatomy
inspection. It does not render Fate NPR and does not sign anything:

```
blender -b -t 1 --python review_original_v3_sewn_anatomy.py -- "$SEWN" "$POSE_RECEIPT" "$DCC_REVIEW"
```

Actual DCC visual and prior full-body native dynamic evidence remain
separate. No source signing, default replacement or production approval.

### A05 full actual source extended identity/expression gate pass

Actual separate Blender readback of A04 and A05 editable source `.blend`
files, via `compare_original_v3_sewn_rest.py`, hashed every continuous
rest POSITION row, ordered triangle index and UV loop value in canonical
binary representation. Both actual hashes are **exactly identical**:
`b39b583ae3510f1eba6dce6b43d9553618fed28ab2da7dee87f0b5a34a3f05a3`.
This is direct actual geometry proof, not merely equal artist manifest.

Actual independent full source review executed:

```
blender -b -t 1 --python compare_original_v3_sewn_rest.py -- "$A04" "$A05"
blender -b -t 1 --python audit_original_v3_sewn_anatomy.py -- "$V3" "$A05" "$A05/extended-pose-review.json" --extended
```

Repeated first actual 108 rig/identity/body poses and15 genuine original
expression states passed. Full additional333 actual states passed:
243 original head identity/smile/blink, 9 original body endpoints and
midpoint, 81 combined head/body identity endpoints and midpoint. Zero
bridge nonadjacent self, retained cross-role or external contact, zero
area/orientation failure. Actual exact semantic seam coincidence 0m
through every state; retained original posed source correspondence
maximum .438μm. Additional minimum bridge area .852953 face/combined
and .999549 body; relative orientation ≥.997569 throughout extended.
Direct actual DCC historical iris/lid coverage at all 9 original blink
levels passed the original strict projected coverage/depth gate:
minimum clearance L .559135mm / R .564478mm, max coverage ratio error
6.87e-7 (< original1e-4). This verifies true original historical
expression, not a procedural replacement or relaxed contact threshold.

Actual full independent source pose/extended receipt SHA
`dae7010d49721f5573bc1068df6c371a5f83b450196bbd63cd4854bfbe7afa4c`.
Source-only continuous topology and actual DCC pose/contact gates now
pass. Actual matched source-versus-sewn visual review still required;
no native GLB binding, signed physical contact, product art acceptance
or current V03/V04b native dynamic proof transfer. Original closed
collision reference remains separate and explicit named semantic/static
identity ownership and lower native contact lineage require independent
review only if actual visual quality justifies continued integration.

### A05 actual matched DCC visual — reject this artist rest anatomy

Actual original overlapping-sleeve source versus A05 continuous sewn
source rendered in the same imported Blender scene, 3+3 neutral
420×420 Cycles CPU front/45°/profile images, exact matched camera
matrices, hair/clothing deliberately hidden for anatomy. Actual original
and sewn source objects toggled visibility, never rendered semantic
pieces simultaneously. Input editable source hash unchanged; actual
raw receipt SHA
`333f79e10c776b78291807607a0e2059a0ebb5b594996ec6a7925bb6e45d5aaf`.
Actual DCC only, not Fate NPR or accepted game imagery.

Visual verdict **reject this A05 artist rest anatomy**, even though
complete source topology/pose/contact gates pass. The old intersecting
neck sleeve is genuinely replaced by continuous connected geometry, but
the newly authored lower chin/neck transition visibly forms an angular
projecting wedge/double-chin lip at 45° and profile, with conspicuous
horizontal under-chin step in front. This is not a natural coherent
mature anime contour. Real technical seam topology/ownership/pose method
is useful, not a production character. Do not proceed to native asset
binding or select this rest mesh as the default; the underlying artist
rest jaw/neck contour needs deliberate separate art authoring, not
additional skin-weight or tested-contact threshold tweaks. Prior V03 and
F02 separate technical native assets unchanged. Raw DCC visual evidence
and private original reference remain private.

## A06 separate direct artist rest sculpt — pending actual rest diagnosis

The A05 continuous source passes technical topology, pose and extended
identity/expression gates but is visually rejected. A06 is not another
weight-gradient or generated cross-section/profile cage. It loads the
actual A05 editable 4,968-vertex sewn DCC mesh, uses explicit direct
artist handles by existing bridge loop/ordinal lineage and standard
Blender `bmesh.ops.smooth_vert` on selected actual anterior bridge
vertices. Old original head/body retained vertices, both actual original
attachment rings, rear bridge and explicit handles pinned. The artist
intent from private front/profile reference is rounded supported chin
with a softer under-jaw→neck recession and no angular lower wedge.
No source reference pixels or procedural replacement mesh.

The actual direct rest displacement is delivered to the continuous
master and both named semantic piece copies of every affected shared
seam vertex, and actual genuine existing shape key rows transport the
same displacement (preserve original source morph delta intent within
float32 arithmetic). Actual topology/index/UV/weights remain unchanged,
new smooth shared normals computed from actual edited surface only in
affected bridge/adjacent seam region; original unaffected corner normal
encoding independently recorded. Exact original source positions and
lineage, eye/lid/rig, separate original closed physical reference and
all previous A05 proof artifacts remain. New source rest and direct
vertex-delta receipt explicit, prior A05 pose gate no longer qualifies
this changed rest, no native/GLB/signature/default.

```
blender -b -t 1 --python sculpt_original_v3_sewn_anatomy.py -- "$A05" face_sewn_anatomy_a06_direct_sculpt.json "$A06"
blender -b -t 1 --python review_original_v3_sewn_anatomy.py -- "$A06" "$A06/sewn-study-receipt.json" "$A06_REST" --diagnostic-rest-only
```

The explicit source rest-only review mode requires exact actual unsigned
new direct artist sculpt and delta receipt, marks unverified first/full
pose gate false, actual same-scene front/45°/profile diagnostic only.
Normal DCC pose-gated review and explicit rejected-only diagnosis remain
separately guarded. If actual rest profile is not convincingly improved,
reject without spending full 108+15/243+9+81 pose tests. If worthwhile,
actual unchanged strict first and full extended source gate required
before any further native/identity review. Actual A06 sculpt/visual still
pending; no visual acceptance claimed.

### A06 actual direct sculpt and matched rest diagnostic — rejected

Actual source bake executed, 27 explicit direct artist handles and 105
bridge vertices moved, maximum displacement 10.958 mm, 4,861 source/rear
vertices pinned. Duplicate semantic position rows and shape-key delta
rows were updated from the same actual surface, measured actual morph
delta error 0.0 on all four stored meshes. Actual topology/index, UV,
skin hashes unchanged. Re-encoding unaffected custom corner normals
produced maximum measured deltas .0005915 continuous/body, .0005079
head and .00004961 neck; this is not a claim of bit-exact normal
encoding. Distinct A06 actual source and delta receipts:

- Editable DCC .blend SHA
  `31f7ba2a90d1f3be0a678281f52f87bb8cb93bb4bb72334d2cf4cb35206b9eef`.
- Source receipt SHA
  `9627273ed29fe6af684e2656268f565cd3a76288c6ed1318b5705521e660ba09`.
- Direct actual artist delta SHA
  `f4f0cb555dabb861f2a96773e30d3c600a79707c083c9bb42364cfe0110e6bdb`.
- Actual matched neutral rest DCC review SHA
  `98a506be9cf3b1912f3e08e85992719478cb60b5cf92033c769216c87d344e6e`.

Actual original and A06 matched 3+3 420×420 Cycles CPU neutral
front/45°/profile captures; prior actual A05 shots added only to private
diagnostic comparison. Hair/clothing hidden; same cameras; explicitly
unverified-rest-only. A06 profile step projects less sharply than A05,
but the broad angular underjaw/neck wedge remains, and plainly visible
pinched shading ridges in front/45° are worse. The result is not a
coherent mature anime anatomy or compelling improvement. **Reject A06
at the visual rest gate.** Do not spend the full 108+15 or 333 pose
checks on this rest mesh, do not export/bind/sign/choose it as default,
and do not transfer prior A05 technical source qualification to A06.
A05 still demonstrates genuine continuous sewn topology and independent
actual posed semantic continuity; neither A05 nor A06 is acceptable
character art. This ends incremental chin/neck correction of this base
rather than disguising remaining art debt with more numeric thresholds.
Private DCC frames and the original reference are not repository assets.
