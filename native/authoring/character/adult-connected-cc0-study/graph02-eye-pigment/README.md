# Original graph02 eye pigment material study (standalone rejected visual draft)

Actual adult CC0 derivative graph02 source SHA1188a58… with exact artist orbital edge selection SHA2c9122f… only. No VRoid texture, user reference pixels, extra globe, fake lash/overlay mesh or replacement face. Inspect the existing eye UV/facing and real outer lid rim before authoring. Each original globe ~14.1mm radius; original UVMap frontmost at (.74755,.25123). Actual aperture ~34×12.5mm. Original 2048² eye paint uses UV triangle interpolation of actual neutral graph02 endpoint globe coordinates, smoky muted purple/brown iris radius6.87mm, pupil2.54mm, one restrained ~1mm highlight, original sclera/iris region image. Measured iris UV texels~59.6k per side and zero sampled conflicting aliases. Existing nonconcentric globe topology cannot claim independently existing iris/sclera meshes; one opaque eye surface with explicit pigment regions, no native catchlight overlay.

Actual upper eyeliner pigment is limited to the exact 11 uniquely identified external upper-rim skin faces per eye, no inner tissue assignments; max planned width 1.08mm. Existing body UV coordinates, eye UV coordinates, source identity shape keys, all vertices/faces/weights/transforms and original source hash retained. Body draft receives one non-destructive extra UV layer for the actual rim texture; no brow is invented on unreviewed facial region. Edit original eye/line maps independently in Blender.

Actual matched Workbench 8 frames (front, quarter, profile and eye close, both neutral-sclera compare and painted eye) were rendered from reopened standalone source, with identical camera and geometry per pair. Actual material follows geometry and remains subtle, but the dark realistic iris and grey sclera in this lighting, combined with inherited staring neutral anatomy, are not mature anime appearance. **Visual acceptance false**, no product material or native signing. Compare a future independent flat-cel pigment variant without changing geometry, then separately review combined face/hair only if warranted. Exact sanitized source and image hashes in the receipt. No private source meshes, textures or user images included in repository.

Reproduce with actual explicit local graph02 .blend, original orbital selection JSON and fresh output folders:

```sh
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 2 --python inspect_graph02_eyes.py -- SOURCE.blend ORBIT_SELECTION.json FRESH_METADATA.json
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 2 --python author_graph02_eye_pigment.py -- SOURCE.blend ORBIT_SELECTION.json FRESH_METADATA.json FRESH_SOURCE_OUTPUT
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 2 --python render_graph02_eye_pigment.py -- FRESH_SOURCE_OUTPUT/Fate-Graph02-MatureEyePigment-DRAFT.blend FRESH_VIEW_OUTPUT
```
