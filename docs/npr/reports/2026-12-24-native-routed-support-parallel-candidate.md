# N86 — Isolated mixed-rig actor preparation scheduling

The mixed-rig street has one primary Jolt garment and an independently
routed signed NPC with its own presentation support solver. Tested an
isolated native session variant in which the NPC's pure CPU pose/support
preparation can overlap the primary actor's preparation. Physics and
renderer publication stay on the main thread behind the existing future
fence; the future carries motion and support success separately.
The existing dual-cloth peer surface audit retains its original eligibility.

The isolated executable SHA-256 is
`d2342b18d685c5c5074631f0dd651b14e95850a2b02e9ef901cda71d072fe1e3`.

Both forced serial and forced parallel ran 168 actual native frames and
12 actual 1280x720 samples each. Every primary and NPC motion, support,
camera, cloth and contact record was exact, and both true RGBA streams
matched the accepted N81 selected candidate:
`92b49dd197531e069d178f45885a45923054810e9b478e4da56028c7ad72d096`.

Four runs in alternating serial/parallel/parallel/serial order used the
same binary and project. Each includes a no-trace control and actual
instrumented run; 30 warm-up frames excluded per group. Original
publication, route, support, pose and cloth records were identical.
Combined actor preparation: serial median 21.4046 ms/P95 37.4473 ms;
parallel median 19.9936 ms/P95 39.9936 ms (276 samples each).
Software frame wall: serial median 985.5043 ms/P95 1635.2427 ms;
parallel median 956.9309 ms/P95 1535.1539 ms.

The predeclared gate required 5% median improvement, no more than 1%
actor-preparation P95 regression, and no more than 2% total frame P95
regression. Median actor cost improves 6.59%, but its P95 worsens 6.80%.
**Reject the candidate and do not integrate.** The existing official
runtime, default scheduling and 120-Hz garment solve remain unchanged.
Software Vulkan is not a physical hardware FPS benchmark. No art sign-off.
