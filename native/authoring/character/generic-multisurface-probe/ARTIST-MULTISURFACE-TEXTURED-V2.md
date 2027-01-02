# Separate explicit packed opaque textured multisurface V2 handoff

Local artist-authoring review only. Existing generic neutral V2 and
earlier V1 paths keep their exact input schemas and default raw/geometry
gates unchanged. No new renderer semantics, production signing, Play,
native ingestion authority, morph or control baking. The separate
fate.artist.generic-deform-rig-textured.v2 plan preserves all existing
stable rig/bone/surface/semantic IDs, and adds exactly one independently
named actual image per surface. Source must satisfy same ordinary neutral
identity LBS, source mesh/corner/UV/weight/palette and complete explicit
surface ownership gates. The plan projection reuses geometry only; actual
material verification is mandatory on this explicit separate path.

Initial supported material is one original packed sRGB RGB8 PNG per
owner, noninterlaced, no transparency or hidden unsupported metadata (only validated sRGB intent,
exact sRGB gamma/chromaticities or valid physical pixel metadata if present),
distinct measured bytes and name, one exact local simple node graph:
Color image to white Principled Base Color and Principled to active
Material Output. Alpha 1, metallic 0, roughness .5; other Principled
inputs match actual pristine same-Blender default profile, no other
links, no muted/invalid nodes or links, actual pristine implicit texture
and color mapping state, source UV0 only implicit FLAT/REPEAT/Linear. No external image,
alpha mode, layered or arbitrary node dependency is silently dropped.
RGBA/tRNS, animated/image sequence or procedural channels, additional
texture coordinate sets and transforms remain unsupported. An artist
may explicitly create a supported separate saved review source, but
this tool does not automatically transform their working material.

Independent actual source pigment witness records original packed bytes'
SHA, size, dimensions, owner/material/image name, sampling and sidedness,
bound to source/plan and geometry witness. Raw proof against ordinary
stock GLB must match actual embedded PNG bytes bit-for-bit with these
independently measured bytes, preserve material owner, actual white/
opaque factors/UV0, exact distinct texture/image binding and
explicit stock linear repeat sampler (mag 9729, min 9729 or 9987,
repeat wraps). This checks level-zero linear sampling intent and
exact imported sampler metadata, not native generated mip or visual
agreement. The existing shared dense raw verifier still checks every
geometry, rest/IBM, palette, raw four weight slots, triangle corner
and used byte view; image buffer views are disjoint from geometry or
other image owners, all texture/image/sampler assets consumed; no URIs,
unexpected extensions, hidden data or source normalization.

Use explicitly selected trusted local canonical source and plan
independent SHA pins; factory/background/noautoexec t1 script
blender_generic_multisurface_textured_v2.py stage BLEND SHA PLAN SHA
FRESH_OUT, then independent cold BLEND SHA PLAN SHA STAGE RECEIPT_SHA
FRESH_OUT. Owner-local regular singlelink and FD identity, fresh private
output, no hostile-concurrent filesystem sandbox. Source disk remains
unchanged. Stock export uses ordinary Blender GLB with AUTO image
format; if actual stock reencodes or changes PNG bytes/names or emits
unsupported metadata, preserve exact actual failure, no repair,
reserialization or fallback. Independent cold remeasures actual packed
source bytes, exact source/geometry/pigment/seam/actual-export map and
raw proof. Stage/cold receipts are separate unsigned nonstageable review
evidence, not a product asset.

Actual future controlled fixture starts from exact previously accepted
abstract multi-owner source/plan and measured geometry/map, saves a
separate copy with only explicit independently authored patterned RGB
packed images/material graphs, same Skin/eye/extension geometry and rig.
Strict actual sampler/muted/mapping/graph/alpha/unpacked/stale negatives, exact stock
and cold positive if actual supported. No human model or new rig.
Future separate native local CPU reader must cross-check actual
Material -> Texture -> Image encoded bytes and exact sampler per owner
with the existing stable source-map semantics; no native/GPU/visual
claim by DCC raw evidence.
