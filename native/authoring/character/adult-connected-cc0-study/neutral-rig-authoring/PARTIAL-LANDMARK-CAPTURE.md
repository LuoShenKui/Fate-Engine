# Private partial operator anatomy evidence

Source-only, not yet tested in Blender. No human landmarks supplied.
Run explicitly in a foreground isolated factory/no-autoexec Blender:

    blender --factory-startup --disable-autoexec -t 1 --python-exit-code 2 --python fate_partial_landmark_capture.py -- capture BASE.blend BASE_SHA FRESH_PRIVATE_DIR

The tool pins the exact supported Base, copies its bytes to an exclusive
0600 workfile within the new 0700 directory, opens only that copy, and
registers a transient Fate Landmarks sidebar. Original Base never opened
for interactive editing or saved. The operator manually positions the
3D cursor at the internal pivot, selects exactly three body vertices
matching one actual oriented tessellation triangle in Edit Mode, enters
explicit barycentric weights and an explicit unit world roll axis
(default zero values are invalid), chooses a semantic role and confirms.
Capture leaves Edit Mode to validate immutable body/eye raw geometry,
UV, transforms, parents, modifier and camera state, exact actual evaluated L3 neutral body/eyes positions and connectivity digest (same witness algorithm as existing artist handoff), current exact private workfile and no-autoexec/global scene inventory. Evaluated digest is bound into every private partial revision and independently cold compared; no cross-source evaluated identity claim. It resolves the
actual triangle and surface point from the protected source and validates
the explicit pivot proximity, axis, distinct positions and perpendicular
outgoing shoulder/elbow chain roles when both captured. These are
coarse evidence guards, not anatomical correctness. No implicit mirror,
automatic centering, rig creation, weights, eye pivot or facial edit.
The operator can revise a role into a fresh exclusive JSON revision;
uncaptured roles remain explicit. No existing evidence overwritten.
Any accidental body edit invalidates capture; restart from original
private copy, never repair or change source through the tool.

Independent cold verification, no rig or save:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_partial_landmark_capture.py -- cold BASE.blend BASE_SHA PARTIAL.json PARTIAL_SHA

Cold opens exact original read-only, remeasures actual source, checks
partial schema/anchors and reports only aggregate captured/missing roles.
No coordinates should leave private workflow. A complete artist-reviewed
rig remains the separate standard neutral rig authoring contract. This
partial evidence is not accepted by its full PLAN validator or generic
nonhuman engine admission.

Future acceptance: pure abstract strict negatives; genuine foreground
selection/pivot/axis confirmation and fresh JSON revision, independent
cold recheck, changed source/triangle/invalid axis/missing confirmation/
nonperpendicular captured chain refusal, exact original preservation.
Real anatomical locations and orientation require actual artist input;
never invent coordinates to make the test pass.
