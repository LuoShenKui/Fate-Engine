# Explicit independent eye pose preview: authoring core only

Existing native named rotation tracks already support artist-keyframed eye joints:
`DecodeNativeMotionV1` resolves unique named nodes and `NativeCharacterMotion`
builds Ozz tracks, preserves untracked bind rotation and samples the actual
model-space pose. The existing [original eye inventory](original-eye-rig-inventory.md)
proves our current 38-joint original has no independently skinned eye joints.
No automatic gaze or default actor change is justified.

The new **unsigned authoring-only** helper
[`PreviewExplicitEyeGaze`](../../native/src/native_eye_gaze_preview.h) takes an
explicit head, two eye joint/mesh-role names, authored orthonormal local
forward/up, bounded yaw/pitch and optional model-space target. It verifies
actual indexed vertex ownership rather than eye-like names: distinct rigid
leaf joints descended from head, each owning exactly one explicit mesh role,
neither influencing any other indexed primitive (including lid/ink). Mixed
weights, unrelated/nonleaf/aliased joints, malformed/singular/nonrigid bases,
invalid limits/axes or target behind either eye refuse the preview. The target
is relative to the evaluated incoming eye basis; yaw is limited to at most 35°
and pitch 25°, with no claim that these caps are suitable for any actual artist
model. The helper changes only those two model-space rotations around their
existing pivot translations. Absent opt-in returns the exact input matrices.
It does not mutate source, Ozz, expression/camera morph state, world or physics.

This is **not** a connected editor tool, runtime controller, visual or
production rig/gaze admission. No current original, reference or signed
asset is modified; independent artist pivot/range/lid contact and complete
native visual proof are still required before any real editor/runtime opt-in.
A new actual eye rig must follow the separate connected-artist admission
contract; no widening of the original exact rig replacement.

## Actual localized CPU proof

Pin `79bc3e47279ad64ae5d3f86f521524516006ff4f` (existing 293 production
Linux libraries, no rebuild/replacement). Actual Debian GCC 14.2.0-19,
C++20, `-O0 -DNDEBUG` new helper/test translation units, original pin's
sysroot/native includes and pinned Ozz JSON include; linked with the
existing project-readonly test library sequence and stripped debug only.
Both compile and link EXIT 0; actual standalone test EXIT 0. The synthetic
explicit independent artist-joint fixture uses the **actual** shared
named-motion decoder, Ozz sample, expression weight resolver, morph blend and
skin-position function. Actual eye skin changes, target alignment > .9999,
clamped bounds reached, head/parent/other matrices and pivot translations exact,
actual blink-skinned point exact, Ozz source pose exact, disabled exact.
Mixed skin, lid dependency, nonleaf, alias, invalid axes/nonrigid pose and
behind-eye target all reject. No actual artist model, camera or GPU approval.

| Exact object | SHA-256 |
|---|---|
| New helper C++ | `5c4979978db6e84f25943cc4e4862e51f4489ea12e7e499fdfbbbaecd6304076` |
| New helper header | `ff1929a565257e0eb732d6103c5aa00bcfff629b9da3fbcd08f59b3e8171565a` |
| Test source | `e36149929212868cfa7c5d7f32f723427f591fb04ad21872ec1dedaa2cb20f62` |
| Compiled helper object | `169c883b2cf999f1a82368d7df1525b96c0e93ee289a3a15a08794af2c069a1e` |
| Compiled test object | `10be42589aef729d002e2e501718d76f3131c3afa157adf2adccdaae0e0ccb5b` |
| Local linked executable | `f8cd7748fbef31e683305684edd2ffca47c9f3bc4621696bacd4758f72222331` |
| [Actual output](evidence/restart-2026-12-31/explicit-eye-gaze-preview.log) | `cd38314a9029c6dafa879dd5c720d6e0fda5875ad1ed75af5ea4e8883850c3a0` |

Exact linked pinned archive sequence (files from unchanged production build;
only new objects/executable in private temporary directory):

| Archive | SHA-256 |
|---|---|
| libfate_native_project.a | `879576a1ba7da4b088fe536dc99b4bc016e49a3285f7109bd1790059d97a249c` |
| libfate_native_character_motion.a | `e236c4e52f6446eeb63088095cdeb1954caf0fcd96d453450de4abf5d3618457` |
| libozz_animation_offline_r.a | `3323c21b2f9a1ec300b81118a3f5124cc35b0c06aad90915a86b385a6f6e281a` |
| libozz_animation_r.a | `52d147a874b8a528c37c7f52546131c99cd98b2781dbbaa1f4f54ebfe0cc8eda` |
| libozz_base_r.a | `71d845dc041cf59986753097d240249b1d8cd38d11302ed87454ef728332986f` |
| libfate_native_navigation.a | `3fa7d7bf03cee9ebccb2368f4510d7172a5e046ef0473ce4022c145c5bdba423` |
| libRecast.a | `d685dec9716806067aa601c15f043eef6dc415ee0d5fe277bf59a8d5c4f0baaf` |
| libDetour.a | `ae409be7cfa23300c313472e2e9bbe4593e1ae3c5f488af357db46a04280f061` |
| libfate_native_garment_contacts.a | `9755002b7a86c3c1342561ecb10f903136c36cec4f3a97b278dc07ebe71f58eb` |

The source adds an authoring-library test target
`fate_native_eye_gaze_preview_test` / CTest `fate_native_eye_gaze_preview`.
Actual integrated CMake/full regression deferred; do not reinterpret this
localized proof as a new production executable.
