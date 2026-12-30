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

Runtime consumers depend on the validated project interface only. Authoring depends on that same interface for transactional validation, not vice versa. Editor and game may share the renderer and motion systems, but camera/framing and draft look controls remain presentation state. The `fate_native_authoring` split now has generated dependency graph and independent actual symbol/link/three-fixture execution proof. See [the evidence](evidence/restart-2026-12-31/README.md). The split has also passed the exact integrated 3842708d and cf6c362 native builds. The [configure-time boundary guard](../../native/cmake/runtime_authoring_boundary.cmake) now rejects direct or transitive authoring dependencies and duplicate mutation sources in the project library. The [player-only entry](native-player-boundary.md) is now separately linked without editor/authoring/ImGui closure. Actual [symbol, export, relocation and software Vulkan receipts](evidence/restart-2026-12-31/player-only/) establish that split; a platform-signed installer and physical hardware acceptance remain separate gates.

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

## 4. Restart evidence and open gates

| Area | Current source / evidence | Gate still open |
| --- | --- | --- |
| Recoverability | [source checkpoint and fresh restore](source-checkpoint-recovery.md), GitHub development branch tree checked after each commit | Preserve every candidate, verify branch ref/tree; no local-only checkpoints or master changes |
| Build | [9b15e70](evidence/restart-2026-12-31/integrated-9b15e70/README.md): 36 native targets and 50/50 selected tests, including 15 graphics tests. [b70e880](evidence/restart-2026-12-31/integrated-b70e880/README.md): 38 targets, 52/54 selected tests; two failed TriggerZone → Door fixtures. [Actual corrected fixture retests](evidence/restart-2026-12-31/integrated-b70e880/fixture-retest/README.md) pass both failed paths with the original binary. | Integrated rerun at a newer exact pin; no relabeling of b70 or full-suite claim. Hardware/installer separate. |
| Runtime | [Actor ownership](native-actor-runtime-ownership.md), stable identity/pose/exposure/support/cloth/renderer, actual 168/336 single and [dual original actor](../npr/reports/original-real-scene-actor-reload.md) Vulkan/stereo; native [TriggerZone editor](native-trigger-zone-editor.md), [explicit typed Door action](native-trigger-door-actions.md), separate [player export](native-player-boundary.md). | Per-fixed-substep action sync and latest presented-skin gate await integrated re-run; independent routed peer motion/cloth, more than one peer, real hardware budgets. |
| Asset | Actual independent Blender topology bind, explicit reviewed Cook, 46-dependency relocated closure, [UV0 verified opaque base color](../../native/authoring/character/pigment/BASE_COLOR_REVISION.md), reviewed Face resource, [combined body and hair diagnostic native review](../npr/reports/body-v03-l04-native-wide-review.md). | No auto-signing or stale identity transfer. New body and hair geometry are quarantined diagnostic compositions, not default assets; authoring and physical package acceptance must be repeated for approved art. |
| Technical art | [Blender extension 0.2](../../native/authoring/character/extension/source/README.md), actual installed authoring/UV bind/export, [full original head expressions](../../native/authoring/character/FULL_ORIGINAL_HEAD_EXPRESSIONS.md), [V03 native skin proof](../npr/reports/body-v03-native-skin-review.md), [L04 wide actual native review](../npr/reports/body-v03-l04-native-wide-review.md). | **Visual fail**: face remains doll-like; hair still stiff; gait and hand art not approved. Require coherent artist-authored neutral face/orbit/jaw/profile, same-pose full 360° close and natural authored key poses. No further tuning of rejected base as if accepted. |
| Rendering | [FX and guide](../npr/reports/render-restart-2026-12-31/README.md); actual [full-head Face field Vulkan](evidence/restart-2026-12-31/reviewed-face-field-actual-vulkan.log) 9/9 control cases, zero outside-Face changes, clear inactive style behavior. | Approved reference likeness, coherent geometry/lines under changing emotions/light/camera, actual target devices. |

The action graph is deliberately an explicit typed subset of the existing Recipe workflow, not a second event engine. Rust authorizes the same Door interaction; Jolt consumes the resulting collider state, then the renderer/audio consume presentation events. The failed b70 fixture is valuable counter-evidence: out-of-range interaction denial must survive an editor export just as normal interaction does. The side Door fixture was actually outside its signed range; the corrected retest keeps the same threshold and uses the same binary. This does not prove the newer per-substep implementation until that exact new build runs.

The original animation contract also has two distinct checkpoints: pure imported Ozz poses versus the final pose after native blend, held presentation and support correction. Passing the first does not guarantee the second. The editor-only final presented-body audit retains this distinction and fails closed on unsupported overlays, without adding diagnostic code to the shipping target. New heel/flat/toe support and full-run motion must satisfy both checkpoints, as well as actual rendered movement; signed Move admission is not implied by a passing DCC or source-only proposal.

When changing an interface, add independent source/compile/function/visual evidence; a candidate can be preserved without its being accepted. No test count is a proxy for the user's visual quality goal.
