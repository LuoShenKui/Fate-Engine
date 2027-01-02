# Explicit measured static inspection serialization (source only)

No actual source asset or mask in Git. The DCC measurement helper reads
an already independently pinned local authorized source with actual
three named mesh owners, source material/image provenance reviewed
separately. Caller temporarily evaluates body Multires L2, retains
the exact source hash and restores the original state before publication.
No source opener/saver or automatic mask. First independent measurement
of full actual L2 oriented triangle world positions, corner normals
(inverse transpose), UV and source vertex IDs produces a digest.
An explicit artist-approved sorted L2 triangle mask must bind that
digest and source file hash. No bounding-plane guess or inferred crop.
Only selected connected skin triangles and both complete independent
eye surfaces are measured. Original packed eye PNG bytes and explicit
reviewed opaque skin PNG must be supplied; no atlas regeneration.

The portable serializer consumes that actual measured witness and
explicit mask, and validates exact role, selection, connectivity,
triangle indices, finite geometry, unit normals and exact PNG SHA/
header/chunk CRC. PNG codec/pixel validation remains native actual
acceptance, not a claim from metadata. Identity mesh nodes bake
world Blender→native Y-up (x,z,-y), UV V flip, and reverse winding
once if actual source transform has negative determinant. Vertex key
includes actual source vertex ID, position, normal and UV; seams
remain split, no arbitrary welding or normal regeneration. Repeated source vertex ID must have one identical measured float32 position; loop normals and UV may differ. Connectivity uses linear star edges and aggregate index budget before graph allocation. Exact three
opaque materials/embedded PNGs, no rig or extensions. Native strict
decoder budgets respected. No signing, Project or renderer admission.

Pure abstract fixture tests (source only) verify seam split, mirrored
corner position, role schema and bad PNG/duplicate pigments, invalid
geometry/normals or mismatched source mask. No human data or artist
acceptance. Future actual test must separately pin exact source,
mask, material receipt and each PNG, independently compare every raw
GLB indexed oriented corner and texture bytes to actual measured
source, then actual NativeStaticCharacterInspection decoder compare
positions/normals/UV/index/material roles; old skinned loader refuses.
No native/Blender execution in this source patch.
