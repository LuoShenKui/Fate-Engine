# Fate original NPR human foundation — B01

This is original Fate-authored geometry, not a VRoid-derived mesh. Prior imported-character fixtures remain compatibility tests, not the product character base.

## Reproduce
Using Blender 4.3.2:
```sh
blender -b -t 2 --python native/authoring/character/generate_fate_head.py -- /tmp/fate-head
blender -b -t 2 --python native/authoring/character/generate_fate_body.py -- /tmp/fate-head/fate-original-head-v01.blend /tmp/fate-body
python native/authoring/character/prepare_original_head_project.py <existing-Fate-street-project.json> /tmp/fate-body
```
The project staging script only retains the scene and fidelity dependencies; actor and NPC bindings are replaced by Fate's original GLB. The authored material field and eye texture are generated from original mathematical designs.

## Acceptance evidence (B01, technical prototype)
- Head: authored ring-based facial topology with eye openings, eye surfaces, ears, hair and independent jaw/chin/cheek morphs.
- Body: 1,874 vertices, 1,944 faces; zero open/nonmanifold edges in the continuous torso/arm/leg mesh. 36 original skeletal bones. Finger components remain separate; hand seams require retopology.
- Original exported GLB SHA-256: 2c6044938624ff3ebeba27b6bab01db9af31d9193b80a8d44e2f88e5e8a0365e.
- Five signed project checks pass on existing C06 native runtime: neutral, jaw, chin, cheek, combined. Existing native Creator loads the original actor, captures four full-body views, and real SDL input verifies draft isolation, cancel, commit and cold reopen.
- Not accepted: artistic quality, skin deformation under animation, body morphs, garment refit, full standalone package, physical hardware. The original body morphology keys intentionally remain draft-only, not exposed by the face guard.

## B02 — continuous hands and actual original rig motion

Retopology: two palms, eight fingers and two thumbs share the body mesh. Each finger root shares web vertices; thumbs emerge from an explicit side aperture. No separate fingers or overlapping decorative cylinders. B02 final candidate: 2,484 vertices, 2,584 polygons, 4,964 triangles, exactly one connected component, zero non-manifold edges/vertex links, zero unnormalized or >4 bone influence vertices. Earlier B02 variants had shoulder/ thumb BVH intersections and were rejected. The selected source relocates the shoulder junction and reshapes the thumb socket, first segment and weights.

Blender armature evaluation of 15 bounded states (neutral, elbow 45°, knee 35°, finger curl, thumb ±10/20/30°, finger 15/30/45°, combined) found zero nonadjacent triangle BVH overlap pairs, zero degenerate triangles, minimum area ratio 0.2323. This is a sampled mesh test, not arbitrary animation or artist acceptance.

Reproduce the independent skin and same-rig native motion checks:
```sh
blender -b -t 2 --python native/authoring/character/audit_body_pose.py -- /tmp/fate-body/fate-original-body-v01.blend /tmp/fate-body/pose-audit.json
blender -b -t 2 --python native/authoring/character/author_original_pose_clip.py -- /tmp/fate-body/fate-original-body-v01.blend /tmp/fate-body/pose.glb
python native/authoring/character/rotation_only_clip.py /tmp/fate-body/pose.glb /tmp/fate-body/pose-rotation.glb
```
The motion converter checks that discarded translation/scale channels are constant rest values; the native StageSameRigMotionAsset tool verifies source hierarchy/rest transforms, rotation keys and Ozz initialization. The compiled authoring harness `native_motion_stage.cpp` is linked to existing Fate native libraries. A signed standalone motion project passed the original native checker and captured 18 real Vulkan images (3 styles × 2 cameras × 3 sampled poses). In the street captures the knees and elbows visibly move; this is an articulation proof, not locomotion. Signed final original GLB SHA-256 `a00372da6c0c92d29a24f72f21d84bf487e5b7f982f0755e93acd4aad15b83ad`; motion SHA-256 `bb1456f0130fc25df12ff240f2a74c5ec15a82ab8591d24ec90dfe0d85112216`. All five head identities and original Creator four-view stage passed on B02 candidate. Body morph/garment refitting and production visual quality remain unaccepted.

## B03 — independent original garment patterns

The first correspondence-offset clothing prototype was rejected (see experiments).
The replacement is independently authored ring topology, not a copy of body triangles:
a tailored vest with lowered arm-side rim and a pleated A-line skirt with smoothly
distributed pelvis/thigh weights. The first two variants failed the stride/arm fit,
then a broader 55-case check detected self intersections at the original body
shoulder/arm. We improved shoulder junction weights/geometry and corrected torso
and leg shape fields so that waist morphs cannot deform an arm and leg morphs cannot
deform fingers. The selected B03 source samples eight shape-box corners and three
interior combinations, each with neutral, modest, stride, reverse stride, arm
twist. All 55 cases: zero body/garment/layer BVH overlap, body/garment self overlap,
inside garment vertices or degenerate triangles. Minimum sampled nearest garment
vertex clearance 6.3006 mm; minimum area ratio body .25138 and garments .75379.
The prior original body pose audit remains zero overlap. These are bounded
skinned fit checks, not arbitrary animation nor Jolt cloth acceptance.

```sh
blender -b -t 2 --python native/authoring/character/author_original_outfit.py -- /tmp/fate-body/fate-original-body-v01.blend /tmp/fate-outfit
```
The neutral outfit GLB a68bdb8d76e655f445fd86c0825b6d42dbd2e3b20eef5c126b64ebd16ff58e31 passed all five signed head identity loads, original Creator four views, same-rig native Ozz clip import and 18 actual native Vulkan captures. No final art acceptance; fixed original body's neutral underlayer and two pattern pieces are a fit proof, not finished apparel.

## B04 — original native body girth control

The signed material profile tags exactly one base, vest and skirt primitive
(`Fate.BodyFit.Base/Vest/Skirt`). Only the base advertises the three
`FATE_ID_Body*` controls; dependent garment targets stay hidden. Existing
identity profile format and editor commit/undo machinery are preserved.
The native loader rejects partial/mis-tagged roles, shared streams, wrong mesh,
non-neutral or unsupported target data, expression/camera aliasing and live
garment/contact stream changes. Apply all selected girth weights atomically
to the three streams, validate bind-space triangles, transport normal changes,
and reject intersecting nonadjacent triangles across/within the three roles.
CPU synthetic positive and negative cases are in `native_character_bodyfit_test`.
This v1 is scoped to a skinned fitted outfit, not a body height/skeleton projection
or a Jolt physical cloth refit.

Actual isolated native rebuild of the three altered C06 TUs and linked libraries:
- 10 signed positive project checks, 7 negative signed project rejections
  (wrong mesh, direct dependent garment, invalid range, duplicate, missing role,
  unknown role, unsigned marker); CPU synthetic positive/negative passed.
- Native SDL Creator six controls, actual waist slider at 0.511, no writes during
  draft/Play state, cancel rollback, signed commit and cold reopen exact. Native
  waist changed base 282, vest 300, skirt 790 exported vertices in that profile.
- Original same-rig signed neutral/combined 3 styles × 2 cameras × 3 poses each
  (36 actual software Vulkan captures), all 18 corresponding pairs differ
  (1,492–18,332 pixels); signed native Creator renders neutral and combined.
- Asset sha `0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74`.
- No full formal rebuild/regression, physical cloth, arbitrary shape/animation,
  desktop hardware or art acceptance claimed.

## B05 — first original dressed art candidate

Author original UV material paint and seven independent collar/bow meshes from
B04 editable source, not borrowed textures or geometry. Both original candidate
palettes were rendered in the actual Creator. The second selected *candidate*
uses subdued chestnut lock/cap paint, jewel-blue illustrated eye, opaque light
blouse, blue collar bow and pleated plaid skirt with dark tights/shoes. It is a
visible step above the blue maquette, still not production anime art.

```sh
blender -b -t 2 --python native/authoring/character/author_original_appearance.py -- /tmp/fate-outfit/fate-original-body-v01.blend /tmp/fate-art
blender -b -t 2 --python native/authoring/character/audit_original_art_geometry.py -- /tmp/fate-outfit/fate-original-body-v01.blend /tmp/fate-art/fate-original-body-v01.blend /tmp/fate-art/geometry-audit.json
blender -b -t 2 --python native/authoring/character/audit_original_appearance.py -- /tmp/fate-art/fate-original-body-v01.blend /tmp/fate-art/accessory-audit.json
```

B05 candidate GLB SHA `06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76`.
42 B04 source meshes retain exact vertex coordinates, indices, rig weights and
shape key values; seven original accessories added. The 55 previously sampled
body girth/pose states have zero accessory intersections against original
body, vest, skirt, neck and head. All ten original signed shape projects still
load; actual original Creator four face views and free orbit/full-body capture,
same-rig signed Ozz neutral+combined 36 actual native images pass. These are
bounded technical and candidate aesthetic checks, not artistic approval or
physics. Base body shirt/tights and footwear painting remain blockout modules;
further dedicated anime silhouette, modular clothes, hairstyles and Jolt cloth
fit are required.

## B06 — signed original hair module family and real native selection

`author_original_hair_family.py` creates separate original scalp shells and
authored 3D lock sweeps on the B05 original head. Two candidate families are
short swept hair and a high tied ponytail, in addition to the prior original
bob. First two geometry variants failed hair-to-head/ear or within-lock BVH
checks; removed/rebuilt those paths. Ponytail candidate 03 passed geometry
but the native side view revealed a visible gap at the tie, corrected by
an original root gather in candidate 04.

Final short SHA `479d2c3178767dae344416c5eb573874dbfad1a44a5469b48869fe23a94c0922`
(25 original meshes / 8769 vertices), high tied SHA
`27c17e91815cb133e4589ac3a6b0ae430cb13acca053d030e0dcdc409efe1483`
(21 original meshes / 8529 vertices). Each 8 head morph corner tests:
zero hair-to-head/eye/skin/garment pairs, no nonadjacent self intersections
within each lock and no degenerate triangles. The intentional layered hair
surfaces share volume, not a simulation collision proof. Native 10 signed
positive identity projects per family, four actual face views/free orbit/full
body and original signed combined face/body Ozz 18-frame style/camera review
per family pass. Art shape still candidate; rigid head mount, no secondary
hair motion or production art acceptance.

`stage_original_hair_catalog.py` stages the three exact verified original
asset/material members into one Project with a signed editor-only catalog.
The original native Character Creator adds real Apply module controls, not
an independent viewer. It preserves body and face weights, rebinds them to
the exact chosen GLB, and uses the existing preflight/atomic Project publish
transaction. Selected asset remains a normal signed CharacterAsset; inactive
catalog members are editor-only and not required by a game runtime. V1
deliberately refuses physical garment, spring or expression remaps. It checks
exact same non-hair rig binds, primitive indices, positions, normals, UV,
weights, morphs, material profile, embedded texture and face field data and
bounded rigid original-head hair mounts. No shared extra runtime engine.

Actual isolated C06/B04-derived two-TU rebuild and link; native API proof
`native_hair_catalog_test.cpp` performs bob→short→ponytail→bob; six nonzero
identity weights, scene and Recipe unchanged on each cold reopen; a wrong ID,
renderer preflight failure and a signed altered non-hair material are rejected
atomically. Real SDL Creator clicks of the three module buttons each pass
the same six-weight/cold-reopen verification. `creator-haircatalog-proof.cpp`
records the actual UI transaction. Full formal regression, independent
packaging from this final candidate, Jolt-driven hair, and final artistic
acceptance remain outstanding.

## B07 — original coordinated eye aperture controls, combined with hair modules

Two original geometry candidates were authored with coherent eye-loop, cornea
and eyelid movement; iris UV reprojection keeps physical pupil size instead of
stretching its texture. A first soft variant failed the existing native cheek
triangle area gate and was rejected; revised candidates 03/04 pass all ten
signed projects and actual four-view/free orbit. They remain visual candidates.

`author_original_eye_controls.py` builds actual grouped authored morphs on the
original Head and two corneas/four lid meshes. Draft iterations 01–03 failed
the strict oriented triangle area margin (0.103, 0.027, 0.260). The selected
eye-control geometry uses bounded lateral support, independent upper-lid opening
and lower-lid preservation for the open endpoint, plus a coordinated narrow
endpoint. 40 sampled additive states (8 existing face corners × neutral/open
half/full/sharp half/full) have zero nonboundary eye-head overlaps, zero head
self overlap/degeneration, exact aperture boundary seam, and minimum oriented
area ratio 0.400435 > 0.30. Signed GLB SHA
`2201ee79eea62c6be0b6f2c4b11ad8e5b60a496d0cdadd6f01857c14e4c96c52`.

Native original eye group accepts only signed seven dedicated head/eye/lid
roles, rigid original Head skin, two exclusive authored endpoints, finite
bounded deltas, pre-existing face morphs plus selected eye shape as one atomic
candidate, exact original iris UV projection, aperture seam, triangle orientation/area
and nonadjacent bind-space intersection. Existing generic face/dynamic morph
guards remain; only validated static grouped eye targets use the dedicated
coordinated path. All 18 positive signed and 5 negative signed project checks
pass (repeat via `verify_original_eyefit.py`). Actual SDL open/sharp slider
draft isolated, cancel/commit/cold reopen pass, seven streams change, two
corneal UV streams change, no unintended non-eye changes. Switching from open
to sharp clears the peer value. Prior identity, appearance, artist region and
bodyfit C++ CPU targets recompiled/relinked and passed.

Refitted original bob/short/ponytail to same grouped GLB family. Each hairstyle
has 80 geometry samples (8 face corners × 5 eye values × 2 body endpoints),
zero hair/body/eye/skin overlaps and no within-lock overlap; three actual
five-project combined eye/body checks pass; signed Ozz combination captured 18
Vulkan frames for each (54 total). Actual native signed catalog API and SDL
three module buttons preserve all eight identity controls on cold reopen,
including one selected eye value. The candidate supports 8 sliders and 3
original discrete hair modules. No Jolt hair/garment refit, full game motion,
entire engine regression, standalone package or production art acceptance yet.


### B09 — original controlled identity to native physical avatar

The editable character remains separate from the cooked player asset.
`author_original_jog_clip.py` authors 17 genuine key poses with analytical
two-link leg IK at 24 Hz, 0.667 s cycle, speed 1.875 m/s, support 40%,
0.5 m stride travel. Maximum authored ankle target miss 34.2 nm. Direct
skinned skirt was rejected (body intersection in all 17 key poses, peak 88).
A separate `author_original_physical_skirt_asset.py` merges the original
body + skirt attributes into the shared stream required by the native Jolt
solver, preserves the opaque original body, and uses the authored signed
material contact contract. This is not a replacement for editable morphs.

`native_character_cook_snapshot.cpp` reads an actual signed native project
through LoadNativeProject. `cook_original_identity.py` bakes the loader's
positions, normals, UVs, joint assignments and weights while preserving rig,
source textures, and triangle indices. The cooker refuses unsupported dynamic
morphs. `stage_cooked_original.py` stages a new playable project using a
previously verified **original** physical player fixture, retains signed
motion, and binds a content-addressed cooked asset. Source editable project
is not modified. The native reloaded cooked sharp-eye + combined face/body
identity has 49 primitives and **exact** position/normal/UV/joint/weight
values and triangle indices after shared-stream remapping. The signed
identity SHA is a9a1773112a0d2c6de585a1feef7ee92e9594fd0eeebde9b6aeb643bee931dc3;
cooked GLB SHA 06a8d4a418b1fe59679d21ebda27ccc72d0833a1f3068811cdd0b6ed027fdc19.

Real native Vulkan capture, 168 logical frames and 336 Jolt cloth steps:
neutral original mapped strain 0.158362031; cooked combined 0.168686748,
both <0.5, pin error zero, zero residual garment triangle pairs in every
rendered frame, 12 repeat-exact native captures each. The first 30 Hz
trial without support slipped; 12 Hz with native support preserves active
stance and per-frame correction. For verification, use continuous Support
phase (not held displayed Gait phase); all eligible consecutive core samples,
including failed solve flags, are measured. Maximum horizontal sole slip
2.00013 mm (left 31 / right 32 measured core intervals); transition maximum
10.00004 mm. One core interval had one inactive support flag but negligible
measured slip. `verify_original_physical.py` rejects missing frames,
nonfinite, residual contact, strain, pin, cadence, and support failures.

Not accepted: artistic character or running quality, original expressive
animation, hair dynamics, comprehensive animation/garment parameter-space,
editor-integrated cook UI, standalone package, formal full engine regression
or actual hardware performance. Existing C++ native renderer and physics,
not a new runtime. No VRoid character dependency.

### B10 — native C++ cook transaction

`native_original_character_cook.cpp` replaces the B09 Python geometry-cook
prototype with a C++ native library function. It verifies the original signed
source digest, exact rig and topology, static target families, and the
reimported geometry byte-for-byte, then (separately) stages a new signed
playable project using the actual native project-loader file-access closure of
an original physical template. It preserves original source textures and raw
skin-weight accessors, avoiding round-trip weight renormalization. Skeletal
compatibility compares joint names, chain transforms and inverse binds rather
than mesh-only node counts, so the original hair modules may differ. Only the
new directory is written; signed source/profile/template revisions are
rechecked; duplicate/digest mismatch/unsupported dynamic morphs reject.

Creator's `Cook playable character` button appears when a saved project
includes a signed `editor_character_cook_template` link. It is disabled for
uncommitted drafts and never replaces the editable project. Author the
template link with `stage_original_creator_cook_template.py`. The physical
template must be an original, same-rig, same-scene player fixture with signed
locomotion, planted-support and Jolt garment data. It is not a universal
arbitrary-asset fitting system. `native-original-cook-proof.cpp` exercises
the real signed loader and native cook; `creator-cook-proof.cpp` drives
actual SDL/ImGui mouse input and cold reload.

B10 targeted actual proof: C++ raw cook + exact cold reload succeeded for
bob, pixie, ponytail (same combined sharp-eye/body identity) and neutral bob;
tampered GLB, wrong template digest, stale descriptor and occupied result
destination rejected. New GLB hashes: bob
`28300ec737c8eecf1560a0089e8d1a7c167db3d66a09eeedc0c8ee7de67e6571`,
pixie `eb86eae2fbbc97737e16c4bb68df67202d560a716298ae03ee74db44aab132d1`,
ponytail `237ad26c8bd069300039ad07d2e36ae073f2bd6eeee4bc3cc00a5a0abd95724e`.
All three actual native 168/336 runtime traces (Jolt cloth, support, sole and
render contact) matched exactly; prior Python-cooked bob full-orbit raw
Vulkan RGBA output exactly matched C++-cooked bob. Actual SDL/ImGui click in
the original Creator including three authored hair choices published one new
signed separate playable project at midpoint identity; cold reopened,
second click did not overwrite output, source descriptor unchanged. Same
final native editor/runtime binary ran that actual result for 168 frames,
336 Jolt steps, residue zero, mapped strain 0.170660257 and core slip 2.00013 mm.
Private owner validation bundle staging is explicitly opt-in; usual export
still rejects all restricted redistribution. The original owned asset
license remains unchanged, and restricted third-party or scene assets remain
rejected even with the private flag (offline staging regression 9/9).
This does not authorize public redistribution or certify artistic quality.

### B11 — original graphic hair candidate (not artistic acceptance)

The optional `bob graphic` mode of `author_original_hair_family.py` creates
wide, flatter original clumps and an asymmetrical swept fringe instead of
round tubes. The first uniform painted highlight band was rejected. Graphic
revision 2 staggers and narrows UV-attached highlights per authored clump.
GLB SHA `7fd62669fa60efd32c6cfa26e5f269a04863889752afae52870377049f8a366f`;
80 face/eye/body combinations show zero hair-to-body intersections, zero
hair self-overlap and zero degenerate triangles. Genuine native Creator
front/three-quarter/side/rear/free orbit screenshot comparison shows less
round tube shading, but the base head/body still look too doll-like. The
open-eye combined identity cooked into independent original physical
player asset SHA `07276da62b55fa25b3ab5319ac9b4203e9d40042f363270fc61270943b129848`;
native 168/336, zero render residual garment contact, mapped .168686748.
No claim of final art style, no change to accepted three original hair
catalog defaults; further proportions/eye/expressive motion work required.

### B12 — original actor-local iris palette

Blue, teal, violet, amber are native Creator choices on the original opaque
eye atlas. The signed actor field `original_iris_palette` is independent of
all geometry and hair-module material revisions, survives cook, accepts
bounded hue weights, rejects invalid/foreign/shared physical-mask bindings,
and never changes the uploaded source texture or geometry. The native
texture upload translates saturated original blue chroma only; legacy warm
palette arithmetic is unchanged.

Actual C++ output against our original authored 256×256 atlas changed
14,265/14,265/14,310 iris pixels (teal/violet/amber) while all protected
sclera, pupils, catchlights and alpha were exact. Real native Creator viewport
A/B on graphic bob at same pose: 629/620/633 changed pixels, bounds entirely
within the two eyes; other viewport pixels exact. Actual SDL click violet
and cold reopen; native saved API test three colors, invalid guards, reset,
pixie hair switch retention, cooked amber retention and same source GLB in
two actor slots with separate teal/violet proven. Legacy native appearance
regression and original sample test pass; 9/9 offline package staging pass.

Final native C++ cook with explicit palette equality guard, actual amber
player runtime 168/336, contact residual zero, mapped strain .170660257,
core slip ≤2.001 mm. 48-entry private owner bundle from the exact final
linked binary, source-hidden separate launch: actual near-orbit raw RGBA
SHA `6d8e94cf427597ca35c0a00b8b6661f90328aed7f3c5704b252fff9b14da37c1`
and physical/animation traces exactly match. This is functionality and
bounded geometry/material verification, not production art or full-engine
regression acceptance.

### B13 — original shorter-chin face archetype candidate

`author_original_soft_face_family.py` spatially sculpts the face and attached
mouth/nose graphics while retaining the actual eye aperture, skeleton and
all eight identity-control targets. First candidate (mouth raised more than
chin) was rejected visually as it lengthened the pointed lower face.
`short` candidate raises the chin cap 11 mm, softens lower jaw width while
preserving the rear neck joint and forehead. Original graphic bob short GLB
SHA `63054c532a450a34acb975206c2dfde327702a3b6945aa3b7b6cc6cb218cba17`.
Actual 40 head/eye variations have zero newly inverted/degenerate head
faces or self-intersections; `audit_original_face_family_contacts.py`
reports 40 raw hair/head pairs zero, minimum neck overlap 8.99994 mm
(original 19.99998 mm), intentional neck seam intersecting ≥51 triangles,
max mouth/nose graphic nearest distance 2.0313 mm (original 2.0228 mm).
23 native signed loader positives/negatives passed. Actual native front,
three-quarter, side, rear, and free orbit. Cooked short identity
`207d528a4e6edf90cc9b7cb226a021476258081d63d9dd0aa6f9f232b2ccb56d`,
native full 168/336 physical test with zero render residual. This is a
distinct original face-family candidate, not final art; later integrate
family selection independently of hair, eyes, and body controls.

### B14 — selectable original base families independent of hair

`stage_original_base_families.py` stages two original base archetypes
(classic and short lower face), each containing graphic bob, pixie and
ponytail. All three short-family assets have 40 actual head/eye variations,
zero inverted/self-intersecting head geometry, zero hair/head overlaps and
the same bounded original attached mouth, nose and neck interface.
The signed family index points to separate signed hair catalogs with identical
hair IDs; native Creator switching preserves the selected hair ID, all eight
committed shape weights and actor-local iris choice. Selection does not load
arbitrary models: existing asset loader verifies the signed target, exact
skeleton/hair/non-face streams and materials, and the original 3-node
lower-face-only displacement/triangle-orientation/area bounds. Source and
target eye surfaces and ink are exact. The first strict comparison rejected
a legitimate nonlinear lower-face sharp-eye falloff (86 vertices below
y=1.531, peak .784 mm); the scoped bound remains ≤2 mm below y=1.535,
without changing eye aperture or dependent lenses. The other authored
head morph differences remain bounded and full native identity validation
still executes before publication.

Actual API exercised all six cross-family/hair choices with exact identity
weights and violet iris retained, cold reopened after each, plus a deliberately
signed +1 mm protected body vertex change rejected without source mutation.
Actual SDL/ImGui Creator button click changed classic to short face and
retained the same bob, iris and identity values on cold open. Final C++
binary ran the API-cooked actual result (violet short bob) 168/336, mapped
strain .168686748, pins zero, residual render contact zero, sole core ≤2.001 mm.
48-entry private validation package source-hidden actual rerun yielded exact
raw RGBA SHA `4dfd24cf503a7641e94a54e90d1a63013710a4beb4736cf376717a2b86e1a323`
and exact animation/physics traces. No public redistribution, no artistic
or comprehensive engine regression acceptance.

### B15 — original actor-local hair pigments

Retain the legacy iris palette type ABI while using the generic
`CharacterTexturePalette` alias and material texture palette field.
Original hair pigment actor field selects Brown/default, Black, Honey or
Silver on the two unique original opaque hair atlases. It maps the existing
authored pigment value into new color ranges; all alpha, value ordering,
source UVs, geometry, masks and image bytes remain unchanged. Twelve actual
C++ transforms (graphic bob and pixie source cap/lock atlases × three new
colors) preserve alpha and authored value ordering. Legacy appearance CPU
palette and seven-control native editor transaction both pass after the
generic field rename.

Actual Creator screenshot pixel changes 19,267/19,270/19,270 for black,
honey and silver, all within hair bounds x346–565, y310–502; independent
iris, central skin/mouth/nose and torso pixel ROIs identical. Actual SDL
silver click/cold reload, signed three-hue/range checks and native API
preserve exact asset, identity, and material profile digests. Hair-style
and base-face switching retain the chosen pigment, cooked original silver
short-pixie player retains violet iris; reset works. Real native 168/336,
mapped strain .168686748, residual contact zero, core sole slip ≤2.001 mm.
Actual 48-entry private validation bundle with source moved away preserves
raw RGBA SHA `82d1bd9316a2ee511f6cafa6df235e95cb52bfb30582c4f9f3c6f0095ff4d4b8`
and complete physics/motion traces. No public redistribution or artistic/
full-engine regression claim.

### B16 — original actor-local skin pigment

Signed original skin tone Fair/default, Warm and Bronze coordinates untextured
head/neck linear RGB and the original authored four-region opaque body atlas.
Physical contacts still read the frozen original encoded image/alpha; GPU
color operation modifies only warm skin, not cool costume pixels or texture
alpha. Actual C++ original atlas: exactly 16,384 warm lane pixels changed and
all 49,152 clothing pixels plus every alpha byte unchanged. Hand RGB warm
245/201/172, bronze 198/146/115; matching linear head/neck multipliers.
Real native Creator A/B 11,845 visible changed pixels for each skin variant;
iris-core, hair-core and shirt ROIs exact, with boundary antialias pixels
allowed; facial skin changes. Actual Creator bronze mouse click, cold open,
3 actual signed positive/2 invalid cases, exact original native appearance
unit regression (old and new). Real API preserved all identity and source
digests, hair style and base family switch preserved bronze; cooked character
retained bronze, violet iris and honey hair; reset passed.
Actual final runtime 168/336 frames/cloth steps, residual garment contact zero,
mapped strain .168686748, pin error zero, sole core ≤2.001 mm. The 48-file
private owner package source-hidden wide orbit real RGBA SHA
`55cb36d2d481afa8cf47c3fda75e9ff7a013fd18eaf5863a4cce2ac5a9b7b153`
and motion/physical traces match exactly. Original assets retained, no public
redistribution, no final artist or full-engine regression claim.

## Independent DCC asset intake (restart checkpoint 2026-12-31)

A good native art asset should begin with a deliberately authored Blender
base, not with a fixed vertex count or previous character vertex indices.
The original character pipeline now includes a non-mutating structural
preflight for a candidate GLB:

```sh
python3 native/authoring/character/preflight_original_dcc_glb.py candidate.glb > candidate-preflight.json
python3 -B native/tests/native_original_dcc_preflight_test.py
```

The preflight runs without Blender or an engine build. It exits 0 only if
its checked subset of the **current legacy original cook contract** passes;
1 identifies a rejected candidate, 2 an unreadable file. It inventories
mesh instances, skins, embedded images, triangles, and morph bindings;
verifies bounded/finite vertex, weight, palette, index and dense/sparse
morph streams; and reports blocked roles and unsupported extensions.
It does not mutate or sign an asset, approve art, or certify native loading.

The editor cannot currently accept an independently sculpted bust as a
playable character by merely giving it old target names. Keep the editable
Blender asset and authored expression shapes. Bind the mesh to an explicit
rig and Fate material semantics, finish body/outfit/physics attachment
roles, and preserve new authored blink/smile via the explicitly versioned authored
expression path below. Do not rename expression shapes as FATE_ID_ just to pass
the legacy cooker; this would silently discard motion. The subsequent
actual signed loader, same-rig/motion/cloth template compatibility, native
Cook cold reload, real editor/game captures, and artistic acceptance are
separate and still required.

### Actual cloud Blender 4.3.2 reproduction

At master ed61d1e, the existing head, body and outfit authoring commands
above reproduce original dressed asset SHA-256
`0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74`.
Preflight exited 0: 42 meshes, 42 primitives, 1 skin, 12 static morph
bindings, 12,927 exported vertices, 21,576 triangles. This is a structural
positive only, not a new native build or final art approval.

For the actual reconstructed art study, export only its visible mesh
objects in a separate temporary file without altering the study:

```sh
blender -b native/authoring/character/assets/fate-original-recovered-art-study.blend -t 2 --python-exit-code 2 --python-expr "import bpy; bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in bpy.context.scene.objects if o.type=='MESH' and not o.hide_render]; bpy.ops.export_scene.gltf(filepath='/tmp/fate-study-preflight.glb',use_selection=True,export_format='GLB',export_apply=False,export_animations=False,export_morph=True)"
python3 native/authoring/character/preflight_original_dcc_glb.py /tmp/fate-study-preflight.glb
```

The exported GLB SHA-256 was
`917e63fed7215d6658c9438cb5c2102a8bd36558c9ce56d572feb88ef260190f`.
The gate exited 1: 52 mesh nodes, 55 primitives, zero skins, 19 exported
unknown/dynamic morph bindings (18 authoring channels with one material
split), 12 embedded images, 18,821 vertices, 34,194 triangles. All 52
meshes lack skin, three have multiple primitives, the head bone and physical
body/skirt pair are absent, and the authored dynamic morphs cannot be
discarded by the legacy cook. Blender's offline procedural toon material
graphs, Freestyle and unapplied modifiers are not validated runtime
equivalents. This GLB export is a negative diagnosis, not a replacement for
the original packed .blend or a new native character.

The new standalone protocol regression passed 11 tests on cloud Python
3.12.16, including two arbitrary synthetic topology sizes, sparse morph
validation, malformed container, skin, weight/index, buffer view, multi-
primitive and expression rejection. CMake registers that same script;
full native configure/build/CTest has not been rerun by this preflight.

## Authored expression bridge v3 (independent DCC topology)

The first independently authored expression protocol preserves real
position-only blink and smile shape keys through the original native GLB
loader and Cook, while keeping static FATE_ID_ identity separate. The
legacy generated eyelid v2 format, its original strict eight-mesh contract
and the old static cooker remain distinct.

For a **rigged** authored character, finish material/rig/body and clothing
contracts before exporting an ordinary GLB from Blender. Export actual
shape-key positions (set `export_morph=True`, `export_morph_normal=False`,
and disable animation weights export). Save a separate explicit mapping:

```json
{
  "version": 1,
  "expressions": {
    "blink": [{"node": "AuthoredLidMesh", "authored_target": "Original_Blink"}],
    "smile": [{"node": "AuthoredMouthMesh", "authored_target": "Original_Smile"}]
  }
}
```

```sh
python3 native/authoring/character/bind_original_dcc_expressions.py source.glb bindings.json bound.glb
python3 native/authoring/character/preflight_original_dcc_glb.py bound.glb
```

The CLI exclusively creates a **new** file and does not change source
geometry, inverse bind matrices, weights, image bytes, or the packed
Blender scene. It renames only the explicitly bound target names,
preserves static identities, and writes `FATE_npr_expression` version 3 with
`expressions: { "blink": [{"node":"AuthoredLidMesh","target":"FATE_EXP_Blink"}], … }`.
The native importer resolves stable semantic node/target pairs on the
actual imported mesh (not a fixed vertex numbering or target index).
All reserved dynamic targets require exactly one owner; static names
cannot alias expression groups.

The native v3 contract admits one or both groups, maximum 64 mesh bindings
per group, 65,536 affected-stream vertices and 200,000 triangles total.
Each primitive and stream must be unique, affected triangles must use
rigid Fate_Head skinning, each position delta must be at most 25 mm,
neutral target defaults are required, and every moved vertex must be
referenced. Current v3 admits **position-only** targets and rejects
normal/tangent expression streams rather than silently dropping them.
For overlapping faces, the first slice allows both groups on one mesh
only when they affect disjoint triangles. Continuous projected triangle
orientation is bounded by an analytic quadratic minimum over each full
weight range, not a few sampled states. This does not certify hair/skin
collisions, eyelid closure, expression likeness or illustrated shading.
Native identity edits still pass their existing signed face-region and
dynamic-overlap guards.

The original cook preserves authored target accessor bytes and explicit v3
groups while baking/removing static controls. The post-cook native import
compares exact expression deltas and semantic binds even if target indices
were compacted. The original physical Project cook retains only the
source-authored facial presentation when v3 is used; it does not synthesize
legacy v2 eyelids or borrow a different template's expression settings.
The physical rig/scene and signed garment checks remain mandatory.
Users can configure `facial_presentation` explicitly using the existing Project
schema; the bridge does not invent cosmetic presets, sign paths or enable
runtime display by itself.

### Targeted evidence, restart 2026-12-31

Cloud C++20 targeted compile and link used pinned cgltf, Ozz JSON and
PicoSHA2 source headers. Executed the actual importer/cooker on new
synthetic independent head topology with one static and two authored
expression targets. All 12 blink × smile mixed states produced **exact**
source/cooked native positions/normals, including the shifted target indices
after dropping the static identity. Nine importer negatives rejected:
missing bind, unknown/aliased target, duplicate bind, overlapping triangle
support, bounded-but-inverting triangle, non-head skin influence,
nonzero target default and missing metadata. The direct Cook also rejected
tampered source digest and modified in-memory binding. The real DCC CLI
mapping of ordinary shape names passed the same native proof, preserved the
BIN chunk byte-for-byte and rejected three invalid CLI cases without
overwriting output. The real B04 Blender-authored dressed GLB (SHA-256
`0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74`)
still passed the legacy static Cook and stripped all legacy static targets.
The standalone DCC preflight's existing 11 unit tests also passed.

The regression is registered as `fate_native_original_authored_expression`
and can be run from a built native project with CTest. These are targeted
native library proofs only; full engine build, signed Project transaction,
actual runtime GPU captures and original art study rigging are separate.
The recovered offline study still has no skin and is not accepted by this
bridge or claimed visually approved.
