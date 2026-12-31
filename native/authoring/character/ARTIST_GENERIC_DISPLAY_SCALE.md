# Generic artist display branch squash/stretch: component draft only

This opt-in review tool uses the existing NativeArtPoseScale component math.
It does **not** modify that component, NativeCharacterMotion, the rotation-only
motion v1 JSON, Project admission, Jolt, or the production character.

Current native_project.cpp requires player-bound locomotion/WalkSupport and
physical Jolt garment contacts for presentation_art_pose_scale; it explicitly
limits node names to J_Bip_L/R_LowerArm and J_Bip_L/R_Hand. Native_session.cpp
applies it only to guarded moving-player displayed exposures. Therefore this
generic wing example is **not an admissible Project**. Its draft has the
component track field shape, for a future explicit native component-only
Bind/Apply numerical proof with a guard callback. No generic runtime support
or physics acceptance is claimed.

## Author

Start with an exact previously reviewed neutral deform rig and its rotation-
only Action copy. Save a separate working copy. Choose one non-root deform
branch in the existing semantic group/track plan, protect any other relevant
bones explicitly. One track cannot overlap any other track. This stage
supports one only, positive scales from .75 to 1.25, the same integer clock
and actual LINEAR XYZ scale FCurves at all existing rotation keys. Keep root
scale unity at each loop endpoint. Inherit Scale must already be FULL on
every branch bone in the original and new source; no rig setting is changed.
Nothing may translate, shear locally, deform another branch, add physics/
drivers/constraints, or silently override rotation.

Example exact display-plan JSON:

    {"schema":"fate.artist.generic-display-scale.v1",
     "root_id":"b:WingA",
     "protected_bone_ids":["b:Chassis","b:TailPivot"],
     "physics":"none"}

Use actual Blender Pose Mode to author local scale on that bone. Preserve
your separate source copy. The CLI verifies actual old Action/neutral
receipts, opens the exact original rotation-only Action and new scale Action,
collects all actual keys and midpoints, and compares every bone matrix to
the independent component formula W diag(scale) inverse(W) on the affected
branch (including descendants and pivot), every actual skin vertex to
original weights and inverse bind, exact unaffected branches/vertices, and
loop endpoints. Positive affine *world* matrices at rotated descendants are
a normal consequence of inherited nonuniform scale, not grounds to silently
modify Blender. Local shear/unsupported T/S remains rejected. Actual
component use would still need its native source/candidate guard.

In the isolated unsaved scale source, remove only the reviewed scale curves
and require the existing unchanged M.review_loaded rotation/neutral proof
to exactly reproduce the prior canonical motion JSON and measured witness
fields. No source file is saved by the reviewer. Verify all input hashes at
end. The output component_track_draft has fields node/interpolation/keys
(normalized phase, XYZ), but is expressly not a signed native profile; the
existing player-only Project rejects this generic wing.

## Review and cold

Use fresh output path and exact input hashes:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python fate_artist_generic_display_scale.py -- review \
      NEUTRAL_BLEND NEUTRAL_SHA NEUTRAL_PLAN PLAN_SHA NEUTRAL_STAGE RECEIPT_SHA \
      BAKED_BLEND BAKED_SHA MOTION_PLAN MOTION_PLAN_SHA UNSIGNED_DIR MOTION_RECEIPT_SHA \
      SCALED_SOURCE SCALED_SHA DISPLAY_PLAN DISPLAY_PLAN_SHA NEW_RECEIPT

Cold: replace review with cold, pass existing receipt and its exact SHA, then
fresh NEW_JSON. All witness rows are explicit actual Blender numeric evidence;
scope keys/midpoints only, no continuous or runtime-exposure-hold claim.

## Actual fixture plan, not yet executed

Test uses exact actual generic neutral and prior WingA control-baked Action
(18 deform bones, 54 skin verts), adds separate local scale keys for WingA with
two rotated descendants (nonuniform and changing scale), nine reviewed
samples, expected actual descendant world affine, protected siblings and
all actual source skin vertices. No original files changed. Seventeen
planned actual negatives include root/protected/physics, non-FULL child,
scale limits and negative, nonlinear/mismatched/missing scale channels,
extra child scale/translation/constraint, nonneutral endpoint, changed
underlying rotation, stale source and plan. Separate cold exact review.

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python native/tests/test_artist_generic_display_scale.py -- \
      ADDITIVE_MODULE_DIR CANONICAL_MODULE_DIR create EXACT_NEUTRAL_DIR EXACT_WING_BAKE_DIR NEW_OUTPUT_DIR

Repeat independently with cold against existing output. Component/native test,
admission, artistic and production acceptance are explicitly separate.
