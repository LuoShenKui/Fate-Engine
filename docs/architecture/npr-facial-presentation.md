# Native authored facial presentation (VRM 0.x)

This module extends the existing C++ character import, native project, and bgfx
renderer. It does not create another character engine, scene format, or demo
runtime. Facial expression is independent from the actor lighting, camera-driven
cheek corrective, Jolt world transform and Ozz skeleton. Legacy GLB/VRM projects
with no facial configuration retain zero morph expression weights.

## Data contract

The native importer preserves geometry-only VRM 0.x
`VRM.blendShapeMaster.blendShapeGroups` binds using the actual glTF mesh and
local target indices. Material splits on the same mesh receive the original
bind; unrelated meshes do not. VRM percentages normalize to [0,1]; binary
groups use the authored binary state. Optional malformed metadata disables the
expression map instead of indexing a wrong target. Explicitly requesting an
unavailable ID rejects project loading. Named custom groups use `custom:Name`.
Material-value expressions and VRM 1.0 expressions are not yet supported;
neither is advertised as implemented or approximated.

A project opts into a presentation profile in its existing `character` object:

```json
"facial_presentation": {
  "expression": { "id": "joy", "weight": 0.35 },
  "blink": { "id": "blink", "period_seconds": 3.5, "duration_seconds": 0.25 }
}
```

Either entry may be omitted. IDs must exist on that character. The idle
expression and blink IDs must be distinct. Blink period is 0.7–30 seconds and
duration is 0.1–0.45 seconds, at most half the period. An optional validated
`blink.preserve_expression` names a distinct continuous authored subset of the
base expression (see below). All quantities are
bounded and finite. The demo can use a shorter period for deterministic
acceptance; a natural timing value remains art direction, not an engine
constant. No new external dependency is introduced.

## Presentation and render contract

- Expression samples publish only when the existing `CharacterPoseExposure`
  publishes; actor hitstop holds the facial state and does not advance its clock.
  Root, collision, input and camera still follow their original clocks.
- VRM 0.x has no explicit eyelid override mask. Summing smile-closed lids and a
  full blink can collapse eyelid geometry, so this first implementation
  crossfades the base expression into the authored blink by default. A signed,
  opt-in independent preserve group allows the same base mouth contribution
  during blink: base * (1 - blink), blink, and preserve * base_weight * blink.
  The importer must see a distinct continuous preserve group that is an exact
  component-wise subset of the original base position and normal deltas, and
  has no support overlap with any active blink delta, even cancelling terms.
  For preservation, affected primitives use a single original base and preserve
  term; aliasing target indices is invalid. Validation follows the same shared
  stream identities and 65,536 vertex / 12-expression-term limits as drawing.
  Invalid or unavailable subsets reject the descriptor; legacy omission still
  crossfades as before. The Shino author tool pins the selected mesh, takes only
  original joy data with no blink support below a boundary derived from the
  actual mouth/eye material regions, and appends that group without modifying
  any original vertex. This is asset art, not a universal author mask or an
  inferred new shape for other rigs.
- The renderer uses an actual authored mesh morph before CPU skinning, not
  manipulated texture pixels. It deduplicates shared decoded streams by
  source/skin/delta/weight identity and bounds active unique vertex work and
  persistent expression buffers to 65,536 vertices. A primitive admits at
  most 12 expression terms plus the existing 4 camera correction terms.
- The camera-independent deformed stream feeds color, internal layers, outlines,
  hard depth and caster geometry. Only the view-dependent correction is transient.
  Facial weight changes invalidate the actor shadow; camera rotation must not.
  An invalid expression mix or rejected resource budget cannot silently activate
  a different group.
- The original project editor Play and independently staged runtime consume the
  same descriptor. Interactive per-expression editor authoring, event-driven
  narrative controls, VRM 1.0, facial lip sync and per-region overrides remain
  future work.

## Verification

The permanent CPU and Vulkan regression gates are described in
[the NPR acceptance library](../npr/Acceptance.md#v03-n03-原生作者表情与眨眼).
`review_shino_expression_sequence.py` validates actual native ray-angle, pose,
physics and raw frame hashes against the previous art candidate, not aesthetic
acceptance. A software-rendered image is not hardware frame-time evidence or
proof of final 2D animation quality.
