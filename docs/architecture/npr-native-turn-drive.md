# N105–N106: bounded heading and fixed-tick turn-drive policy

This module extends the original Fate Native Runtime player/controller. It is opt-in; descriptors without the fields retain the original immediate input and presentation behavior. It deliberately does not claim a finished anime turn animation.

## Configuration

- Character `presentation_turn_rate_degrees_per_second`: finite 180–1800, player-bound locomotion only. Presentation facing follows the measured movement heading using a deterministic shortest arc, caps angular travel per animation tick, resets on load, and retains ordinary control/sprint/camera/physics.
- Character `locomotion_turn_drive`: optional object with numeric `hold_angle_degrees` (60–135) and `release_angle_degrees` (0–45), release < hold. Requires the existing opt-in turn rate and player locomotion. At fixed 60 Hz, input heading advances immediately, horizontal speed is zero outside the hold angle and smoothly releases toward full speed. Jump/sprint preserve existing horizontal control behavior; absent config retains legacy input behavior.
- Diagnostic `FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE_PREFIX`: integer 1–168 for the ordinary 168-frame headless street test. Captures the first N native 960x540 rendered frames while still executing all physics/cloth/contact/refinement gates. Mutually exclusive with all-frame/stereo capture. No output on invalid configuration.

## Accepted technical evidence

- N105 first candidate removes one-frame 180° turn; maximum 15° per 60Hz tick, settles after 12 ticks. Actual 168 native raw frames + 336 cloth steps, root path/camera/other actor exact, no new garment/hand/layer rejection.
- Exact old N104 configuration on first new runtime: all 12 raw images exact; full dynamic trajectory exact. The early gait-support experiment was rejected because near-ground per-frame foot displacement P95 worsened from 117.29mm to 223.78mm. It was removed, not silently adopted.
- N106 actual fixed-tick drive: first 12 frames exact to the old project before input; yaw reacts on first input tick. Holds horizontal movement for first six ticks and ramps through 0.312/1.056/1.944/2.688/3.0m/s. Root travel in 12 ticks 0.2m versus prior 0.6m (intentional opt-in gameplay behavior). Actual 168 frames/336 cloth steps and 32 native raw frame hashes, zero selected garment/hand/outer/alignment rejection.
- Actual Jolt fixed-step unit: 60 and split120 frame schedules exact, hit first six hold ticks, 0.2m acceleration, immediate legacy 3m/s, checkpoint, release, sprint and jump bypass. Two core CPU units and one Jolt integration unit passed.
- Conservative opaque shoe mesh audit of actual final skinned matrices, 270 triangles per shoe, every 168 frames: old and bare yaw two overlapping frame events at 146/148 (11 and 8 triangle pairs), drive candidate zero. Shifted positive control demonstrates detection. The audit does not certify containment or arbitrary characters.
- Real control quality is still separate from final pose quality. N106 still rotates an idle stance and has a run-blend foot jump; near-ground turn displacement P95 198.61mm. Dedicated authored turn step is the next layer, with left/right clip assets and actual collision gates.

## Evidence

- Native N106 runtime SHA `81cc55ba8de752974803c6e275abfff6f4b3cdfb63d5916e7956cd2ac3e3bf8c`.
- Native actual first32 RGBA SHA `4551b4b907448b2532314cd2518e1da5b12c6e62491d0e4de690d4bf6b722b4b`.
- Full 176-test regression uses one per-test JUnit, not inherited old CI. See current formal regression receipt once completed.
- Original source assets unchanged; short-cycle animation art, physical device performance, final product and artist acceptance are not established.

**Formal gate:** Linux Release 176/176 registered tests, zero failure or skipped, all individual JUnit verified on the exact runtime above. This is technical regression acceptance only, not final artwork.
