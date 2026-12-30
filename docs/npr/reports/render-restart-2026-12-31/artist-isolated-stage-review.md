# Native artist isolated NPR stage inspection

The F10 ordinary 3D comparison deliberately disables a broad combined
presentation, not a single production-stage feature. The existing
face-layer comparison tests reveal stencil on motion sequences, and
Head360 provides the original fixed bind-pose multi-angle head
framing. Neither is a general read-only stage-by-stage artist review.

## Original renderer, frozen signed scene

```sh
fate_native_room --capture-npr-stages SIGNED_PROJECT.json NEW_DIRECTORY
```

Editor/runtime authoring executable only, offscreen Vulkan. Existing
verified Project loader and selected signed 1x Fidelity, one primary
actor with a unique verified face anchor. Reject a multi-actor scene
rather than silently omit peers from the scene; this is a bounded
static primary actor diagnostic, not actual live gameplay. Uses the
original scene geometry, default closed doors, immutable character
asset, actual bind-world neutral pose and fixed Head360 framing
0°, 45°, 180°. No timeline, animation, simulation, input or camera
easing advances. No signed files, materials or style changed. New
directory required.

For each view, capture baseline **A**, one isolated authored stage
disabled **B**, and exact restored **A** per configured stage. Each
stage leaves other authored feature selections as before. The
existing SceneRenderer and CharacterGpu paths are used; no new
shader or substitute demo. Capture the linear RGBA8 digests and
actual sRGB PNG digests, changed RGB/alpha pixel counts, maximum
8-bit linear RGB delta and inclusive changed RGB bounding box in
PNG top-left convention.

- Eye material detail; Hair material detail; Face field/detail:
  individual existing production controls (color-only, so alpha
  must be unchanged).
- Face-layer reveal: existing actual stencil/depth-gated reveal
  switch, not blanket removal of ordinary transparency.
- Actor outline: only actor outline hull/coverage skipped, using
  new non-persistent renderer review flag default true. Scene/door
  outline branch stays enabled according to the signed profile;
  exact reported scene outline state checked at disabled/restored
  submission. No global ink toggle.
- Authored camera morph: existing authored camera-dependent morph
  switch only, other camera correction retained.
- Independent actor key: disable actor-specific key so actor falls
  back to scene key (including downstream light-dependent actor
  outline thickness). Keep face key, character shadow tint and
  exposure. Does not mutate the scene's key.
- Independent Face key: only dedicated Face/Skin key and its
  optional tint disabled; independent actor key and other lighting
  retained. Color-only alpha guard.

A stage without configured control is **inactive** (no disabled
capture). A configured stage with no changed RGB/alpha samples at
this view is **unobserved**, not a failure or proof of missing
implementation. A changed stage is **observed**. A non-exact
baseline replay, scene outline-state change or unexpected alpha
change for a color-only stage is a diagnostic **failure**. No
requirement to manufacture a changed pixel when actual authored
style/material does not support a visible effect at that view.
No claim of artistic quality or general rendered-pixel semantic
segmentation; the bounding box is a useful human review guide.

The completion receipt `npr-stage-review.json` records exact scene,
Recipe, character, material, identity and Fidelity digests, bind
matrix digest, camera framing, baseline/disabled/restored actual
files, active/observed counts and per-case status. Its scope is
static native technical art review, not animation, physics, GPU
performance, platform or product/art sign-off.

## Source/CPU proof and actual native gate

Focused actual C++20 RGBA comparison test passed: exact inclusive
coordinate bounds for both raw image origins; RGB-only and alpha
changes; maximum channel delta; malformed dimensions and buffer;
inactive/unobserved/observed/failed status and required exact replay.

```sh
g++ -std=c++20 -Wall -Wextra -Wpedantic -I native/src \
  native/tests/native_npr_stage_compare_test.cpp -o /tmp/npr-stage-test
/tmp/npr-stage-test
```

Actual focused compiler syntax checks of `look_capture.cpp`,
`main.cpp`, `scene_renderer.cpp` using current integrated headers
and original native build flags all passed (preexisting u8path
deprecation warnings in main only). Python actual native verifier
compiles; no actual GPU proof is inferred from source/CPU checks.

The shipping player boundary regression includes the new authoring
CLI and must reject it. Opt-in actual software Vulkan test on an
existing signed original single-actor fixture (output outside source
closure) checks all PNG hashes, framing/digests, A replay, status,
full input directory bytes unchanged and collision with existing
output refused:

```sh
python native/tests/native_npr_stage_review_test.py \
  FATE_NATIVE_ROOM SIGNED_ORIGINAL_PROJECT.json NEW_DIRECTORY \
  --require-observed actor-outline independent-actor-key
```

For another selected signed style, explicitly choose only that
style in a separate review Project; do not change the original
production Project to make a diagnostic stage visible. Authoring
scene defaults remain unchanged. Actual integrated native GPU AND
shipping boundary evidence pending the coordinated build queue.

Ordinary CMake CPU regression `fate_native_npr_stage_compare` is
registered unconditionally. Optional actual native Vulkan positive
fixture via `FATE_NATIVE_NPR_STAGE_PROJECT`; optional valid signed
multi-actor/non-1x rejection fixture via
`FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT`; optional list
`FATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED` can pin stages deliberately
visible in that specific fixture. CTest's temporary output is separate
from the input closure and is safe to rerun. Incorrect stage-scope
fixture requires preflight rejection and no output directory.

The existing real native scene viewport test also now explicitly
renders the known visible door with scene outline off and on
(positive ink sensitivity), then isolates actor-outline review off
and verifies the entire scene image exactly unchanged with scene
outline still enabled; exact restoration follows. This adds real
GPU pixel evidence to the separate actor-only state guard rather
than merely asserting a boolean. Actual integrated execution pending.

Independent shadow-state invariant additionally records baseline actual
static/actor shadow cache build counters and active flags, requires
those exact values unchanged for every disabled/restored stage.
The world directional shadows/cast pose must not be rebuilt or
silently disabled by a purely presentation-local artist switch.
This is independent of exact A replay and scene outline state,
not proof that a third-party asset is visually accepted.
