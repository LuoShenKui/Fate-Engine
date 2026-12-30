# Fate Native restart: architecture and technical-art contract

Date: 2026-12-31, owner-authorized restart. Master checkpoint: `ed61d1ed732c80cf94f0f3c4a102136235870c18`. Development branch: `chappie/restart-20261231`. This is a current decision record, not a replacement for [original NPR requirements](../npr/Requirements.md) or [acceptance conditions](../npr/Acceptance.md). The December 14 readiness audit remains historical. The final character art handoff is a study, not a production asset.

## 1. Authority and dependency directions

The native C++/SDL3/bgfx runtime remains the product; the existing Rust kernel owns persistent world facts. Unity stays a compatibility/reference adapter. No separate renderer or character engine is authorized.

| Boundary | Owns | Must not own |
| --- | --- | --- |
| Rust World Kernel + Jolt | world events, authoritative snapshots, physical positions, contacts | camera-facing art changes, 2D graphic coverage, authoring UI |
| Project/runtime data | validated Project/Recipe/Brick/Asset/Fidelity references, signed content, resolved immutable runtime resources | editor mutation, UI state, saving intermediate DCC data |
| Native authoring | explicitly validated, reversible editor commands and atomic publication of Project/Recipe revisions | alternate scene schema, live world mutations, GPU identities |
| Animation and deformation | skeleton/motion samples, presented poses, semantic facial expression, artist-directed corrective geometry, garment/attachment calculations | persistent decisions, camera-dependent writes into world or base mesh |
| Rendering | independent actor/scene light, semantic material response, depth/stencil/outline, non-emissive FX, actual presentation | asset authoring or authoritative simulation writes |
| DCC and cook | editable original Blender asset, semantic skeleton/morph/material bindings, validated cooked runtime output | substituting offline renders for native runtime evidence; signing visually unaccepted experiments |

Runtime consumers depend on the validated project interface only. Authoring depends on that same interface for transactional validation, not vice versa. Editor and game may share the renderer and motion systems, but camera/framing and draft look controls remain presentation state. The `fate_native_authoring` split now has generated dependency graph and independent actual symbol/link/three-fixture execution proof. See [the evidence](evidence/restart-2026-12-31/README.md). Full integrated rebuild remains pending. This is not a claim that the existing editor-enabled executable is a stripped shipping binary.

## 2. A real artist-to-engine pipeline

```text
artist-approved original face/head/hair + body reference
    -> editable DCC master (separately versioned)
    -> artist-authored rig / semantic material & expression contract
    -> read-only GLB admission preflight
    -> signed model / skeleton / identity / expression / physical bind
    -> deterministic cook + independent material/style configuration
    -> existing Native Creator, animation, physics and renderer
    -> independently relocated native package
```

The admission preflight now distinguishes structural rig readiness from an offline study. It is a diagnostic, not permission to sign. The recovered study has attractive-reference intent but zero skin bindings in the actual GLB export. It cannot drive the existing character runtime. Do not force an independently sculpted new head into the precise vertex numbering of the rejected procedural base: a new artist-approved topology requires a new, versioned semantic rig/identity binding. Static identity morphs and dynamic authored expressions must be distinct; preserving the latter must be demonstrated in cook and runtime, including unchanged legacy assets. Independent shape, hair, body, clothing, expression, shader, and animation controls are separate capabilities, not interchangeable parameter counts.

## 3. Acceptance sequence

1. **Visual foundation**: compare same lighting/cameras in actual Blender renders against the private supplied three views; front, 45°, both sides and rear reveal silhouette, eyes, facial planes, hair root/overlap. Reject an implausible human, helmet-like hair or new major contact violations. Do not lower the art bar to meet a technical test.
2. **Authoring/rig**: preserve source provenance, original geometry, legal rights, authorable topology, expression/shape keys and their semantic mapping; check mesh/contact and geometry validity, then review real posed views. Reject missing skins/roles or unsafe composition.
3. **Cook and runtime**: bind signatures, verify actual native compile, editor open/update/save/reopen, joint/morph deformation, independent actor lighting, hair/eye stencil, depth/outline, and 60Hz movement with separate presentation exposure and 120Hz physics. Test stationary and moving 360° observations including actual blackout, and re-open a relocated source-independent package. Do not confuse CPU math, software Vulkan, physical hardware performance, and customer visual acceptance.
4. **Composition/product**: editor can create a playable scene with an additional actor under existing supported capacity; add/remove uses the same loader/cook contracts. Do not advertise unbounded actors while runtime still consumes a single peer. Extend generalization deliberately, and measure scene budgets before claiming scale.

## 4. First restart evidence and open gates

| Area | Current source / evidence | Gate still open |
| --- | --- | --- |
| Recoverability | [source checkpoint and fresh restore](source-checkpoint-recovery.md), actual GitHub branch tree | Preserve every candidate, verify branch ref/tree; no local-only checkpoints |
| Build | native CI path guard fixed; original master CMake config and locked Rust tests passed | fresh candidate full native C++ build + headless GPU; real desktop and physical hardware separate |
| Runtime | shortest-angle spring impulse fix with old/new C++ regression | registered native CTest + composed actual motion |
| Asset | [original Creator preflight](../../native/authoring/character/README.md), true original GLB passes and unrigged new art rejects | authored expressions/rig semantic transfer and successful native cook |
| Technical art | [new fringe study](../npr/reports/art-restart-2026-12-31/Fate-fringe-art-study.md), actual offline A/B; V2 head contacts worsen | rejected for production; build new coherent sculpt rather than tweak old silhouette |
| Rendering | [FX exposure source and arithmetic evidence](../npr/reports/render-restart-2026-12-31/README.md) | shaderc and native Vulkan pixels; no art acceptance yet |

When changing an interface, add independent source/compile/function/visual evidence; a candidate can be preserved without its being accepted. No test count is a proxy for the user's visual quality goal.
