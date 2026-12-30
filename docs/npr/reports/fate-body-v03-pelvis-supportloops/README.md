# Body-v03 independent pelvis/hip support topology study

**Actual full-body Blender skin gate passed. Native B25-compatible Cook, independent actual Ozz skin/contact + physical cloth, complete gameplay and visual acceptance remain separate. Do not overwrite or reuse the existing signed Body-v02/B25 asset identity.** This is a second original versioned technical-art geometry proposal, not production animation or new signed native body. Existing old root/feet and rig structure remain exact. Root/asset/QA coordinate any explicit new independent binding.

## Root cause, versioned explicit repair

Body-v02 fixed shoulder/elbow skin but retained 0–6 exact inherited pelvis inversions at each of 33 key/midpoints (90 occurrences, 12 actual source faces). Original B05 source `generate_fate_body.py` leg ring generator weights shared pelvis boundary fully Pelvis; first leg profile z=.835m and each above knee weighted fully Thigh. The exact 12 affected faces 600–603, 626–627, 1067–1071, 1076 have two old vertices 100% pelvis (boundary z=.895 or shared crotch seam z=.855–.875) and two 100% thigh at z=.835. Medial crotch seam spans only .02–.04m across this hard switch. Native B25 signed V02 QA independently located same anatomical pelvis region; numbering differs after GLB split/triangulation. Source ownership receipt preserves actual source face IDs/deform weights/semantics/adjacency and avoids exporting original mesh positions.

On exact authorized Body-v02 canonical source streams, infer actual contiguous 32-vertex proximal leg rings from existing bone ownership, original proximal generated z=.835m profile and real manifold quad edges, then traverse to shared pelvis boundary and next thigh rings. Add four complete support bands per side (two between root/first thigh, one each next two bands); 8×32=256 new vertices, 2708→2964, 5412→5924 triangles, 2808→3064 polygons. Shared nine original crotch seam vertices `[0,24,615,616,617,618,619,620,621]` and weights exactly preserved; no seam split. Each same-column proximal vertex uses smooth two-influence Pelvis→Thigh blend over actual longitudinal distance .16m from its original boundary vertex; shorter medial column stays pelvis-influenced longer, without touching knee/foot weights or existing Body-v02 arms. 330 local weight rows affected by blend; no new bones. All other original deform weights outside columns exactly retained, including all 224 V02 arm support vertices. Original vertex positions, per-corner UV island semantics, shape key values and existing semantic regions exactly retained; added support semantic groups are separate. Morph points transfer by same explicit interpolation fraction. UV name retained `Fate_Original_Body_Paint_UV`. Manifold connected, normalized at most four existing bone influences; source rig rest digest exact.

Direct V02→V03 source mapping: 256 added-vertex barycentric rows, 3064 source-face lineage rows, 384 generated changed/new vertex weight rows. Composed original B05→V03 explicit source mapping: 480 added vertices, 3064 original B05 face lineage rows, 864 generated changed/new weight rows, original B05 source stream digests and exact V02 intermediate map/digests. Composed UV transfer via original per-corner source face and explicit fraction interpolation (no seam averaging), shape transfer exact old + same fraction new positions. No old signed asset identity inferred from matching vertex IDs. New topology must re-bind native role/material/normal streams, identity morph keys and actual lower-body collision/garment semantic region anchors under explicit reviewed new version. Lower-body geometry change makes previous V02 collision region identity insufficient.

## Actual entire-body DCC skin validation

Actual Blender 4.3.2 source-neutral body, 33 original legacy Move native 24Hz key/48Hz midpoint samples, 33 previously authored tight upper-body study samples (95–101° elbows), plus 3 neutral original identity morph endpoints. Actual evaluated linear skin triangle crosses versus weighted transported geometric rest normal, nonadjacent triangle BVHTree self pair excluding shared original vertex, area thresholds unchanged. All arm and pelvis angles are actual evaluated rig poses. Same protected Root/Pelvis and all Thigh/Shin/Foot pose matrices **exact byte-for-byte old/new for all 66**, legacy vs offline decoded protected matrix max numeric delta **0.0**. Source old body identity and original motion untouched; positive strict technical result not a new full run art approval.

| Actual metric (per sample range) | V02 baseline/legacy pelvis | V03 legacy/tight study |
| --- | --- | --- |
| Whole-body self intersections | 0 | **0** |
| Whole-body geometric normal inversions | 0–6, inherited pelvis | **0** |
| Min whole-body weighted normal dot | −.797726 | +.391046 |
| Arm min dot | +.97439 legacy / +.69382 tight | exact preserved |
| Degenerate / low-area triangles | 0 / 0 | **0 / 0** |
| New skinned body-vs-garment source-face/triangle lineage contacts | n/a | **0** |

All actual 66 poses, neutral and all 3 source identity endpoints zero self-contact, zero whole-body geometric nonpositive normals, zero degeneracy, zero low-area, zero new garment lineage contacts. Existing B05-style skinned body vs vest/skirt full-body lineage pairs were 0–66 across source poses, now zero all candidate samples. This is actual Blender skinned garment comparison only, **not** native Jolt cloth, body collision proxy or gameplay performance proof. Source face lineage comparison explicitly checks candidate pairs against old source faces; no contact exception or lowered thresholds.

Independent replay from separately rebuilt V02 source file: same source semantic streams, candidate geometry/UV/morph/weights/rest hashes, explicit direct new mapping and generated weight rows exactly identical. Composed lineage provided with separate upstream map hashes; Blender library file SHA can differ due source bundle metadata. No source private .blend, GLB, original source geometry positions, motion JSON or rendered images in public proof. Native skin/cloth/identity acceptance belongs to separate reviewed projects; do not silently sign or modify current approved baseline.

## Reproduction

Use independently generated authorized Body-v02 `.blend` from source proof, same original Move JSON, exact prior offline anatomical recipe JSON and exact V02 topology map with semantic source hashes. Enable Fate Authoring 0.3.0 in isolated Blender 4.3.2, own work directory/TMPDIR (no use shared full `/tmp`).

```sh
blender -b BODY_V02_PRIVATE.blend --threads 1 --python-exit-code 1 --python author_pelvis_supportloops.py -- ORIGINAL_BASELINE.motion.json OFFLINE_RECIPE.json BODY_V02_MAP.json NEW_OUTPUT
# Optional true same-camera private geometry check (no source save):
blender -b NEW_OUTPUT/body-v03-private-study.blend --threads 1 --python-exit-code 1 --python review_pelvis_supportloops.py -- NEW_REVIEW_OUTPUT
```

Independent V03 topology source is preserved for reviewed actual native admission later. The old lower-body gait still looks like crouched walk; quality requires separate complete authored running gait after skin/cloth integration, not presentation of this geometry fix as beautiful animation.
