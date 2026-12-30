# Fate Hair Plates — independent artist DCC draft module

This is an additive Blender authoring experiment. It does not change the installed
Fate Authoring 0.5 release, replace old signed assets, import third-party meshes,
or claim that a particular hairstyle is beautiful.

The old B05 fringe and L04 shell studies have explicit source-specific control
cages. A broad, continuous 2D hair lock should instead be authored by a human
as an open plate: one actual Blender Bezier path per lock, independently shaped
width, roll, and cross-section camber. There are no procedural elliptical tubes,
automatic scalp wraps, inferred skin weights, or baked private references.

## Usage (Blender 4.3.2 standalone)
1. Install or load `fate_hair_plate.py` as a local addon (or import and call
   `register()` in an isolated Blender session). In Object Mode, open **Fate
   Hair** from the 3D view sidebar. Choose an explicit neutral scalp mesh
   without modifiers, constraints, animation, or shape keys. Coordinates use
   metres and +Z up; apply scale/reflection before review.
2. Put the cursor near the intended scalp root, press **Add editable hair
   plate**. This creates a new three-knot Bezier guide, not an automatic hair
   model. In Edit Mode manipulate actual knot positions/handles, radius
   (full width = radius × Width), and tilt (radians). Choose a deliberate
   root width axis in local space and mild lateral camber; width frames use
   parallel transport, then explicit knot tilt.
3. Choose HairBase or HairDetail and a material whose custom property
   `FateHairRole` equals that explicit role. This is material ownership,
   not a native signed pigment/profile. Select the intended guides, choose
   **Build new plate preview**. A new mesh is made; sources and any previous
   previews are left untouched. Each plate is a broad five-column open
   sheet with independently packed paint UV island, its entire boundary
   marked as a seam, one explicit role material, and monotonically sampled
   V along arc length. There is no automatic thickness, welding, topology
   transfer, or skinning.
4. **Audit current draft** recalculates from all exact source curve/scalp
   data; editing controls or geometry invalidates the stale preview. **Export
   draft review JSON** writes a new file only, never overwrites an existing
   file. Save your .blend separately. Rebuild rather than changing the
   preview if you want a reproducible source-to-mesh relationship.
5. Review front, quarter, side, rear actual orthographic silhouette bounds
   (+Z up, front along -Y). These are geometric diagnostics, not an
   aesthetic classifier. Color/line art, shoulder/face clearance, actual
   posed dynamics, skinning, thickness, transition/fan seam handling,
   hand-made shape refinements, approved topology, native Cook, and actual
   free-view art assessment remain separate.

## Strict bounded source-only gate
- 1–16 named controls, 3–20 open Bezier knots, 4–24 samples per segment.
- Finite metric widths, tangents and positive-scale transforms; reject abrupt
  reversal and degenerate/folded quads. Actual BVH nonadjacent self overlaps
  and cross-plate overlaps are rejected without exclusions between plates.
- All five first-row points must resolve to the selected neutral scalp within
  the explicit 1–8mm root tolerance, with actual scalp triangle IDs recorded.
  Only first-row interval scalp intersections are allowed for root insertion;
  later intersections fail. This is a source root witness, not a closed
  scalp binding or collision/skin proof.
- Reconstructed topology, coordinates, material slots, UV corner values,
  nonzero signed UV area and seam ownership must match the untouched preview.
  Each plate island is inset into its own horizontal atlas strip. Generated
  UV and role material assignment are audited; arbitrary shader graph
  appearance or runtime material signing is not part of this gate.
- Any artist edits invalidate the previous witness; shape keys, modifiers,
  transform reflection/shear/scale and preview edits are refused.
- The included actual .blend is a small synthetic scalp panel with two
  artist-editable curve strips. It contains no character, user reference,
  original source mesh, or licensed external geometry. It provides tool
  validation only, never visual acceptance.

## Actual background proof
```sh
B=path/to/blender
"$B" -b -t 1 --factory-startup --python-exit-code 9 --python test_hair_plate.py -- build fresh-proof-directory
"$B" -b -t 1 --factory-startup --python-exit-code 9 --python test_hair_plate.py -- reopen fresh-proof-directory
```
The test invokes actual add/preview/audit/export operators, source immutability,
review refusal tests, unload/re-register, saves a portable source and actual
preview, then independently reopens with automatic scripts disabled and checks
the exact saved source/report. Only original synthetic source is publishable.
