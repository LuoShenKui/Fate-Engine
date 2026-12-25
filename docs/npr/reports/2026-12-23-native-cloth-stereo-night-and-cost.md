# Native NPR garment, stereo and night integration (Dec 23)

## Scope and preservation

This work builds on the original Fate Engine native runtime at master baseline
33d82da, never on a separate demonstration renderer. The production candidate
uses the same signed Project, VRM0 character asset, Ozz motion, SDL3/bgfx renderer,
Jolt gameplay physics, Rust World Kernel, Fidelity presets, and package closure.
No remote push or merge is included. The ordinary anime street remains the
existing scene; the character is the focus. Cloud Linux software Vulkan is
technical evidence, not real Windows, Metal, headset hardware, artist, or
product approval.

## Acceptance matrix

| Capability | Source / compilation | Actual functional / visual evidence | Remaining |
| --- | --- | --- | --- |
| Signed garment physics | Native Jolt Soft Body, existing MIT Jolt dependency, opt-in signed Cloth binding. | Original character's 742 render vertices and UV retained; 168-particle / 288-face physical cage, 24 waist pins, 120 Hz. Original skin cutout supplies an animated triangle collision surface. Actual 168-frame run, 336 steps, 67 sampled poses at 24 Hz; zero recorded residual skin/garment contact; cage/mesh peak strain .411/.383, both below .5. | General character/garment authoring, multiple actors and garments, self collision, wind, real device performance and artist approval. |
| Dynamic stereo | Native parallel off-axis 64 mm IPD, 60° per-eye FOV, shared center-observer artistic deformation. | Source-hidden 49-file relocated package; 12 left/right pairs (24 verified raw hashes) while character moves, unchanged camera, physical, pose, face and cloth data. | Physical stereo output/headset calibration and user acceptance. |
| Complete darkness | Optional actor linear exposure linked to signed environment mood; all material highlight, line, and impact channels scale without changing depth or alpha. | Same relocated package, control and six-mode each 168 actual frames; 24 complete-dark frames max RGB 0, 24 returned daylight frames byte-exact versus untouched control; actor, camera, cloth, physical trajectories exact. | Artistic moonlight and hardware acceptance. |
| Cadence and posture | Signed 24 Hz presentation remains separate from 60 Hz logic and 120 Hz cloth. | Original 12 vs 24 cadence actual same route (34 vs 67 publications). 7° and 4° torso variants preserve head orientation and lower-body traces. At 4° the independent package ran 168 frames/336 cloth steps with zero residual collision and .469/.438 strain, versus 7° .492/.457. 4° selected for the next artistic candidate, not final art. | More natural arm swing/landing; visual assessment in continuous 60 Hz output and real gameplay. |
| Joint-normal cost | Local commit fba712a, same exact weighted cofactor arithmetic cached by joint. | Full source build, focused normal CPU 1/1; 60,000 microbench normals byte-identical; real Jolt 168 raw pixel hashes and full camera/pose/cloth/contact traces exactly equal. | Full 150 regression subsequently passed, no hardware 60 fps claim. |

At befe831, full Linux Release CTest **149/149** passed, zero failures or skipped
tests (76 graphics, six review, 361.04 seconds). The exact normal-cache commit fba712a subsequently passed **150/150** (zero failures/skips, 76 graphics and six review, 349.28 seconds). Every proof refers to an actual
engine run, not a copied image or a numerical-only render fixture.

## Actual timing, same signed input

1280×720 native software Vulkan; each condition ran control and opt-in
instrumented 168 frames, 30 warmup excluded. Input and pose traces exactly
match each profiled control.

| Actor prepare CPU stage | Median | P95 |
| --- | ---: | ---: |
| Legacy spring/clearance, 24 Hz | 15.47 ms | 33.20 ms |
| Jolt initial, same 24 Hz | 24.79 ms | 63.32 ms |
| Jolt plus exact normal cache | 22.32 ms | 62.19 ms |
| Plus exact cloth reference/immutable geometry cache (1e690f8) | 17.83 ms | 36.60 ms |
| Plus immutable bind-point cache and sparse garment traversal (e824926) | 15.92 ms | 37.03 ms |

The first observed median gain was about 10%; held median 16.56→12.47 ms,
published median 36.11→29.81 ms. All three actual optimized builds reproduced
168 raw native frames and complete animation, camera, cloth and contact traces
exactly. Across the three passes the median measured actor-prepare stage fell
about 36% relative to initial Jolt. P95 is still above one 60 Hz frame, and
slightly worsened in the final pair despite the median gain. Software raster wait is much larger and varies
between runs. This is not evidence of target-device 60 fps. Do not weaken
collision constraints, reduce cloth cadence, or extrapolate from synthetic
component timing. The two subsequent exact cache candidates preserved every substep
and all existing output gates in actual 168-frame replays. The e824926 full Linux regression **151/151** passed (zero failure or skip,
76 graphics, six review, 363.69 seconds); the selected 4-degree 49-file
relocated native package also replayed all 168 motion/cloth/contact records
exactly, with 12 captured 1280×720 frames byte-identical to the previous
selected candidate. This is technical proof, not an artist acceptance. Keep the selected 4° asset independent of
production source and preserve the original signed clip.

## Engineering assets

Use the cumulative source patch from the pinned master, immutable signed
project candidates, actual raw SHA logs, CTest XML, source tree/binary hashes,
per-frame timings and independent recomputation. Keep source / compile /
functional / image / artistic and device acceptance separately. Authoring
needs a real reversible signed profile switch in the existing native editor,
with rejection of unsupported configurations, actual Jolt initialization,
cold reopening and native Play/Stop. No hard-coded demo-only control is a
substitute for this workflow.


## Production authoring milestone (ea9aa41)

The actual SDL/X11 editor exposes a reversible solver choice on an existing
signed Cloth slot. The writer rejects unsupported bindings, creates a signed
revision, performs a genuine Jolt initialization preflight, and rolls back
on failure. Actual clone authoring preserved 55 original files; the real
window closed Jolt, reopened cold, observed the disabled field, restored it,
entered native Play with topology 168/24/288/558/408 and stopped normally.
All 58 project files after restoration and Play had exactly the original
byte hashes. Cloud audio device unavailable; no audio certification.
Full Linux Release **152/152** passed (zero failed/skipped, 76 graphics,
six review, 374.29 seconds). The independently relocated package made from
the actual editor-authored project reproduced all 168 dynamic records and
12 native 1280x720 reference image hashes. This does not certify hardware
performance, artistic quality, arbitrary garments, or multiple characters.


## Routed scene character cloth (03f5b79)

The former player-only bound garment is now permitted on the existing single
routed scene character with a verified navigation goal and locomotion; an
unrouted or standalone actor still rejects physical cloth. The authored
route remains in the original Recast/Jolt system (no new controller).

The first independent same-route 600-frame native control and Jolt run
arrived and idled and produced six actual image pairs, but FAILED strict cloth
acceptance: Recast voxelized start height was about 12 cm above the actual
static collision mesh, producing airborne launch contacts, remaining pairs
6 and mapped strain .5034. Bounded static upward-surface ray and contact
refresh at navigator spawn removed all remaining body contacts while still
arriving. A lower signed .20 m skin excursion worsened strain/contact and
was rejected. The selected .24 m signed NPC fabric excursion then passed
the same original thresholds: 600 exact route/state records, 1200 Jolt
steps, 240 authored pose publications, arrival within .0401 m, actual walk
and idle, zero remaining body contacts, .420109 cage and .411197 render mesh
strain, positive minimum capsule clearance .0038485 m, no legacy hem art.
Both independent packages had six repeat-verified 1280x720 pose captures
with visible character and distinct cloth pixels. This is a technical
route proof, not final artistic evaluation, general arbitrary cloth or
multiple concurrent characters. Player profiles without the optional signed
excursion keep their exact previous .22 m default. New parser rejects
values outside .04–.25 m. Full Linux Release **152/152** for 03f5b79 passed (zero failure/skips,
76 graphics, six review, 404.19 seconds). The original editor-authored
player 4-degree independent package, with unchanged .22 default and source
hidden, reproduced all 168 motion and cloth records and all 12 captured
1280x720 raw image hashes exactly. The next planned work is native authoring
of the signed fabric excursion and further motion quality review.

## Signed fabric excursion authoring (549cddb)

The native Cloth inspector now edits the signed Jolt skin excursion within
0.04–0.25 m. Same-value no-op, non-finite and out-of-range values are
rejected, and solver-disabled excursion edits are rejected. A previous
implicit .22 m default stays implicit after restoration. The existing
revision writer and real renderer preflight protect the original assets.
The actual player and routed NPC CLI authoring transactions preserved 55
and 65 original dependencies respectively, with three/four new revisions.
The real SDL/X11 editor authored .22 → .24, saved, cold reopened and showed
.240, restored .22, saved, entered native Play and returned to Editor
on Escape. All 59 original project files matched exactly after restoration
and Play/Stop. Focused Linux Release three tests passed. Exact source 549cddb full Linux
Release **152/152** passed (0 failures/skips, 76 graphics, six review,
390.98 seconds). Actual relocated authored packages, with original project
paths hidden, also matched all previous 168 player and 600 NPC dynamic
records exactly; native raw SHA matched 12 player and six NPC 1280×720
frames. Neither parameter-authoring path regressed physics or rendering.

## Arm-swing art candidate

Using the same selected 4° torso clip, amplify only the two upper arm
rotation tracks around their authored mean (1.15 and 1.30). Preserve all
other keys and sign the new motion asset. Actual independent native Vulkan
runtime generated 168 raw 960×540 frames per condition, all validated against
native frame SHA. Both variants change 155 frames, while camera, foot,
support and swing-arc traces remain exactly identical to the control.
All three retained 336 cloth steps, cage .469047, render strain .438273,
zero residual contacts, zero artificial hem art, and identical pin/clearance.
The real-time and repeated-frame half-speed side-by-side video uses those
actual frames. The 1.15 variant is a restrained visual candidate; neither
is final animation acceptance. The next actual test compares an even
30 Hz cadence at 60 Hz display against the existing 24 Hz setting,
without modifying gameplay, camera clocks or physics thresholds.
