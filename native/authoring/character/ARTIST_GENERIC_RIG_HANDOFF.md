# Generic neutral deform rig handoff (original Fate artist workflow, draft)
Additive CLI beside Studio; does not change the original Fate_Head binding,
the existing character artist UI, original source or signed recipes.
Use one independently authored editable neutral deform-rig .blend with
explicit named semantic groups; do not use VRoid or automatically construct
a character. Believable creature art still requires actual artist work.

Stage1 supports one local identity-transform armature and one local
identity-transform mesh in armature rest space, one neutral untextured
material, one ordinary LBS armature modifier. Source rig/mesh are unique
local data, neutral Basis and one or more actual deform bones in arbitrary
rooted hierarchy. Optional shape targets are explicitly named unmasked
neutral Basis-relative POSITION deltas, generic not original expression.
Optional zero/one rendered UV0 is inspected at every triangle corner.
Normals, artist pigment, face/eye contracts, pose/collision, retargeting,
animation control baking, native loader/Cook/signing, art acceptance are
not approved. Existing signed humanoid workflows remain separate.

Explicit plan v1:
- schema: fate.artist.generic-deform-rig.v1
- rig_object, mesh_object: exact Blender object names
- bone_ids: [{"id":"b:tail","bone":"TailPivot"}, ...] for EVERY actual
  deform bone (stable source-owned unique ID; names explicit, no inference)
- semantic_groups: [{"id":"tail","kind":"tail","root":"b:tail",
  "bones":["b:tail","b:tip"]}, ...] optional; each has a connected actual
  parent tree with explicit root; forked branches allowed; groups disjoint
  in this first draft, no automatic locomotion/IK semantics.
- shape_targets: ordered list of explicit actual generic morph names.
- excluded_control_objects: exact names of separate source control armatures.
  These are not selected for export. A constrained rig, nondeform/control
  ancestor, action/driver, B-bone, DQ/envelope/masked weight deformation or
  other unreviewed modifier is refused. Artist must create a separately
  reviewed neutral deform-only source; this tool never bakes or deletes
  control bones. No "export_def_bones" guess or silently truncated weights.

Inputs must be exact quiescent local .blend and plan JSON SHA256; no concurrent source writers. In isolated
background Blender the stage checks actual rig rest/parents, finite
rigid transforms, neutral pose, named normalized <=4 positive weights,
actual triangles/morph rows and optional UV0, then invokes the installed
Blender exporter with selection-only/rest/Y-up/neutral settings, no
animations/leaf bones/extras/texture dependencies. It opens neither a
user reference image nor a production template. A new output directory
is required; a failed export retains diagnostics/output as unapproved,
no pass receipt. Source file, plan, actual emitted GLB digest, and in-memory geometry
snapshot are all rechecked before any pass receipt.

Independent verification parses actual embedded GLB, validates scene
closure, at most 1024 total nodes (current Ozz scope), exact source bone
names/parent edges/skin palette (no exporter index identity assumption),
global rest C @ Blender bone matrix_local and inverse bind, C maps
(x,y,z)->(x,z,-y), explicit identity rig/mesh frame. It rejects unexpected
nodes (including control/neutral bones), unsupported extensions, stale
rest/skin mappings, invalid indices and ANY extra JOINTS_/WEIGHTS_/TEXCOORD_ stream suffix (only exact suffix 0 within declared profile). Exact
oriented triangle corner geometry/optional UV matches the independently
captured Blender source, exporter vertex splits/reordering are allowed
only with corresponding triangles, full named normalized weights
(tolerance 2e-6) and morph position deltas (2e-6 m). Rest/inverse binds
2e-5 matrix component tolerance. No inferred matching or silent fallbacks.
Zero weight slots can legally contain any valid palette index; all slots
are range checked, nonzero named ownership exact. The output proof is tied
to source witness SHA and exact GLB digest. Missing features remain
unapproved.

CLI actual invocation (after build resource release, source QA):
    blender -b -t 1 --disable-autoexec --python-exit-code 1       --python native/authoring/character/fate_artist_generic_rig_handoff.py --       stage SOURCE.blend SOURCE_SHA PLAN.json PLAN_SHA FRESH_DIR
    blender -b -t 1 --disable-autoexec --python-exit-code 1       --python native/authoring/character/fate_artist_generic_rig_handoff.py --       cold SOURCE.blend SOURCE_SHA PLAN.json PLAN_SHA STAGE_DIR RECEIPT_SHA NEW_COLD.json

Actual technical test (pending Blender execution):
    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1       --python native/tests/test_artist_generic_rig_handoff.py --       native/authoring/character native/authoring/character create NONHUMAN.glb FRESH_TEST_DIR
    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1       --python native/tests/test_artist_generic_rig_handoff.py --       native/authoring/character native/authoring/character cold NONHUMAN.glb FRESH_TEST_DIR

Uses exact original nonhuman technical fixture GLB
4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a
from the generic nonhuman CPU probe (19 glTF nodes, 18 deform bones,
four arms, tail and two forked wing branches). Imported Blender neutral
copy deliberately removes imported animation actions and restores neutral
pose; preparation records old action list and exact original GLB hash,
keeps importer-produced editable source. No assumption that imported
Blender rest orientation equals original GLB axis/bone basis; export
verified against the ACTUAL new source. A separate explicit synthetic
control rig is excluded. Invalid imported neutral fit refuses, not
auto-fixed. Negative tests source IDs/group ownership/control/constraint/
nondeform/weight/hash, and actual emitted GLB altered palette/parent/
inverse-bind/weight/morph/control leakage, extra JOINTS_2/WEIGHTS_2, and
a real complete TEXCOORD_2 float stream. Independent cold reopen
re-derives exact original source and export witness, rehashes plan/GLB/
receipt/source before success. No source or actual
native execution yet; no claim this prepared source is tested.

Reusable canonical source helper preflight_original_dcc_glb.py SHA
3b1c70d82f571118a9ca36bc2db95cbf10c9b5a051510da73e890c5fa30313bd
(embedded GLB and accessor parser). Art-owned ID/group witness does not
claim runtime capability mapping or permission to sign.

### Actual first import failure and precise fixture-only correction
Blender 4.3.2 first create run failed before saving/exporting because the
stock BLENDER bone heuristic populated an additional hidden display mesh.
Raw first log SHA256
6d35d3fc8b970a3f6ade6ea1f3d23b058966d81abdd991c023b177bce80da197.
Independent actual same-GLB import inventory (no save, source unchanged),
raw log SHA256
3472e37d894c1e175a137c1daf21cb8a915513adc45d813af5f4432d5960b,
confirmed exactly one editable 18-bone Armature, one actual TechnicalMesh
(54 vertices, 18 triangles, actual Armature modifier and 18 named weights),
both identity world transforms, plus unselected non-skinned Icosphere
(42 vertices, 80 polygons, no armature modifier or vertex groups) in
glTF_not_exported collection with viewport/render hidden. All 18 pose
bones use that Icosphere solely as a custom display shape; seven original
motion actions present. Installed Blender importer code explicitly supports
disabling this optional custom bone shape. The new technical fixture sets
disable_bone_shape=True, verifies no remaining custom_shape references and
retains actual one-rig/one-mesh assertion. This is not a production
validator change or art/source mesh modification. No user asset, rest
transform, weight, shape or animation data changed by this setting; other
explicit neutral-copy preparation remains as documented. Corrected actual
rerun pending.

### Actual corrected export and cold proof; preparation metadata correction
Actual create2 and independent cold process both EXIT0 after display-helper
exclusion: 18 deform bones, 7 explicit connected semantic groups,
20 actual exported nodes (armature + mesh + deform bones), 54 vertices,
18 triangles, actual TailAccent position morph, all 17 actual negatives,
no UV0/animation/pigment/production signing. Actual source/plan/GLB and
stage proof re-derived exactly cold. Source remained immutable.
However the historical create2 fixture-only preparation record contains
**incorrect actual_imported_skin_objects=64**. The fixture strictly
asserted exactly one skin mesh before saving, but variable ms was
later reassigned to the 64-character plan SHA before logging len(ms).
This is diagnostic metadata shadowing, not an extra 63 exported meshes
or a weakened source gate. Historical raw preparation and full test
receipts are retained unchanged and explicitly labeled. Corrected
fixture uses separate meshes and plan_sha variables and requires the
actual count equals 1 both before saving the preparation record and in
the independently reopened cold test; the raw preparation file must
match the embedded receipt. No validator, source mesh, rig, thresholds,
geometry, export settings or biological art changes. Fresh actual
rerun pending; actual2 does not establish corrected preparation metadata.
