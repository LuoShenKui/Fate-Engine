# Generic multi-surface deformation admission: Stage 1 prerequisite

Source audit: 637cc038 (existing generic path, no main checkout mutation).
This is an additive original abstract fixture and future native importer probe,
not a new skinning engine, DCC export or admission API. No actual native build
or Blender execution is claimed.

## Exact source boundaries

- `native/src/native_skinned_character.cpp::DecodeCharacter` (624–641)
  decodes every skin palette against the shared node inventory; (699–724)
  visits every node with mesh AND skin and every primitive. `AppendPrimitive`
  uses the skin in its vertex-stream identity (190–198); four indexed weight
  slots are validated and normalized, and JOINTS_1/WEIGHTS_1 refused.
  `SkinPosition` (962–976) computes each world-joint times inverse-bind times
  mesh-local position. The mesh transform must not be applied again afterward.
  `CharacterGpu::Initialize/Update` (character_gpu.cpp, 311–403, 794–809)
  already iterates actual primitives and per-skin normal palettes. This is
  not yet an actual graphics proof for this fixture.
- `native/src/native_generic_rig_semantics.cpp::InspectNativeGenericRigSemantics`
  v1 explicitly requires one mesh/skin/primitive/material, identity rig/mesh
  frames, bone count + 2 equal to all nodes, one palette covering every
  declared bone, and joint-world times inverse-bind equal identity. Keep it
  exactly unchanged; v1's branch-scale and neutral morph contract is useful.
- `native/authoring/character/fate_artist_generic_rig_handoff.py::capture`
  and `verify_export` require one identity mesh parented to the rig, one
  ordinary LBS modifier, all actual bones deform, one material/primitive,
  identity owner transforms and one complete palette; the neutral standard
  Base has a body Multires stack, eyes parented to body, an authored nondeform
  structural root, and three separately owned surfaces. Do not modify the
  artist workfile merely to satisfy v1; in particular no Multires bake,
  transform rewrite, or root removal until its effect is separately verified.
- `native/src/native_eye_gaze_preview.cpp::ValidateRoleOwnership` already
  uses each primitive's actual palette and indexed vertices, validates all
  four slots, requires one primitive per explicit named eye role, exactly
  one positive owner joint and zero positive eye-joint weight on every
  other surface, and the explicit rigid gaze leaf must descend from head.
  There is no need to add name-based humanoid inference.

## First actual importer proof (source staged)

Run the generator twice in a future fresh temporary directory, then link the
C++ probe against the existing native character importer target/runtime. The
standard `native/cmake/nonhuman_rig_probe.cmake` test convention can register
a separate future CTest, independent from the v1 semantic test.

    python -B make_generic_multisurface_probe.py separate FRESH/separate.glb
    python -B make_generic_multisurface_probe.py shared FRESH/shared.glb
    native_generic_multisurface_probe FRESH/separate.glb FRESH/shared.glb

Both files are original abstract triangle fixtures, not modeled anatomy and
not sampled user data. Same explicit permuted nine-node graph, four deform
joints, structural ancestor outside all palettes, three real indexed
mesh/primitive/material owners; two layouts: distinct palette and distinct
nonidentity mesh owner world translations; shared palette and common identity
mesh-world transforms. Actual native numeric test compares all nine
positions against an independent simple world-space translation oracle,
including half-weight body vertex, exact rigid owner exclusivity, all four
slots, left-only pose movement and opposite surface unchanged. No actual
DCC, Ozz animation, GPU or art acceptance. The pose array is a direct
independent skinning oracle; later actual authored-precision Ozz is separate.

## Follow-on explicit review contract (not implemented here)

New optional v2 generic multi-surface review, not a widened v1 or signed
Project profile. Declared stable IDs with exact unique node names distinguish
structural ancestors (zero positive weights anywhere) and deform nodes
(explicit hierarchy/rig root). Semantic branches generic optional labels.
Each named surface specifies one exact node/material/primitive inventory,
allowed positive joint IDs; optional exclusive rigid joint ID has exactly
one unit positive owner on the indexed surface and zero positive support
across all other surfaces. This is generic: a mechanical hinge, wing tip,
eye globe or extra hand can use the same exclusive rule. For this first
profile require one indexed primitive per surface, no morphs, no camera
correction, no special texture/material/physics, bounded surface count
and total vertices/indices/nodes (existing limits), all finite weights,
all actual indexed vertices covered and explicit unambiguous owner mapping.
Later multi-primitive/morph review needs a separate contract.

For each actual palette validate unique declared deform nodes, valid full
parent graph and no cycle, finite rigid rest matrix, exact mesh owner bind
world from hierarchy, and narrow matrix agreement
`joint_world * inverse_bind == mesh_world` (same 2e-5 rig tolerance policy).
A reused skin is permitted only if every owner's required bind relation
holds; no forced identical palette ordering or one skin per object.
Verify all positive joint IDs per stream using its actual palette and require
full indexed surface coverage, no duplicate positive joint IDs or invalid zero slots (repeated valid zero padding is legal).
Per-vertex native rest position equals independently measured mesh-world
coordinate; actual authored small pose compares every vertex with an
independent Blender evaluated witness. Retain old exact v1 acceptance.

IMPORTANT: decoded native `SkinnedCharacter` cannot prove every raw GLB
object/mesh is admitted; decoder skips mesh-without-skin and does not retain
unused raw mesh count. It normalizes raw weight sums (within existing
0.02 importer band), so a post-decoder review does not prove raw authored
weight sums. A separate strict exact-byte DCC GLB inventory/corner witness
must verify *all* raw nodes/meshes/skins/materials/primitives, attachment,
source triangle corner correspondence, raw four-slot values and no unknown
extensions/objects (including a hidden unskinned eye) before native review.
No alternate asset or file digest inferred from a name. Compare independent
raw/decoded surface signatures and explicit approved source hash; refuse
unknown extra fields rather than promoting ordinary runtime import.

Negative acceptance before DCC use: omitted/unskinned eye; surplus unused
mesh/material/node/skin, duplicate named owner and two surfaces sharing a
joint with positive weights, wrong inverse-bind on one owner, shared skin
with unequal mesh transform, malformed zero-weight slot, structural/root
positive influence, unresolved/wrong branch, loose/unindexed vertex,
nonfinite inputs and malformed/nonneutral morph. Actual immutable source
and old v1 case remain exact after rejection.

Future real Base: operator supplies actual separately reviewed landmarks
and complete topology-constrained weights, no automatic transfer or old rig.
Use a fresh export-only normalized derivative with explicit neutral
materials for body and both globe surfaces, actual ordinary LBS and
independent Blender indexed rest/pose witnesses. Preserve original art
workfile and source closure, including Multires; if native GLB export
normalization/bake changes geometry or correspondence, refuse rather than
silently substitute. Native decoded proof, Ozz and eventual GPU checks
remain distinct from Base artistic acceptance, Creator/cloth and runtime
scene admission.
