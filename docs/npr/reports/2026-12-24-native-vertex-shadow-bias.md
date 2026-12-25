# Native per-vertex artist shadow threshold (N94)

## Contract

The native skinned asset imports the opt-in glTF custom vertex attribute
`_FATE_SHADOW_BIAS`: dense FLOAT SCALAR, one finite value per POSITION in
[-1, 1]. Missing means neutral zero. Sparse or normalized encodings, invalid
type/count/data, and nonfinite or out-of-range values fail closed. It is
independent of the existing glTF COLOR_0 outline alpha channel.

A signed character material profile can specify
`vertex_shadow_bias_strength` in [0, 0.5], default 0. A positive strength
requires an explicit stream for every primitive of that named material and is
limited to ordinary opaque or cutout surfaces, not Eye or specialized face
fields/reveal layers. The renderer interpolates the bias and computes the
ordinary cel ramp coordinate as saturate(normal-light coordinate + bias ×
strength) before antialias derivatives. No alpha, outline, light direction,
exposure, camera geometry, texture or world simulation is altered. Per-draw
uniforms reset to zero for unbound slots. Total darkness remains governed by
the existing final exposure multiplication.

The authoring tool `native/tools/author_vertex_shadow_bias.py` accepts an
explicit map of material → POSITION accessor → bias list. It appends one
accessor to each affected original shared geometry stream and preserves the
original GLB BIN prefix. Only indexed vertices of selected slots contribute;
other vertices remain neutral. If two materials share the same physical
vertex and request different biases, it rejects rather than splitting the
physics stream. Every primitive sharing the original stream receives the same
new accessor, preserving the skirt/body solver's existing shared-skin
contract. The material opt-in decides which primitives display paint.

## Verification gates

- Official Linux Vulkan runtime compiled/linked:
  `ab483de4c4d8ea60f4142ce1eea1490aef7be1ad4ae40daa796ba733aeccef63`.
- Native importer fixture CTest completed: 11 import cases (legacy neutral,
  shared, explicitly split unbound geometry, 8 invalid encodings) and 7 invalid
  author maps including conflicting shared vertices and prior-paint overwrite.
  Zero failures. The new registration raises the expected total to 170.
- Actual original Shino asset with shared stream 97: 1,424 top and 742 skirt
  vertices receive distinct signed bias values in the same accessor 179. All
  original BIN bytes, material definitions, nodes, skins, primitive indices
  and other attributes are preserved. Source SHA
  `1a818463088f656e90a5f34054a7ecf01c94c3a46a8715c1c4c596b0d85178e2`;
  derived SHA
  `92e5e97dd040ea34f3393a1b2a926502134527f40a0c51e7c835228286d21e21`.
  Real signed project checks accept unbound/top/skirt/both and reject excessive
  strength, missing stream and protected face request.
- Real native legacy control and painted-but-unbound comparison: both 168
  frames / 12 raw images match the prior N90 source-hidden package exactly
  (aggregate SHA `387f01bbe29681f0741466a264cf45ebc7bc77c6a73563649bd2b18e8c5efd63`),
  and all motion, camera, cloth contact and NPC trajectory logs match.
- Independent positive top/skirt/both comparisons, multi-light/camera and
  final formal regression/package remain pending at time of writing. Human
  images must use the N91 sRGB display transfer; raw hashes remain linear.

## Actual 360° source comparison (first candidate)

The five actual native runs covered 840 logical frames and 60 actual
720p linear RGBA captures. Every frame's logged pixel hash was checked.
The base and stream-only unbound controls are pixel-exact with N90.
Top-only, skirt-only and combined binding produced nonzero changed pixels
in each captured frame, with alpha and all dynamic traces identical.
Combined pixels changed across the 12 frames were
3032, 7301, 8895, 5188, 935, 2415, 2039, 2481, 2724, 2349, 2426, 2343.
Zero changed pixels were outside the union of the two individual material
effects; six pixels expected from that union canceled in combined
edge/overlay composition. All physical and NPC trajectories remained exact.
The actual display-corrected A/B sheet has been reviewed and delivered.

The waist dark patch survives this feature, including stationary samples.
It is not accepted as desired illustrated detail; its source must be
diagnosed rather than concealed by palette tweaks. The result verifies a
reusable artist shading control, not final anime art. 170 formal CTest
cases are running, then independent packaging and night/stereo verification.

## Formal source-hidden package acceptance (06:57 CST)

All 170 registered Linux Release tests completed with exact per-test JUnit
receipts, zero failed/skipped, same official binary
`ab483de4c4d8ea60f4142ce1eea1490aef7be1ad4ae40daa796ba733aeccef63`.
The independently staged signed package ran with source directory hidden:
two actual rigs, 168 frames, exact dynamics, 12 exact raw RGBA frames against
the selected both-slots candidate. Aggregate raw hash
`e0ae83bb3ea424ecd234821775d4e6765934be4e34f9c012282ec2a8b4140570`.
Package archive SHA-256
`f346b9faa568bb8c4cdb99c043a5e9f7c664f79e01eef2bd24f9e82b237efce8`;
76,471,033 bytes. Source restored. Formal technical acceptance only.
Dedicated N94 night/stereo, artist quality and physical devices remain open.
