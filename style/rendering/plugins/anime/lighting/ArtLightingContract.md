# Artistic lighting contract v1

Track: NPR_ARTISTIC / ANIME. Input is authored lighting semantics, not PBR shading. The World Kernel remains unchanged. `style/rendering/contracts/anime-lighting-profile.schema.json` specifies portable JSON; canonical example profiles are in `style/profiles/anime/lighting/`. The lighting profile composes with, and does not replace, the v1 Ramp profile. Validate against schema and cross-field checks before import; JsonUtility runtime validation is semantic, not full JSON Schema validation.

## Rig selection and role priority

A rig contains one explicit world-space directional key, fill and rim. Each has linear RGB in [0,4], artistic strength [0,4], direction magnitude [1e-6,1e6] (normalized by host), band threshold [0,1], half softness [0,0.5]. Key threshold/softness are reserved and ignored: the Ramp and Face threshold maps define primary shadow regions. Environment RGB is [0,4] and weight [0,1]. `scene` is mandatory; `character` is optional. An explicitly selected character rig replaces scene rig in its entirety when present, otherwise falls back to scene. One slot has one active rig, independent of other slots; there is no automatic physical-light ranking or blending of competing rigs in this version. Host supplies the selected light semantics and calls Apply on changes. Exact semantic/region response > same semantic with empty region > default response. All four response weights [0,1]. Use `Skin/Face` and `Eye` for artistic protection weights; `Hair` and `Cloth` can retain stronger rim or fill. Zero key response neutralizes key color/intensity, not direction.

## Evaluation order

1. Select effective key direction (legacy Ramp key when disabled). Forward shading, face threshold, hair highlight and outline use the same effective key.
2. Evaluate Ramp + Face/Eye/Hair specialization. Keep fixed eye catchlight for final step.
3. If enabled multiply each surface channel by `lerp(1,keyRGB*strength,keyResponse)` and `lerp(1,environmentRGB,environmentWeight*environmentResponse)`.
4. Add `baseRGB*fillRGB*fillWeight` from a half-Lambert threshold; add `rimRGB*rimWeight` from view edge and directional gate. No physical BRDF, occlusion or energy conservation. HDR values are permitted. Rim is gated to front-facing samples; the hard front-face cutoff is deliberate for opaque surfaces. No tone mapping is added.
5. Composite fixed eye catchlight last, then output. Outline uses effective key only; ink color is not tinted. Disable restores legacy key and bypasses tint/fill/rim; no shared Material or world mutation. No per-frame parsing required: the host applies on change.

## Acceptance

Portable scalar tests compile the HLSL functions using C++17 and cover hard/soft thresholds, zero response, directional rejection, identity and sweeps. JSON schema/cross-field tests validate four canonical presets, sample byte parity and invalid input. Unity Edit Mode tests cover rig priority, semantic overrides, invalid-input rejection and slot isolation; these require Unity. The Lighting Lab fixture allows visual A/B comparisons, proposed baseline gate within 1/255 per channel with disabled temporal/post effects. Test actual URP compilation, actual GPU screenshots, skin/eye/hair/outline integration, changing light directions, and material slot isolation before merge. Scene light discovery, multiple competing sources per role, cast shadows, local light attenuation, authored light volumes and a unified whole-style manifest remain future work.
