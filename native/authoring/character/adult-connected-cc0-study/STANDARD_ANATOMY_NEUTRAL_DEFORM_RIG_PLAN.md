# Standard Base v0 — fresh neutral deformation rig plan

Source-only next-stage plan following the actual official CC0 rig
inventory. No armature/weights authored here, no asset/runtime/art
admission. Face refinement remains independent of this technical gate.

## 1. Source authority and coordinate frame

Start from an explicitly selected, hash-pinned Base v0 neutral revision
approved for this technical task; preserve that .blend. The actual raw
skin topology has 10,582 vertices, 10,590 faces, one connected manifold
skin and two independent anatomical eye meshes. Use a fresh private
derivative, preserve the exact raw local coordinates, ordered faces
and UV corner rows, and determine actual ground/metre/forward convention
from that source. Multires settings and evaluated anatomy are separate
witnesses; never silently apply/rebuild sculpt grids or present evaluated
mesh as raw topology. The original CC0 skeletal objects are anatomical
meshes, not a rig. If used as non-rendering reference guides, fit them
independently to this female body's anatomy in front, side and oblique
views; external skeleton rest coordinates or equal vertex count do not
establish correspondence.

## 2. Explicit artist-owned semantic landmarks

Use a visible editable Blender landmark collection (not runtime
geometry). The artist selects actual source mesh vertices or triangle
and barycentric landmarks with exact source topology digest, plus
intentional internal joint-center positions and axes supported by
those landmarks. Record each source witness, rest point, orientation,
bend plane and role. Do not infer bone names or joint centers from
unrelated mesh positions. Symmetry can propose a paired landmark but
the actual opposite side must be checked.

- Pelvic center/hip sockets; lumbar/thoracic center line; ribcage,
  neck base and head pivot.
- Clavicle/scapular support, glenohumeral joint, elbow epicondyles,
  wrist, hand palm, each digit base and interphalangeal landmarks.
  A hand is a branching rig, not one finger wedge.
- Hip, knee joint line, ankle, heel/ball/toe and actual foot forward.
- Separate actual anatomical eye-globe centers, forward and up axes;
  independent head-relative eye rotation joints. Eyelids/skin remain
  head or later explicitly authored lid owners, never eye weights.
- No inferred oral aperture/interior or facial deformation owner.
  Jaw/lid and expression controls remain unavailable until the artist
  explicitly authors their anatomy/ownership and poses.

Reject missing/duplicate/invalid landmark roles, stale topology,
unverified joint-axis orientation, asymmetric conflicts and a joint
outside its intended anatomical region. No automatic landmark from
a fixed old vertex number or generic population proportion.

## 3. Fresh deform skeleton and bounded weights

Author a local deform-only armature with stable asset-local bone IDs,
explicit hierarchy/rest matrices and bone orientations. No fixed bone
count: root/pelvis/spine/neck/head, each clavicle/arm/forearm/hand and
anatomical digit branches, each thigh/shin/foot/toe, independent eyes.
Optional DCC controls are separate and baked to actual deform bones
when producing animation; helpers and unsupported constraints do not
escape to GLB.

Use topology-owned anatomical vertex regions and explicit overlap
bands at shoulders, hips, elbow/knee, wrist, hand web and neck.
Blender bone heat may propose initial weights on a private copy, not
approve them. Restrict actual positive supports to permitted adjacent
roles per artist-authored region, with no cross-limb/body leakage;
explicitly solve hand and neck transitions and visually review
crease/volume. Do not silently discard influences above four,
renormalize arbitrary invalid rows, transfer old Fate weights, or
declare copied names a semantic proof. Require all actual weighted
skin rows finite/nonnegative, normalized, at most four positive
named influences; report each failing vertex/region for artist
correction. Neutral output geometry and UV remain exact. Each
independent eye mesh must have one rigid single-joint owner with
all weights 1, all other vertices zero positive eye-joint weight.
Keep two separate indexed eye streams at export.

## 4. First actual technical pose and native comparison

Before any new signed identity/Cook/Creator binding, test only neutral
bind and one artist-authored modest unilateral elbow flex (about
30–45 degrees; forearm twist only if authored). Capture actual Blender
evaluated posed geometry, neutral and posed armature-world matrices,
axis/unit transform, indexed oriented triangles, UV corners and source
named weights. Classify the prior 131 non-adjacent broad BVH candidate
pairs by exact triangle intersection and actual topology. Broad-phase
candidates are not final collisions. Preserve/report inherited contact
separately, refuse new non-adjacent penetration/degenerate/inverted
pose geometry and visually review elbow volume. No threshold weakening.

Export a privately reviewed embedded GLB with body and two independent
explicitly skinned eye mesh owners. Existing fate_artist_generic_rig_handoff.py
and InspectNativeGenericRigSemantics v1 require one mesh/skin/primitive/
material; do not relabel them as actual full body + two-eye validation.
Reuse native component functions LoadSkinnedCharacterBytes, exact node/
palette/skin checks, ReadSameRigGlbMotion or explicit local quaternion
clip format, NativeCharacterMotion::Initialize(...AuthoredPrecision),
and actual SkinPosition on each indexed row. Compare exact neutral
matrices/skin and the same authored held keys and representative
intermediate sample against independent Blender evaluation; verify
protected unaffected branches and index/weight owner correspondence,
no hidden unskinned eye mesh. Reject wrong source hash, changed hierarchy
or inverse bind, invalid/zero-positive weights, missing/duplicate
semantic/eye owner identity or old identity reinterpretation.
Cold reopen and independently rederive witness/source/GLB receipt.
No public user-reference, workfile or geometry export.

This first component gate would prove only ordinary LBS rig binding
and one checked pose on this actual anatomy. It does not approve
facial art, gaze, lip/eye morphs, arbitrary animation, retargeting,
walk/IK, cloth/collision cage, scene/render grade, Creator or production
signing. Old original signed identities, rig and physical profiles
remain independently immutable. New connected skin material split
and expression/garment admission require their own actual review
using existing role/seam witnesses and new explicit topology-specific
maps, not old numeric IDs.
