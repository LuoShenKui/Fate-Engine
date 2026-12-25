# Native local posed actor cast shadow

R05 / M06, M07, M08, M09, M10; V07-N02. The signed scene shadow style
supports an optional boolean `actor_cast`. Omitting it preserves the
previous static-only pipeline. A true value requests the posed role's
light-space silhouette in addition to the static environment depth.

A separate 512-square local D32F target fits the actual referenced posed
caster vertices. Radius is quantized and the light-space center is snapped
to its texels. Depth extends a bounded 24 m downstream beyond the local
sphere, not an infinite cascade. Pose, actual world root/yaw and scene
direction constitute its cache key. The existing 2048 static scene cache
does not rebuild when a role moves. Both reserved views run before the
original presentation/depth/outline/editor/readback views. The two depth
maps are sampled only on environment receivers and combined using the
maximum coverage (no double darkening on full overlap).

The new depth shader consumes the same published CPU-skinned model stream
as color, with authored masked texture alpha, including front bangs.
The mask removes the transparent half of a test surface; blended eye
reveal, pure blend cards, view-dependent mesh correction, inverted hulls
and procedural smear/ribbon are deliberately not world casters. This
keeps the world contour stable when the camera changes; it is not a
perfect screen-space silhouette of a stylized face at every angle.
Character color shaders and its independent key remain unchanged.

## Reproduce and verify

- `ctest -R 'fate_native_(scene_shadow_profile|vulkan_scene_shadow|vulkan_actor_cast_shadow)$'`.
  Valid/legacy/unsigned/malformed style loading, static regressions,
  actual opaque and cutout actor shader coverage, blended reveal negative,
  X light reversal, root and bone motion, A/B/A, camera-only cache reuse,
  identical pose republish, and no double darkening of full overlap.
- From the previously signed sunny street:
  `python native/tools/author_street_actor_cast.py <fit-sunny-shadow> <fit-actor-shadow>`.
  This changes only the actor cast bit in the signed Fidelity presets.
- `fate_native_scene_shadow_test --actor-project <descriptor> <captures>`
  exercises original Shino and two different real published Ozz walk
  poses/positions with both static and dynamic depth maps. No role color
  changes are accepted outside the background shadow difference.
- `python native/tools/verify_street_actor_cast.py <capture-root> --previous <old-proof-log-directory>`
  expects the control/candidate native 168-frame center and crossing
  replays, 96 raw image pairs each, 360° camera, exact trajectories and
  frame hashes. Enable `FATE_NATIVE_SMOKE_ACTOR_SHADOW_TRACE=1` on the
  existing sole/camera replay to log real map construction counts.
  The previous accepted renderer's static-only pixel and physical trace
  is compared exactly.
- Original editor Play isolation and relocated standalone staging,
  followed by native route test and exact actor A/B test in the relocated
  project.

Source, compilation, native software GPU feature and moving-frame
technical appearance are separate from hardware and artistic sign-off.
Current slice has one active animated character, no giant-world cascades
or general multi-role shadow allocation. Direct strength/tint/softness
editor authoring has not been implemented yet.

A supplementary `--sprint` replay validates the accepted high-speed input,
one burst/cue, 15 drawable smear frames (12 held), 97 effect-only changed
pixels in both off/on runs. The existing sprint pose-only diagnostic
temporarily renders walk-control and restores sprint pose on its first
publication; this produces exactly two additional local depth builds beyond
normal simulation. It is identified in the trace rather than attributed
to camera movement or hidden in a tolerance. Static depth remains one
build for the entire run. All three 168-frame pairs retain exact trajectories
and pose cadence, and the two walking controls match the previous accepted
static renderer's complete pixel and motion traces.
