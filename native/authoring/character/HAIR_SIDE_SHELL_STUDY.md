# Original B05 editable side-shell study — rejected hairstyle candidate

The actual native 360° inspection exposed a structural issue: the four
original 22×8 swept side-lock tubes use a global-X ring basis, presenting
narrow rails in profile. On the repaired-apparel original B05 neutral
mesh, actual Blender BVH audit found root samples 0.65–38.54mm from the
cap, mostly deeply buried; 470 head/ear triangle intersection pairs
across the four locks. This is a geometry issue, not a shader.

The explicit artist-editable cage in
`hair_side_shell_cage_b05_v3.json` replaces those four tube surfaces with
broad adjacent two-surface quad plates and stitched edges, original mesh
names/material role/head skin retained. It does not alter the head,
ears, eyes, existing back locks, apparel or rig. The inner root strip is
fitted to the actual original cap surface, not an old vertex index.
The cage coordinates are explicit in original Blender rig space; the
result .blend is an editable art study, never a production hairstyle.

```sh
blender -b -t 2 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/author_original_hair_side_shell_study.py -- \
  /private/strict-original-B05-support-fit \
  native/authoring/character/hair_side_shell_cage_b05_v3.json \
  /private/new-side-shell-study
blender -b -t 2 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/audit_original_hair_side_shell.py -- \
  /private/new-side-shell-study/candidate.blend /private/new-side-shell-review.json
```

The authoring study explicitly marks signed runtime and art acceptance
false. The independent audit samples head identity/body girth and head,
neck and chest poses, validates shell manifold, degenerate/self pairs,
skin/ear intersections, panel pair intersections and cap root contact.
It separately reports inherited old-back-hair layer contact, which must
not be ignored to obtain acceptance.

## Actual original B05 study and rejection

- V1 closed plates/root attachment passed but ear collision failed: 36
  cases, 792 skin triangle pairs. Rejected.
- V2 corrected the ear clearance but two opaque same-side panels had 115
  below-root intersections on each side. Rejected.
- V3 coherent neighboring cage seam: actual 108 cases zero
  skin/ear intersections and zero side-panel intersections; all four are
  144-vertex closed manifold shells, no degenerate/self pairs, cap inner
  root gap maximum 0.886mm. Actual export preflight passed; comparison
  proved only the four specified side-lock streams changed, every other
  mesh/morph stream, rig/inverse binds/materials/textures/images exact.
- Actual exact integrated 69bb920f native 360° A/B verified 48 PNGs and
  same fixed neutral pose, camera, Fidelity, scene and material. Profile
  rails no longer look like separate sticks; lateral mass is visibly
  more coherent. Actual B05 source GLB
  `0e558d86b370ca0ccd24c6134d7b1ef6d20b6da5e738c7ccdc0ea853ee8c71a5`,
  candidate study GLB
  `f996024de634304148dfd43d2337ee450033e2dc79fdf4478974d71ce491183a`.
  Actual private native receipt hashes source
  `ae0b28a068eba73c303ef29ee8acd0a449ec544722d979dcfbb25166c6bf5089`,
  study `4b3bed4516033d226202e084b03789b5f03f258d799f52ff8ccb9f84bf5e39d3`.

**V3 remains REJECTED for whole hairstyle:** 577 neutral below-root
triangle intersections with inherited back-lock tubes remain. This is
not a passing interlayer gate. Actual profile still has angular flat
ends, a small slit, and short/helmet-like mass unlike the desired
continuous long side-parted shoulder-length silhouette. Keep this only
as editable topology/workflow evidence. Do not sign it into a character,
physical Cook, or claim final art quality. Coherent replacement of
adjacent back layers, proper hair volume/silhouette, genuine art review
and full contact gates are still required.
