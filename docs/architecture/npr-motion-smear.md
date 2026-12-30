# NPR-03 motion smear: action and presentation boundary

The engine-side gate accepts an explicit action event and two distinct
published samples of an actor or an authored attachment in world metres. It
does not accept camera position, camera velocity or unpresented intermediate
skeletons as input. Sample times are monotonic within a scene. A valid action
profile supplies duration, minimum motion speed, shutter length, displacement
cap and teleport cut-off; an invalid author edit leaves the last valid cue
intact. A scene/camera cut clears profile history (ordinary camera movement
does not). A runtime teleport cancels the cue instead of drawing an arc across
the scene. With no new presentation pose, the gate emits no new motion vector.

This source slice is a native gate and unit test, **not a rendered effect**.
Next wire a signed authored action event and rig attachment to pose exposure;
retain previous/current displayed root + pose for GPU skinning, derive a
view-projected extension using the current camera only, and submit one expanded
silhouette path with depth/occlusion bounds. Test same move with effect off/on,
static actor plus orbit, held poses, cut/teleport and reset. Keep an explicit
artist-authored smear override. The demo stub must not be the sole consumer.

The pose attachment adapter resolves a unique authored node and transforms its
local offset by the published glTF bone matrix and the actor model matrix in
that order. Camera matrices and camera-dependent correctives are not valid
inputs: with a fixed actor root, fast limb animation can generate motion;
orbiting a still actor cannot. Unknown/ambiguous targets, incompatible pose
sizes and malformed matrices fail closed. The adapter does not yet wire
action events or submit any visual geometry.

The exposure adapter pairs the resulting world-space tail with its origin.
Repeated draws or duplicate presentation timestamps never resample it; it
expires with the action or when pose history is too old. A cut, rollback,
scene reload, or unavailable attachment invalidates the retained sample.
This is the input contract for a future native effects pass, not a rendered
effect on its own.

The native scene renderer now has a separate, opt-in graphic streak pass. The
vertex shader tapers a world-space sweep supplied by the presentation
adapter; the camera only supplies its facing plane. It is depth-tested
against the opaque scene and actor and never writes to depth or stencil.
The native GPU fixture injects a checked pose publication, not a gameplay
action: the event producer and editor authoring still need integration.

Native Play and standalone can now opt in on a **scene-bound** clip with
`character.clip_smear`. It names a unique rig node and offset, a phase strictly
inside the initial clip duration, a bounded duration, speed floor, shutter,
stretch cap and teleport cutoff. Only entering the marker's time once per
loop authorizes the effect. Pauses do not re-arm it, and delayed frames do not
replay expired cues. The current implementation does not map player
sprint/slash commands yet.

Under the native editor's Character motion preview, Smear action marker
offers pickable unique node names, time and duration, with offset, speed,
stretch and shutter controls under tuning. Save/Remove uses the same
verified, atomic Project descriptor transaction as other motion settings.
Play runs the saved marker; editing the slider does not change or export an
unsaved descriptor.

A player-bound locomotion character may opt in to a short sprint via
`character.sprint`. A Shift press with a grounded, moving player schedules
one bounded burst on the 60 Hz Jolt path. The existing standstill and jump
behavior is unchanged outside the burst. Rejected inputs, going airborne,
stopping, or loading a checkpoint do not replay the input later.
Optional `sprint.smear` uses the body/limb attachment only when a physics
tick actually started a sprint, not merely when the Shift key was pressed.
The Jolt test checks full and half-sized display advances, exact burst
duration and no movement after release. Full player animation and editor
authoring for this new sprint profile remain separate acceptance gates.

The opt-in native sprint fixture pushes a non-repeat Shift event through
SDL, then a repeat event after the cooldown, while running the original
player collision, motion, camera and Vulkan path. It checks exactly one
accepted burst and one cue, a drawable effect that subsequently expires,
and held effect samples in the 12 Hz variant. It also compares the full
continuous/12 Hz movement and camera traces. This is an automated SDL queue
and render-path gate, not a physical keyboard, sprint-specific authored
pose, or final visual acceptance. The software Vulkan variant now also takes
three captures at a fixed sprint pose and camera: on, off, on. It requires
nonzero RGB differences against off and exact recovery when re-enabled.
The original Shino diagnostic walk fixture changes 27 pixels in both
continuous and 12 Hz modes; this is not the final sprint choreography.

Player-bound rigs with authored locomotion expose Player sprint in the
native Character motion preview. The panel controls fixed-step burst
length, cooldown and speed, and optionally authors a bone-bound smear
with independent timing and shape. Save and Remove use the verified
descriptor transaction; Play reads the saved Project while assets and the
Recipe stay read-only. A headless transaction gate covers bad timing,
missing bones, a refused renderer preflight, a stale editor, cold reopen,
removing just the effect, and removing the sprint profile itself.

## Optional authored sprint pose

`character.sprint.motion` is an optional Project-relative native motion
binding (`path` plus `sha256`). The native loader and independent bundle
stager use the same verified motion dependency pathway as ordinary
locomotion. Saving burst or Smear tuning preserves the binding; removing
the sprint removes its dependency. Existing projects without a sprint motion
keep the legacy locomotion blend and rendering.

Selection uses the last applied fixed Jolt step, not Shift or measured
speed. Airborne takes precedence. The grounded sprint selects a fourth Ozz
layer, restarts on entry, and holds its terminal pose if the burst outlasts
the clip. Simulation movement and the animation publication clock are
unchanged; a burst shorter than one selected exposure is not guaranteed
to have a separate visible drawing. A dedicated production clip, editor
asset picker, and rendered sweep remain needed for visual acceptance.

### Optional native sprint ribbon

A player-bound sprint can author a separate world-space strip without changing
the existing smear. The `character.sprint.ribbon` descriptor is optional;
older projects keep identical behavior. Example for a rig with a right-hand
node (choose two authored offsets appropriate for the prop):

```json
{
  "base": {"node": "J_Bip_R_Hand", "offset_meters": [0, 0, 0]},
  "tip": {"node": "J_Bip_R_Hand", "offset_meters": [0, 0.35, 0]},
  "duration_seconds": 0.25,
  "lifetime_seconds": 0.2,
  "teleport_meters": 1.0
}
```

Only an accepted physics sprint opens the window. The strip uses the same
published skeletal pose and actor transform as smear, including resolved
secondary motion. Held frames do not add samples; checkpoints clear the
strip. Sprint tuning preserves this field. The NPR color pass draws a
double-sided translucent ribbon after opaque depth, with no depth or stencil
writes. The previous smear remains independent; neither scene depth-only
nor the non-NPR view draws the ribbon. There is no dedicated ribbon authoring
widget. The `fate_native_vulkan_sprint_ribbon` regression uses the original
character and checks fixed-camera A/B, exact replay, front-wall occlusion,
fade while holding the same geometry, and exact reset.

### Actor exposure contract for non-emissive motion marks

Smear and ribbon are motion marks attached to the primary actor, not light
sources. Each native draw binds the *current* actor linear exposure
(same state as the body, eye, hair and outer ink), and multiplies the
fragment RGB after the authored pigment. Coverage/alpha, geometry, depth
test, stencil and held-history behavior are unchanged. The signed default
`[1,1,1]` preserves the previous daylight appearance; total-dark `[0,0,0]`
cannot add coloured pixels to black; mixed RGB grades suppress the matching
channels. Updating a mood must immediately grade a still-held effect.
The native fixed A/B Vulkan smear and ribbon tests now also use a test-only
dark environment and white, zero and red-only actor exposure. Positive
controls must visibly brighten red and blue, zeroed channels must never
brighten, and day off/on readbacks must be restored exactly. A test-only
mood is coverage evidence, not a claim of artist-approved action staging.
