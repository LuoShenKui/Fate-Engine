# Generic DCC authored motion handoff — source-only draft

One additive CLI for an artist's actual Blender quaternion Action on an exact
independently reviewed neutral generic deformation asset. Existing original
humanoid key-pose Studio and neutral rig handoff remain unchanged. This
does NOT generate character art, retarget motion, bake a control rig,
strip unsupported channels, sign a Project, or claim actual animal
locomotion/IK/physics. Artist retains the native editable action .blend.

The exact neutral source/plan/stage receipt/actual GLB are pinned and
independently revalidated using fate_artist_generic_rig_handoff
(H.capture/verify_export). A separate source .blend, saved at an explicit
authored key, owns one active action on that exact deform rig. A motion plan:

- schema fate.artist.generic-motion.v1
- group_id: one existing reviewed semantic group ID; optional group topology
  may fork (wing rays), no assumption of two human hands/feet.
- track_ids: explicit unique stable bone IDs from this group only.
- action: exact actual active Blender Action name.
- fps: integer source frame rate, actual scene fps_base=1.
- frames: strictly increasing explicit integer frames, scene start/end exact,
  2..240 keys, native float32 duration <=120 seconds.

Each selected bone requires actual all four quaternion component FCurves
(wxyz Blender storage), identical authored integer key frames, linear
component interpolation, constant extrapolation, finite unit q,
continuous shortest sign with nonambiguous positive dot, loop terminal
exactly equals first normalized quaternion. No Euler, translations/scales,
nonselected curves, FCurve modifiers/mute, NLA/drivers, unresolved
pose/object/data constraints, active blending or arbitrary action slots.
Static unselected pose must be neutral at actual samples. Loaded observable
unkeyed pose differences are refused; this does not inspect unsaved GUI
work lost before opening the file. No automatic cleanup of a real authoring
rig or control bake.

Native JSON is v1 signed-format *unsigned candidate*, with absolute
local rotation xyzw keys in seconds, not Blender's pose basis delta:
child GLB rest local = parent bone rest inverse × child bone rest; root
rest local uses Blender→glTF basis C used by actual neutral export
(x,y,z)→(x,z,-y). Compute native rest-q × actual authored basis-q,
sign-continuous, normalized. Preserve explicit authored key clock; do not
silently replace Blender LINEAR quaternion component curves with slerp.
No translations/scales approximated. Actual key and every consecutive
key midpoint require real Blender evaluated bone pose, rigid local/world
matrices and rest T/S. Independently calculate scalar quaternion normalized
lerp of emitted native float32 keys and forward-kinematic local/world
matrices using actual exported GLB node hierarchy; compare actual Blender
basis/local/world to it at EPS_REST=2e-5 matrix component bound.
Explicit identity for unselected basis, zero location and unit scale.
This is a sampled source proof with strict linear-channel contract, not
native runtime precision, continuous mesh collision or artistic approval.

After sampling, only the private unsaved loaded process clears the Action
and resets deform pose bases; the exact neutral source witness/actual GLB
re-derived using existing neutral helper must equal pinned original.
This ensures unchanged actual bones/rest/mesh/named weights/morph/semantic
groups; never save that neutralized review state over artist work. All
source files and prior stage bytes rehashed at completion. Cold review
reopens actual base and action files, rederives identical unsigned motion
JSON and receipt bytes. Quiescent exact inputs only, no simultaneous edits.

CLI:
    blender -b -t 1 --disable-autoexec --python-exit-code 1       --python native/authoring/character/fate_artist_generic_motion_handoff.py --       stage BASE_BLEND BASE_SHA BASE_PLAN PLAN_SHA NEUTRAL_STAGE STAGE_RECEIPT_SHA       ACTION_BLEND ACTION_SHA MOTION_PLAN MOTION_PLAN_SHA FRESH_OUTPUT
    blender -b -t 1 --disable-autoexec --python-exit-code 1       --python native/authoring/character/fate_artist_generic_motion_handoff.py --       cold BASE_BLEND BASE_SHA BASE_PLAN PLAN_SHA NEUTRAL_STAGE STAGE_RECEIPT_SHA       ACTION_BLEND ACTION_SHA MOTION_PLAN MOTION_PLAN_SHA MOTION_STAGE MOTION_RECEIPT_SHA NEW_COLD.json

Actual fixture instructions (pending Blender validation):
    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1       --python native/tests/test_artist_generic_motion_handoff.py --       native/authoring/character native/authoring/character create EXACT_NEUTRAL_DIR FRESH_OUT
    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1       --python native/tests/test_artist_generic_motion_handoff.py --       native/authoring/character native/authoring/character cold EXACT_NEUTRAL_DIR FRESH_OUT

Uses the exact verified actual3 neutral technical fixture:
editable .blend 34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997,
plan 18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513,
actual neutral GLB f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8,
stage b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b.
Requires that exact local folder (not committed editable binary).
Fixture creates 3 real separate Blender Action copies with actual
keyframe_insert: one arm root/tip, one tail three-link branch, one forked
wing root/two independent ray bones; 12fps frames 1,4,7,10,13, five authored
keys and four midpoints per action, each endpoint loop. Test planned 27
source pose samples and 17 actual negatives (stale hash/group/duplicate,
translation/Euler/partial q/nonlinear/time/sign/loop/outside-channel,
constraint/driver/NLA, actual observable in-process unkeyed pose edit on
the loaded fixture (not a saved/reopened dirty-source or unsaved UI test),
altered actual neutral morph/weight).
Proof rest/mesh and source unchanged; no native/artist claim.
Source prepared, actual Blender/native execution **pending**.
