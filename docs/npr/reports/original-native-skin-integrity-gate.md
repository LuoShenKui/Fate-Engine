# Native original B25 skin geometry gate: reviewed Move V1/V2 are rejected

The existing strict native Jolt garment, sole support, camera and stereo
functional checks passed the two reviewed Move candidates. Those checks do
**not** prove the skinned body itself does not fold or self-intersect.
Independent QA has now verified actual signed B25 native Ozz skin geometry
(not the separate B05 Blender authoring template). The original baseline
passes this specific arm geometry gate; V1 and V2 both fail. V2 remains
a rejected diagnostic candidate even though its actual rendered upper-body
motion visibly differs across the cycle.

## Scope and reproducible implementation

The C++ proof loads each actual signed Project using the native Project
loader and evaluates the verified Move clip with actual
`NativeCharacterMotion::Initialize/SampleLoop` and `SkinPosition` at 33
samples (17 authored key phases, 16 midpoint phases). This is the pure Move
cycle, not the blended/held production capture pose. It dumps the actual
body primitive's used vertices, source indices, bind positions, triangles,
bone-weight region, and actual native posed geometry. It transports the raw
geometric triangle rest normal through the three corners' weighted
world × inverse-bind linear matrices, matching the artist-side deformation
analysis. It compares this expected orientation to the geometric posed
triangle cross product, not artist-edited NPR shading normals.
Inversion means normalized dot <= 0; low-area means <0.1 of bind area;
zero area means <1e-10 m². These are geometry-specific diagnostic guards.

The independent offline Blender 4.3.2 BVH builds directly from those actual
native positions, not a Blender armature sample. It excludes triangles that
share an actual source vertex or a bind-space seam vertex within 1 μm.
It reports all nonadjacent raw BVH pairs separately from confirmed proper
noncoplanar crossings: an edge must strictly straddle the other triangle's
plane and intersect its interior. Tangential/coplanar candidates are
reported separately. No blanket elbow, finger, hand or arm contact
exemption. Affected triangles have at least one corner with total arm
bone weight >= 0.25; dominant bone-weight groups localize the findings.
The primary body primitive only is tested; separate skirt, hair, eye,
face, and other outfit pieces are excluded. All-body raw pairs are recorded
for context, but only arm-influenced intersections, transported orientation,
low-area and degeneracy are judged. This is not blanket all-body geometry,
physical garment, visual, or artistic acceptance.

Opt-in CMake module `cmake/original_skin_gate_test.cmake` after native
Project/motion/Python discovery:

```text
FATE_NATIVE_TEST_ORIGINAL_SKIN_BASELINE=<signed baseline B25 Project>
FATE_NATIVE_TEST_ORIGINAL_SKIN_V1=<same asset and V1 signed Move Project>
FATE_NATIVE_TEST_ORIGINAL_SKIN_V2=<same asset and V2 signed Move Project>
FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER=<Blender executable>
FATE_NATIVE_TEST_ORIGINAL_SKIN_GATE=ON
```

Default is the strict actual arm geometry acceptance test, which must fail
on these known invalid candidates. To specifically test the regression's
known rejections without accepting deficient art, separately select
`FATE_NATIVE_TEST_ORIGINAL_SKIN_KNOWN_REJECTIONS=ON`. It verifies exact
original B25 cooked digest and exact known V1/V2 Move digests before requiring
baseline PASS, V1 REJECT and V2 REJECT. No arbitrary new failing candidate
is converted into a passed art/compliance gate. Both options default off;
original fixtures are private and no mandatory base build suite is weakened.

For actual private evidence, the standalone test wrapper accepts a fresh
`--output` directory and `--diagnostic-only`; it runs three native dumps
and one bounded Blender process. The existing audit receipt can also be
checked independently:

```bash
python3 native/authoring/character/check_native_skin_acceptance.py receipt.json --variant baseline
python3 native/authoring/character/check_native_skin_acceptance.py receipt.json --variant v1
python3 native/authoring/character/check_native_skin_acceptance.py receipt.json --variant v2
python3 native/authoring/character/check_native_skin_acceptance.py receipt.json --known-rejected-v1-v2
```

## Actual independent native results

Same signed original cooked B25 character GLB:
`f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`.
Actual body primitive includes 6982 used runtime (UV-split) vertices,
4964 triangles, 2160 arm-influenced triangles, zero degenerate bind
triangles. Actual 33 pure Move samples each; signed body geometry and
face ordinal mapping are exact across three motions.

| Actual arm-only geometry metric | Original | V1 | V2 |
| --- | ---: | ---: | ---: |
| Nonadjacent arm BVH pairs (max) | 0 | 0 | 36 |
| Confirmed strict noncoplanar arm penetration pairs (range) | 0 | 0 | 11–36 |
| Arm inverse triangles (range) | 0 | 0–1 | 7–11 |
| Minimum transported geometric arm dot | +.572967 | -.064341 | -.999982 |
| Low-area arm triangles (max) | 0 | 0 | 1 |
| Zero-area arm triangles (max) | 0 | 0 | 0 |
| Invalid transported normal basis (max) | 0 | 0 | 0 |
| Absolute arm geometry | PASS | **REJECT** | **REJECT** |
| New confirmed arm defect vs same-phase baseline | none | **yes** | **yes** |

Baseline and V1 each have up to one unrelated nonarm *raw* body BVH pair
on 8/33 samples. We do not claim a whole-body clean geometry result or judge
that nonarm raw pair as a confirmed penetration in this scope. Baseline arm
raw overlaps, strict crossings, inversions and low-area counts are zero.
V2 has strict arm penetration and negative arm normal at **all 33 phases**;
none of its confirmed strict crossings are simply coplanar/touching pairs.
V2 maximum 36 penetration pairs occurs at phases .46875, .5 and .875.
Across samples, confirmed pair regions include right forearm/upperarm (241),
left forearm/upperarm (225), right upperarm/torso (229), left upperarm/torso
(144), and arm-influenced dominant torso/torso (47). V2 orientation defects
span 18 distinct triangle ordinals (left-upperarm/right-upperarm/torso),
with 139/139/40 inverse occurrences across the sampled cycle. V1 has one
left-upperarm inverse triangle ordinal 3057 at phase .25.

The quantitative geometry issue explains actual V2 distorted angular
shoulder/upper-arm silhouettes visible in the existing native captures
(e.g. front logical frame40, rear82, profiles60/105). Those distant actual
captures do not themselves resolve individual skin triangles. Pure sampled
Move geometry at .46875 is near the actual held native frame71 phase .475,
but is not a claim of exact blended submitted vertex identity. Real view
evidence and strict geometry results remain separate. A better-looking
upper-body key pose is not accepted if it folds or self-intersects.

A new topology/skin proposal must be reviewed as a distinct signed
B25-compatible body asset, with its own baseline and candidate motion samples;
old/new different topology triangle indices are not compared as though equal.
Shoulder/armpit/upper-arm support loops and smooth weight transitions,
not merely shader normals or elbow-only tuning, are indicated by the
localized defects.

## Exact proof provenance and acceptance

- Actual native dump binary
  `e840e9b57df0d8aed4ad74a82c5989eb1b3459884ecb930f9abdc70f6f235265`
- Native archived 4b33244a Project/motion loader and Ozz archives; no GPU
  redraw or Blender pose approximation.
- Signed baseline Project
  `8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40`
- Signed V1 Project
  `5f0053fc996def3490eb743274bd614cb42cd19e0f040e0ff6b756eb1b07a8e1`
- Signed V2 Project
  `53ea086e5318d7ea222ce3b14ea6e939e3ae2a4d12a9a26ff99d30965213cf68`
- Signed baseline/V1/V2 Move
  `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`,
  `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`,
  `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`
- Native baseline dump
  `055e2fc61802fb54a9b3a60472c89bca789bbc6702ce2011a4e383d7dd4107c1`
- Native V1 dump
  `2c9c6199a179404f8068c2fa3cf1586f97ee45e221b7bbe75644672f1e5ae16d`
- Native V2 dump
  `2623a01dbd7f625ae9790b45cdf2f70f350e6f46ae863ead7eda1b25fd4c1ce7`
- Actual independent all-phase BVH/normal receipt
  `7cfe8d0479ab5a4ef280d0ddf2c2f532126f1f4e69937776853f2bf45c908b5a`
- Existing actual candidate V2 native orbit raw
  `286d3685960b1f023773e222dbf26544a17b652d1dea651f7e637ee1236f26fb`
- Actual direct baseline gate log (exit 0)
  `f840b4b2b804d803a9825eddfaf208929ef52a030cea0773ff52175e7b8a1ece`
- Actual direct V1 gate log (nonzero)
  `5b5baaa15dd4a12ed9b215d486e62752b64a9da44943775b05103814d2d4467c`
- Actual direct V2 gate log (nonzero)
  `40cd363bd89c21da3944417f307e07bfb9e31ecca041e338e14c400c0f70f77f`
- Actual known-rejected regression check (exit 0; both candidates remain rejected)
  `efb3cbfd743af8a54bc94aadeacfd17a8bdd7df3fd8b1a0fc6b9231464ddb322`

Actual native pose dump triplet, offline BVH diagnostic and direct per-variant
receipt acceptance checks ran successfully, including baseline positive and
V1/V2 negative. The opt-in CMake test registration is reusable; the integrated
CTest executable has not been separately rebuilt/run for this expensive
diagnostic. No private geometry dump, raw render, screenshots or licensed
original asset bytes are included in the repository. Original cloth and
foot acceptance standards have not been changed.
