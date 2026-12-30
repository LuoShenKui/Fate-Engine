# Explicit static scene actor ground placement

A real two-original-actor native viewport exposed an elevated static peer:
a manually-authored position Y of -0.02 m placed the model above the road.
Existing placement intentionally accepts exact XYZ, while routed actors use
their own signed navigation/support policy. Automatically changing those
authored values on load or Apply would be incorrect.

The scene-character inspector now offers **Snap draft Y to ground** only for
static scene characters. It suggests a new Y from the exact current draft
X/Z and current model bottom. It is read-only, leaves the descriptor untouched,
and the artist must separately select **Apply actor placement** to save.
Existing explicit placement, including deliberate elevated Y values, is
unchanged. Routed actors, player and standalone moving peers are excluded.
The code does not acquire a Jolt dependency in the native authoring library.

The suggestion uses the existing Recast collision navigation bake and
requires the exact X/Z to lie on a walkable polygon, not merely near its edge.
It refines voxelized navigation elevation with the unquantized, signed
collision triangle at the exact X/Z, under the existing 45° upward slope
criterion. It rejects ambiguous distinct support layers and corrections
beyond 0.75 m. Render-only decorations are excluded through the existing
`SceneGeometry::CollisionPositions/CollisionTriangles` path. Local model
bottom is measured from the actual skinned bind mesh, not assumed to be zero.
No actor ID, yaw, X/Z, primary player, Recipe, movement, or route logic changes.

## Actual Linux proof

Standalone replacement authoring/nav objects and matching PhysicsWorld source
linked with the pinned 4b33244a native project/Jolt/Recast libraries. A separate
real original pair fixture copy was used throughout.

| Measurement | Actual |
| --- | ---: |
| Authored peer draft Y | -0.0199999996 m |
| Suggested placement Y | -0.169999868 m |
| Actual skinned bind bottom | +0.0199998617 m |
| Resulting world mesh bottom | -0.150000006 m |
| Independent actual settled Jolt capsule feet | -0.149999082 m |
| Absolute difference | 0.000000924 m |

Synthetic flat, sloped and stacked-floor tests resolve exact collision
elevation; outside, eroded-nav-edge, unbounded vertical and nonfinite input
are correctly rejected. Real unknown actor, out-of-scene X/Z, excessive
height and NaN controls are rejected without file changes. The suggestion
leaves the saved Project intact. An explicit renderer preflight reject is
atomic. Explicit Apply, cold reopen, primary/scene/Recipe and peer identity
unchanged, and manual restoration of the previous elevated Y all pass;
the complete copied scene file set is byte-identical after restoration.

- Actual test binary:
  `98f6293e95218db0154d381fc86c5360cfdee695fe62db2835ae16f9203a636c`
- Actual CPU receipt:
  `f556fa3217479f4540ceb521f9eb813c6cd0aeeaa95d00691649a9064b340304`

The actual 4caedc79 integrated ground CPU and real-Project tests passed.
The first native graphical test failed before any actor selection because
the test looked for an ImGui window called "Hierarchy" while the real
production window is called "Scene Hierarchy". Correcting the test's
window name and adding stage-specific diagnostics preserves all existing
acceptance assertions; no production ground behavior or threshold changed.

The corrected test was compiled and linked against the exact archived
4caedc79 editor workspace/engine libraries and the unchanged pinned viewport
and third-party archives. Actual offscreen Vulkan/SDL/ImGui clicks passed:
select the real actor in Scene Hierarchy, click Snap draft Y (saved descriptor
byte-identical), click Apply actor placement (exact expected Y with same
XZ/yaw and stable actor identity), cold reopen, and explicitly restore the
previous elevated Y. The disposable project wrapper passed full file-set
byte equality. No test-only editor shortcut was used.

- Corrected actual native workspace test binary SHA-256:
  `33fe1c832743e5234271498c9ee19587380a213caaf552a9b5a64d63c1cb398e`
- Actual SDL UI result log SHA-256:
  `62be33de2f88797245575feddb4d39f719d07cc2853a24624e70ef6c5c5704ab`

This is a focused actual UI rerun, not a claim that the entire integrated
suite was rerun. Use the private elevated static actor Project option
`FATE_NATIVE_TEST_REAL_STATIC_GROUND_PROJECT`. The reusable CTest wrapper
takes a disposable full Project copy and checks byte-identical source
closure after CPU or UI execution. Native ImGui test mode
`--scene-character-ground-snap-ui` exercises the real UI.

No actual original art, private Project, or capture file is included.
