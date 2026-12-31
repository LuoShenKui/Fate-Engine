# Independent actual orbital topology diagnosis
Scope: inspect existing licensed CC0 Blender Studio stylized head / stylized female
and realistic adult female base surfaces with their actual separate eyes. Compare
the already rejected mature-anime radial morph. No model fitting, asset copying,
source vertices exported, material/shader edits, rerender or art approval. No
MB-Lab data imported. The professional source is a topology-method benchmark,
not the user's mature anime silhouette target.

## Actual source and visual distinction
The official Blender Studio bundled stylized-head preview is a colored topology
view of facial regions. The actual standalone mesh is 4118 vertices/4134 faces
(4098 quads,36 triangles, closed connected surface from prior actual metadata).
The sculpt face-set IDs are real mesh attributes, not inferred labels. The actual
full female stylized source is 12502 vertices/12500 quads, two independent closed
802v/832-face eye globes. The realistic adult body is 10582 vertices/10590 faces
(10570 quads,20 triangles), separate 546v/544-face eye globes.

The standalone source's eye geometry was not present in the prior selective
study, so no invented globe locations: use the actual female stylized and
realistic body's eyes for the following localized comparison. Stylized source
eye horizontal diameter / actual center spacing = .8107 (center spacing
94.661mm), realistic source .3650/.3651 (65.741mm). Those are underlying eye
globe proportions, **not** visible aperture size or a target for the mature
character. The professional topology accommodates much larger eyes without
needing a spatial annulus pushed through the same realistic cheek topology.
The user's target is more mature; do not copy oversize globes.

The actual current adult registered neutral front and rejected same-base
morph clay show the precise defect: the new orbital perimeter becomes a
sharp circular mask-like ring while the original adult base flowed naturally.
Because these are neutral same-source DCC clay views, the ring exists before
NPR, materials or lighting. It is a geometry/shape interpolation issue.

## Actual graph evidence from sculpted surfaces
Independent read-only Blender 4.3.2 selective append only exact named objects
from prior 14MB CC0 source (no evaluating entire large bundle).
Source modifiers disabled in private memory for this base-topology inspection,
not saved. Actual eye mesh transformed to head/body local coordinates.
BVH triangle overlap localized to a generous explicit actual eye extent,
grouped by real head polygon IDs and then actual face edge adjacency.
This is descriptive source topology, **not** a semantic eyelid label or
acceptable clinical/native contact gate.

- Standalone stylized head has actual FACE-domain INT `.sculpt_face_set`.
  IDs27 and28 each have 288 all-quad faces in two connected symmetric
  144-quad components; ID37 has448 quads in two224-quad components.
  These are authored partitions, not invented semantic names.
- Full female stylized eye contact patch: both L/R each 113 contiguous
  quad polygons, source set37 (74) and set28 (39). Breadth-first face
  edge rings from actual contact polygons contain 113,136,70,59,51 faces,
  all quads. Group27 enters at distance3 (34 faces) and distance4 (36 faces).
  This is a real, coherent multi-ring edge-flow support structure into
  the surrounding face; the IDs are observed, not named anatomical landmarks.
- Realistic adult contact patches: left41 quads in two components21/20,
  source set17 (21), source set2 (20); right31 quads in two components17/14,
  source set17 (16), source set3 (15). L distance ring counts 41,46,42,45,46;
  R 31,35,42,43,45, all quads and no transition to distinct authored outer
  group during these sampled layers. Existing realistic base therefore
  should use explicit artist-selected lid contours and broader brow/cheek
  support within connected group17, not adopt stylized source indices.

## Actual rejected radial morph failure mechanism
The rejected candidate used compact ellipsoidal spatial support:
radius axes .024/.027/.024m, full affine eye enlargement inside r=.88,
smooth fade between .88 and1.33. Even a mathematically smooth scalar
falloff does not preserve actual mesh surface normals when neighboring
vertices move by differing amounts across a short transition band.

Measure actual raw same-topology Basis vs rejected endpoint from saved
shape key, face normals per polygon and adjacent face dihedral angles
at actual manifold edges. Explicit exploration region: midpoint
frontward of selected eye center by 2mm, normalized radius below1.60.
Classify core (<.88), transition (.88–1.33), outside (1.33–1.6).
This is a raw base-edge diagnostic, not an all-vertex/morph/native acceptance.

| Front local zone | Edges | Edge stretch ratio p05 / median / p95 | Displacement gradient p95 | Abs dihedral change p95 |
|---|---:|---|---:|---:|
| Core |710|1.156 / 1.323 / 1.406|.409|7.949°|
| Transition |213|.609 / .973 / 1.341|1.212|148.808°|
| Outer |140|.787 / 1.000 / 1.018|.336|21.553°|

Actual transition minimum edge length ratio .378, maximum adjacent face
dihedral change164.485°. Its actual raw rest dihedral p95 21.652° becomes
151.860° in the rejected candidate. Severe concentrated geometry strain /
folding corresponds to the visible annular mask. This is not merely an
unfortunate shader shadow or cosmetic stain, and not a numerical threshold
to relax. The old raw contact/triangle acceptance failed as recorded by
the art team. The new Laplacian approach must preserve actual eyelid
opening/eyeball relationship and use a broad coherent face graph support:
explicit connected lid contour, then orbital, brow/cheek and temple support,
fix independent protected anchors and review actual curve continuity.
Measure dihedral changes by region as a useful separate diagnostic, not
a replacement for strict intersection/triangle/eye coverage gates.
Real actual clay front/profile/45° must be artistically coherent first.

## Provenance, operations and limits
Existing licensed upstream bundle SHA256 3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137,
prior selective source SHA256 25f8760463ac7078e5a6b0000a1a01dbd1e1c6119eb3750cf63e7530b26cc1a2.
Source and rejected candidate receipts unchanged before and after actual test.
Actual JSON SHA256 47a1a48e7f4914a2a80e9c1d6bd18c6990e50598282f5d8af3e6ec684e08f3ad;
actual successful log SHA256 afc39353fe19318973e2fadaba725c24eed16ef035c91236e4eaab8a01852f24.
Initial attempt to open whole bundle stopped at agreed RAM safety, EXIT130,
no result. First selective trial EXIT9 at strict object-name assertion because
the Blender library API replaced list elements with object references; copied
expected name tuple, then actual selective retry EXIT0. No threshold changes.
No private reference image, source geometry or raw third-party asset included.

Official documentation: [Blender Studio stylized base-mesh workflow](https://studio.blender.org/training/stylized-character-workflow/base-meshes/);
[Blender sculpt face sets](https://docs.blender.org/manual/en/3.0/sculpt_paint/sculpting/editing/face_sets.html);
[Blender Studio realistic base mesh topology](https://studio.blender.org/training/realistic-human-research/use-of-base-meshes/).
As a separate conceptual reference, MB-Lab's official
[character template config](https://github.com/animate1978/MB-Lab/blob/master/data/characters_config.json)
lists anime variants, but its [data license](https://github.com/animate1978/MB-Lab-docs/blob/master/docs/license.rst)
covers the meshes under GNU AGPL3. Documentation reference only; no MB-Lab
mesh/import/copy or derivative use. These describe workflows, not guarantees
of aesthetic quality or unrestricted use of other model files.
