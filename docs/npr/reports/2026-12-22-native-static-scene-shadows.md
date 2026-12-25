# Native directional environment cast shadows

**Scope**: static opaque environment caster and flat/textured environment
receiver. This is not a baked contact decal or a change to the character's
key light. Refer to R05 / M06, M09, M10 and V07-N01. Existing presets are
unchanged unless their signed Fidelity adds this optional style:

```json
"scene_shadows": {
  "strength": 0.66,
  "softness_texels": 1.25,
  "tint_linear": [0.52, 0.66, 0.85]
}
```

All components are validated at loading, including the existing preset
signature. Strength zero is the off case. The scene key can already be
edited via the original Recipe override; it does not redirect the role key.

The static pass fits an orthographic D32F map to opaque scene geometry,
excluding the panoramic sky and every blended batch (including hidden
Jolt support). It reserves a view before the existing camera occluder,
viewport, editor and readback views without changing their relative order.
The depth-only program uses a native world-space view. Flat and textured
receivers sample the separate depth texture with point comparison and an
optional three-by-three kernel. Backend depth range and UV origin are
explicit. The world-space depth map is cached until the scene key changes;
a moving camera/animation does not clear or recast static geometry.
Existing off-mode programs and actor shader programs are unchanged.

## Reproduce

- `ctest -R 'fate_native_(scene_shadow_profile|vulkan_scene_shadow)$' --output-on-failure`.
  The CPU entry test exercises valid, off, legacy, unsigned, malformed
  and out-of-range signed profile cases. The graphics test uses actual
  flat and textured receivers, a known caster and alpha-zero and sky negative
  controls; X/Z light reversal, asymmetric geometry, exact A/B/A, cached
  repeat, independent role key and invalid-style refusal.
- `python native/tools/author_street_scene_shadows.py <fit-returns> <fit-shadow>`
  or add `--sunny-scene` for a high angled scene key independent from the
  original actor presets (used for the actual street art review).
- `fate_native_scene_shadow_test --project <shadow-project>/fate.project.json <new-captures>`
  accepts the signed real Shino project. Use the static-only pair to locate
  changes from shadow receivers, and compare the same camera/role in the
  actual street. All role pixels in both authored shots must stay unchanged.
- Moving comparison: `verify_street_scene_shadows.py <capture-root> [--sunny]`
  expects two 168-tick pairs (center and garden crossing), raw 96-image
  per-route sequences with matching hashes, exact camera/pose/root/ground
  trace, perceptible projected shade and no unexpected brightening.
  With `--sunny`, the control has the same independent scene key and omits
  only the shadow style, not the key override.
- Package/export: use original editor Play/Stop and the signed project
  staging tool, remove source project and verify the relocated bundle and
  native traversal fixture.

**Evidence separation:** source present, six Vulkan shader stages and C++
Release compile, software Vulkan directed cast/receiver cases and native
street/editor/package tests passed. Metal source compilation is only a
source probe. Real GPU hardware performance, desktop swap-chain review,
final animation/art, dynamic actor cast onto ground, arbitrary moving caster,
cascaded large-scene shadows and direct shadow strength authoring UI remain
unaccepted. Scene shadow settings are signed Fidelity data in this slice,
not yet a dedicated inspector control.
