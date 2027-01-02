# Explicit editable generic multisurface deform-rig handoff V2

Separate local review-only authoring seam. V1 single-mesh plan and native
loader/admission are unchanged. This tool is not a generator, auto-rig,
retargeter, shape baker, exporter replacement or signer. A user provides
a trusted saved editable local Blender stage-source and an explicit
canonical plan, with independent exact file digests. No original source
save, hidden copy, material substitution or automatic stage promotion.

The v2 plan schema fate.artist.generic-deform-rig.v2 has one named stable
rig (id/object), exact bone IDs and actual bone names, 2–8 independent
surface rows (id/node_id/object/role/material/allowed_bones/exclusive_bone)
and arbitrary semantic groups (id/kind/root/bones). No predetermined
humanoid type, anatomical name, left/right count or limb count. A rigid
exclusive owner requires an exact positive unit weight on every vertex
and no foreign owner may use its bone. Other owners may share explicitly
allowed deform joints. Every group is a complete actual disjoint subtree
and every declared deform joint has actual positive weight somewhere.

Initial deliberately bounded source: one local neutral identity ordinary
LBS deform rig, all actual bones explicitly deform, actual positively
weighted, no control/structural-only/constraint/driver, no shape keys,
no texture or node-material graph, no unsupported mesh attributes,
no hidden extra mesh, rig, camera or source content. Each independent
identity mesh has one actual armature modifier, one distinct neutral
opaque material (metallic 0, roughness .5, actual base color) and one
rendered UV0. Source meshes are not automatically reparented or transformed.
Actual standard source may not qualify; artist may create a deliberate
separate reviewed neutral deform-stage source, but this tool never drops
or rewrites their main file. Textured/material/morph/control and richer
rig variants require future independent review. No actual human source
is supplied by this work.

Use exact isolated Blender 4.3 command with factory/background/noautoexec,
one thread, Python exit code 2, script blender_generic_multisurface_handoff_v2.py:
stage BLEND SHA PLAN SHA FRESH_OUT, then independent cold BLEND SHA PLAN SHA
STAGE RECEIPT_SHA FRESH_OUT. Inputs must be canonical trusted quiescent
owner-local regular single-link files, not group/other writable (FD identity
pre/post checked) and distinct private output trees;
this is not a hostile concurrent filesystem sandbox.

Actual capture measures independent source bone rig matrices, source
positions, corner normals, UV0, actual four-slot positive named weights
and every oriented triangle prior to stock exporter. A separate measured witness seam-vertex to raw Blender source-index map
retains stable source identity and semantic roles, not exported index identity.
After strict raw verification, a second independent actual GLB indexed-corner
walk emits actual-export-map.json: every actual exported index resolves
to one witness seam row and one raw source vertex ID of its owner. Ambiguous
merges of distinct source IDs refuse; no postrepair. Stock ordinary GLB export only; the existing exact raw
multisurface verifier checks actual scene graph, ownership, palettes,
inverse bind, raw weight sums, corner streams and complete raw inventory.
No metadata repair, postprocessing, structural bone promotion or
normalization; preserve actual stock failure, if any. Independent cold
source recaptures the exact witness/map and raw proof, and independently rechecks
the actual exported index map. Stage receipt,
cold receipt and source/plan/GLB/map/witness digests are separate review
evidence, not a package or signing/Creator admission token.

Actual future acceptance uses separately saved editable abstract
four-owner source (mixed weighted Skin, rigid independent eyes and
arbitrary wing extension), distinct plan and ordinary tool invocation,
actual stock/raw/cold proof, separate morph/foreign-weight/control/stale
source negatives. Pure plan/tree failures and all old v1 paths unchanged.
Actual native per-owner semantics/pose/corner acceptance is a later
separate feature; no renderer, physical rig, signed Project, production
or artist-accepted mature face claimed.
