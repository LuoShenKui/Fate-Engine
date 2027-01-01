# Private midface guide-only recovery

This is a new guide-only authoring file, **not** recovery of the lost original
calibrated Blender workfile, comparator model, image registration or user
reference. The operator supplies an exact previously reviewed local guide
JSON and SHA256. The earlier guide positions are maintained in their stated
world-millimetre coordinate frame, with explicit source metadata and limitations.
No input image or old Blender file is loaded. Public source/tests contain no
private user coordinates or image data.

Pure schema validation verifies 12 semantic paths, 72 finite explicit stations,
order, side, shared canthi, mirror, named roles, source provenance pin syntax
and historical observation arithmetic. The original private images and
registration cannot be authenticated by this new tool; no historical projection
fit, anatomy approval or original camera recovery is claimed.

From factory startup, create a new scene of 12 editable open Bezier curves
(initial VECTOR handles preserve the station path, not automatic sculpt
tangents) and three **new reconstructed orthographic** inspection cameras.
Camera basis is original declared +X right, −Y forward, +Z up; yaw 0/45/90
around the historical menton/hair-crown frame, framing derived from those
anchor values. These are not the former registered cameras. No reference
images, mesh datablocks, bevel/extrusion, generated surface, deform rig,
production source stage frame, or source asset is created. Curves are
visible, editable, hidden to renders, and marked non-stageable Studio
helpers. No Auto Pack or image dependency. The new guide-only file is private
and must never be included in public Git. Source JSON remains unchanged.

## Technical stage and cold

Use fresh output directory; run in an isolated background Blender:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python prepare_private_midface_guide_only.py -- stage PRIVATE_GUIDE_JSON EXACT_SHA NEW_PRIVATE_DIR

Output: Fate-private-midface-guide-only.blend and private-receipt.json.
Independent cold reopen:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python prepare_private_midface_guide_only.py -- cold PRIVATE_GUIDE_JSON EXACT_SHA EXISTING_DIR RECEIPT_SHA NEW_COLD_JSON

Re-verify unchanged source/new file bytes, actual 12 open editable curves/72
station positions, all three camera transforms, viewport visibility, no mesh
or image/Auto Pack, no source-stage frame and explicit art-unaccepted status.
Only public aggregate sanitized evidence is suitable for Git. This is not
a rendered character screenshot, an accepted sculpt or production art.

Pure synthetic schema test (no Blender/private reference) verifies one
positive and thirteen negative cases:

    PYTHONDONTWRITEBYTECODE=1 python native/tests/test_private_midface_guide_only_schema.py

Next milestone: artist uses these guides as editable construction references
while authoring an independent coherent head/neck midface and broad orbit-to-
cheek primary surface; guide lines are not the skin or a target fit algorithm.
Actual neutral frontal, quarter, profile and rear clay review and a user
visual acceptance are separate. No procedural primitive substitution.
