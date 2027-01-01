# Exact original heroine / prior Shino native frontal topology diagnosis

The actual front captures already documented at 746f372 (original) and
5b50554 (VRoid-derived comparison) use the same native renderer and exact
signed Classic preset. Both are technical diagnostics, not approved character
art. This audit compares the same recovered runtime character bytes, not
the later six-vertex independent-head physics fixture and not a synthetic
face, regenerating or importing either character.

- Fate original physical-template character GLB:
  `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`
  (actual V1 Project SHA `8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40`).
- Prior original CC0 Shino VRoid-derived N129/N130 review asset:
  `4a7c5f7749188d7f20dcdab8c671cb531f776a68ba00e0e9e464658530dea2c2`
  (actual Project SHA `a7b96b3499d60cb9f9a651a56144b0328a06d7ea99a70fd794476fc1e9cfdb7a`).
  Manifest declares VRoid Project/pixiv source and subsequent Fate material/
  expression/hair candidate changes, CC0-1.0. It remains the external
  clothed technical reference, not Fate's own product mesh.

Actual source-only audit exited successfully using Python stdlib. It reads
exact pinned runtime GLB/VRM POSITION and index accessor bytes for named
material roles, positional diagnostic weld at 1µm grid, undirected edge
incidence/components, actual boundary graph degrees, independently mutual-
nearest 1µm seam correspondence and opposite shared edge direction. Both
inputs rehashed unchanged. It does not change topology; no Blender mesh
import, pose evaluation, weight/morph/texture/normal acceptance, no inferential
quad-loop recovery from triangulated GLB, no render and no user guide data.
Aggregate geometry bounds and counts only. Raw path-free receipt
`actual.json` SHA-256
`699f318c7859181dd6efb2e9036dea02a2a70dc322690e9bac05aec76ef5d38d`.
Prior independent Blender topology/weight/normal evidence on other exact
original F02 and canonical Shino revisions is in
`docs/architecture/vroid-fate-anatomy-study.md`; do not conflate them.

## Actual measured structure

| Material role / object | Welded positions | Triangles | Boundary structure |
|---|---:|---:|---|
| Fate main head shell | 2502 | 4952 | two 26-edge eye apertures only |
| Fate eye surface (one side) | 79 | 130 | 26-edge lens aperture |
| Fate upper or lower eyelid skin (one side) | 174 each | 258 each | each separate 88-edge open boundary |
| Fate mouth line | 50 | 48 | single 50-edge open ribbon |
| Fate nose line | 26 | 24 | single 26-edge open ribbon |
| Fate neck | 128 | 192 | two 32-edge rings |
| Fate body skin | 2484 | 4964 | closed |
| Shino face skin | 728 | 1342 | face/body 38; oral 32; two eye 24-edge apertures |
| Shino mouth-inside role | 298 | 496 | four components incl. one 32-edge oral boundary |
| Shino body skin aggregate | 3909 | 7732 | includes 38-edge face interface and other components |

The main Fate head really has designed eye apertures with 26 matching
boundary vertices to each separate eye lens (exact positional match for the
measured left lens), **not** a spherical eye pasted over an unbroken shell.
But the matched lens edges are not oppositely wound (zero of 26 in this
source), so do not describe a welded, anatomically closed orbital tissue
connection. The independent upper eyelid skin has no 1µm matching boundary
to the head. This is a layering approach, not a proven anatomical eyelid
socket enclosure. The head and independent neck share zero boundary matches;
the body has no open matching seam. The original mouth/nose ribbons are
genuine original meshes but have no matching oral opening in head skin.

By contrast the actual Shino split face/body material interface has 38/38
distinct mutual boundary matches, 38 oppositely directed edges, max gap
0.596058 µm; the actual face/mouth-inside role has 32/32 matches and all 32
opposite edges, max gap zero. The body material contains eleven connected
components and additional boundaries; this audit does **not** certify the
entire Shino body as closed or a production asset. It verifies the named
skin interface and oral boundary. The face skin has fewer triangles than
Fate: the difference is authored anatomical distribution, not density.

## Why the original method misses the visual target

The recovered original editable head generation source
`native/authoring/character/generate_fate_head.py` explicitly constructs a
64-column x 40-level regular cross-section grid. It uses Gaussian functions
for shallow socket, nasal bridge, cheek and lip displacement, rounds fixed
rectangular eye cuts, caps crown and chin, creates separate lip/nose graphic
ribbons at estimated front-surface offsets and a separate four-ring neck.
Its own topology receipt states the source is not production accepted.
This explains the structural failure: head/neck are overlapping independent
parts and the main surface distribution is not artist-led orbital/perioral/
nasal/cheek support flow. The GLB topology measurement itself cannot prove
the absence of every local internal edge loop; this finding is grounded in
the exact source construction and the actual boundary inventory.

Shino's graphic eye/lip and hair layers are another art difference, not
evidence that its renderer or extra shader made the face attractive.
Independently cross-checked the renderer review (sanitized note SHA
`4f37754ca52496eef2c449ee701edce231893e5575bc75fae38cc0abb7522962`):
both actual frontal captures used the same signed Classic preset
`a0adb9316d4c21aba81da38e289e1cc88968531e5dbb396dc33aaf01cb63af44`
whose actual feature flags are outline=true, eye=false, hair=false,
face=false. The current wrappers used actual 1x viewport, not requested 2x.
On the exact raw actual RGBA inputs (original SHA
`5c43f48aee47d16f0fbb5af010814018da166f86e08bbde5eb605ac0525a1b0a`,
Shino SHA `efe29ec98add6ddbb3f49bb798e1fb83358f7d91bb1895a6e108e334ee5b8491`),
two 30×25 approximate cheek patches each contain 750/750 identical
RGB(235,180,150) original pixels, versus 142/135 distinct Shino colors
(dominant RGB(222,179,155)); these are approximate visual-region
measurements, not pixel-aligned correspondence. Independent actual GLB
material read confirms Fate_Head_Skin has no base texture and constant
linear [.94,.72,.59], while Shino face skin has an authored base texture;
Fate EyeSurface is OPAQUE with baked iris/glint map, Shino owns separate
OPAQUE eye white, MASK iris, BLEND highlight/extra and BLEND eyeline,
lash and brow. These actual authored layers and texture variation survive
the matched detail-off capture. They motivate a later independent pigment/
eye-layer review after neutral geometry, not a shader fix for a bad jaw
or orbit. Do not silently enable other features under this signed Classic.
Do not recreate Shino's youthful proportions, geometry, texture or exact
private design. The user target is an independent mature original anime
heroine.

## Practical authoring sequence: stop gates before adding more controls

1. Independently sculpt one coherent original adult neutral face, jaw,
   neck and shoulder source in Blender. Work directly in front, 45° and
   profile; create real artist-directed orbital upper/lower/canthus support
   edge paths, eyelid tissue turning into socket, cheek/cheekbone transition,
   alar/nasal-side and philtrum/perioral flow, actual lip corners and a
   bounded oral interior for open-mouth shapes. Preserve a continuous
   head-neck source interface, no overlapping capped primitives. A licensed
   adult anatomy benchmark may be studied but not substitute for the original
   anime target. First STOP: if actual clay neutral still reads uncanny or
   mechanical from any required view, reject before eyes/pigment/hair,
   shader or slider work. Mesh density is not an acceptance metric.
2. On that reviewed neutral, author actual eye coverage against the exact
   lid rim, separately editable iris and highlight/eyeline/lash art where
   real role/depth/UV/mask semantics support it. Inspect actual 0/45/90 and
   closed blink, not a circular disk hiding a bad skin. Require no new
   unintended intersections, stable skin continuity and actual purposeful
   lid overlap/pigment. Actual smile/open-mouth and eye closure should use
   genuine artist shapes on the connected source. Separate static identity
   morphs from dynamic expressions; maintain explicit semantic binding.
3. Keep the existing original bone names, rest hierarchy/bind transforms
   and baseline motions unless a separately reviewed rig change is justified.
   Transfer/author weights with explicit new source-to-export correspondence:
   no old vertex indexing or guessed old shape deltas. New topology must
   receive actual newly authored morph endpoints; verify exact neutral
   and unaffected stream/role, reviewed seam positions, opposite winding,
   named weights, normals and morph rows when material/UV splitting
   duplicates corners. Re-derive physical contacts/garment indices where
   topology actually changes; no old numeric collision map copying.
4. Only after the coherent head/eye/mouth artist STOP gates pass, build
   original hair clumps and deliberate directional highlights, facial
   pigment/shadows and final native material roles. Reuse existing Fate
   authoring tools and exact Cook/manifest review path; verify actual
   neutral and expression native front/45/profile plus full round trip.
   Preserve old diagnostic assets unchanged. Technical tests are necessary
   but not artist or customer approval. More random parameter sliders or
   trial-and-error shader additions on the rejected cross-section base are
   explicitly not the next art task.

Reproduce against the two authorized local runtime files, not downloaded or
newly sourced assets:

```sh
python3 -B audit_front.py ORIGINAL_FATE_GLb PRIOR_SHINO_VRM
```

No raw mesh, texture, private guide, image or model binary is published.
