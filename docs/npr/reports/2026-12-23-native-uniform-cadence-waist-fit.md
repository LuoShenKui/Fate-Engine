# Native 30 Hz presentation and original garment waist fit

## Requirement and evidence boundary

The desired character must move naturally in a 60 Hz camera/logic loop.
At the previously accepted 24 Hz pose rate, 168 actual frames published 67
poses with alternating 2/3-frame holds. The new optional 30 Hz authored
rate has 84 exact two-frame holds, while the input/camera/physics remain
independent. This is not a replacement of the default until all scene
combinations pass, and it is not artistic or hardware acceptance.

- Initial authored 30 Hz transaction failed because descriptor validation
  still enumerated prior rates. This failure was retained. Shared rates
  now drive clock, parser and editor; JSON validation checks exact numeric
  candidates before narrowing. Four focused tests and the exact source
  `9446081` full Linux Release **152/152** passed (0 failures/skips, 76
  graphics, 6 review, 428.85 seconds). Direct valid 24/30 accepted; float,
  unsigned-overflow, negative, unsupported and string descriptors rejected.
- Actual native SDL/X11 editor selected 30, saved, cold-reopened at 30,
  restored 24, Play/Stop returned to Editor; all 62 original clone files
  byte-identical. Audio device not available in cloud.
- Initial 30 Hz native 168 frame replay: 336 Jolt solver steps; same camera,
  grounding and gameplay root trace; residual garment contact 2 on frames
  4/5. The .08/.06 waist taper and .24 Jolt excursion candidates each failed
  the same gate. They were not accepted and no threshold was changed.

## Cause and repair

An isolated diagnostic compiled from the real native contact solver showed
that the two residual intersecting triangles used three fully pinned
original-geometry seam groups (11 duplicate indices, bind y=1.049–1.076m,
above the original 1.045m waist cutoff). Corrective displacement was exactly
zero for these pins; the iteration cap was not the cause. This is an asset
fit problem, not a reason to loosen pin constraints or hide penetration.

`native/tools/author_shino_waist_fit.py` (commit `49704f2`) generates a
non-destructive signed Shino derivative from the exact reviewed CC0 asset.
A smooth bind-space radial adjustment is capped at 4 mm and fades out below
1.005m. Only 209 of 742 exclusive skirt position indices change. All original
body/other positions, triangle topology, normal/UV/skin/morph bytes and
camera-face guard limits remain exact. The source stays unchanged, repeated
authoring refuses overwrite, independently regenerated output matches hash
`6c0b4292fc960c1cae395299897fb8a31078a1673b41700e07be3a67d93e8291` and the
native asset signature preflight passed. This is character-specific, not a
general automatic retargeting solution.

## Actual native result

- Same 30 Hz root/camera/sole/support/skeleton records and 336 steps / 84
  publications: 168 frames, 12 actual 1280x720 raw hashes verified. After
  fit, residual contact 0 (including frame 4/5), cage strain .453591 and
  render strain .422488, pin error 1.86e-9m and no legacy art hem.
- 49-file independent native package with original source moved away: all
  168 dynamic records and 168 actual 960x540 raw frame hashes verified.
  Video compares the same input at 24/30 in real time and half speed.
- Common support transitions for heel/toe (not all walking frames): combined
  median/P95 displacement 4.0/17.591mm at 24, 2.338/15.929mm at 30. Left
  support P95 slightly worsened, right improved. This is a sampled gait
  metric, not elimination of foot slip or artistic approval.
- Source-hidden wide sprint: 168 frames, 12 native raw hashes, 336 steps,
  84 publications, residual contact 0, cage .455071, mesh .450467, pin
  1.86e-9m and no artificial hem. Accepted one physical sprint and 530
  effect-only pixels. Eye-level sprint produced all 168 frames and 12 raw
  captures but the native validation rejected no visible effect-only pixels:
  ten effect triangles fully below viewport, five partly in viewport; cannot
  certify this as crop-only. High-resolution diagnostic and remaining lenses
  being checked. Keep this negative result separate from cloth fit acceptance.

## Final technical recheck (3822f9e)

The isolated same-frame 1280x720 depth-off counterfactual revealed actual
smear pixels in the five partly visible near-face triangles (44, 28, 445,
244, 1303). Original depth-on RGB was exactly unchanged. The other ten
were fully cropped. The production smoke harness now certifies each frame
by geometric clip or positive depth-off control followed by exact normal
depth restoration. Existing Vulkan door test verifies the override affects
only the smear and restores the original. Exact source 3822f9e fully passed
152/152 (0 failures/skips, 76 graphics, six review, 380.06 seconds).
Source-hidden new package eye and wide sprint each reproduced all 168
prior dynamic records and 12 raw image hashes, eye 10 crop + 5 verified
depth-occluded, wide still 530 actual effect-only pixels. Low exterior face
view also matches all sprint motion/cloth and 12 actual raw SHA.
Six mood runtime matches all 168 camera/pose/cloth records, 168 SHA,
24 true zero RGB frames and 24 day return frames byte exact. Actual moving
stereo independently verified 12 different left/right pairs / 24 raw hashes
with unchanged 168 motion/physics records. The accepted technical
30Hz candidate stays within the original native engine; still not hardware
or artist sign-off, and not a general arbitrary garment or multi-actor solution.
