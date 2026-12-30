# Body-v04b independent thumb IP support topology — selected original + Grip2 DCC geometry pass, Grip1 rejected

This is a separately versioned offline hand topology/weight study, not a signed Body-v03 overwrite, native motion, physical cloth or production art approval. Body geometry, old signed source and original approved clip unchanged. Prior broad V04 hand-socket attempt was rejected (new proximal contacts/inversions); V04b deliberately preserves the original source palm socket where authored Grip2 already achieved zero contacts. No threshold softened, no new pose tweaks; exact old Grip2 digit recipe and actual fullrun source keys preserved. Grip1 remains rejected, do not hide aggregate all99 false.

## Source lineage and targeted deformation design

Exact authorized V03 body semantic stream and original rig signature verified. Actual six-vertex thumb rings inferred through source deform group ownership and manifold quad adjacency, no hard-coded ring IDs. Original shared palm aperture six vertices per side and both proximal `.28` and `.40` rings remain exact geometry/weights. Add 3×6 support rings per side only between `.40→.48`, `.48→.56`, `.56→.72` across measured proximal-interphalangeal region. Total 36 new vertices (2964→3000), 72 new triangles (5924→5996), old coordinates and unaffected faces exact. New IP smooth overlap: existing Hand .15 at `.40` fades to0 by `.48`, Thumb2 rises smoothstep from0 at `.40` to1 at `.72`, Thumb1 retains remainder; normalized original up-to-three local deform influences. No change to root/shared palm aperture/proximal socket or nonthumb weights, all V02/V03 arm/pelvis support vertices exact. Existing UV corner values and Basis +3 identity morph target positions at old vertices exact, new support values same explicit midpoint interpolation. Original `Fate_Original_Body_Paint_UV` name retained; no native material role copying. Rest rig exact, no new bones. 36 direct added vertex barycentric rows, 3100 source-face lineage rows, 60 generated changed/new local weight rows. Composed original B05 mapping 516 added, 3100 original B05 face lineages and 924 generated weight rows; explicit V03 upstream map and all canonical source/candidate stream hashes.

Actual independent source replay recreates prior Grip2 byte-exact from separate fullrun study, then exact V04b semantic geometry/face/UV/shape/weights/rest and direct/composed topology mapping match excluding private Blender library binary hash. No source-image geometry payload or private binary in package. New identity remains distinct and cannot assume old runtime/GLB split indices. Signed original body remains V03; V04b body and new fullrun motion require separate reviewed native binding and guard.

## Actual full-body and exact targeted face proof

Actual Blender 4.3.2 17×24Hz keys +16 midpoints per each original fullrun, previously rejected Grip1, target Grip2; 99 total source input samples, neutral+3 neutral creator morph endpoints. Actual evaluated linear skin, geometric rest normal transported with actual weighted skin, nonadjacent BVH (exclude source shared vertex), degen and area ratio<.1 strict, no new garment lineage contacts. **Selected original fullrun and Grip2 both pass all33 each**: zero full-body self intersections, zero nonpositive orientation, 0 degenerate, 0 area ratio<.1, 0 new skinned body-vs-garment lineage contacts. Neutral and three existing creator morph endpoints pass body skin and no-new garment lineage gate. Existing upper/lower garment geometry or physical cloth not altered or accepted. Actual protected root/pelvis/legs/foot world matrices exact old/new across all99, grip vs original delta0.0. Original fullrun min body area ratio .16289 and min normal +.20553 unchanged.

| Route (actual key/mid sample range) | Source V03 | New V04b |
|---|---|---|
| Original fullrun | strict PASS 33/33 | strict PASS 33/33 |
| Grip1 rejected digit target | 2 right palm/thumb self-pairs/33, zero inverse/low area | **same 2 pairs every sample**, rejected unchanged; no new inverse |
| Grip2 selected digit target | 0 self/inverse, 1 low-area each sample, min .072283 | **strict PASS 33/33**, zero self/inverse/low-area; full body min area ratio .120043 |

Aggregate `strict_zero_skin_and_garment_contact_pass=false` because clinically unapproved Grip1 is deliberately retained as negative diagnostic, not hidden or relabeled. `selected_original_and_grip2_strict_pass=true`. Grip1 is not included in selected motion acceptance. Do not use broad V04 candidate (previous rejected topology introduced new socket inversion). Existing source V03 Grip2 failure specifically triangle5881, source face3039, vertices2458 (Hand .15 Thumb1 .85),2459/2464 (Thumb1 .5 Thumb2 .5), old area ratio .072283–.072313. Actual separate focused face-lineage audit maps old face3039 to new V04b polygons3062/3063: all mapped split triangles across all33 Grip2 min area ratio **.777433** vs old .072283, exact source face/triangle/vertex and generated weight mapping and actual ratios retained. This proves repair of specific fold rather than aggregate metric masking.

## Boundary and next step

V04b is a technical correction of actual hand IP deformation, not original character art approval; target grip source pose improved from open protruding thumb/fingers to compact grip, actual close visual review separately reported if available. Native actual Body-v03 prior original/V1/V2 signed diagnostics remain independently verified/untouched. Fullrun has new root/lower/wrist baseline and phase-dependent heel/flat/toe contact pivot; current legacy original motion guard does not admit it. Runtime reviewed support contract, source sole native GLB marker bind verification, separate reviewed native V04b hand/fullrun composition and strict actual Ozz/Jolt/skin/ground tests still required. No sign or native asset staging from this source authoring proof. User's animation quality bar remains 360° hand-drawn-feeling art, not geometry metrics alone.

## Reproduction

Use authorized private offline fullrun source recreated from original Body-v03 recipe; author rejected Grip2 from its source recipe and independent old Grip1 source recipe, exact upstream V03 explicit topology map. Install Fate Authoring 0.3 in isolated Blender and use own workspace TMPDIR. No prior V04b candidate loaded for replay.

```sh
blender -b GRIP2_PRIVATE.blend --threads 1 --python-exit-code 1 --python author_hand_ip_supportloops.py -- FULLRUN_RECIPE.json GRIP1_RECIPE.json GRIP2_RECIPE.json BODY_V03_MAP.json NEW_OUTPUT
blender -b NEW_OUTPUT/body-v04b-private-study.blend --threads 1 --python-exit-code 1 --python audit_ip_face_lineage.py -- NEW_OUTPUT/body-v04b-explicit-topology-map.json NEW_FACE_RECEIPT.json
```

For close review, `review_ip_grip_close.py` loads original/rejected Grip2 V03 private scene and fresh output directory, or selected V04b private scene with final `--v04b` argument, same wrist-local close camera geometry. Source-only artifacts include explicit map and actual receipts, not private `.blend`, GLB, original motion, image or texture data.
