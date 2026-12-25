# Artist-directed native hair light and silhouette

This extends the existing Fate character detail shader, not a second rendering
pipeline. Existing materials retain the original directional hair highlight.
The signed per-material `hair_band` optionally declares:

```json
{
  "image": "F00_000_Hair_00_spe",
  "center": 0.68,
  "width": 0.22,
  "softness": 0.04,
  "strength": 0.38,
  "view_response": 0.2,
  "highlight_tint": [0.14, 0.24, 0.38]
}
```

The response [0,1] mixes an authored, UV-stable painted band with the legacy
light/view-normal band. Response 1 means the original calculation; omitted
tint is the original linear RGB [0.21,0.33,0.53]. The authored component receives
a mild actor-key lighting factor without sliding with the camera. Hair detail
off still disables the whole band. A user can therefore choose flat graphic,
partially view-responsive or original dimensional highlights without changing
materials outside the selected slot. Invalid type, nonfinite and out-of-bounds
values fail project load. Accessory artwork is independent from the hair mask.

The example CC0 Shino review tool pins the existing curated asset digest,
append-only authors a less striated highlight mask from the true UV mask, and
can widen seven specified lower front hair locks below Y=1.43 m. It uses the
actual authored cross-section UV lanes, preserves all original binary bytes,
UVs, rig, skin weights, author normals, face morphs and other vertices and caps
displacement at 3.5 mm. This is a character-specific art authoring operation,
not a general deformation imposed on other rigs. A bright thin slit that remains
when specular is off can be geometrical exposure of a white shirt; don't treat
it as a lighting-only defect or recolor a separate blue clip.

The native smoke capture has an opt-in `FATE_NATIVE_SMOKE_STREET_MORPH_HD=1`
for six 1280×720 direct raster samples using the same logged logical ticks as
the original 640×360 full orbit. It does not change normal gameplay resolution
or claim a hardware performance pass. Existing full 96-frame mode remains
unchanged. HD samples retain actual on/off/on hash checks and bounded raw
output. The review script verifies raw hashes, trajectory and separate lower
lock comparison; no pixel metric by itself signs off aesthetics.

The wall proof selects explicit, route-specific foreground gates. The default
legacy fixture remains unchanged; a revised character start/route needs
preselected world positions where the slab actually lies between camera and
actor, with visible clear/away controls. Facial trace must remain identical
across the three visual-only variants (walk and sprint). A zero difference in
the clear view does not prove occlusion.

See [NPR acceptance library](../npr/Acceptance.md#v02-n04-原生艺术发束与轮廓).
