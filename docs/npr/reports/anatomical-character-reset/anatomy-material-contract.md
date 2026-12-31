# Fate primary geometry reset — artist material and runtime binding contract
Scope: read-only comparison of the current original F02 and the existing authorized CC0
Sendagaya Shino compatibility asset, official VRoid/VRM documentation, and the actual
Fate renderer. Shino is a clothed/head-only technical benchmark, not a replacement
character, a source topology to copy, an adoption decision, or artistic approval.

## Actual visual evidence and where the defect lies

The existing original B05 authoring neutral head-only front/profile clay renders
(720×720) remain visibly incorrect before NPR is enabled: mechanically flat
forehead/cheek bands, an eye hollow without convincing orbital support, tiny nose
and lip projection relative to the face mass, abrupt under-jaw step, cylindrical
separate neck. The front shows disproportionately large elliptical eye apertures
and blunt, weakly supported lower jaw. The profile clearly reveals the head-to-neck
attachment as an overlapping shape, not a continuous anatomical turn.
These are actual original DCC-rendered observations, not a newly generated concept.
Current F02 actual Classic Cel frame has an unmistakable angular helmet/cut fringe,
oversized round/staring irises, weak lower lid, thin isolated mouth/nose marks,
rigid underjaw highlight, no credible skin/inner ear paint. The native renderer
shades these surfaces consistently but cannot correct the geometry that produces
them. The B05 neutral head and F02 composed runtime are related source generations,
not byte-identical same-pose A/B; use them as complementary evidence, not a
quantitative controlled render pair. Independent asset/character teams own the
matched real clay and anatomy volume measurement.

Actual source image digests, no image bytes in this report:
- B05 original head-only front 10f42eb9cac2d7b40e3bdda15ce874574bb8bb11075ae0e70e5c1a2f59ef4c62.
- B05 original head-only profile dee7345d9838fe250a4031edb66c47b2cf8982cc710ca758fc2fbe0b6a1fb19a.
- F02 native Classic front 6897e476ab42baad8c178fc2ec8e2ce4363fad17174adeab33f654bc560cf7de
  (exact software Vulkan runtime source 25fe06a).

## Exact actual material partition (not inferred from an illustration)
Original F02 cooked GLB SHA256
2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2.
Existing Shino pinned VRM SHA256
1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5.
Shino is pixiv's old 2018 sample; VRM metadata exporterVersion is VRoidStudio-0.8.1,
top-level generator UniGLTF-1.24. Exported runtime data is not its .vroid edit
source and cannot reveal proprietary authoring algorithms.

| Surface | F02 | Shino actual VRM |
|---|---|---|
| Total material slots | 18 | 17; all actual base textured |
| Facial mass/skin | Head Base 2502 vertices/4952 triangles, plus four independent 174v/258tri lid-skin patches, all same untextured Face material; external face field | 2339 shared Face accessor rows across its material primitives; skin 1064+278 triangles, textured Opaque |
| Eyes | L/R opaque textured 79v/130tri each; sclera, iris, white catchlight painted together | Independent material/submesh roles: sclera Opaque 96tri, iris Mask192, highlight Blend192, extra Blend64 |
| Eyelines/lashes/brows | separate opaque untextured lids 50v/48tri×4, brows38v/36tri×2, same generic ink semantics | separate textured Blend eyeline384tri, eyelash224tri, brow160tri; actual UV+alpha masks |
| Mouth/nose/ear | mouthline + nose interior + ear folds share one opaque untextured ink material; neck+ears share untextured Skin | textured mouth496tri and skin surfaces with separate role and artistic pigment |
| Hair | two opaque textured HairBase primitives, wrap3938v/7104tri and fringe1252v/2496tri; separate opaque cap641v/1216tri; no guide, shared atlas overlap >99.9% of fringe | Hair001 has 12832 shared accessor rows, 48 actual cutout primitives/locks in two material groups (46 + 2), separate Blend HairBack394tri on Body, actual highlight map reference in VRM material extension |

Shared accessor rows must not be counted repeatedly per primitive; triangle
counts are material-specific index counts. More triangles alone do not improve art.
F02's main Head has more raw vertex rows than Shino's entire Face stream, but
Shino uses professionally authored topology, separate index materials, and
paint/coverage in meaningful places. Actual authoring docs confirm face-item
categories (sclera, iris, highlight, eyelids, eyeliner, lash, brow, etc.) and
brush-editable textures; group/individual hair control points and separately
assignable base, highlight and outline materials. These describe a workflow,
not proof of the exact historic sample's unexported authoring algorithms.

Official primary sources:
- [VRoid Sendagaya Shino sample license (CC0)](https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino)
- [VRoid Face editor](https://vroid.pixiv.help/hc/en-us/articles/4406164546969-How-to-edit-faces)
- [VRoid face expressions](https://vroid.pixiv.help/hc/en-us/articles/4408150140825-How-to-use-the-Expression-Editor)
- [VRoid hair guides / control points](https://vroid.pixiv.help/hc/en-us/articles/900005678786-How-do-I-customize-hairstyles)
- [VRoid hair material authoring](https://vroid.pixiv.help/hc/en-us/articles/900005965706-How-to-edit-hair-color-and-texture-material)
- [VRM MToon material specification](https://vrm.dev/vrm1/mtoon/)
  and [official material math](https://vrm.dev/en/api/material/make_custom_material/custom_mtoon/).
  This current 1.0 design is a comparison, not a claim that Shino's 0.x
  implementation is identical.

## What the native Fate NPR renderer can already do (actual existing code)

- `native_skinned_character.cpp:674+` imports named material slots, exact
  base UV0 texture, alpha mask/blend mode and factor; iterates all skinned
  mesh primitives (shared decoded streams possible). It already renders the
  above Shino material partition rather than requiring one material per actor.
  It does not interpret the VRM/MToon material extension as native shading.
  A separate explicit signed Fate material semantic profile is used.
- `SceneRenderer::BindColor` selects the programmable ramp by semantic
  *and* region (`AnimeRampProfile::ForMaterial`), supports actor independent
  light, actor-shadow tint, face independent light, and plain continuous
  diffuse diagnostic. The face and hair do not need a separate engine.
- `fs_character.sc` supports exact base texture/alpha, signed face-field R/G
  threshold/protection and B shadow paint, optional UV rectangle, painted
  line distance field, vertex threshold bias, resolved artist normal guide,
  UV scalar hair band with directional/stable response, and explicit eligible
  textured blended eye catchlight. Independent actor exposure is applied last.
- `CharacterGpu::Submit` uses actual posed geometry, opaque/mask depth writes,
  blend ordering, hard world/actor depth and stencil-owned bangs reveal.
  `SubmitOutline` uses the same displaced pose and visible actor coverage,
  with per-slot scale and vertex-alpha width, no hull generated by blended
  overlays. Opaque near surfaces and foreground actors still occlude.
- Actual original F02 hair diagnostic on exact unchanged 276 renderer:
  722/1132/2979 changed RGB pixels (front/oblique/rear); zero outside visible
  material support, final alpha, or independent outline change, exact restore.
  Actual eligible Shino overlay compatibility changed 19/21 pixels, exact
  alpha-preserving independent support 23/25, zero outside and outline change,
  exact restore. The earlier dark RGB-only support missed exactly seven each;
  corrected isolated test only, old integration failure not rewritten.
  Existing tagged compatibility variant actual reveal measured 60 pixels
  dedicated window and 11 preview, exact restore and lifetime/ownership.
  These prove existing mechanism, **not** F02 eye/strand authoring quality.
  Original F02 opaque eye lacks eligible overlay; no source or signature edited.

## Concrete gaps to close, in order (after artist geometry and silhouette)

### P0 authoring data / binding, not a shader
1. Start from one coherent artist-authored connected face/jaw/neck/upper chest
   DCC surface. Real smooth cheek, orbital and under-chin support, nose/lip
   structure prior to any texture. Keep independent editable eye globe/sclera,
   iris and highlight overlay, lid skin, eyeliner, lashes, brows, mouth and
   ear surfaces; choose textures vs real mesh on the basis of intended 360°
   silhouette and clearance, not old vertex correspondence. Establish true
   posed aperture and blink/smile/phoneme semantic bind and shared seam weights
   and deltas. Existing native loader supports multisubmesh but
   `native_original_character_cook.cpp:367,384` currently expects one primitive
   per mesh; an independently reviewed DCC partition/export must preserve
   seam-equal positions/normals, weights, morph endpoints and exact material
   ownership. Don't weaken this to silently split/arbitrarily reindex.
2. Hair: professionally lay broad directional plates with coherent scalp
   part/crown, root attachment, clump taper and neck clearance. Each lock/group
   explicit ownership of rig/support and material/UV islands; deliberate UV
   aliases allowed only as reviewed shared paint policy. Actual F02 reused
   nearly entire atlas per owner, preventing independent lock painting.
   First-author HairBase signed data and separate Eye overlay admission must
   remain explicit reviewed transactions, not hidden profile defaults.
3. Face texture: real independent eyelid/iris/sclera alpha paint, facial skin
   and lip/ear pigment. Design UV0 face atlas with known mirrored facial
   coordinate and explicit face region. Existing shader samples mirrored U
   (`vec2(1.0-faceUv.x,faceUv.y)`) within a declared rectangle; arbitrary
   asymmetric/heterogeneous layouts cannot automatically produce correct SDF.
   Require actual new UV witness, no old-index map reuse, signed R/G/B review.

### P1 renderer gaps on the future approved original asset (not today's cosmetic work)
1. **Material-specific lit/painted shade pigment**: current shader multiplies
   base RGB by ramp RGB. It has per-semantic/region stops and face-only
   multiplicative painted shadow, but no independent per-slot shade/base map
   mixing like MToon's explicit separate shade pigment. Actual Shino extension
   varies shade shift by Face Skin (-.9), many other slots (-.6), Hair (-.3).
   Fate's semantic ramps can express this broad boundary today; independent
   material shade color/texture workflow is missing. Add only after art
   approves the required shade swatches and actual UV maps; optional signed
   material override, old behavior exact when absent, independent actor
   exposure and outline/depth/alpha unchanged.
2. **Per-material cull/alpha order contract**: importer captures alpha mode
   but not the parsed glTF double-sided intent or VRM cull/order metadata;
   native color path `CharacterGpu::Submit` has no color cull condition and
   blends all transparent draw origins by posed centroid only. Actual Shino
   MToon has multiple cull modes and differently ordered transparent eyelash/
   highlight/eyeline material passes. A complex new ribbon/eye overlay can
   reveal backfaces or swap overlapping layer order as camera orbits. Define
   a small explicit per-material cull policy and bounded same-owner overlay
   layer semantics (lids/hard depth and world occlusion authoritative, no
   blanket overdraw); gate front/rear/oblique/stereo plus moving blink.
   Do not use sort-order tricks to fix intersecting physical head anatomy.
3. **Independent per-slot outline color/normal**: existing actor globally
   selected stroke color and per-slot width/vertex-alpha cover much already;
   renderer `SubmitOutline` uses one ActorOutlineStyle ink RGB across slots.
   For a future artist-designed hair/skin/outer garment, independent colored
   slot stroke is a practical opt-in gap; actual Shino source uses different
   MToon outline flags/width. Existing original UV ink supports interior
   strokes. Don't multiply hull passes before mesh silhouette is correct.
4. Native importer rejects base UV transforms/non-UV0 and does not consume
   arbitrary MToon normal/shade maps. That is a deliberate current boundary,
   not evidence of a bug in the original F02 renderer. For initial original
   character keep coherent UV0, actual artist custom normals and authored
   pigment; consider UV transforms/tangent maps only when production art
   specifically requires them. Implement no general PBR stack.

## Required release gate
Approve matched neutral geometry (front, 45°, side, rear, up/down, hair off/on)
before material work; code/math/triangle counts do not establish attractiveness.
Then approve actual independent semantic skin/eye/iris/lash/hair materials and
their deformed topology, exact UV role map, and stable same-pose NPR A/B/A
three styles. Repeat 360° and actual posed blink/smile/close eyes; zero unwanted
cross-layer/physical contact, exact old role bindings or explicit versioned
new identities. Only then Cook/rebind a separately reviewed native revision.
No original asset replacement, no Shino adoption, no signature writes,
no new shaders, no new GPU run performed for this report.
