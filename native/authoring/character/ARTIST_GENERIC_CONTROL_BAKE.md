# Generic artist control-to-deform Action bake (stage1)

This is a narrow additive native authoring handoff, not an automatic control
rig or IK/retarget system. Start with an exact reviewed neutral Blender source,
plan, GLB and receipt from ARTIST_GENERIC_RIG_HANDOFF.md. Save a separate
artist-owned working copy, with one of its plan-declared excluded control
armatures as the control rig. Leave the deform rest, mesh, skin, morph, object
transforms and semantic IDs unchanged.

The first slice supports independent root nondeforming control bones,
matching the orientation of each selected deform bone in rest model space,
with one explicitly named control per deform bone in a semantic branch.
In Pose Mode, add exactly one Copy Rotation constraint to each selected
deform bone: Target the excluded controller and its explicit bone; target
Local Space, owner Local Space, Replace, X/Y/Z all enabled, no inversion,
no offset, full influence, unmuted. Nothing else may animate or constrain
the deform rig. Author one real control Action: quaternion mode, all four
components, matching LINEAR integer key clock and exact repeated loop key.
No driver, Euler, nonlinear, NLA, other constraint, translation, scale,
nonrigid, or unrelated control dependency is accepted. Controller bone length
and placement are independent of the deform skin; controller is never
exported. This is not IK, pole targets, bone translation, squash/stretch,
procedural curves, root locomotion or arbitrary constraint baking.

The control-plan JSON is explicitly:

    {"schema":"fate.artist.generic-control-bake.v1",
     "controller":"DeclaredExcludedArmature",
     "pairs":[{"deform":"NamedDeformBone","control":"NamedControlBone"}],
     "motion":{"schema":"fate.artist.generic-motion.v1",
               "group_id":"existing-semantic-group-id",
               "track_ids":["existing-stable-bone-id"],
               "action":"NamedControlAction","fps":12,"frames":[1,4,7,10,13]}}

Pairs are ordered exactly as the selected stable deform track IDs, unique on
both sides. All controller bones must be accounted for. The source action name
is also used for the new baked action.

## Actual witness and output

At keys and midpoints, Blender evaluates the actual constraints and skin.
The reviewer derives each local quaternion from the actual posed relative-parent
matrix (rest-relative rotation = inverse(rest) @ posed),
checks it against the explicitly authored control quaternion and verifies the
complete rig using independent FK. Every actual evaluated source skin vertex
is checked against original reviewed LBS/inverse binds, not just a sample of
moving joints. No T/S/shear or hidden movement is silently converted. After
evaluation, neutralize only the isolated in-memory source, and require exact
original neutral capture/export evidence. Neither the control source nor the
original neutral is saved.

For a successful source review, open the original neutral source afresh, write
a new Action copy with only the derived deform quaternion keys, not the
controller action. The existing motion wrapper independently validates and
stages its unsigned named absolute-local rotations. Every actual baked model
matrix and skin vertex is compared with the constraint-evaluated source at all
reviewed samples (including unaffected siblings). Cold separately reopens and
rechecks source, baked Action and exact motion receipt. Original source files
and all signed-stage input hashes must remain unchanged. A failure leaves any
partial output unapproved; do not admit it. No native Cook, signing or art
approval. The proof covers explicit keys and midpoints, not continuous
interpolation or runtime 12fps presentation holds.

## CLI (fresh isolated output path)

Run Blender with scripts disabled, one thread. Use the exact neutral and
control digests supplied by the operator:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python fate_artist_generic_control_bake.py -- stage \
      NEUTRAL_BLEND NEUTRAL_SHA NEUTRAL_PLAN PLAN_SHA NEUTRAL_STAGE RECEIPT_SHA \
      CONTROL_BLEND CONTROL_SHA CONTROL_PLAN CONTROL_PLAN_SHA NEW_OUTPUT_DIR

For cold, replace 'stage' with 'cold', pass the existing output directory,
its receipt SHA256 and a fresh NEW_JSON. Output is baked.blend, motion-plan.json,
unsigned/{motion.json,receipt.json} and receipt.json. The latter includes
source and baked actual model matrices/skin rows at all reviewed samples.

## Technical fixture (pending actual execution)

The test starts from the exact previously admitted synthetic generic neutral
18-bone fixture (four arms, tail, forked wings), builds three separate editable
control-source copies with genuine Blender COPY_ROTATION constraints and real
Action FCurves, and checks actual source/baked poses and skin at 27 combined
samples. Separate cold reopens all three. Twenty-five planned negatives exercise
unlisted or duplicated control ownership, missing targets, transform-space/
mix/axis/influence/constraint changes, outside branch, hidden control
constraint/driver/NLA, constant T/S, nonlinear/fractional clock, deforming
control, changed morph/weight, changed loop terminal and stale source/plan hashes. This is a program-authored technical
fixture, not professional character animation. Actual execution is separately
scheduled after source review.

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python native/tests/test_artist_generic_control_bake.py -- \
      ADDITIVE_MODULE_DIR CANONICAL_MODULE_DIR create EXACT_NEUTRAL_DIR NEW_OUTPUT_DIR

Repeat independently with 'cold' against the existing output directory.
