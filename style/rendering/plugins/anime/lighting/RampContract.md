# Programmable Cel Ramp v1

This module is part of `NPR_ARTISTIC / ANIME`; it consumes a normalized artistic light coordinate rather than a PBR lighting result. The profile is host-independent data, the actual shader and binder live in the Unity adapter. See `docs/RenderTracks.md`, `docs/AnimeRenderStylePRD.md`, and `style/rendering/contracts/anime-ramp-profile.schema.json`.

- `colors` are **linear RGB multipliers**, not sRGB colors (1–8 entries, each component 0–4).
- N colors require N−1 strictly increasing thresholds in (0,1) and N−1 half-transition widths in [0,0.5]. AA optionally widens by 0.75 times the input derivative; overlapping edges are blended sequentially, not forced into disjoint plateaus.
- Host input direction is world-space surface-to-light. The initial adapter maps `dot(N,L)` to [0,1]; future face/eye/hair/light interpreters may supply a different coordinate without changing this ramp.
- Semantic override priority: exact semantic and region, semantic with empty region, default ramp. `Skin/Face` maps the experiment's `face`; `Generic/Line` maps the experiment's `line`. `Accessory` is a region, not a replacement for the canonical material semantic. No asset is required to bind a Unity shader.
- Full JSON validation: schema + semantic cross-field checks. The adapter validates values, lengths, ordering, identity and keys, but Unity JsonUtility is not a strict JSON Schema validator.

`style/profiles/anime/programmable-cel-v1.json` is a port of the v0.2 five-band example, not a visual claim about a named anime. Legacy profiles include additional lighting/face/hair rules, so a Ramp alone cannot reproduce their complete look.
