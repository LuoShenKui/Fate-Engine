# Original head/neck/body attachment: independent topology evidence

Status: A03 remains **rejected** by the unchanged original strict contact
gate. This report proposes a separately versioned artist-authored topology
contract; it does not grant a new tolerance, waive the existing gate, approve
any model, or authorize a production asset replacement.

## Actual source and rejected study

Independent exact-position source topology inspection, using the existing
embedded GLB accessor reader (no Blender/GPU or new asset):

```sh
python3 -B native/authoring/character/inspect_original_attachment_topology.py \
  ORIGINAL_V3.glb new-source-topology.json
python3 -B native/authoring/character/inspect_original_attachment_topology.py \
  A03_REJECTED.glb new-a03-topology.json
```

Exact input SHA-256:
- original historical full-v3 `b245adb770f17047e72b66af1ad2c122a69da2e6cfd36c6b6d37007b954ad8f4`
- A03 `15c1c62b7c80ca84be4c7aede010f0a7f2c89172a19903b6a829602c09e594ed`

Actual exit 0 inspection receipts:
- source `9fe57707804a52e1f24012c71c07b6bc8b9e12c361d41669b4544467881dc876`
- A03 `138be86cdf1b562c64f8be1733f79fd08e1ade4f19ebc675b99d194bb89e741d`

Both assets have the same observed topology:
| Region | GLB rows / exact unique positions | triangles | boundary components |
| --- | ---: | ---: | --- |
| Head | 2502 / 2502 | 4952 | two 26-vertex rings, eye apertures (Y 1.538–1.566 m); **no neck opening** |
| Neck | 128 / 128 | 192 | two 32-vertex rings, lower Y 1.352 m and upper Y 1.452 m |
| Body | 6982 / 2484 | 4964 | no boundary edges (closed exact-position surface) |

Every observed boundary vertex has degree two; no same-oriented two-face
edges or collapsed distinct-vertex triangles. The head/neck and neck/body
pairs each have **zero exact shared positions**, even rounded to 1 µm
coordinates. Exact-position grouping here describes the historical GLB's
attribute splits, not a rule for inferring welded topology from proximity.

Attachment skin evidence (historical source): all 321 head rows with
Y 1.4–1.46 m have Fate_Head weight 1.0. Each open neck ring's 32 rows are
Fate_Neck weight 1.0. All 97 body rows in Y 1.4–1.46 m are Fate_Neck
weight 1.0. A rest-only weld preserving different head/neck rigid weights
would therefore not preserve a seam under independent head articulation.

The old design is an open, intersecting neck sleeve through separately
capped skin surfaces. Exact triangle-pair retention is a conservative
regression for this topology, not a general definition of a continuous seam.

### Existing actual A03 failure remains

The original actual 243 facial + 9 body cases produced 7,065 new contact
pairs, all with the old six BackLock roles (00/01/02/08/09/10). Those roles
are retired only in the separate F02 hair asset, not in A03. Actual contact
receipt SHA `d8ea4ed5de4695332d263bcbc728dfde29db8fe53ab66de85fd70eef937e3a25`.
Counts by old role: 1296, 1251, 756, 1008, 1404, 1350 respectively.
Original head↔neck pair losses 27 and neck↔body losses 247 across cases;
orientation and new self-pair counts zero. Historical blink check passed.

NPR's exact lost-pair diagnostic (actual source/candidate triangle coordinates,
log SHA `fc42c67a0fdbf593b4066d6cdf3168b1a0aa2f3745d1f8cd5583f2d79cf9f0ab`)
identified the head↔neck pair (4825,161) with approximate source/candidate
triangle gap 0.0261/0.0242 µm, and neck↔body pair (158,1151) with
0.00708/0.00722 µm. Both near-tangential pairs deviate from common affine
by ≤0.04843 µm. This evidence does **not** show a macroscopic gap for
these particular pairs; it also does not establish a new continuous seam
or excuse lost contacts. Keep old exact pair gate and full A03 rejection.

## Separate new artist-authored seam contract (proposed, unimplemented)

Avoid further tolerance workarounds on the overlapping-sleeve design.
An artist must explicitly cut surface rings in the head and torso, remove
the matching hidden caps only in approved regions, and connect the neck
through authored bridge/support loops. Do not globally weld by rounded
position, and do not remove the valid eye aperture boundaries. Keep
head/neck/body semantic roles, materials, expression IDs, and outside
streams exact except separately reviewed redesigns.

A new versioned seam receipt should bind source and candidate GLB/Blender
hashes, signed rig/skin palette, exact old→new source mapping and approved
face removals, bridge triangles, and explicit logical seam vertex IDs. At
each head-neck and neck-torso join, duplicate GLB vertices due to per-role
material/UV splits must be assigned the **same** canonical seam ID by the
artist map; distinct physical vertices must not be silently joined by
distance. Validate the following independently:

**Topology and skin**
1. Both joined loops are closed, simple, one-to-one and oppositely wound.
   Canonical seam edges have exactly two incident faces, one from each
   side; connected vertex fans, no extra edge valence, T-junctions, duplicate
   faces or unmapped cracks. Verify actual connected head-neck-body surface.
   Legitimate eye aperture loops remain explicit protected exceptions, not
   a generic relaxation of manifoldness.
2. Corresponding seam vertex positions, named joint weights and inverse-bind
   palettes are exact at rest to encoded precision; independently compare
   evaluated positions for every supported morph endpoint and pose.
   Author continuous weight support bands to accommodate head rotation
   rather than putting head-weight1 and neck-weight1 at the same rest point.
   Across repeated GLB entries, sum-to-one weights and named influence
   distributions must agree; no zero or arbitrary remapped joints.
3. Compare signed expression target owners, untouched vertex coordinates,
   UVs, normals/weights and unchanged triangle lineage. Preserve valid
   eye-lid/eye-surface coverage. Separate material UV islands are permitted
   only with explicit correspondence and no texture discontinuity;
   do not demand numerically equal UV values across independent atlas
   islands. New chart triangles must be nondegenerate and correct-facing.
4. The new joined skin surface must have zero unintended non-adjacent
   self-intersections and zero head/neck/body crossing, excluding only
   true canonical shared-vertex/edge adjacency. No whole-region exemption.
   New triangles have no old ID for area ratio: compare them to their own
   authored rest area and transported normals across pose, with no
   reversed or degenerate triangles and the current strict area floor.
   Untouched old triangles retain the original guard.

**Actual dynamic/visual verification**
5. Run existing full 243 facial and 9 body identity cases, cross all 81
   face/body identity combinations at minimum neutral expression, plus
   worst combined blink/smile. Explicitly test head yaw/pitch/roll extremes
   and in-between, ordinary and extreme shoulder/neck animation. Run exact
   actual native Ozz 33-phase Move samples and final 168-frame presented
   skin snapshots (including idle/start/stop/held support), checking canonical
   seam duplicate positions agree to 2 µm coordinate logging precision
   (not a physical collision/clearance tolerance), no reversed/degenerate
   triangles, and zero unintended crossings. Native skin output must not
   be inferred solely from Blender posed geometry.
6. Re-evaluate hair cap/back/front/side strands, collar, blouse and neck
   contact against the exact composed candidate instead of declaring retired
   roles irrelevant while present. Preserve the existing strict blink/depth
   gate, whole-body/garment and Jolt/sole checks. A03's B05 body source
   is not current V03's reviewed physical body topology; compose through
   exact new V03-compatible body mapping and fresh named collision-region
   selection/cook without changing old physical thresholds.
7. Actual native near head/neck/collar captures front, ±45°, ±90°, back,
   above/below neutral sightlines in each NPR style, under neutral and
   relevant mood key light. Inspect seam outline and depth closure, normals,
   color/UV transitions, skin deformation and garment contact under
   rotation. Add opposite camera/backface and depth inspection; attractive
   far-field shaded pixels must not hide a seam gap. No pixel-quality/art
   acceptance from structural statistics alone.

A concrete negative fixture for the new contract should duplicate a
canonical seam vertex with mismatched head/neck weights while retaining its
rest position, or remove one bridge triangle. Both must fail without
loosening the old A03 triangle-pair gate. An overlapping-but-not-joined
old sleeve is also a negative for the *new* explicit seam contract, even
if it passes its original conservative old-topology checks.
