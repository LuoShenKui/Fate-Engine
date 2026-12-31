# Exact e61580c trio stereo compile failure

Pinned source `e61580c5db67f05d41baa715cc745fedde8ee32b`, tree `5dd80ada72a783662e5a7898a5674ec8b3f19fdd`. Cloud Linux pinned disconnected Release/Ninja. Actual configure exit 0: 243 registered,11 selected,9 named targets, six exact prior fixture keys, no missing tests/targets. Whole fixture fingerprints, dependency locks and source exact.

Actual build exit 1 at first C++ compile of scene_renderer.cpp:555. GCC rejected initialization of a two-element std::array of bgfx::TextureHandle with two BGFX_INVALID_HANDLE braced macro expansions:

`error: too many initializers for ‘std::array<bgfx::TextureHandle, 2>’`

No actual newly linked native named target; no CTest executed. Result is a build failure, not a passing or failing runtime stereo test. No change made to frozen source, threshold or fixture. Fix requires a separately identified source candidate. Previous b4dcc 13 actual live artifacts and eight retained 4b8c coordinator artifacts rehashed exact; previously retired authorized CPU3 paths remain absent, full durable representations available. Source worktree clean.

## Planned selection (not executed)

The eleven selected tests, none executed at this pin:
- `fate_native_eye_overlay_profile`.
- `fate_native_npr_overlay_order`.
- `fate_native_npr_pass_schedule`.
- `fate_native_vulkan_actor_pair_occlusion`.
- `fate_native_vulkan_character_occluder_depth`.
- `fate_native_vulkan_eye_overlay_order`.
- `fate_native_vulkan_owned_pair_stereo`.
- `fate_native_vulkan_stereo_same_frame`.
- `fate_native_vulkan_trio_mono_diagnostic`.
- `fate_native_vulkan_window_tagged_view_ownership`.
- `fate_native_vulkan_window_view_ownership`.

## Exact actual evidence

- Configure receipt SHA-256: `21de87ff16e3279bb50423ef28856993fecee891b00edcdc6febbe96d3210f0d`.
- Configure runner SHA-256: `03bc18ef25f4659eca3ce679c6c87a526385c4ec6120eac5c43b5a3d65c0c154`.
- Actual failed build log SHA-256: `2dd0fcc498d8550ec74e3826fad207bb5aa2869717b8691c6b29f28194a8e6f3`.
- Failed phase receipt SHA-256: `b41fe43418309d30313de093cd65919700fe4b84b5910ab3a8ae3e25c023222c`.
- Post-failure preservation receipt SHA-256: `f93add2a5a6be5ec48e2e92474b2525df7201d6ed01131a622c3da469bb353b2`.
- Actual build low-water workspace 2,358,505,472, tmp 447,025,152 bytes: both guards passed, not a disk stop.
- Exact old 205-member/62-required representation verified postbuild; whole six fixtures unchanged.

No fresh stereo runtime, hardware, art or product admission; no claim about new scheduling source.
