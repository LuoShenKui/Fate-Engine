# Closed volumetric artist locks (opt-in source tool)

Existing Fate Hair Plates are deliberately open five-point cambered ribbons lofted from Bézier center curves. They are useful for drawn surface accents, but do not create a closed volume. The original procedural character scripts have recipe-specific closed locks, not a reusable artist section editor. This companion leaves the existing plate component, stable plate atlas, extension default and Native Project unchanged. No VRoid/Sample/model geometry was reused.

## Authoring

In Blender 4.3+, register the existing `fate_hair_plate.py` module, then explicitly register `fate_hair_volume_lock.py` (same Python import path). The opt-in **Fate Closed Volume Locks** panel is in the same Fate Hair sidebar. Use Blender's actual mesh editing tools:

1. Create an independent static wire mesh in metre scale, with 3–24 disconnected *closed* planar cross-section cycles, each 4–24 vertices and equal corner count. Author the actual XYZ coordinates of every corner. No mesh surface or longitudinal wires in the source. Sections are intentionally restricted to simple strictly convex rings (including tapered ends with finite radius), not an arbitrary concave hairstyle generator.
2. Assign vertex groups `FateLockSection.000` (root), `FateLockSection.001`, etc. in longitudinal order. Every vertex belongs to one exact weight-1 section. Set `FateLockSeam` to one weight-1 corner per ring. This is deliberate artist correspondence along the lock's longitudinal paint seam; the tool never estimates an old hair index or a best-fit rotation.
3. Assign one explicit **distinct per-lock** material with existing `FateHairRole` of `HairBase` or `HairDetail`. Select the existing explicit neutral scalp mesh and root tolerance. Tag the source, build a fresh lock preview, then audit it. Editing the source invalidates the preview. The preview does not modify the wire source or any previously generated lock. No automatic generation of a hairstyle.
4. Side corners have a real longitudinal UV chart (length-dependent V, circumferential U); first/last rings are capped with separately owned UV islands, both cap perimeter seams and the artist's longitudinal seam marked in actual Blender edges. The same source deterministically reproduces the per-lock paint chart without depending on other locks or their ordering. Distinct material ownership is required: this is compatible with the *policy* of stable independent paint, not an extension of the existing open-plate shared atlas algorithm. A shared mask/atlas or rig requires separate review.

## Actual source gate

Geometry uses the authored section rows; no radius curve or fitted guide synthesis. It refuses open/disconnected/collapsed/crossed/nonplanar rings, ambiguous ownership or seam, axis/path reversal, folded/inward side quads, cap inversions, nonmanifold/wrong-winding edges, nonpositive signed volume, degenerate/flipped UV faces, nonadjacent triangle self intersection, disconnected competing scalp root neighborhoods and non-root scalp intersections. The declared root and first interval are the only scalp-contact exemptions, and every actual root corner plus center must lie within the explicitly selected neutral scalp tolerance and compatible root normal. This is a narrow static geometric source audit, not a whole-body/posed inter-lock/contact solver.

The actual Blender fixture has 4 explicit synthetic 8-corner sections, 34 generated vertices and 64 triangulated faces including both caps, boundary edges 0, Euler characteristic 2, signed volume 5.61835e-6 m³ (positive), 19 marked UV seams (3 longitudinal and 16 cap-perimeter edges), root gap 1.0 mm, nonadjacent self pairs 0 and non-root scalp pairs 0. The actual Python Blender operators tag, build and review; unregistering the opt-in component keeps the original plate component registered. A fresh process opens the saved actual Blender file and reproduces the review exactly. All 15 malformed-source/stale/UV/seam cases were actually rejected. No character, rig, art acceptance, signature or runtime admission is implied.

## Reproduce on cloud Blender (no raster)

From the repository root, choose a fresh directory outside the source tree:

```sh
D="$PWD/native/authoring/character/hair-plate"
OUT=/tmp/fate-volume-lock-proof-fresh
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python "$D/test_hair_volume_lock.py" -- "$D" "$D" create "$OUT"
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python "$D/test_hair_volume_lock.py" -- "$D" "$D" cold "$OUT"
```

The fixture bundle is generated, not copied into product assets. The source-only actual receipts include the synthetic .blend hash, canonical old HairPlate module hash, source geometry/preview digest and precise rejection outcomes. The first test attempt correctly failed because a floating-point displacement/undo test did not restore the exact source transform; only the fixture restoration was fixed (store and restore the exact original location rather than add/subtract). Geometry or review thresholds were not relaxed.
