# Controlled 128-square opaque minification fixture (source only)

Separate technical fixture, not a new artist model or a widened
texture/Project policy. The existing strict textured V2 source/stock/cold
profile already accepts bounded RGB8 sizes; this fixture requires exactly
four genuine 128x128 RGB8 packed opaque source pigments, explicitly
confined to the independently pinned accepted four-owner abstract neutral
BLEND and its exact topology/weights/rig/UV source witness. It creates a
distinct saved local BLEND with the same existing textured plan, graph,
material/image names and roles without modifying the original neutral or
the previous nine textured 4x4 source/stock/cold inputs or original PNGs.

The deterministic pattern has distinct low/high RGB pairs per owner,
alternating 2x2 blocks containing exactly one or three high texels, rare
corner selection varying asymmetrically in coarse 8x16 bands. This is
intentionally high contrast and axis-asymmetric. The pure PNG generator
writes opaque RGB8, filter0, complete CRC-checked image bytes. In a future
actual create, each source image is independently packed by Blender
and the exact measured geometry/map and actual original packed bytes
are checked before saving the new source. Use existing untouched strict
stock and independent cold tools; no exporter postrepair or alternative
format.

    python3 -B run_generic_multisurface_mip128_fixture.py BLENDER PRIOR_NEUTRAL.blend PRIOR_NEUTRAL_PLAN.json EXACT_PRIOR_TEXTURED_ROOT FRESH_PRIVATE_OUT

Exact nine prior pins and four corresponding prior original PNG files,
new source plan/source/stock/cold closure and independently measured
texture source graph/bytes remain checked. Independent raw comparison
requires the same complete indexed source geometry/map/export-map rows
apart from exact source/GLB receipt hashes; every non-image stock BIN
view byte exact vs original, full JSON equal except necessary buffer
length, image-view lengths and displaced view offsets. New stock bytes
are never modified. Actual source/stock/cold remain unsigned,
native-unverified, nonstageable and art-unaccepted.

Read-only design preflight from prior exact actual planar stock geometry
at the existing fixed 1280x720, 55-degree camera, eye Z=3.2: per oriented
triangle 128 texel derivative rho approximately 2.369158/2.648800,
LOD 1.244375/1.405339. The *proposed pattern*, not an actual source or
GPU result yet, predicts 861 eroded sample centers per triangle and
large counterfactual separation: minima over all eight triangles of
824 base-level-only, 406 nearest-level, 861 encoded-average mip,
and 818 nearest-texel samples exceed four linear RGB LSB. This is
a numerical design estimate, not tested native trilinear sampling.
Future independent GPU acceptance uses actual original stored PNG
bytes and exact actual mip levels, same-source legacy level-zero and
full-chain actual minification, independently predicted per-triangle
linear trilinear color and strict original two-LSB gate. No camera,
source geometry, tolerance or mip-selection fallback changes to rescue
an actual failure.

Pure pattern/schema/stock-comparison tests and real source/stock/cold
are separate. No human data, visual/production acceptance or GPU tested
by this source preparation. Maintain prior genuine 4x4 storage and
raster proofs independently.
