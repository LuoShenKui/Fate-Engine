# V08-N10 author-signed cloth cage and parameterization

## Scope

The original Native Runtime and its MIT Jolt Soft Body solver remain the
runtime. Existing automatic cylindrical skirt and authored waist guide
remain the exact defaults. A new optional signed garment cage owns a
bounded welded physical triangle mesh, explicit source-bound fixed
particles, weighted source skin attachment, and optional 0–1 excursion
paint. Free vertices without paint use a multi-source surface-geodesic
distance envelope. The physics world, 120 Hz internal cadence, body mask,
root/camera/input and 30 Hz presentation remain unchanged.

Actual synthetic Jolt CPU regression: 25 cage particles, five explicitly
side-pinned vertices independent of height, moving reference, 120 repeated
deterministic steps, pin error zero, .0537283 m displacement,
9.56059e-5 cage strain; 81 finer render vertices with true mapped detail
and duplicate seam checks. Wrong/out-of-range/duplicate/unused/all-pin,
conflicting welded seam and unpinned disconnected islands rejected.
Painted envelope is also tested with two identical 60-step sequences;
invalid type/count/range/no-pin paint rejected. Arbitrary triangle
mapping reconstruction and rigid transform exact within 1e-5 m, invalid
topology/order and remote/degenerate geometry rejected transactionally.

## Real negative evidence, not an acceptance

Automatic nearest-triangle mapping with single source pin attachment
failed on all three selected Shino scene sequences: air, walk, sprint
cage strain .605/.612/.609, render strain 3.360/4.997/5.181, final
body residual 5/13/5. No body/hand test threshold was changed.
Weighted source pins and explicit excursion paint restored the physical
cage trajectory exactly, with body/hand intersection zero, but several
automatic mapping attempts still failed the render strain gate:
smooth shared triangle frames .788/.788/.703; compact weighted neighbor
frames .780/.780/.796; continuous support and centroid local rotation
.852/.852/.848. Worst true authored edge 6417–6416 was compressed from
40.342 mm to 5.962 mm during running. This identifies a topology
correspondence problem, not a numeric epsilon or Jolt solver problem.
Do not ship an arbitrary automatic mapping as artist-approved. The
prototype remains opt-in and must be evaluated asset by asset.

## Production-compatible periodic author mapping

A DCC-authored explicit regular skirt cage can declare its periodic grid
order to preserve the continuous source parameterization, avoiding
automatic nearest-space guessing between pleats. The bounded topology
order, declared ring/sector counts and source-distance checks are
validated by the parser and the actual Jolt preflight. The new CPU
periodic author test reproduces automatic cage bind and deliberately
deformed high-resolution mesh bytes exactly; wrong topology/order fails.

Actual original CC0 Shino: 168 author cage vertices, 288 triangular
faces, 24 fixed vertices, each explicitly weighted over the original
109 waist vertices, exact old painted excursion. The signed direct
material fingerprint is
d6deb9db0805fda4e938c84406206745a4d8945ee969970365acacd37e910789.
Actual native jump 360, ordinary and sprint 168 each, raw 12 sample SHA
per sequence and every recorded camera, sole, support, physics,
secondary node, cloth, body/hand, hem and animation trace exactly equal
the accepted automatic skirt baseline. 720/336/336 Jolt steps,
180/84/84 publications. Cage/render strain .421552/.456450,
.431516/.457690, .447929/.469761 respectively; zero final body or hand
intersection and zero artificial hem. Actual direct selected project
does not change the underlying world or actor art assets.

Actual native authoring API reads bounded Project-relative cage JSON,
rejects missing/escaping/invalid/stale/no-op/preview-failure inputs,
writes a checked signed material revision only, and retains old
automatic waist profile; cold reopen and automatic restoration pass
with actual Jolt initialization. Real SDL/X11 garment inspector imported
the author cage, saved, cold reopened, Play/Stop, restored original
automatic cage. All 114 original files byte-exact restored; actual
saved descriptor fingerprint
29ef366642fcb6cc20b89ba1025a5ca19a27ac0116a05a8f96a09669cf5e5d8c,
material fingerprint
9f8ac73ea45cddac40c034cdd7be4a4302f2d0eaf235e7c5b5a32f193f154bb9.
The independent 49-file package with source authoring directory hidden
and raw imported JSON absent (embedded signed material only) exactly
reproduced all dynamic traces and 12 actual raw frame SHA per sequence,
all strict body/hand gates and physical publication counts preserved.

This is evidence for the authored skirt cage path and generic solver/
authoring core, not arbitrary cloth mapping, garment self/layer
collisions, other character topologies, physical device performance,
real audio or final anime artistic/product acceptance. Next author
correspondence must be defined in DCC patches rather than guessed solely
from proximity; retain the accepted periodic route.

Linux Release full CTest: 152/152, 76 graphics, 6 review, zero failures, disabled or skipped, 447.25 seconds.
