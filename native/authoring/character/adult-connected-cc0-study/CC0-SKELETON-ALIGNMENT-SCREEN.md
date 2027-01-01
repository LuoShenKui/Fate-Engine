# Standard adult neutral Base: independent anatomical-reference alignment screen

The actual official Blender Studio/community CC0 Human Base Meshes
v1.4.1 source inventory proved 407 objects, including 135 named
`GEO-skeletion.*` anatomical **meshes** (not editable deform armatures;
zero actual rig datablocks, vertex groups/positive weights). Actual
skeleton hip is a separate root, with sacral/spine/cervical/skull chain,
bilateral scapula/clavicle/humerus/radius/ulna/hand, femur/tibia/fibula/
patella/talus/foot and digit geometry. Actual upstream tibia-like
objects are literally named `GEO-skeletion.leg_tibula.L/R`; the
source screen retains that exact anomalous spelling, no inferred alias. Inventory recorded mesh counts,
parent names and modifier types, not coordinates, source scene placement,
sex, neutral pose or anatomical correspondence. Female and male actual
raw body mesh both have 10,582 vertices/10,590 faces but different exact
geometry and UV hashes. No verified matching rig, no assumed transfer.

## First tiny read-only screen (source only)

Future approved cloud Linux Blender 4.3.2 background t1:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python inspect_cc0_skeleton_alignment.py -- EXACT_OFFICIAL_BLEND EXACT_NEUTRAL_BASE_BLEND BASE_SHA

The script pins trusted exact official upstream and either independently
observed standard Base v0 container. Selectively appends the actual 135
anatomical mesh objects (including parent closure), exact female and
male control raw bodies and female anatomical globes, then exact Base
body/globes to a fresh temporary scene. No source scene modified, no
save/export/render or any auto-fit. Parent/mesh/weight/modifier and
exact raw source/Base geometry and actual UV maps of body and both eyes checked. It tests whether
the independently measured female-source-to-Base object transform is a
proper uniform similarity mapping **actual same-index female body
and both eyes** (max residual <=2e-6 m), not an inferred skull or
skeletal fit. If shared body/eye frame does not match, refuse this
prerequisite. This transformation is never applied to skeleton geometry
for registration or used to generate anchors.

All anatomical comparison takes actual appended object-world coordinates
with unaltered parent transforms, no recentering/matching/ICP/translation
by inferred joint. Raw skeleton extent ratios, root separation scalar,
AABB fraction and unsigned raw BVH surface nearest distance ratios
against actual female and male control bodies, exact named anatomical
mesh groups (pelvis, cervical/skull, bilateral shoulder, elbow, wrist,
hip, knee, ankle). These are aggregate coarse negative screens, not
geometric fit proofs. Root object origins, body bounds, raw mesh nearest
points and vertex centroids are not joint centers. Source library may
have separate display placement, and the skeleton may have a different
anatomical pose, sex or proportions; no arbitrary root-local alignment
assumption. Raw MIRROR/SUBSURF-bearing skeleton geometry is not its fully
evaluated surface; unsigned nearest distances and AABB inclusion are
not containment/contact tests. This first tool deliberately does not
evaluate source Multires or anatomical skeleton modifiers to keep
actual measurement bounded. Existing inherited raw body intersections
also preclude a skin/collision acceptance claim.

Output is path-free aggregate JSON: hashes, counts, scalar scale/error,
extent ratios, query distances summarized over complete named groups,
no vertex coordinates, landmark coordinates, individual source point
indices or images. No private body data exported. Source bytes checked
unchanged. Explicit false alignment proof, artist semantics, anchors,
weight transfer, native and artistic acceptance flags. A low distance
or AABB inclusion is never automatic positive admission; an unclear
comparison is a stop.

## Future artist-confirmed semantic correlation (not implemented)

1. If the original coordinate screen is incompatible or inconclusive,
   do not auto-correct it. Determine exact authored display frame,
   actual evaluated MIRROR/SUBSURF anatomical pieces, units, source
   neutral orientation and documented sex/pose. Compare source female
   and male as independent controls. If no same-body alignment evidence,
   use anatomical meshes as an illustration only; actual human deform
   landmarks must be newly authored on the exact candidate.
2. An anatomy-informed artist selects actual articular mesh patches AND
   corresponding body surface patches, preserving side and topology
   evidence. Pelvis/hip: sacral/pelvic frame and acetabulum/femoral
   head; shoulder: scapular glenoid/humeral head, clavicle not joint
   center; elbow: humeral trochlea and actual radius/ulna surfaces;
   wrist: actual distal radius/ulna/carpal region (merged hand-center
   may be inadequate); knee: femoral condyles/tibial plateau/patella;
   ankle: distal tibia/fibula/talus; cervical: skull/atlas and cervical
   intervertebral support. Eye pivots come from exact separately owned
   globes, not skull center or names. Each patch must have actual indexed
   face/barycentric samples, known source transform and explicit artist
   meaning. If patch geometry or semantics insufficient, leave missing,
   do not guess joint positions or local axes.
3. Only after matched actual source anatomical landmarks are confirmed:
   private operator-authored internal joint positions and axis/roll
   plan referencing exact body triangle barycentric anchors, as required
   by existing separate `neutral-rig-authoring` contract. Independently
   validate local rests, bilateral pose and actual topology-constrained
   authored weights. Do not reuse old Fate 38-bone rest or vertex
   maps, skeleton mesh origins/nearest points as automatic pivots,
   or apply anatomical symmetry as automatic visual correction.
4. Review independent neutral and one small actual Blender-authored pose,
   existing generic multisurface raw+native indexed skinning evidence
   path, separate skin/eyes/body and no artist/human approval implied.
   Face refinement remains independent; no rig gate blocks the user's
   current artist-directed face work.

No actual Blender run or result for this source tool yet.
