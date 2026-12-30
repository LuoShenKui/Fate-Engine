# Original Fate V03 hand construction diagnosis (not an art pass)
Read-only Blender 4.3.2 actual geometry and rig inspection of the exact
original Body-v03 proposal source SHA e9393266f429a4617e7b03f110334c4a3e757917610a795de720b8c29f4ddbb6.
An induced continuous hand patch is defined as faces whose vertices have
positive weights on the exact matching side's Hand or ten digit bones.
Each side has the same counts. This diagnostic includes the wrist mixed
weight row but not a body rewrite.

* 354 vertices / 368 faces (322 quads + 46 triangles); 721 edges and one
  closed wrist cut with 16 boundary vertices, no >2-face edges. Four
  interior valence-10 poles, seven valence-6, four valence-5, 323 valence-4.
* Only 51 vertices fully Hand rigid, placed in three sparse palm bands:
  13 at longitudinal 25.95–27.29 mm (52×32 mm width/depth), 13 at
  70.85–72.35 mm (64×26), 25 at 91.07–92.52 mm (64×22). The original
  generator uses a rectangular four-column/four-depth boundary, then
  full 5×5 knuckle grid with shared finger root boundaries. All 25
  knuckle-grid vertices are Hand rigid. There is no individual palm
  arch/cupping/metacarpal support articulation. The coarse near-planar
  knuckle grid and common straight root rank explain faceted broad
  palm, hard digit transitions, and difficult human grip silhouette,
  even when geometry passes.
* 4 long digits have 10-vertex joint rings, each generated profile
  Hand→Digit1 .25/.75 (10 vertices), Digit1 rigid (10), Digit1/Digit2
  repeated .5/.5 (20), Digit2 rigid (21 incl cap). No gradual proximal
  knuckle blend across independent anatomically shaped palm support.
  Thumb uses six-vertex socket, Hand→Thumb1 .85/.15 (6),
  .55/.45 (6), .15/.85 (6), then .5/.5 Thumb1/Thumb2 (12) and
  Thumb2 rigid (13). Existing two-bone digit hierarchy means no separate
  third phalanx bend/DIP or palmar metacarpal cupping joint can be exposed
  without explicit new skeleton/rest-binding admission. Do not silently
  claim that additional pose sliders resolve this representation gap.
* Grip1 original socket intersection actual triangle pairs at right
  proximal Hand/Thumb1 transition. Grip2 removes these but actual old
  V03 source face3039/tri5881 compresses to ratio .072293 of neutral,
  below existing strict area threshold .1. A follow-up V04b adds three
  six-vertex support rings per side at thumb IP, smoothing that transition
  only; proximal socket, palm and MCP remain the original design.
  V05 sculpt visually rejected even when source strict geometry passed.
  The actual recent wrist halfgrip corrects visible orientation modestly,
  not the faceted palm shape or underlying art.

## Privately inspected CC0 construction benchmark
An independently available licensed CC0 stylized hand construction, no rig,
shape keys, modifiers or vertex groups, actual original benchmark object
871 vertices / 880 faces (858 quads, 22 triangles), 1749 edges, closed
topology, no nonmanifold edges. 822 valence-4, 26 valence-3, 22 valence-5,
one cap valence-22. It demonstrates denser mostly quad-oriented construction
and pole routing as an available study reference; it is NOT a binding,
motion or shape-quality benchmark. No geometry, UVs, vertex IDs, coordinates,
weights or reference imagery copied or inferred from the benchmark.
Source file SHA 3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137
recorded only as private inspection provenance; topology count analysis
refers to that mesh, not matching wrist-cut subset of the original.

## Proposed artist-owned hand patch and pose review
New independent original hand source patch, not a procedural replacement
or signed asset mutation. Artist models continuous hand including palm,
thenar mass, distinct knuckle arches, interdigit web and relaxed fingertips.
Use one explicit wrist join, continuous manifold except that join; mark
semantic edge cycles, web paths, landmarks, and assign exact mapped
Fate_Hand / Digit1 / Digit2 weights. Review rest-local order/metric support
around joint boundaries; no inference of correspondence or new skeleton.
Neutral and author-selected action at explicit times (keys and midpoints)
must use actual linear skin with source geometry intact, transported geometric
orientation and area, confirmed nonadjacent penetrations, comparable body
and garment collider witness where supplied. Functional source gate,
art acceptance, full wrist seam/body mapping, native skinning and Cook
remain separate. No automatic geometry, weight guessing or native signing.
