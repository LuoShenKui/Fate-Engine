# Native same-exposure expression and pose update

Original Fate engine selected current native character runtime only.
Measured paired trace using the same actual 168-frame signed project,
camera and input, 75 authored publications, excluding first30 frames
and using 138 measured rows. No pixel readback or hand-surface audit
in performance mode; actual fixed four-point sole/gait diagnostics
needed for this route. Software Vulkan measurements do not certify
physical GPU or shipping frame rate.

## Root cause and isolated proof
For authored motion expressions on a bound player with real simulated
garment and support pose, old submission did SetExpressionMix with
old published skeleton after new cloth exposure was staged, then
SetCharacterPose with final corrected support skeleton. Both resolve
the whole scene actor mesh, including expensive garment contact work.
No intermediate pose is drawn. Batch validated expression with final
skeleton, only this guaranteed real supported non-plain presentation;
the old separate API/other actors/F10 plain path remain.

Actual original selected route isolated old vs batch all 696 frames
Walk168/Air360/Sprint168 exact dynamics, includes expression mixes,
skin/support/body/hand/cloth/root/camera/cadence and 36 true raw SHA.
Actual F10 both old selected packaged binary and isolated candidate:
168 logical frames exact and five same-camera SHA exact; A/B/A
pixel restore, change9172 pixels, both actual.

Measured same actor software-Vulkan CPU preparation P50 24.339→17.312ms
(-28.87%), P95 53.139→27.429ms (-48.38%). CPU actor geometry call
stages median:
- palette .029→.018ms
- raw skin 2.368→1.375ms
- garment 6.818→3.984ms, P95 24.315→8.186ms
- upload .739→.430ms
- expression 2.041→1.188ms
- actor GPU Update total 11.383→7.022ms
- identical skeletal pose Update calls 99→37 (exact62 fewer);
  changed pose calls unchanged82.
Physical hardware 60fps not declared; even cloud CPU median remains
above16.67ms, further Jolt/cloth diagnosis remains. Isolated result
is not final official source acceptance.

Official source built, targeted4/4 50.25s: real actor expression/pose
combined vs separate fixture color and shadow equality, invalid mix
does not propose an actor pose, unchanged held publication retains
shadow cache, exact clear; strict existing occluder, sprint and hitstop
graphics regressions passed. Official actual selected Walk168/Air360/
Sprint168 strict three modes preserve ALL detailed dynamic records,
including face/expression traces, and 36 raw image SHA exactly vs
prior selected source. Official F10 five same-camera frame SHA and
actual A/B/A summary9172,1 exactly match the previous selected package.
No new user art data or UI config. The official complete regression
and unchanged selected project in the original editor/export workflow
are still required for final technical acceptance.

Remaining actual isolated cloth-stage diagnostic on selected batch
source, separate quiet control+profile repeated all dynamic traces,
276 real 120Hz substeps during 138 measured display frames. CPU
per-frame median reference skin .521ms, interpolation .191ms, body
collision mesh rebuild4.032ms, Jolt solver5.009ms, map/strain.535ms,
total cloth10.929ms (P95 25.214). No identical reference matrices in
these motion samples; held visual pose is not a frozen 120Hz physics
source. This run has different cloud timing variance than prior
renderer stage timing, so its overall prep is not a direct A/B.
Next test faster collision tree build, retaining exact dynamics and
geometry or reject; never freeze the collider or reduce physics rate.

Official whole Linux Release CTest XML152/152, zero failures/skips,
76 graphics +6 review, 454.54s. Actual native SDL/X11 opens the
existing author-selected Project, Play initializes Jolt garment,
F10 shows plain and restores NPR, Escape returns to editor, all54
source hashes unchanged. 49-file selected independent package is
relocating with actual strict mode replays; Air and ordinary already
exact, Sprint pending. No user Mac, push or merge, art or real
device acceptance still separate.

Final actual GUI-selected relocated 49-file bundle: original source
directory unavailable during all three replays, Air360, ordinary168,
Sprint168 all detailed dynamics including facial expressions plus
36 real sampled raw SHA byte-identical, strict zero hands/body.
Restored all 54 original project file hashes. The asset selection
continues unchanged and the optimization is accepted technically.
