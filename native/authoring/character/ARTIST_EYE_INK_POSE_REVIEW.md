# EyeInk explicit pose replay (draft-only stage 2)
Separate optional Python API; canonical neutral attachment stays unchanged
(SHA a9bed648975a4e7926336d21328bf1983da7a1474c7e930cf794cf058256b84c).
It requires an exact dual raw/preview neutral attachment proof, explicit
existing unmasked, unmuted Basis-relative shape key spanning 0..1 at a
neutral starting state, fixed triangulated skin and strip. The original
artist source, material and shape-key data are never modified. An isolated
mesh/object/key copy is evaluated using actual Blender dependency graph
at nine samples 0, .125, ..., 1 and removed, without saving the source.
Source snapshots are compared after cleanup, including failed samples.
Actual skin topology, loop triangle ownership, UVs and direct shape-key
interpolation are checked; anchor triangle barycentric coordinates and
directed margin edge, finite positive normal lift and physical overhang
are replayed from the actual posed coordinates without projection.
The temporary actual rebuilt strip is independently checked for fixed
topology/UV, area ratio, support-normal orientation, full posed skin
BVH contacts and nonadjacent self contacts. Full posed skin also requires
positive orientation, area ratio and no nonadjacent self contacts.
Both neutral raw and rebuilt checks are required from stage1; posing
rebuilds only, not an arbitrary separately keyframed artist strip.
No exemption for collisions or automatic geometry edits.

Usage: `poses(skin, strip, exact_neutral_record, "ExplicitKey", bpy.context.scene)`
returns review summaries; `require_review(...)` refuses any sampled failed
pose. The explicit source metadata captures all shape-key rows, no rebind.
Closed-rim draft remains a **generic sampled shape deformation**, not
certified human Blink. Open retopo branch requires the already existing
bilateral `fate_artist_eyelid_review.review` with explicit closed eye proxies,
but this stage's actual positive is deliberately closed-rim synthetic
only; the open branch is not a separately validated positive fixture.
No continuous clearance, eye material/alpha coverage, skin deformation
rig, actual character blink, native export/signing or art graduation is
claimed.

Actual Blender 4.3.2 fixture (t1, no raster):
```sh
blender -b -t 1 --factory-startup --python-exit-code 1 \
  --python native/tests/test_artist_eye_ink_pose_review.py -- \
  native/authoring/character native/authoring/character create /tmp/fate-eyeink-pose-fresh
blender -b -t 1 --factory-startup --python-exit-code 1 \
  --python native/tests/test_artist_eye_ink_pose_review.py -- \
  native/authoring/character native/authoring/character cold /tmp/fate-eyeink-pose-fresh
```
Fresh output required. Actual positive all 9 pass, minimum whole-skin
area ratio .55, normal dot .958821, zero skin self / strip contact or
self. Deliberate posed posterior contact yields 5 actual strip-skin
pairs at endpoint (plus skin inversion/self) and fails; the separate
collapse yields zero-area and all four anchor frames invalid. Eight
negative cases (including stale shape/UV, tampered anchors, insufficient
eligibility and nonneutral source) reject. Independent script-disabled
cold reopen reproduces exact receipt. The first create failed due to
a variable-shadowing error in the COLLISION negative fixture, before its
pose replay; corrected fixture variable name, not the module or geometry.
Actual create1, create2 and cold2 logs retained.

Published log paths redacted; original runtime logs retained separately.
- `fate-eyeink-pose-review-cold2.log` original SHA-256 `44f2e18ca8f04f2551fd9cb002ac9ba91432abf90447989ced6319d928e4c7d9`.
- `fate-eyeink-pose-review-create1.log` original SHA-256 `3a3d138998961fbe6536782e4d1f558770c7a8bfcdac391e17cef59666718eea`.
- `fate-eyeink-pose-review-create2.log` original SHA-256 `1b7e41ff5868d6a482b507bf9ef78acbc48a73f4d0f1611874afe44ae3ad0b0d`.
