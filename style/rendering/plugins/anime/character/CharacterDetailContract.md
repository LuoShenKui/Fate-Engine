# Anime Eye and Hair Detail Contract v1

Track: `NPR_ARTISTIC`; Style: `ANIME`. These are semantic material-level extensions of the programmable ramp, not a PBR specular stage. The following is the host-neutral input contract implemented by the Unity adapter 0.3.0. It does not change the existing ramp JSON schema or the physical mesh, collision or animation runtime. Detail settings currently live on the adapter component; portable JSON serialization of these settings remains a separate task.

## Eye

- Semantic: `Eye`. Raw mesh UV0 (not base-map tiling). Linear data mask: R=iris region excluding pupil, G=authored catchlight shape, B=lower iris fill mask. A unused. Masks in [0,1]; clamped textures recommended. The asset artist places the catchlight; it is not a reflection probe, refraction or dynamic corneal simulation.
- Ramp channel floor in [0,1]: `ramp + (max(ramp,floor)-ramp)*iris`. Never dims an already bright ramp; outside iris leaves the base ramp unchanged.
- Lower fill: `linearFillRGB * iris * fillMask * fillStrength`, strength [0,4]. Catchlight composites after fill: `lerp(surface,linearCatchRGB,glintMask*catchStrength)`, strength [0,1]. Both color vectors have finite channels [0,4]; values above one intentionally allow HDR. No promise of display brightness under tonemapping.
- G is independent of R, so a painted glint can extend across the pupil. It remains fixed in UV, independent of light and view. No eyelid/eyelash geometry changes, iris parallax, eye motion or occlusion.

## Hair

- Semantic: `Hair`. UV0 flow texture in linear data space: RG encode signed tangent-plane direction via `2*RG-1`; B primary streak mask; A secondary streak mask. Preserve alpha on import. Tangent basis derives from the mesh tangent plus handedness (including mirrored object transforms). Near-neutral flow (length squared <=0.0004) uses the mesh tangent. Missing/degenerate tangent or half-vector suppresses highlight rather than inventing an axis.
- Key and view directions are normalized; H = normalize(key+view), coordinate = dot(flowTangent,H). This is a signed artistic band placement coordinate, not a physically calibrated lobe. For each band: center [-1,1], half-width [0.001,1], softness [0,0.5], strength [0,4], independent linear RGB [0,4]. Softness defines a smooth region around the half-width boundary; if zero the boundary is inclusive. Overlapping bands add. Front gate = saturate(N·L*4)*saturate(N·V*4); neither band contributes on unlit/back-facing surfaces. Camera motion changes view-dependent streak positions. No hair self-shadow or face shadow casting.

## Binding and compatibility

`AnimeRampBinder.Apply` resolves canonical semantic plus optional region; `AnimeDetailBinder.ApplyEye/ApplyHair` explicitly selects the corresponding specialization and uses the same renderer/material slot property block. These explicit low-level calls require a matching role supplied by the caller; Inspector `AnimeRampBinding` validates the semantic and exclusive specialization before binding. A semantic change clears incompatible detail; `AnimeFaceBinder.Apply` clears Eye/Hair and vice versa. Default and disabled modes preserve the previous Ramp equation. A slot must have a single owning controller. Shared materials and world facts are not modified. Detail textures and tangents are asset inputs; no name heuristics.

## Acceptance gates

1. CPU test compiles the scalar HLSL include as C++ and checks inclusive hard boundaries, soft transition, iris masking, glint independence, flow length, mirrored signed band and light/view gate. Existing ramp/face arithmetic regressions must pass. This does not compile the Unity shader.
2. Unity Edit Mode tests validate settings, slot isolation, invalid-input no-write, specialization switch and stale-mode clearing. Test actual shader import and compile in Unity 2022.3/URP 14.0.11 (proposed baseline).
3. Character Detail Lab: A/B cards under fixed profile. Capture 0, +/-30, +/-60 degree light yaw, view 0, +/-30 degrees. Disable each specialization: image must return to baseline at the same position/view or compare fixed-camera sequential toggles of the same mesh. Verify eye glint remains in authored UV as light changes; primary and secondary hair masks separately disable each band; check negative scale, invalid tangent and missing flow fallback on an explicit mesh fixture. Record screenshot, profile/map hashes, host/graphics API, expected vs actual. These are pending Unity tests, not completed visual criteria.
4. Real character acceptance requires a licensed asset and art-approved eye and hair textures, face/hair interaction and animation checks. No performance claim or art-quality certification until measured.
