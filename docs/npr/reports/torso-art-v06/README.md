# V06 shoulder / open-neck blouse draft — rejected garment, not native art
An actual editable Blender DCC study on the quarantined Body-v04b private
source. The old signed native body/vest/cloth/cage are not changed. This
study addresses the generic rigid sleeveless vest and floating collar/bow
fragments rather than adding shaders. Source body has a broad shoulder
shelf at z=1.365 m then a sudden narrow neck ring at z=1.395 m, and no
independent clavicle bone. An independent ART_TORSO_ClavicleShoulder_v01
shape key modifies 222 source vertices, blends shoulder slope and chest
plane, leaving all original source Basis, topology, UV, rig rest, original
morph positions and weights exact in the B proof. Body-only technical
result is scoped to the sampled DCC poses, not a signed identity.

New separate blouse surface is a source-geometry-derived drape scaffold,
not a new physical cage. Explicit source triangle/edge barycentric lineage,
per-corner UV, bone weight transfer, inherited shape-key deltas and
neck/cuff/hem boundary vertex sets are serialized. Four manifold open
boundary loops are verified in B (neck, hem, L/R cuff). Both candidates
are independently editable; old disconnected vest/collar/bow retained
in private scene but hidden in the candidate. No previous physical cloth
mapping is copied or accepted.

A: 649 vertices / 1072 tris, one continuous V-neck and sleeves. Strict
failure: max shirt self61 / shirt-body170 / old hair95. B: same body key,
revised concave armhole clearance envelope and shallow back scoop, 630
verts /1032 tris. Strict still FAIL: shirt self1 / shirt-body94 (already
neutral) / hair0 / neck0 / skirt0. Body geometry on all 70 cases
(33 fullrun + 33 Grip2 + neutral + three neutral creator endpoints)
has zero self, negative triangle orientation, degenerate, low-area
triangles and new skirt contacts. B rest sculpt relative to source min
orientation .96481, min area ratio .72358. No source collision/skin
test lowered; all native Cook/physics/visual acceptance flags false.

Actual contact localization: A/B residual pairs concentrated in concave
armhole where facing torso and upper-arm surfaces lie near each other.
A surface-normal inflated shell is not valid garment fabrication here.
Next production approach must author an independent armhole seam/gusset
and shoulder/sleeve panel topology with verified deform weights,
source UV and actual full geometry/physics—not another normal-offset
tweak. Hair clearance B passes only old source locks, not a composed
new hair candidate. Separate native review required.

## Reproduce
Use original private Body-v04b source rebuilt by previously published
support-loop chain and exact V04b topology map; original fullrun and
Grip2 source recipes already archived separately. Blender 4.3.2
background 1 thread, workspace temporary dir, new output dir:
```sh
blender -b body-v04b-private-study.blend -t 1 -P author_open_blouse_b.py -- source-only-full-run-recipe.json grip-source-recipe.json body-v04b-explicit-topology-map.json NEW_OUTPUT_DIR
```
Repeat A with corresponding author_open_blouse_a.py. Receipts preserve
actual failed cases, not target or synthetic values. Private .blend and
rendered pixels not published. Visual review and independent exact B
replay pending at this checkpoint.
