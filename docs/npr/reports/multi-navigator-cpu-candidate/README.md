# Multi-actor runtime: first CPU navigation candidate

**Source candidate only.** Reviewed in isolation, not compiled or functionally accepted yet. Existing signed project loader, scene serializer, editor actor count, runtime scheduler, actor motion/rendering/occlusion, and Rust world persistence still support only their existing scope. No claim of a production crowd or expanded scene admission.

## First bounded slice

- Explicit pre-start opt-in capacity 1–4 navigators; default one remains the shipping configuration. Stable named navigator ownership; map iteration gives deterministic ordering. Each route owns its Recast path, local motion and detour state, and Jolt capsule. Shared collision list includes all active capsules. Door callback refresh and camera hard/soft clearance account for all active peers.
- Admission rejects invalid/reserved/duplicate/late/full IDs, route failure, nonfinite values, mixed geometry/partition/navigation identity and final ground-snapped capsule overlap before publication. Late admission is explicitly disallowed even in default-one mode; shipping startup calls remain before the first advance.
- Multi mode seals one caller-owned NavigationMesh and its successful bake generation. Replacing that mesh during a fixed-step callback stops further steps; already-completed physical state is not rolled back. The caller retains mesh lifetime responsibility, not arbitrary shared ownership or thread safety.

## Required actual gates

`fate_native_multi_navigator` is a genuine Recast/Jolt CPU test, not mocked route or synthetic screenshot acceptance. Four bounded owners, invalid admission, final ground-snap collision, geometry identity, failed/successful rebake and callback guard, independent disjoint routes, opposed contact/no-through, reverse admission and split-tick exact traces, both door contacts refreshed between fixed substeps, min camera clearance. Door callbacks exercise physical collider changes, not Rust event authorization. Run existing navigator_owner, character_pair_physics, actor_frame_inputs, trigger-zone and dependent camera/runtime tests and separately record any unselected targets. No ABI mixing after headers change.

## Remaining dependency order

1. Acceptance of this bounded CPU subsystem first.
2. Generalize immutable per-actor frame input and motion/simulation registry; bounded deterministic prep/join and signed clocks.
3. Generalize renderer actor submission/occlusion: per-actor other-depth excluding self, independent stereo/window targets, ordering and finite view budgets. Three-actor genuine overlap/pixel/stereo regression before scene admission.
4. Versioned loader/stager and transactional editor actor bind/remove/save/cold/export with stable IDs and sibling isolation.
5. Explicit versioned NPC snapshot and world persistence; legacy player/door/trigger state preserved. No arbitrary crowd, hardware performance or production animation claim before these pass.
