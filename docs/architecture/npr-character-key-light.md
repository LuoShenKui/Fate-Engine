# NPR-01: Character key light spaces

The native Fidelity preset remains the source of the authored light space.
The scene key and the character virtual key are separate. A camera orbit,
character turn, or edit of the character key may not change the environment
key. Both the shaded character and its outline use the same resolved vector.

Optional signed Fidelity fields, inside the existing version-1 preset:

```json
{
  "actor_key_light": [0.32, 0.48, -0.81],
  "actor_key_space": "camera"
}
```

- `world` (default): a fixed world-space direction. Existing presets keep
  their original result, including an originally shared key when neither key
  is independently overridden.
- `actor`: use the skinned character's model rotation, not its translation.
  Axes are the native avatar's model axes after import.
- `camera`: use the same view basis as the render pass, without translation.
  Local +X is screen right, +Y is screen up, and +Z points into the scene.
  A negative local Z places the key toward the camera.

An explicit space without an explicit finite nonzero character vector is
invalid. The character-light panel can preview a different space; Apply and
Save persist the pair without changing the signed Fidelity preset. Existing
Recipe arrays still inherit the preset's axes. An explicit Recipe edit stores
`{"direction":[0.32,0.48,-0.81],"space":"camera"}` in the same map. Changing
the dropdown deliberately reinterprets the numeric direction in the new axes;
it does not attempt to preserve a frame's appearance when changing spaces.
Scene keys are unchanged. Orthographic authoring and runtime perspective each
resolve against the actual view being rendered.

**Acceptance:** A fixed-world key is unchanged when orbiting and turning the
avatar. A camera key follows yaw and pitch and is unchanged by an avatar turn.
An actor key follows the avatar turn and is unchanged by camera orbit.
Translation does not affect any key. Under the same camera, toggling character
light spaces must not change pixels outside the character and its outline.
Capture both face and outline views before claiming visual acceptance. Story
states and additional face SDF coverage are separate requirements.

The optional signed `actor_shadow_tint_linear` field adds a linear RGB
multiplier to the character's shadow bands only (each channel 0 to 2). It
does not change the brightest band, alpha, environment or independent eye
catchlight. The profile itself supplies the palette; this is not a general
hue-rotation filter and a preset without the field is unchanged. Use a world
key with the same pose and light direction for the technical tint comparison.

### Mood states

A signed Fidelity preset may supply `actor_moods`, an ordered table of stable
IDs, labels, key direction, key space and shadow tint. The starter Bishoujo
table contains Sunny Afternoon, Sunset Backlight, Oppressive Overcast, and
Extreme Dramatic. These are starting points, not finished cinematic grades.
Native Play/standalone **F7** cycles these four states and then Base; **F6**
changes Fidelity and resets the mood to Base. Old Fidelity presets without a
table retain their appearance and ignore F7.

The runtime can select a mood by ID (the same entry point used by F7), or reset
with an empty ID. An unknown ID leaves the prior mood untouched. Neither scene
key nor project or saved Recipe changes. Story event binding and palette
authoring UI are not part of the first state-table integration.

## Boundaries for authored camera morphs

- The native character GLB/VRM importer retains morph positions, normals and tangents as shared, bounded delta streams. Target ordering, names when present, and glTF node-over-mesh default weights are retained per primitive. Missing names do not become invented asset identifiers.
- A future signed look binding should identify a target by an explicit authored selector and reject ambiguous/missing targets. The imported default weights are metadata at this stage; neutral remains the renderer default to avoid changing existing looks.
- Position and normal deltas blend in bind space before skinning. Keep normal normalization in the skinning/render stage, not between targets. Tangent deltas are retained but not evaluated because the current character vertex stream has no tangent channel. An authoring layer must report that limitation, not claim tangent correction.
- Base vertex sharing cannot determine the converted stream on its own. Runtime sharing must also compare the active morph sources and weights. All character color, depth, stencil, and outline draws for a camera must consume the same deformed positions; physics keeps the original collision representation. Account for editor preview and game cameras differing before selecting an update/cache strategy.
- Importer tests use two primitives sharing a base stream with different position targets; they verify node/mesh defaults, packed sparse overrides over an interleaved base, malformed/non-finite input rejection and bind-space-before-skinning order. This is an import/math gate, not rendered camera-curve or art acceptance.

A digest-verified material slot may opt in via `camera_morph` with exactly `target`, `head`, `yaw_degrees`, `pitch_degrees`, `yaw_radius_degrees`, `pitch_radius_degrees` and `peak_weight`. The named position target must be unique on each primitive using the slot; named head uniqueness and finite bounds are checked on load. The resulting binding is stored on each primitive because a shared stream can use different target indices. Presence in `--check-project` reports successful binding, not that a render pass applied it.
