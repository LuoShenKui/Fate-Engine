# NPR regional diffuse normal guide

Technical-art issue: Blender/glTF `NORMAL` currently supplies both diffuse
ramp shading and inverted-hull outline extrusion. A flattering painted
normal can move an outline in the wrong direction; flattening shadows should
not require changing the avatar topology, garment solver, or an ordinary
material's geometric normal. The existing `Artist.<name>` semantic/region
ramp override chooses a palette, not the direction used to select a band.

An optional **signed character material profile** field adds a narrowly
scoped, topology-independent directional reference. Example for a chest
panel (material and rig names are authored by the artist, not engine IDs):

```json
{
  "semantic": "Cloth",
  "region": "Artist.ChestPanel",
  "ramp_normal_guide": {
    "direction": [0, 0, 1],
    "strength": 0.65,
    "node": "Chest"
  }
}
```

- `direction`: three finite numeric components in [-1,1], length >= .001.
  `strength`: numeric linear blend amount [0,1]. Omit `node` for actor-local
  direction; a node must be a unique non-empty imported rig name. No fixed
  vertex indexes, topology, texture or external resource are required. The
  optional joint reference follows its posed directional basis before actor
  yaw, excluding translation. The transformed vector is normalized; this
  is an art-direction reference, not a geometric surface normal. A singular
  runtime direction falls back to ordinary shading, not invalid pixels.
- The shader computes the usual diffuse ramp coordinate `d`, then blends it
  with the guided direction's light coordinate. Existing signed vertex bias
  remains a subsequent threshold offset. We blend **coordinates**, not
  normals, so opposing directions never create a zero-normal singularity.
  Strength zero (or missing field) bypasses all new shader arithmetic.
- The same asset guide is independent of the Fidelity palette: Classic Cel,
  Bishoujo and Volumetric Anime still apply their own material ramps, light
  direction and feature toggles. Independent character moods and final
  exposure still govern the result. This does not create a fourth style.
- Valid only on an assigned ordinary opaque/masked slot. Eye, Face, Line,
  explicit face SDF/reveal layers and blended materials reject the guide;
  the face SDF owns its specialized threshold. Hair highlight geometry,
  physical/cloth data, outline geometry and width, base texture, alpha,
  depth and stencil are unchanged. Use a dedicated face SDF for facial
  shadows and per-vertex bias for local authored detail, not a replacement
  mesh or broad shader trick.
- Reset guide, bias and ink on every ineligible draw. The plain-3D comparison
  must disable all three; previously it still used the signed vertex bias
  even while its other NPR layers were hidden. This corrects the debug mode,
  not the legacy styled result.

## Reproducible evidence gates

`fate_native_character_ramp_guide`: actual C++ direction resolution with
9,260 nonzero grid directions and explicit translation, yaw, joint, scale,
zero strength, invalid and degenerate cases. This is arithmetic acceptance.

`fate_native_vulkan_ramp_normal_guide`: existing pinned CC0 compatibility
fixture, same GLB and other signed material entries; one cloth slot with a
positive guide, one properly signed strength-zero control. Actual readbacks
across all three Fidelity styles and opposite light controls must change
pixels only on the guided slot (paired marker captures), no alpha change,
exact zero-strength and plain debug. Signed malformed schema, zero vector,
non-numeric/out-of-bounds strength, missing node and protected material
requests must be rejected by the normal project loader. Compatibility test
only: original Fate DCC artwork, physical GPU and artist/product acceptance
are separately gated. Editor UI authoring and independently sculpted
per-vertex lighting/outline normal streams remain future work.

## Native artist workflow

In the saved Project's primary-character material Inspector, **Edit ramp
normal guide** opens a dedicated draft. Pick a real assigned eligible slot;
Face, Eye, Line, face-layer bindings and blended materials are intentionally
absent. Set local XYZ direction, strength and Actor local or a unique
imported rig node (selected from the rig names, not a numeric index). The
control validates both the bounds and bind-pose directional resolution.
Zero strength, disabling, or **Reset to geometric shading** removes the
optional guide on Apply. Cancel never authors a revision. Current settings
load from the signed profile on open or slot selection.

**Apply ramp guide revision** calls the same `NativeEditSession` digest-backed
material revision transaction used by other artist tools. This API requires a
preflight callback; the actual editor prepares its existing scene renderer with
the candidate before publishing the Project descriptor. Stale descriptors,
malformed guides, no-ops, protected materials and a refused preflight leave the
saved descriptor and earlier signed profiles untouched (no abandoned new
revision file). Strength-only edits preserve unchanged JSON channels and rig
name; only the selected slot's guide is authored. No GLB, texture, scene,
Recipe or motion asset is replaced.

`fate_native_ramp_normal_guide_authoring` stages the existing pinned CC0
compatibility model in a disposable project and exercises the actual signed
loader and authoring transaction: slot/node eligibility, invalid values,
mandatory preflight, rollback, cold reopen, stale/no-op rejection, independent
slot composition, strength-only change, zero reset, and exact content-addressed
profile replay. This does not simulate actual mouse/viewport acceptance. Native
UI and artistic approval remain separate graphics gates.
