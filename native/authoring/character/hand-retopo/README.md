# Fate artist hand retopology and source pose witness

Separate standalone Blender 4.3+ source tool, not another character
generator or release-wrapper change. The artist owns topology, shape,
weight paint, action and semantic choices. No copied third-party geometry,
automatic weight assignment, native binding or signing. The current
original hand is a three-band rectangular palm with shared rigid knuckle
grid, abrupt weight transitions and two-bone digits. A thumb IP local
support fix cannot replace anatomical palm/web volume and knuckle topology.
See actual original and CC0 construction counts in the diagnosis.
The CC0 benchmark was inspected only for structural statistics.

## Artist workflow
1. Sculpt a coherent original left/right hand in neutral rest, model
   tapered fingertips and relaxed finger arcs, rounded knuckle flow,
   thenar/hypothenar volume, smooth thumb web/interdigit webs. Retopologize
   it as ONE oriented connected genus-zero patch with only an intentionally
   open wrist join. Create one UV layer and one explicit material tagged
   FateHandRole = HandSkin. This is draft role metadata, not signed native
   material. No shape keys, other modifiers, object animation or parent;
   use exact armature-local metre object frame, unit rigid transform,
   one linear armature modifier. Skin weights are artist-authored groups;
   never copy unrelated weight/bone data.
2. Choose actual original Fate armature and side in **Fate Hand** sidebar.
   Existing contract is Fate_ForeArm.L/R -> Fate_Hand.L/R with named
   Thumb/Index/Middle/Ring/Little each having Digit1 parent Hand and
   Digit2 parent Digit1, touching at rest joint (0.5mm tolerance).
   This deliberately does NOT add or pretend to expose independent DIP
   or metacarpal/palm-cup joints. To support those, separate reviewed rig
   re-design and native binding is required.
3. In actual Edge Select Edit Mode mark/recall one explicit WRIST_JOIN
   cycle and independent PALM_SUPPORT cycle, each digit's five ordered
   support cycles MCP_IN/MCP_OUT/IP_IN/IP_CENTER/IP_OUT, dorsal knuckle
   arc and four actual web paths linking neighboring MCP_IN cycles.
   Use actual topology edges: at least four per cycle, two per open path.
   Only the wrist join must be the complete boundary and marked UV seam;
   all digit support cycles are distinct vertex sets. Web endpoints must
   be on named digit cycles and internal paths separate with explicit
   palm ownership. Mark one actual vertex each on knuckle proximal band,
   distal pad and digit tip (15 distinct).
4. **Audit hand source** validates actual selected edge continuity,
   oriented connected open-wrist topology, no nonmanifold/coincident
   vertices, actual bounds/positions of ordered rings relative to named
   real rest joint axes, material role, finite nondegenerate UVs and
   wrist seam, normalized 1–4 influences only within exact chosen arm
   and digit hierarchy, allowed local weights on rings and deliberate
   progression through proximal and distal joint bands. This is an
   editable hand patch source witness, NOT an art pass, proof that the
   entire hand has beautiful edge flow or complete UV atlas packing.
5. Use original artist-selected action on that exact rig (no active NLA,
   hidden constraints, drivers or preserve-volume skin). Select a
   frame interval of 1–32 frames and at most 33 actual authored key
   times; includes fractional keys and adjacent midpoints. Select a
   separate optional explicit collision mesh. **Sample explicit action /
   export source receipt** evaluates actual Blender rest and every key/
   midpoint using the existing action, independently verifies positions
   against explicit authored linear skin to <50 micrometres, evaluates
   per-triangle area ratio >=.1 and positive orientation vs weighted
   transported geometric rest normal, rejects ALL nonadjacent triangle
   overlaps (shared vertex adjacency excluded only), and rejects any
   actual explicit collider triangle overlap. Records collider evaluated
   vertex/triangle digest at every sample. Rest and pose sampled vertices
   must have no rig scale/shear/reflection. No collision exemption,
   no implicit original garment permission or contact mapping.
   Rest pose and source scene frame restored even on failure, geometry,
   weights, UV, rig/rest and action digest unchanged; output JSON uses
   exclusively a new filename.
6. Visually review neutral and actual relaxed hand poses against the
   user's anime art goal. Distinct knuckle arch, thumb web rounded
   transition, palm cupping and smooth taper remain human-created.
   A source semantic test can prove topology and sampled skin behavior,
   NOT human aesthetic acceptance. The open patch is not automatically
   sewn to original forearm; exact wrist mapping, seam continuity,
   original body shape keys/UV/material transfer, complete collisions,
   native rest/skin metadata and Cook/project review remain separate.

## Actual proof and reproducibility
Included actual Blender source is a small independent synthetic branching
hand-like grid and exact named two-bone structural rig, not production
character/art and not a third-party hand. Generated solely to exercise
mark/recall, source gate, actual fractional/action poses, strict geometry
and collision failures, lifecycle and cold reopen. It intentionally
doesn't claim pleasing shape or natural closed-grip pose. The separate
actual original V03 diagnostic refuses missing explicit WRIST_JOIN labels,
rather than guessing semantic topology or declaring the old hand approved.

    blender -b -t 1 --factory-startup --python-exit-code 9 --python test_hand_retopology.py -- build fresh-proof
    blender -b -t 1 --factory-startup --python-exit-code 9 --python test_hand_retopology.py -- reopen fresh-proof
    blender -b authorized-original-v03.blend -t 1 --python-exit-code 9 --python test_hand_retopology.py -- original fresh-proof
