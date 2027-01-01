# Fate NPR Character Creator — native production specification (C01)

**Goal:** create original anime characters as reusable Fate assets, not a separate character-preview application or a copy of photorealistic MetaHuman. The editor, runtime, importer, material profiles, animation, Jolt physics and signed packaging are the existing Fate Native systems.

## Asset boundary / dependencies

1. **Identity**: a versioned, reusable asset tied to an exact base mesh GLB. Authored neutral identity targets (`FATE_ID_*`) are independent from expression and camera-dependent shape channels. Resolve before skinning, never mutate the source GLB. The same vertex positions feed NPR normals, stencil/eye layers, outlines and physics. The new profile is hash-verified using the native Project loader and exported through the existing dependency capture.
2. **Base mesh family**: topology, rig, UVs, skinning, artist normal/shadow maps, semantic material slots and compatible outfits. Distinct base families can coexist. Body proportions require a new rest-pose/retarget/collision contract; clothes must be refitted/rebound and physically tested, not scaled with a visual hack.
3. **Face and body controls**: initial face shape controls (jaw, cheek, chin, eye proportions, brow, nose) from DCC-authored bounded targets, with meaningful soft ranges and combinations. Later body height, limb lengths, shoulder/waist and head ratio; no claims for controls that have no validated asset target.
4. **Appearance**: color palettes, iris, hair styles and highlights, brows, skin, makeup, outfits/accessories. Existing signed material revisions and NPR style profiles are authoritative. Hair and outfit swaps need common attachment anchors, texture/normal recipe, collision transfer, spring/cloth data, licensing and independent preview.
5. **Native authoring**: dedicated character workspace with live front/profile/back/oblique views, orbit/lighting/expression/action preview, per-control reset, named presets, save/undo/redo, cold reopen, duplicate/new character, export. Preview edits must never touch the original asset until a validated new revision is saved. Authored identity survives all runtime poses and is distinct from transient expressions.

## C01 first implementation scope

A signed per-actor `identity_profile` link points to a JSON payload `{ "version": 1, "asset_sha256": "…", "shapes": [{"mesh":0,"target":"FATE_ID_Jaw","weight":0.5}] }`. Bounded normalized weights, up to 16 bindings; string target names/mesh identity, exact GLB identity. No profile preserves prior loader behavior. First runtime guard accepts only rigid head face triangles, bounded combined displacement and orientation/area, independent of every dynamic morph on affected triangles, with shared geometry applied once. Invalid bindings fail atomically. This is deliberately a conservative foundation, **not** the final sculpt system; the authored face family needs actual collision/topology proofs for wider combinations. Body morphs/eye-hair swaps are not yet supported by this slice.

## Acceptance matrix (do not conflate)

- Source: versioned profile, model contract and native editor transactions with requested controls. Invalid, duplicate, stale and tampered profiles rejected; old absent/neutral output exact.
- Build: original Linux Release full suite, separately record other real device builds.
- Function: two genuinely different reusable licensed characters; independent identity/expressions/camera corrections; shared stream, silhouette, collision and signed relocated standalone export; Save/Undo/Redo/close/reopen/Play/Stop use original editor. Verify both standalone and two actors in one scene. No rollback side effects.
- Visual: anime art director/user review of close face and full body from 360° with six lighting moods, blink, speech/expression samples, walk/run/turn, clothing/hair interactions; zero inverted triangles or unacceptable clipping. Show real captures, no synthetic illustrations of runtime results. The existing 120 Hz cloth and preserved support phase gates remain mandatory. Hardware and artist acceptance remain separate.

## Execution order

C01 identity profile/loader + real asset proof; C02 native Character Creator window and immutable preset transaction; C03 dedicated no-write creator workspace; C04 coherent face-width recipe and combination acceptance; C05 recognizably distinct eyes/face presets, then hair/iris/palette variants; C06 body & garment fitting/retargeting and independent two-character production validation. N133 running candidate remains provisional and N134 motion transaction remains a separate engineering backlog item, not a reason to defer character creation.

### C02 native identity controls (first editor slice)

The existing native Inspector discovers `FATE_ID_` controls from the signed actor GLB and resolves the saved profile. The slider is a draft; Apply prepares the original scene renderer and atomically publishes a content-addressed identity profile/reference. Invalid combinations, stale data, and renderer refusal must leave the original Project unchanged. Reset-to-neutral clears the identity reference on Apply and preserves the original mesh. Session-local identity Undo/Redo commits validated previous/next control values using the same transaction; unrelated scene/Recipe edits stay protected. Cold reopen and Play use the saved identity, and the native stager carries its signed asset dependency. Front/side/rear face-focus controls reuse the native orbit camera. This is a first native authoring panel, not a finished creator workspace: continuous unsaved viewport scrubbing, dedicated fitted full-body workspace, a real multi-control anime face catalog and whole-body compatibility remain separate acceptance work.

### C03 dedicated native workspace
The original editor hosts a dedicated Creator workspace and private candidate SceneRenderer. Static natural idle preview advances the original Jolt cloth solver for 30 ticks at 120 Hz; no visual-only cloth substitute. Front, three-quarter, profile, rear and free orbit are real scene-rendered views. Draft is coalesced, not saved until validated Commit. Actual SDL interaction and relocated signed game package have passed targeted acceptance (60 files / 168 frames / 336 cloth ticks). Full C03 formal regression is not yet recorded.

### C04 coherent face-width identity (in development)
A normalized face family has a versioned `face_width_identity` asset-manifest object bound to the exact GLB SHA, explicitly declaring mesh 0, head, left/right eye sets and their child eye nodes. The reserved `FATE_ID_FaceWidth` is a procedural recipe, not an ordinary vertex-only morph. Weight 0 is byte-exact neutral; 1 narrows face to scale 0.86. Eye skinning receives weighted rigid eye translation with unchanged local geometry; the face POSITION and NORMAL bases, all dynamic target deltas, eye local/world translations and inverse binds are coherently transformed. Source GLB stays immutable. Shared base/delta streams are remapped with non-face isolation. The existing independent static identity guard remains intact, including atomic combined identity failure.

V1 excludes widening, unsupported rig topology, tangent morphs, unrelated skin/cloth streams, unreviewed descendants and non-translation bind pivots. Each nonzero draft is guarded on the actual transformed bind triangles, with the existing 0.30 orientation and 3x area contract, and bounded displacement/derived-vector budgets. Dynamic actual pose/animation and hair/eye occlusion acceptance remain separate. No general-purpose character generation or full body support is claimed.

First direct CPU real data proof: 23,390 face vertex references and 2,034,930 dynamic basis vector references, v1 endpoint matches the independent offline corrected asset (max position and bind error 3.73e-9, normal and morph error zero), max visible neutral width displacement 15.22 mm, halfway interpolation error 3.73e-9; non-face geometry is exact. Synthetic tests preserve the prior 11 negative cases and add six width recipe negatives. Actual original native Project CPU integration also passed: two controls, neutral/half/full width, width plus half chin, no-file-write drafts, exact commit/cold reopen, invalid weight rejected and no double application. Actual native GUI slider and Vulkan motion orbit passed: four width/chin configurations × 168 frames / 336 cloth ticks, 11 named physical/camera/expression traces unchanged; independent reconstructed skin triangles under the actual published expression and camera values showed zero new negative orientation events in each comparison, including shallow cases (existing baseline 224 negative events remain; not absolute zero). Native SDL cancel preserves source, commit/cold reopen preserves the draft, 7,471 stage pixels change and committed stage is pixel-exact to draft. Combined editor-authored 60-file signed package passed after source relocation, with all 12 actual 720p orbit frames byte-exact to the direct run. Full regression and C04 stereo, arbitrary combinations, artist and product acceptance remain separate.

### C05 safe eye-shape and editable face presets (formal technical acceptance)
The normalized signed face rig may also opt into an `eye_shape_identity` bound to the same exact GLB. The `FATE_ID_EyeAlmond` control continuously rescales the weighted eye region vertically from 1.0 to 0.78; it preserves all non-face streams, compensates eye child bind pivots and transforms position/normal morph bases coherently before original width and authored identity shapes. The v1 positive round direction is explicitly rejected: the candidate and two blink-fit corrections introduced posed triangle reversals. Two same-template editable presets set the three supported control values: Soft natural (0,0,0), Slender almond (chin .5, eye 1, width 1). No mesh swapping, private draft remains transactional. Actual C05 SDL preset, Cancel, Commit, cold reload and multi-view test passed. Native motion proof on neutral/half/full/slender each 168/336 and 12 captures: 11 physical/camera/expression traces exact, no added posed face reversal; 224 prior negative events reduce to 204/168/168 at half/full/slender. Full and combined native images differ from independent offline prototype by only two pixels of 1 channel level over 12 720p frames each. 60-file committed source-hidden package reproduces actual native 12 RGBA and 11 traces exactly. Final integrated Linux Release 183/183 (102 non-graphics, 81 software Vulkan; no failure/error/skip); same final binary in the independent 60-file package matches the 12 targeted images and 11 named traces exactly. Broader identity scope, visual direction and physical GPU acceptance remain separate.

### C06 signed native appearance palette (formal technical acceptance)
The optional version-1 appearance_palette_identity declares the precise base GLB digest, used hair and brow material slots, base/two endpoint colors and highlight colors, and an unambiguously owned iris image. Four reserved appearance controls share the existing private character identity draft/commit. Within each of the hair and iris groups only one endpoint may be nonzero; conflicting authored profiles fail before application. Color is applied to existing material state and decoded iris RGB; alpha/masks/textures not designated and geometry/joints remain unchanged. This is an initial palette contract, not a finished skin, hair style or body authoring catalog. Native slider/presets/commit/cold-reopen and five actual signed projects have targeted proof; all five 168/336 actual motions match 13 C05 traces, neutral/slender pixels exactly match; native GUI-saved independent 60-file package reproduces 12 raw images and all 13 traces. Final integrated Linux Release 184/184 (103 non-graphics, 81 software Vulkan; zero failures/errors/skips), with exact same-runtime relocated package images and traces. Final product-art-gates and hardware performance remain separate.

### B21 original face / body / hair catalog (targeted engineering acceptance)

Fate's original authoring meshes, not imported VRoid or a finished character, now have two separately selectable upper-body silhouettes (regular and narrow shoulders) for each original face family. Each face/body combination has the same three original hair choices. Version 2 of the signed catalog adds explicit face and silhouette keys and requires a complete paired silhouette set for every face. Version 1 remains readable. The native Character Creator exposes independent face and body buttons: face selection preserves the body silhouette, body selection preserves the face, and both preserve hairstyle, saved identity controls and actor-local pigments. Drafts must be saved before switching, and render preparation is verified before publishing the descriptor.

The narrow shoulder preset uses the same authored spatial map for original skin, tailored vest, collars and bow pieces, including all existing body morph endpoints. Native validation verifies that map to 2 micrometers, protects topology, material, UV, bind hierarchy, weights and all unrelated geometry, and bounds normal and triangle changes. A same-face body switch may not introduce even an otherwise admissible face variant. A signature alone is not permission to change geometry.

Acceptance evidence:
- Six original Blender assets (two faces × three hairstyles) generated and eight body-identity corners per asset passed the original mesh/garment contact audit.
- Native targeted Release compile/link on the original C++ project. CPU proof switched all 12 signed combinations and cold reopened every one with exact saved controls, violet iris, honey hair and bronze skin. Two individually re-signed 1 mm unauthorized lower-body and same-face mutations failed without publishing a descriptor.
- Actual native SDL event/UI: classic regular → classic narrow → short narrow → short regular; each selection synchronized disk, renderer and cold reopen, and kept the selected hair and identity weights.
- Native one-click cook, then original gameplay: 168 logical frames, 336 Jolt cloth steps, 12 real captures, maximum mapped cloth strain 0.168686748, zero residual garment contacts and planted-core sole displacement at most 2.001 mm. A 48-file source-hidden private package reproduced those exact captures and physical metrics.
- The predecessor source commit `5239ca3` had clean Linux Release build and all 188 tests pass; B21 is targeted acceptance only until a fresh complete formal run of the new source. Optional `FATE_NATIVE_TEST_ORIGINAL_BODY_PROJECT` and `FATE_NATIVE_TEST_ORIGINAL_BODY_NEGATIVE_PROJECT` fixtures register the new positive and protected-geometry tests, isolated from the authoring source.
- **Not an art acceptance:** the current shoulder shape and face are original engineering candidates, not finished anime-quality characters. Height variants require signed rig/rest/motion/cloth refit and are not body catalog choices yet.

## Artist Standard Base → first real authored identity target (implementation contract, not admission)

The Standard Base artist handoff records a neutral anatomical reference and three
zero-delta artist key placeholders, not three usable controls or an accepted
character. See
[`actual-standard-base-artist-handoff-review.json`](../../native/authoring/character/adult-connected-cc0-study/actual-standard-base-artist-handoff-review.json)
and `prepare_standard_base_artist_handoff.py` in that directory. Its reference
surface, sculpt detail and region selections are authoring aids, not a runtime
cage, rig, signed character or permission to stage art. The neutral reference
need not become the shipped mesh.

**Smallest real product slice:** one artist-approved nonzero relative Basis
shape on an individually approved low-poly, rigged, origin- and license-reviewed
neutral candidate. The existing Creator can already edit a generic authored
identity; no second runtime, new slider framework or change to old signed
identities is needed for that first eligible shape.

1. **Author and freeze the actual neutral.** Review front, 45-degree and profile
   images of the neutral and the proposed endpoint before export. Author the
   relative shape on the same runtime cage topology as Basis; choose a regional
   head-only target away from the orbital/oral/neck interfaces and other live
   targets. Supply real named bone weights, actual material ownership, UVs,
   normals and a named head joint. Preserve the neutral rig/rest and inverse
   binds and all non-target vertices. A future independently retopologized
   character needs its own reviewed rig/rest, garment-contact and material
   contracts rather than copied old vertex or primitive numbers.
2. **Bind artist source to exact export.** Existing
   `native/authoring/character/capture_connected_skin_source.py`,
   `export_connected_skin_handoff.py`, `verify_connected_skin_split.py` and
   `verify_connected_skin_rest_bind.py` provide the connected source,
   role-split corner/UV/normal/morph lineage and same-rig rest/bind
   checks. They are geometry witnesses, not a material/signing/Cook grant.
   For a newly reviewed export, bind the precise source shape name and Basis,
   source/receipt and runtime GLB digests, semantic role/node, actual destination
   mesh and target, default and delta streams. Use a dedicated non-reserved
   `FATE_ID_...` target name, authored relative to Basis with exact zero default.
   Export only the actual nonzero eligible Head target as that control;
   Neck/Body and seam deltas must be exactly zero, including normals. The
   connected exporter can carry zero-only keys into multiple semantic pieces,
   and the current Creator enumerates by mesh/name, so do not publish such
   duplicates as controls. Reverify the actual target mapping and all other
   streams after any future export/catalog normalization. Never infer the new
   mesh number from a historical asset.
3. **Honor the existing guard, not the artistic intent.** In
   [`native_character_identity.cpp`, `ApplyAuthoredMorphs`](../../native/src/native_character_identity.cpp#L18-L133)
   ordinary authored targets require unique mesh/name pairs, finite [0,1]
   weights, zero defaults, finite POSITION and optional NORMAL deltas and valid
   normal vectors; at most 16 selected bindings and 65,536 vertices across
   affected unique streams. Combined displacement is at most 25 mm from neutral.
   Shared physical delta terms are applied once and distinct controls cannot
   alias them. Every triangle touched by any moved vertex must belong to a
   material with a reviewed `face_field` and all three vertices must be rigid
   to its actual head joint. No garment/body-contact stream or moved
   unreferenced vertex is allowed. Triangle original cross-product squared
   length must exceed 1e-18, cross-product dot with the result must be at least
   0.30 of that original squared length, and result squared length at most 9
   times original. Expression/camera target aliases and any nonselected morph
   delta on those triangles fail closed; this includes normals and even
   unchanged triangle neighbours. A key that needs moving eyelids, lips, neck
   support or cloth cannot bypass these rules by a different name. Existing
   reserved procedural recipes and the narrow review-only sewn companion
   validator are not general region or rig admission.
4. **Use the existing actual Creator.** The signed asset manifest/runtime GLB,
   signed material profile (including the face field) and reviewed animation/
   expression/physical dependencies must first load and pass their own
   admission gates. No automatic signing or staging of the reference. The
   loader's [identity profile path](../../native/src/native_project.cpp#L1795)
   verifies the profile digest and exact runtime asset binding. The existing
   [`CharacterIdentityControls`, `PreviewCharacterIdentity`, `ConfigureCharacterIdentity`](../../native/src/native_recipe_save.cpp#L2923)
   discover signed authored targets, preview from the reloaded neutral asset
   without a signed draft profile, and commit a content-addressed version-1
   `{version, asset_sha256, shapes:[{mesh,target,weight}]}` profile plus validated
   Project reference through the existing transaction. Use the existing
   [Creator preview/commit](../../native/src/editor_workspace.cpp#L4763)
   and [identity transaction/history](../../native/src/editor_workspace.cpp#L5209),
   not a separate viewer. Zero removes the active binding. Actual source
   geometry is immutable; save publishes the validated profile/reference,
   not edited GLB bytes.

**First gate once genuine artist source exists:** review actual neutral and
endpoint from front/45/profile under the same lighting and camera, then actual
native zero/.5/1 (including interpolation and independently mapped vertex delta),
preview/cancel without changed disk or source, Commit, Undo, Redo and cold
reopen; compare unchanged non-target streams, rig, seams and material ownership.
Exercise actual blink/expression and posed skin/eye/lip/neck contact against the
same accepted neutral, with no new triangle reversal or invalid contact. Test
wrong GLB/profile digest, wrong role/mesh/target, nonzero default, malformed
delta/weight, alias and overlapping target refusals; verify the previous valid
preview, descriptor and dependency closure remain intact. Only after actual
signed packaging/relocation and the relevant real physical/motion gates pass
can the corresponding runtime scope be accepted. Art rejection, missing rig,
or incompatible physical geometry stops this handoff, regardless of CPU tests.

**Later regional catalog:** the current generic inspector enumerates targets
from GLB prefixes; it is not an artist-curated regional combination catalog.
Orbital, jaw/cheek and nose/lip selections in the zero-key authoring reference
overlap substantially. A later explicit reviewed catalog may assign
artist-facing controls to exact named node/mesh targets with proven companions,
region/combination and expression compatibility. The existing single-target
guard remains unchanged; individually valid controls do not imply a valid
combined or partially active blend. Broader deforming facial regions require
reviewed actual pose and contact evidence and a separately scoped runtime
contract, not a blanket overlap exception. Existing examples are technical
proofs, not acceptance of the new Standard Base or any current artist key.
