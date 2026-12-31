# Actual2 Blender technical pass; one incorrect fixture metadata field

This is the unchanged historical actual2 neutral generic rig export test
after optional importer bone display helper was disabled. Create exited 0;
17 actual negative cases correctly refused; independently reopened cold
test exited 0. Actual exported GLB 20 nodes, 18 deform bones, 54 vertices,
18 oriented triangles, named weights and actual TailAccent position morph,
no excluded control mesh. Neutral source and GLB unchanged. UV0 absent;
no positive UV coverage, no runtime pose, loader, Cook or art acceptance.

**Important:** the historical fixture-preparation.json and embedded copy
in actual-test-receipt.json contain incorrect actual_imported_skin_objects=64.
The actual fixture asserted one imported mesh and one imported armature.
A local variable was then reassigned to the 64-character plan SHA before
logging len(ms). This did not change the rig/mesh or actual stage proof.
Raw receipt copies not modified. The subsequent cold test at that time
re-derived the stage proof but did not independently validate this fixture
preparation count. A corrected test adds explicit count and cold fixture
preparation record assertions. Its fresh actual rerun is not yet performed.
Do not promote this historical metadata field as accepted, or infer 64 meshes.

Sanitized logs omit local absolute paths only; raw log hashes are in the
annotated report and raw logs retained separately. The technical fixture
contains no user reference/character. Actual editable .blend and exported
GLB binary are independently retained with hashes, not embedded in this
source-only report archive. No automatic signing.
