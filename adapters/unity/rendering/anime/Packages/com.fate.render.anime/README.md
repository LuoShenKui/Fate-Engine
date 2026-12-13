# Fate Anime Renderer — Unity adapter 0.5.0

First production-path implementation under the original `adapters/unity/rendering/anime` boundary; no dependency on the archived Three.js experiments. Development target is Unity 2022.3 / URP 14.0.11 (initial explicit baseline, not an already verified engine requirement). The package provides the independent `Fate/Anime/ProgrammableCel` shader, JSON profile loader, semantic selector, and per-material-slot binder.

## Setup (requires Unity verification)

1. Create/open a Unity 2022.3 URP project, add this package using Package Manager > Add package from disk > `package.json`. Use Linear color space. Create a material using `Fate/Anime/ProgrammableCel` and assign it to a mesh.
2. Import `style/profiles/anime/programmable-cel-v1.json` into the project as a TextAsset. Validate the source against the schema and semantic rules before import.
3. From a Unity script, call `AnimeRampProfile.Parse(profileAsset.text)` and `AnimeRampBinder.Apply(renderer, 0, profile, "Cloth", "", new Vector3(-0.55f,0.6f,1f))`. For the face choose `"Skin", "Face"`. Renderer slot must use the shader; unbound slots are magenta. Explicitly bind all slots and reapply on style/light change.
Alternatively, add `AnimeRampBinding` to a GameObject and assign Renderer, material slot, profile TextAsset, semantic, region and key direction in the Inspector. Use its context menu to reapply. In a test-enabled Unity project, add `com.fate.render.anime` to the manifest `testables` array and run its Edit Mode tests. They have not been executed here.

4. Compare sphere fixture, then independent material slots, and then real assets. This slice is opaque with optional alpha cutout. It has no shadow caster/depth-only pass, internal structure lines, physical eye reflections, transparent sorting, skin correction, or render graph executor. Do not represent it as a complete renderer. Property blocks may prevent SRP batching; measure later. Unity/URP import, C# compile, HLSL compile, rendering and performance remain unverified here.

The C++17 cross-check compiles the exact ramp include under a small vector/intrinsic shim and compares its arithmetic to experiment v0.2 fixtures. It is not a GPU or Unity compilation test.

## Face threshold module (0.2.0)

The opt-in Skin/Face threshold branch reuses the programmable ramp; see the repository `style/rendering/plugins/anime/character/FaceThresholdContract.md`. Assign a linear red threshold/green protection map, head axes and coordinates in AnimeRampBinding. Import the Face Lab sample via Package Manager for a procedural A/B fixture; see its README. This is an authored threshold field, not mesh SDF generation or actual nose/hair shadow casting. CPU arithmetic tests run in CI; Unity import, rendering and Edit Mode tests remain pending.

## Eye and hair detail (0.3.0)

On `AnimeRampBinding`, explicitly select `Eye` + `useEyeDetail` or `Hair` + `useHairDetail` (one specialization per slot). Assign linear data maps and colors; see `style/rendering/plugins/anime/character/CharacterDetailContract.md`. Direct hosts can apply the ramp then call `AnimeDetailBinder.ApplyEye` or `ApplyHair`. Hair requires valid mesh tangents, and has two independently masked highlight bands. Missing tangents fall back to the unmodified ramp. Import **Character Detail Lab** from Package Manager Samples to compare both branches against plain Ramp on procedural meshes. This package retains Face Lab. Test actual shader import and visual output in Unity before merge.

## Pixel-width outlines (0.4.0)

Add `AnimeOutlineFeature` to the active URP Renderer Data (Renderer Features). After binding the Ramp, use `AnimeOutlineBinding` or `AnimeOutlineBinder.Apply` per material slot. Width and linear ink color interpolate with artistic lighting, optionally weighted by vertex alpha. Import Outline Lab for near/far and orthographic/perspective comparisons. See `style/rendering/plugins/anime/outlines/OutlineContract.md`. This is an expanded hull pass; no guarantee of exact rasterized line thickness, internal lines or temporal/VR stability. Unity render validation pending.

## Artistic lighting (0.5.0)

Import a canonical JSON from `style/profiles/anime/lighting/` (or use the Lighting Lab sample presets). Apply Ramp first, then use `AnimeLightingBinding` with the same material slot and semantic/region; select scene or character rig explicitly. Direct hosts can call `AnimeLightingBinder.Apply` and `Disable` on changes. Separate key/fill/rim roles, environment tint and material response weights preserve the independent NPR track. The selected key is shared by forward/face/hair and outline; fixed eye catchlight is composited last. There is no automatic Unity Light discovery or physical shadow integration. See `style/rendering/plugins/anime/lighting/ArtLightingContract.md` and Lighting Lab. Unity GPU and Edit Mode validation are pending.

### Unity 6 host validation target (development branch)

The checked-in Fate host pins Unity 6000.0.0f1; its manifest does not yet activate URP. The repository's isolated host gate targets URP 17.0.3 without replacing the production project's active renderer. Build-time URP 17 detection enables the native Render Graph implementation of `AnimeOutlineFeature`; URP 14 and URP 17 Compatibility Mode retain the existing execution path. Both schedule the same opaque material pass after opaque draws. The native pass preserves existing color and uses depth read-only. The source change is not a Unity 6 support certification or proof of outline rasterization. See `docs/npr/Acceptance.md`.
