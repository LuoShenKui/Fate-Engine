# N108: Native close-foot stop swing clearance

This is an opt-in correction to the original Native Ozz/Jolt presentation path, not a different engine or automatic art sign-off.

## Authoring contract
- The optional `presentation_stop_swing_clearance_m` accepts 0.01–0.06 meters only with the existing calibrated player stop-transition refinement, rig-supported gait and signed project. Absent configuration preserves old behavior.
- The Move→Idle transition selects a lifted limb only for a close lateral landing with a meaningful vertical gap. Model-space outward direction is determined from the actual thigh pair. The authoring reserve is augmented by the actual signed lateral crossing distance, capped at 0.06m; no character-name, frame-number or gait-phase rule selects the limb.
- Bounded 4/11-tick smooth envelope on actual presentation exposure. Immutable held sample and reset/cancellation; existing solver preserves segment lengths, foot orientation/vertical height, opposite support and protected branches. Explicit spring/cloth/garment state and hard constraints remain.
- Optional capture start plus existing count captures contiguous native frames without changing simulation. Reject orphan, invalid, overflow, stereo conflicts.

## Technical evidence
- First 45° actual baseline had two shoe-surface intersection frames (146/148 = 26/6 pairs). Actual correction applies only ten pose frames 144–153 and produces 0/168 shoe intersections with all other hard constraints passing. Each shoes mesh uses 270 source triangles, positive overlap control. Right-foot opposite phase initially remained unsafe with fixed 3cm (frame146=34 pairs); measured signed crossing required effective .0565213m. Final adaptive candidate passes both actual sides; left small-turn original corrected output remains pixel exact.
- Positive and negative prior 180° configurations: each 168/336, 48 raw frames, all authored poses/cloth/root/camera/other actor exact to N107, no unintended stop layer. Quarter-phase ordinary stance remains exact and passes; three-quarter phase likewise stays unchanged and shoe collision is zero, but **one inherited artistic arm-topology protection rejection at running frame 127 remains** in both baseline and corrected output. This is an open product/visual defect; not counted as a fully accepted additional phase. Existing safety protection is not weakened.
- Native runtime SHA `9b7136d4bbb7d2f91237c719a4524ccd792e72857d4b24040465b81aa8026f88`.
- Native source-hidden relocated 58 signed files, original directory absent during actual 168 logic/336 cloth steps; all 28 native end-window raw frames exact to corrected 45° case SHA `000be69d4bdb643c2264c4f768ab41d0f016cd2fa982ad126bc796792400cfa3`, 23 categories of actual trace exact.
- Full Linux Release **179/179** individually verified JUnit at the exact above runtime. Distinct technical acceptance only. The broader animation art, inherited phase defect, physical M4/Windows and final product acceptance remain separate.
