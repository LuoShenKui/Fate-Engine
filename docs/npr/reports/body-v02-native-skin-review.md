# Body-v02 separate reviewed native diagnostic: arm pass, whole-body reject

A separate technical-art Body-v02 support-loop/weight proposal was admitted
only into a private native Cook diagnostic with full-head/apparel source,
not into an existing production asset or master. The original signed B25
body's V1/V2 arm defects were previously demonstrated by
[original-native-skin-integrity-gate.md](original-native-skin-integrity-gate.md).
The new body has a different triangle/vertex map, so old and new topology
face indices are never treated as equivalent.

The new verifier option `--single` runs absolute native skin geometry on
one separately signed topology, no historical face-ID comparison. It
reports arm acceptance and whole-body diagnostic separately:
```bash
fate_native_original_skin_pose_dump new-body.project.json new-dump.json
blender -b --factory-startup -noaudio -t 1 --python-exit-code 2 \
  --python native/authoring/character/audit_native_skin_pose.py -- \
  --single new-dump.json new-proof.json --require-arm-valid
```
Add explicit `--require-all-body-valid` for strict confirmed full-body
penetration, geometric triangle orientation, low area and degeneracy;
it is **not** synonymous with arm acceptance.

For three same-new-topology signed baseline/V1/V2 native samples, add
`--review-all-body` to the existing actual three-body-dump comparison.
It adds confirmed full-body crossing and inversion maxima, and exact
nonarm inversion face-set comparison at the same phase, without lowering
any arm guard. Existing default arm-only output/known old rejection mode
remains unchanged. The direct receipt evaluator also supports optional
`--require-all-body-valid`. This lets the team validate a topology repair
without accidentally accepting inherited nonarm problems.

## Actual signed topology and native Ozz samples

- Actual new cooked body GLB
  `5135543191d46442080a58887dc905048df20a166ada883c196fec5be8bb6802`
- Actual native cooked CharacterAsset manifest
  `674a59aad35be62fae5ed16eb6bde51945492ced0c9a35a82275208d9096809e`
- Signed original material profile
  `6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f`
- New-body baseline descriptor
  `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`
  (relative descriptor bytes may match another independently cooked Project;
  the verified CharacterAsset/GLB closure is the authoritative asset identity)
- Explicit same-rest reviewed V1 diagnostic Project
  `15ea1258f77f77c9ee996c8f04e1997355fa2b0f183b42746859a3f4ee071810`
- Explicit same-rest reviewed V2 diagnostic Project
  `b9de438cda2c038d7ad2bc05a998bdcb293b7e02c24ef52069b2696bd1432d01`
- Verified original / V1 / V2 Move SHA:
  `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`,
  `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`,
  `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`

Actual native geometry on all three new-body Projects is identical in
character/material digest, bind-space positions, indices, triangle regions
and source mapping. The native body primitive contains 7418 used runtime
seam-split vertices, 5412 triangles, 2532 arm-influenced triangles, no
degenerate bind faces. Actual 33 pure Move samples each (17 authored key
phases +16 midpoints) evaluated by the same archived 4b33244a native
Project/Ozz/SkinPosition dump, with independent Blender offline BVH
and geometric normal transport. No raster render or Blender pose
approximation is substituted.

## Actual results: compared within new topology only

| Metric | New baseline | New V1 | New V2 |
| --- | ---: | ---: | ---: |
| All-body raw nonadjacent BVH pairs | 0 | 0 | 0 |
| Confirmed full-body crossings | 0 | 0 | 0 |
| Confirmed arm crossings | 0 | 0 | 0 |
| Arm inverse triangles | 0 | 0 | 0 |
| Arm low-area, degenerate, invalid transport | 0 | 0 | 0 |
| Minimum arm transported normal dot | +.974509 | +.951924 | +.820258 |
| Nonarm inverse triangles (max) | 6 | 6 | 6 |
| Full-body low-area/degenerate/invalid transport | 0 | 0 | 0 |
| Absolute arm geometry / no-new arm defects | PASS | PASS | PASS |
| Absolute full-body geometry | **REJECT** | **REJECT** | **REJECT** |

The old actual signed B25 V2 had 11–36 confirmed nonadjacent arm
penetrations and 7–11 arm inversions per native sample. The separately
reviewed Body-v02 topology eliminates those actual native arm defects in
all three same-new-topology motions **without changing the original V1/V2
motion files or lowering the geometry criterion**.

The remaining 12 distinct nonarm face ordinals
1153,1155,1157,1159,1205,1207,2055,2057,2059,2061,2063,2073
have rest-position centroids at Y .8517–.875 m around the pelvis/crotch.
They have 90 inverse occurrences across the 33 samples; the exact nonarm
inverse face sets are equal at every matched phase between all three
new-body motions (max new 0). This confirms the shoulder topology proposal
did not introduce additional nonarm orientation regressions, but also did
not fix the inherited pelvis issue. The separate Body-v03 pelvis research
must be independently admitted and evaluated on actual signed native
geometry; it is not made valid by this report.

## Actual proof digests and scope

- Baseline dump `237552074c2f0c9c4f36ac9921bfe1c4a7f7946c2a0528285acdb15c7d456c47`
- V1 dump `948ee95adb0d2ea3dd2a3c4b83650fd0ddd8e722960093f4647957f962b3531b`
- V2 dump `fb0be5b4fc0ba4993582ce0ac26a5302cd9590d70cd96b616d3d77d2f47174e1`
- Actual baseline absolute arm-only positive receipt
  `4d8a4f2cbdce43da2ea569afe2a891b64df80b12b65b87cee3719fb09c40d5cf`
- Actual explicit baseline full-body negative receipt
  `0b28ca8e487e79731f1b8badcb7307d15e7b28f47d2737a0af50c44c5ca44050`
- Actual same-new-body triple strict arm positive and full-body
  diagnostic receipt `38fa1dfc47f5aa38e0ce88384e612e2bce21db4887e0fba40c165bd0cccead1b`
- Actual triple BVH log `5168aa601283f3f0cbde85f94528fe35e4ca7930265302bd68da07379e471db0`
- Direct arm acceptance log, exit0
  `5a86d7c0eae1e47d5e53d74ef9570fc46234d022d8e32639ca4edf1bc8520191`
- Direct strict full-body acceptance log, nonzero
  `e524236701c6aad4d2a1de798a0b76d16162202b15255a02199a13721083f041`

Known old original arm regression (baseline PASS, V1/V2 REJECT) was
independently rerun on its exact previous receipt with byte-identical
known-rejection output. New absolute arm scope is legitimately improved
but original strict **full-body** geometry remains rejected; original cloth
and foot thresholds remain unchanged. This report does not assert native
physical, visual, art, packaging or production acceptance of the new
topology. The private diagnostic Cook assets and all native dumps/images
are not included in this patch.
