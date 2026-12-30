# Original B05 apparel support correction — technical art candidate

The actual eight-angle native inspection exposed a structural problem:
the B05 original decorative cloth polygons float centimetres in front of
the torso. The earlier accessory audit checked only intersections, so a
bad detached accessory passed. This is a geometry/attachment problem,
not a shader, SDF, camera, or model-routing problem.

Run the new explicit original-specific diagnostic:

```sh
blender -b -t 2 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/fit_original_apparel_support.py -- \
  /private/B05/fate-original-body-v01.blend \
  /private/B05/fate-original-body-v01.glb /private/new-support-candidate
```

This deliberately accepts only the exact pinned original B05 pair,
checks seven known original collar/bow roles, preserves projected triangle
corner positions (Blender X/Z, exported glTF X/Y), original pattern,
artwork/UV/mesh roles, and derives new depth from the actual body/vest/neck
support surface. No old triangle/vertex indexing is assumed across GLB
exports: original support skin weights are interpolated at actual neutral
ray-hit triangles, and export seams are compared by oriented projected
triangle corners. The authored fold relief is bounded and material
layer separation is explicit. No new character, head, clothing design,
shader or image is generated.

The candidate is only published to a fresh local directory after all
strict gates: real Blender 54 sampled body-girth/upper-body pose cases,
all seven accessories sampled at vertices, edge midpoints and triangle
centroids; each near-support gap 0.2–12mm, no penetrating samples, no
accessory/support triangle overlap, no inter-piece overlap. Actual GLB
preflight verifies that only seven specified accessory streams change;
all other mesh/morph streams, node/rig transforms, inverse binds, skins,
materials, textures and embedded image bytes remain exact. The knot
naturally splits its exported normal seam from 4 to 6 vertices; the
original oriented triangle design is unchanged. Failure does not publish
a candidate or relax the gate. There is no automatic signing or Cook.

## Actual cloud technical evidence, not model approval

The original source neutral vertex/edge/centroid directional support
measurement exposed real gaps: collars 27.9–34.7 mm, wings 44.1–55.4 mm,
knot 53.9–56.9 mm, tails 36.4–42.3 mm. The corrected candidate over all
54 evaluated cases had nearest-support gaps 0.80–8.43 mm, zero
penetrating sampled points, zero support overlap, zero pairwise
accessory overlap. Existing non-target streams are byte/semantic exact.
Actual strict run reproduced the identical candidate GLB SHA:

- Source original GLB `06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76`
- Candidate GLB `0e558d86b370ca0ccd24c6134d7b1ef6d20b6da5e738c7ccdc0ea853ee8c71a5`
- Strict support-fit receipt SHA `d231398af3eb8eecc8b0010701f651b96758cd43ed9db8d8c7daad0377f6b4c8`

Two isolated signed technical diagnostic Projects were staged for actual
native `Head360` A/B (same scene, pose, material, Fidelity, camera/radius,
only actor GLB digest changed). 24 source and 24 candidate native PNGs
verified. True ±90° profile renders show the previously detached collar/
bow floating out in empty space now close to the original torso surface.
The original front design is retained. Private local native A/B evidence
receipt hashes source `92de8254efd11ada8271074d8f8552f911b497f3f7aa6ab239e5cd9040d3d79b`,
candidate `a058aae8856e7cea34dd18e8296b0ac9db29c3cc671e75792df6d53296cf9a13`.

The legacy original B05 corrected source is not a complete physical
runtime asset. The actual reviewed native Cook checked its 43-file
source closure and original B25 physical template prerequisites but
rejected the missing authored blink expression: **Facial presentation
refers to an unavailable authored expression: blink**. No physical
candidate was published. Do not disable that condition or fabricate a
blink. Physical integration requires a compatible independently verified
v3 authored expression source and actual native Cook/physics acceptance.
The corrected B05 original still has serious face/hair/style quality
gaps. This is a real targeted attachment correction, not character art
approval, release, simulation performance, or completed engine.

## Append-only transfer to the independently verified v3 expression fixture

A complete B05 corrected original head cannot be physically cooked by
pretending it has the missing v3 blink. For technical physical composition,
the deterministic support delta can instead be transferred to the existing
**independently bound v3 expression fixture** built from exactly the same
original B05 body. That fixture's six-vertex head is intentionally synthetic:
the real original body, rig, accessories, cloth, authored blink/smile
binding and motion infrastructure are useful technical closure evidence,
not an accepted character head or visual target.

```sh
python3 -B native/authoring/character/apply_original_apparel_support_delta.py \
  --original /private/B05/fate-original-body-v01.glb \
  --corrected /private/new-support-candidate \
  --support-receipt-sha256 <exact-reviewed-support-fit-receipt-sha> \
  --bound /private/verified-v3-bound \
  --bound-receipt-sha256 <exact-v3-binder-receipt-sha> \
  --output /private/new-unsigned-v3-apparel-candidate
```

The original, corrected and independently bound GLBs must each pass
original-native GLB preflight. For every one of seven roles, the old
target primitive's full streams must exactly match the pinned original,
its rig joint name order and inverse binds must match the corrected
source, and projected corrected triangle corners must remain exact.
Only appended accessor/view bytes are introduced. Existing target BIN
prefix, accessors, every other JSON property, material and independently
authored v3 expression extension are compared byte/semantic exact.
This is a new unsigned geometry revision; it does not reissue a source
UV receipt, alter a signed Project, trigger automatic signing/Cook,
or authorize distribution.

```sh
python3 -B native/authoring/character/test_original_apparel_support_delta.py \
  /private/B05/fate-original-body-v01.glb \
  /private/new-support-candidate /private/verified-v3-bound
```

The actual fixture regression passed and rejected wrong support/binder
digests, a correctly rehashed receipt reporting a penetrating sample,
a correctly rehashed and preflight-passing v3 target whose pre-repair
accessory POSITION stream was changed, and an occupied destination.
No original input changed.

### Actual physical technical closure (no expression gate bypass)

The real existing fixture with bound GLB
`7ab06cbdf76d95139f6e6dfef1620ea193b90f9c766c30226f9d64e8770e68e4`
has independently authored v3 blink and smile. The exact matching seven
pre-repair streams and joint palette/inverse binds passed. The preserved
unsigned delta GLB SHA is
`8821b19556ee30a4d8ebc357feface5f07f73d90394895afe87cf792ed50b01d`.

In the isolated synthetic archive fixture only, existing
`stage_original_dcc_physical_source.py` prepared the signed editable
candidate; the actual `fate_native_dcc_reviewed_cook` used an explicit
fixture-only reviewed closure approval against the original B25 physical
template. The genuine native Cook passed, resulting in 46-file cold-loaded
closure SHA `10787ce1667130ce576d7804c0507ba15090a90ff2b61e85e9be803b5342a528`,
cooked GLB SHA `db0807105260ecb157ab46acb5b8d07cb18535f1fa0dbf8fc2ac03fab1e21dc6`.
Independent decode confirmed all seven repaired vertex/index/skin streams
and exact v3 blink/smile extension survive Cook.

The real existing `fate_native_original_physical_cloth_project_test`
headless Ozz/Jolt/WalkSupport regression exited 0 on this cooked candidate:
168 logical frames, 336 cloth steps, 34 pose publications, root travel
4.125 m, max pin error 0, cage strain .143319249, mapped strain .158361077,
support applied 83, moving 132, grounded 163. This is actual physical
runtime compatibility of the corrected original *body* attachment, not a
production face, artistic sign-off, cloth solver redesign or final full
character/demo quality. The full original B05 corrected head still needs
real authored expression integration before physical Cook.
