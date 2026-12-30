# Original bob layout — rejected visual and source study

**Rejected.** This privately tested original Fate B05 scalp fit is not a new
production asset, accepted hair art, or a native render. It uses ten explicit
original artist-guide paths, not old ellipse tubes, auto-wrapped hair rails or
reference-image pixels. The strict tool was not altered, threshold relaxed, or
signed native assets modified. The exact private .blend and eight actual
matched Workbench renders are retained separately for internal review, not in
public source. The provided source-geometry and render receipts contain
sanitized metrics, provenance hashes and exact visual artifact hashes.

## What actual Blender showed
- 10 actual Bezier paths, 9 five-knot/1 six-knot and 12 samples per segment;
  roots all within 0.570 mm of the actual neutral scalp. No nonadjacent self,
  non-root scalp, original face/eyes/ears/neck/body/collar triangle overlap in
  the diagnostic subset (root row interval excluded).
- Strict source rejection: four actual folded quads on the two inner nape
  panels, longitudinal rows 10/11, outer width columns 0 or 3. Geometric
  normal dots .130545, −.717935, −.752527, −.634690. The main side-sweep and
  lower-left face-framing piece also overlap in 27 actual triangle pairs.
- Four actual matched neutral views of both old and candidate from front,
  45°, profile and rear, 520×620 Blender Workbench images with unchanged
  geometry, framing, material-color treatment and camera. Candidate is
  visibly worse than the already unaccepted source: front cap is exposed
  under separate arches; quarter and profile show conspicuous air gaps and
  detached-looking loops; rear has disparate taper tips, exposed neck and
  gaps between rigid strips. The high separated root departure and excessive
  center-to-outer arc clearance defeat the continuous bob silhouette.
  This is not a rendered image generated from a description. The actual
  material-color clay views deliberately do not establish final eye pigment,
  facial art, linework, runtime lighting or NPR quality.

## Useful human artist workflow, not another automatic tweak
1. Create **one coherent underlying sculpted volume first**: crown should
   flow continuously into temples and occipital/back mass; natural side
   part belongs to this volume (not a cap plus hanging ribbons). Use original
   neutral head reference, front/45/profile/rear camera setup, artist-authored
   sculpt/retopology, and inspect the naked silhouette as a solid clay form.
   The reference is the user's private three-view of a mature woman with
   shoulder-length side-parted hair. Do not reproduce reference pixels.
2. Shape broad continuous side curtains and a believable staggered layered
   hem around nape/shoulders; coherent silhouette and face visibility are
   primary, while narrow detail locks are secondary. Avoid excessive
   clearances which create a basket of root arches. A short outer crown
   layer and lengthening underlayer should read as one hair mass from every
   angle, not individual plates bent away from the head.
3. Mark purposeful part/seam/root regions on that approved outer mass.
   Use Fate Hair Plates for **secondary flow accents, sweep/face-frame
   controls and authored paint UV islands**, not to replace the entire mass
   with independent open strips. Seat the curve root and several initial
   rows tangent to the APPROVED outer surface; plan physical separation
   so overlapping in projection still has no triangle penetration. Use an
   independent explicit fit witness. Keep controls editable and make actual
   source-only neutral contact checks before any binding/export.
4. For this rejected layout specifically, the two inner nape folds occur
   during the first bend while their widths grow: shape a gradual curve
   transition with curvature radius greater than half-width, or redesign the
   two surface patches around an actual continuous volume. The left face
   framer and main sweep occupy overlapping space: choose which is the
   outer layer and design the other on a corresponding separate surface.
   Do not just increase arbitrary root lift (which made the appearance
   worse), exempt the overlap, or narrow every lock into a rope.
5. Review actual front / 45° / profile / rear neutral clay and pigment under
   the same camera before preparing thickness, authored custom normals,
   line/pigment, rig weights and native physics. A visual acceptance
   failure remains a failure even if geometry checks later pass.

## Reproduction boundary
The authored JSON contains only original new artist guide paths in metre
coordinates; private original mesh, cap, user reference and all actual portrait
images are excluded. To replay, supply the exact authorized original fitting
source with the SHA in the sanitized rejection receipt, load the standalone
Hair Plate module from its parent folder, and choose a NEW output directory.

```sh
export PYTHONPATH="$(cd .. && pwd):${PYTHONPATH:-}"
blender -b -t 1 --factory-startup --python-exit-code 9 --python build_bob.py -- /authorized/source.blend bob-layout.json fresh-private-dir
blender -b -t 1 --factory-startup --python-exit-code 9 --python render_bob.py -- fresh-private-dir/private-editable-bob.blend fresh-private-views
```

The diagnostic raw mesh is created only on rejection and explicitly tagged
`REJECTED_DIAGNOSTIC_ONLY` instead of a preview or approval witness. Its
render is retained solely to inform human artistic decisions.
