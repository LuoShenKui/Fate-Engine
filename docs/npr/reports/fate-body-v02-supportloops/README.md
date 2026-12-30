# Independent Fate original Body-v02 support loop study

**Scope: technical arm deformation gate passes on actual original B05 Blender data, NOT a whole-body, native B25 or visual/product acceptance.** Existing signed body, rig identity, legacy baseline and guards unchanged. New versioned independent `Fate_OriginalBody_Authoring_v02_UNAPPROVED`. New support loop triangulation and weights require explicit reviewed asset identity/material/garment binding and independent native Ozz test before any signing/activation. Root/asset/QA coordinate this separately.

## Actual topology and source mapping

Source actual B05 original neutral-mapped body from authorized archived offline study: manifold connected 2484 vertices, 4964 triangles, 2584 polygons. Inferred actual original 16-segment contiguous arm rings using old `SEM_ShoulderRing.L/R`, `SEM_ElbowRing.L/R`, `SEM_WristRing.L/R` group membership and source manifold edge/quad adjacency; no hard-coded old numeric ring IDs in authoring algorithm. Inserted 14×16 actual support bands (2 shoulder bands and 5 elbow bands per side), resulting 2708 vertices, 5412 triangles and 2808 polygons, same old neutral landmarks and unchanged unaffected topology. Each new vertex explicit interpolation of two source vertex IDs; each new face explicit original face index; UV interpolated **per face corner**, not seam averaging; all old UV semantics and image map coordinates preserved. Source UV name `Fate_Original_Body_Paint_UV`. Source Basis + Waist, Shoulder and LegBuild shape keys: old vertex values exact and new support positions explicit midpoint interpolation, three neutral endpoints independently tested zero arm defects. Old original semantic non-deform group weights exact; additional support semantic groups separately named. Rig rest digest exact and no new bones; normalized max 4 existing deform influences. This is not an art-sculpted new body, only geometry/weight support topology.

Shoulder two-influence broad Chest→UpperArm smoothstep over −.025..+.13m longitudinal socket ramp; elbow proven two-bone ±.095m transition. Actual source map includes all 224 new barycentric vertices, 2808 new-face source identities and 480 changed/new generated weight rows; no silent reuse of old signed identity. Canonical source/candidate positions, polygon stream, UV corner, shape position, weight and rig rest digests separately recorded. Two independently created original study Blender `.blend` libraries have different binary hashes but source/candidate semantic streams and entire generated mapping are exactly equal excluding library file hash. Replay does not load a previous candidate.

## Strict actual evaluated Blender skin gate

One neutral, 33 existing original baseline samples, 33 unapproved tight anatomical run study samples (17 original 24Hz keys plus 16 normalized quaternion midpoints), and neutral shape endpoints. Actual source triangle rest geometry and evaluated Blender linear skin; nonadjacent self-BVH pairs excludes triangles sharing a source vertex, zero area <1e−10 m², area ratio below .1, weighted skin-transport normal dot <=0. Arm-only vs garment skin contact limited to actual B05 Vest/Skirt, not physical cloth. New normals not artificial NPR normals. No threshold weakened. Candidate vs source:

| Gate | Original body, tight study | Body-v02, tight study |
| --- | --- | --- |
| self-skin pairs | 53–56 | **0 across all 33** |
| arm geometric nonpositive orientation | 19–20 | **0** |
| min arm orientation | −.87475 | +.69382 |
| degenerate / low-area triangles | 0 / 0 | 0 / 0 |
| arm vs vest/skirt contact | 0 | 0 |

New body original Move baseline all 33: zero self pairs, zero arm inversions, zero degenerate/low area, zero arm garment pairs, min arm dot +.97439. Original neutral and all three source shape endpoint neutral comparisons maintain zero skin/self/arm defects. No character geometry/input/rig source file changes, new private study only.

**Whole-body legacy blocker remains:** original baseline, new-body baseline and new-body offline tight study have exact same nonarm negative triangle IDs, source face IDs, dominant deform group and dot values at every one of 33 samples. All are inherited `Fate_Pelvis` (90 occurrences, 12 unique source faces 600/601/602/603/626/627/1067/1068/1069/1070/1071/1076, 0–6 per sample, min −.797726). Old protected lower-body motion/weights unchanged; this is not a global all-body orientation pass. A separate versioned pelvis/crotch topology/weight and complete gait authoring study is needed; do not weaken native absolute acceptance or claim old lower-body quality.

## Actual visual review (private images, hashes in receipt)

Ten real Blender neutral clay images: same-camera full-body front/profile at two original offline keys, and one tight shoulder/elbow skin-only close A/B at key1. Close view original shows sharp inward pinched/folded elbow seam; new support loop mesh visibly rounds the joint and removes crease collapse. Whole-body silhouette essentially unchanged, old gait still stiff/carry-box appearance, wrists/fingers/vest/hair/art style unacceptable. **No production visual approval.** No original source image/texture/private Blender or GLB included; original materials in local neutral study not equivalent to signed B25 pigment roles. Actual full-head/apparel body composition, rebind of role/UV/identity morph and cloth/semantic anchors, signed native stage only under explicit approval, and independent Ozz 33 phase skin gate remain separate required work. Do not publish or stage old V2 motion on old body, which actual B25 QA found inverted/crossing arms.

## Reproduction

Use authorized original B05 archived `.blend`, exact native rig GLB, original Move and earlier offline study2 source recipe (see anatomical-baseline-study), independently create offline editable study. Enable Fate Authoring 0.3.0 in Blender 4.3.2 isolated profile. Run:

```sh
blender -b AUTHOR_OFFLINE_STUDY.blend --threads 1 --python-exit-code 1 --python author_support_loop_body.py -- ORIGINAL_BASELINE.motion.json OFFLINE_STUDY_RECIPE.json NEW_OUTPUT
blender -b NEW_OUTPUT/body-v02-private-study.blend --threads 1 --python-exit-code 1 --python review_body_supportloops.py -- NEW_REVIEW_OUTPUT
```

The resulting private independent study keeps original source copy hidden and versioned candidate visible; not runtime data, no native loader/Cook/signing. `body-v02-explicit-topology-map.json` is source-only explicit mapping, not a native identity recipe. Candidate vertex order and material semantics must be independently audited by explicit asset-binding contract. Source replay validated exact generated streams and mapping twice.
