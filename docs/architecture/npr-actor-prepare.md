# Native NPR independent actor preparation

This is an extension of the existing native session, not a separate renderer,
animation clock or physics engine. The signed Project/Recipe and all pose,
spring, Jolt cloth and presentation parameter contracts remain unchanged.

## Ownership and scheduling

- The main session samples player/NPC navigation states and their presentation
  clocks, and owns all Flecs and scene operations, renderer calls, diagnostics,
  and frame submission.
- Only the verified pair of independent physical locomotion actors (player and
  additional routed actor, each with its own garment simulation) is eligible.
- The NPC's independent Ozz playhead, spring state, cloth state and previous
  actor frame advance on a separate asynchronous lane. The main thread advances
  the player. The worker has no scene queries or renderer access; the main
  thread joins and publishes the NPC result before shared rendering/readback.
- On asynchronous thread resource denial the same NPC computation runs
  synchronously, not omitted. Unexpected computation errors fail the frame.
- On a machine reporting zero or one hardware thread, on other project
  compositions, or with `FATE_NATIVE_PARALLEL_ACTOR_PREP=0`, use the serial order.
  `=1` explicitly exercises the parallel path; reject an unsupported actor pair.
  Reject every other nonempty or empty configured value, rather than silently
  selecting an unintended mode. This is diagnostic policy, not an asset setting.

## Evidence and acceptance

The prior isolated real street dual-actor A/B exercised 168 frames per mode.
Every selected original navigation, pose, gait, cloth, facial and camera
trace and all twelve full-resolution actual RGBA captures were identical.
In 138 post-warmup samples on Linux software Vulkan, independent preparation
was 32.80 -> 23.76 ms median and 67.21 -> 43.13 ms P95. A repeated same-binary
comparison preferred async at 22.46/38.24 ms over a persistent lane at
24.44/42.60 ms. Exact contact grid and subdivided contact calculation passed
CPU differential and real visual equality but worsened measured aggregate
preparation (24.29/57.15 and 28.10/69.92 ms), so are not integrated.
The faster-BVH candidate was not exact and is also excluded.

Production gates: policy test incl. absent/invalid flag and unsupported
compositions; default, forced serial and forced parallel actual execution
with exact dynamics and twelve RGBA captures; another same-binary controlled
profile; full native regression; source-hidden relocated signed project bundle.
A prior isolated candidate's successful test is not a production gate pass.
No reduction of 120Hz garment simulation, constraints, or pose quality is
allowed. Linux software GPU wall time is not a physical GPU FPS claim.
Cross-character severe cloth/body overlap, final aesthetics, and actual target
hardware still require separate acceptance.

### Formal native integration evidence, 2026-12-24

The integrated runtime (SHA-256
`626c334052b17c18bb8e643b082502e2d358ddc7e81c377a0e3638f0abe45adb`)
compiled and all three scheduling modes (default, forced serial and forced
parallel) replayed 168 native frames with the same signed dual-role motion,
cloth, exposure and camera traces, and twelve actual RGBA captures with SHA-256
`096548b4d29305eb041ee7d786fcaa453e0fa7ab5f389583cdb3314fe9899ce9`.
A same-binary profile of 138 post-warmup samples measured median
32.33 -> 26.77 ms (17.2% reduction), P95 58.82 -> 58.47 ms. The tail was
essentially unchanged; no physical 60 FPS claim. The unsupported forced
single-actor mode and invalid value were rejected.

The native Release regression covered all 165 distinct registered tests:
111 completed before an execution interruption; the identical binary
completed tests 112–165 (54/54) on resume. Names and order were checked
against the registered suite; no failed or skipped tests, but not one
uninterrupted execution. The relocated 56-file verified bundle replayed the
same complete 168-frame dynamics and twelve actual RGBA captures after hiding
its original source project. Artistic and physical-device signoff are open.
