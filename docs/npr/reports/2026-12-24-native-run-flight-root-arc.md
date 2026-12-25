# N87/N88 — Running flight arc refinement

The accepted Shino native run descriptor already has an authored 27-key
visual root height curve. It dips during stance, and has two explicitly
flat zero-height flight intervals. The goal was a modest visible
takeoff/landing weight rhythm, not a change to the controller or Jolt
root motion.

## N87: initial candidates, rejected

The original 27 keys and the entire authored stance and fade intervals
remain identical. Two reversible descriptors add four keys during the
zero-height flight intervals, with 12 and 24 mm maximum model-space lift.
All other descriptor fields, signed motion assets and scene remain
unchanged. The original engine is used without a new runtime.

Actual original and both candidate renders: 168 frames and twelve
1280x720 raw samples each. The reused baseline exactly matches the earlier
N81 selected candidate. Added lift exactly reaches 12/24 mm across 55
published frames. Gameplay root/camera, NPC route/support/exposure,
pose clock, facial and expression records match. Existing planted
support interval/slip and minimum foot height nonregression passes.
Jolt 336 substeps, zero actual residual body/hand garment contact, zero
spring fallbacks, cage and render strain under .5 in all runs.

However, the minimum coarse capsule clearance in the cloth solve went
from −14.589 mm to −15.500/−15.479 mm, exceeding the predeclared
0.5 mm proxy nonregression limit. This is not an actual residual body
surface intersection, but it is a rejected safety margin. The actual
regression occurs at frame 61 (phase .822), when the second flight arc
has already begun. Both original proposals are rejected and preserved.

## N88: measured failure isolation and delayed second rise

Two new signed descriptors use the 24 mm first flight lift. The
first-only version isolates whether the first flight causes the
regression; the delayed two-flight version holds the original zero
height from .73 through .85, then raises the second flight late.
Both preserve all original keys, all stance/fade intervals and every
other descriptor field. The first is a diagnostic, not an artistic
choice; the delayed candidate is the technical two-flight option.

Both actual 168-frame runs, twelve true samples each, preserve the
original physical player root, camera, NPC, pose/face clock, and
planted support gate. First-only moves the visual root on 23 frames;
delayed on 41, each with measured maximum 24 mm. Both measured minimum
coarse clearance −14.594 mm, only 0.005 mm difference from original;
delayed cage/render strain .431510/.460411, no actual residual body/hand
contact, zero spring fallback, full 336 original Jolt substeps. The
same original proxy and real contact gates are used. Both technical
candidates pass; no changed physics world trajectory or reduced cloth rate.

Fixed-camera complete frame-sequence and slow side-by-side visual
review are separate from these 360-degree sampled actual captures.
Technical eligibility is not a final Japanese animation art sign-off.

## Complete actual motion sequence

The original and delayed candidate each produced all 168 frames at
960x540 under the same native fixed-wide camera. Each of the 336 raw
frame SHA-256 values matched the engine's recorded per-frame digest
before encoding. Both fixed-camera runs reproduce their respective
orbit-camera published skeletal matrices, support, cloth and actual
hand/garment telemetry exactly. The logical root, camera and NPC
records match across both variants. All 336 Jolt substeps, real
residual contact and proxy nonregression gates are retained.

A 2x slow side-by-side 1920x540 video preserves all 168 source frames
per side, with no pose interpolation. Visual delta is modest, and
the candidate is retained for optional composition rather than
presented as finished Japanese animation or replacing the default.
Video SHA-256:
`a8082d4ba8f2caf0fe358c5c9979d8e6792cd51acd1513c1e2de0c3355d650f0`.

N87 rejected actual source/capture archive SHA-256:
`cd1040b6c755bfc8b9382ab3122744959109bee9eb35ef894ee40e2c1cbd441a`.
N88 actual candidate/source/capture archive SHA-256:
`2b9a5321db32e71757b211f170aac2be4276aa71748c517cfb4082c3a6263ea4`.
No remote push/merge or physical hardware/art acceptance.
