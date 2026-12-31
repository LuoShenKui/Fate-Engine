# VRoid export anatomy study versus current Fate original asset

## Scope and provenance

The pinned external reference is the existing licensed Sendagaya Shino CC0 VRM, SHA-256 `1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5`. Its own VRM metadata declares the title and CC0, leaves author blank, records `VRoidStudio-0.8.1` as VRM exporter version and `UniGLTF-1.24` as top-level glTF generator. [Pixiv's official Shino page](https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino) identifies the named model as a VRoid Studio sample introduced in v0.4.0 in December 2018 and explicitly publishes it under CC0. These facts support a VRoid-export benchmark; they do not expose its editable `.vroid` authoring file, sliders, or proprietary generation algorithms. Shino is not a product asset or Fate replacement. The analysis imports the original clothed file as-is in Blender, performs head/neck geometry and aggregate rig/topology measurements, and produces no render or unclothed reference. The independent CC0 adult human Blender base study is a separate anatomy source.

The Fate comparison is the existing original F02 technical diagnostic Cooked GLB SHA-256 `2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2`, not artist-approved production. The separate original uncooked source GLB `fd39624dac7418be981803397d59ad64e61e3e0ab2e8e61cb8706414cd425931` is used for declared identity target inventory only, because Cook bakes identity and retains runtime expressions.

## What VRoid officially exposes to artists

- [Editor organization](https://vroid.pixiv.help/hc/en-us/articles/360012681033-About-Editors-Design-and-Texture-Tabs-Properties-Panel): separate Face, Hair, Body, Clothing editor sections, parameter design and texture paint in a live 3D preview. These are an underlying authored topology, controls and material workflow, not a renderer that invents anatomy from styles.
- [Face editor](https://vroid.pixiv.help/hc/en-us/articles/4406164546969-How-to-edit-faces) and [expression editor](https://vroid.pixiv.help/hc/en-us/articles/360012333974-Face-Editor): separate iris, highlighter, sclera, brow, eyelid, eyeliner, lashes, nose, mouth/inside, lips, cheek, skin and expression categories. Shape and texture can be authored separately; expression presets are composed controls.
- [Hair authoring](https://vroid.pixiv.help/hc/en-us/articles/900005678786-How-do-I-customize-hairstyles): editable guide surfaces/control points, freehand or procedural strand groups, volume/length/thickness controls, individual retouch and material base/highlight texture distinction. [Hair bounce](https://vroid.pixiv.help/hc/en-us/articles/900006910023-I-want-to-edit-hair-bounce) groups hair into bone groups and adjusts movement/collider controls.
- [Body editor](https://vroid.pixiv.help/hc/en-us/articles/360012340434-Body-Editor) uses parameter controls and separate skin painting. [VRM export](https://vroid.pixiv.help/hc/en-us/articles/15760756822297-I-want-to-learn-more-about-the-VRM-export-feature) explicitly distinguishes editable `.vroid` from runtime `.vrm`, exporting neutral geometry while retaining configured expressions. [Texture editor](https://vroid.pixiv.help/hc/en-us/articles/4405430561817-How-to-use-the-Texture-Editor) supports layered 2D/3D painting and immediate preview.

## Fate implementation implications

1. Own the connected anatomical skin source before subdividing it into rendering roles. If head/body materials require distinct primitives, exact coincident seam positions, opposing edge winding, weights, normals and identity/expression behavior must be proven across the seam for every pose; source topology can remain welded while exported UV/material seams duplicate vertices. This is qualitatively different from interpenetrating closed head/neck/body solids. Keep native physical collision source separately semantic and rederive its indices on any legitimate topology change.
2. Build the face from orbital and oral support loops in one coherent rest mesh first, then separate actual sclera/iris, eyelid/line/lash/brow and optional transparent catchlight overlay with explicit UV/material contract. Native existing Eye catchlight requires a real textured Blend eye overlay; an opaque Eye surface must not be reclassified automatically.
3. Author face identity morphs and dynamic expression poses independently. A connected neutral anatomy must remain stable under actual blink/smile/open-mouth poses; do not increase slider count to compensate for an unacceptable base shape. Preserve source morph owner mapping and runtime binding instead of guessing old vertex indices.
4. Use editable artist hair guides/sections, independent or intentionally shared UV paint and material ownership, then bone/spring controls; do not claim one globally overlapping HairBase atlas supports independent authored bands. Existing first-author HairBand preflight is read-only and already rejects this exact F02 ambiguity.
5. Adopt Blender editable workfile plus explicit reviewed export contract as Fate's own `.vroid`-like workflow concept, not the VRoid file format. The engine continues to consume original Fate asset manifests, native material profiles, skeleton/animation, and Cook/validation. No external mesh or texture bytes enter the product.

## Actual source measurements

See the source-only sanitized receipt for exact Blender 4.3.2 results and source hashes. The measurement imports the existing model exactly, uses neutral shape values and armature rest in memory, excludes glTF importer-generated bone display helpers, counts material-role triangle/vertex topology, and compares boundary coincidence using position quantization and mutual-nearest 1µm seam matches. This is diagnostic only; it does not mutate/weld asset geometry, render the model, or certify artistry. Skeletal ratios and face-bounds measurements describe the specific source, not universal human anatomy or a prescription to copy its proportions.

### Actual refined Blender comparison (neutral/rest, not a beauty judgment)

| Measured source | Shino reference | Fate F02 original diagnostic |
|---|---:|---:|
| Actual imported skin/face/hair mesh objects | 3; Face 2,339 vertices/3,150 triangles; Body 7,796/11,645; Hair 12,832/16,416 | 33 role-specific meshes; body source 2,964 welded vertices/5,924 triangles, head shell 2,502/4,952 |
| Armature / semantic mapping | 148 shared joints, 54 VRM humanoid mappings, 17 secondary-animation groups | 38 bones in this exact original rig; native motion/physics are a separate engine contract |
| Face skin topology | 728 welded positions, 1,342 triangles; one connected visible patch | Head shell 2,502 positions, 4,952 triangles; one connected shell |
| Anatomical apertures | Face/body boundary 38, mouth 32, eye 24 + 24 | Head shell has only eye 26 + 26 openings, no matching mouth aperture/head-body seam; neck shell has separate 32 + 32 rings; body skin is closed |
| Head/neck/body attachment | 38/38 distinct mutually nearest skin seam positions within 1 µm | 0 corresponding boundary vertices or edges between head, neck and body core shells |
| Expression asset | 41 declared Face targets and 15 VRM expression preset groups | Exact uncooked source head has 3 identity + smile; body 3 identity; 10 runtime expression target owners across blink/smile, Cook identity baked |

This is a structural difference, not a count target. Shino face skin meets body skin on a boundary extending from jaw to scalp, not a disconnected horizontal neck stub. Refined matching establishes all 38 edges at the seam with opposite orientation; maximum measured gap 0.596 µm, all 38 matching named weight rows (symmetric L1=0), minimum symmetric corner-normal dot 0.98922285 and mean 0.99951716. Diagnostic union removes that seam and leaves exactly 80 boundary edges in the mouth and two eye apertures, zero invalid vertex-link fans, nonmanifold edges, degenerate faces or wrong-direction shared edges. The diagnostic remap does not write or weld a mesh. The 10 µm grid alone matches only 34 positions because tiny floating-point differences cross rounding cells, so the one-to-one 1 µm proof is necessary.

Fate's individually inspected head and neck shells have valid vertex-link fans, but share no anatomical seam with each other or the body. Separate head-role eyelid overlays and neck-role ear pieces complicate position-only aggregate diagnostics (4 invalid aggregate link fans and 48 aggregate same-direction shared edges respectively); these are not asserted to be failures of the independent render meshes. The central deficiency is lack of a continuous anatomical skin connection and a genuinely editable source rest shape. Shino and Fate both evaluate in neutral/rest to less than 0.14 µm from imported base coordinates; the comparison is not animation drift.

Shino's raw material roles explicitly divide opaque white, masked iris, blended highlight and optional eye extra, plus blended eyeliner/lash/brow and opaque skin. Hair001 is one Blender mesh containing 48 masked lock primitives (46 + 2 across two materials); the blended HairBack primitive belongs to Body.baked. Fate F02 instead has a distinct cap and two original hair meshes sharing one opaque HairBase slot, but the measured F02 UV occupancy overlaps almost completely. VRoid's authoring model suggests independent artist groups, base/highlight channels and explicit bone control, not a reason to copy Shino's locks or assign catchlight to an opaque Fate eye.

Measured visible face bounding dimensions and rig distances are recorded as source-specific, not universal anatomical ratios: Shino visible face skin width/height 217.46/233.19 mm, Fate head shell 182.00/228.00 mm; Shino eye-bone separation 41.34 mm while the exact Fate rig has no separate eye bones. Shino head-to-neck joint distance 74.36 mm, Fate 95.00 mm. The controlled next step is an independently authored connected **adult** human base with correct orbital/oral support, then mature anime proportions, expression/rig and layered material tests. Keep the external Shino benchmark separate from production.

Reproduction (source files supplied locally; `.vrm` is a GLB envelope, use a temporary read-only `.glb` alias if necessary):

```
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python native/authoring/character/measure_vroid_fate_neutral.py -- \
  SHINO_READONLY.glb FATE_F02_COOKED.glb FATE_F02_UNCOOKED.glb FRESH_REPORT.json
```

All three source digests are re-read after measurement, and report creation is exclusive. The exact actual evidence is `docs/architecture/evidence/vroid-fate-neutral-anatomy.json`. No raw private/external mesh, texture, image or workfile is included.
