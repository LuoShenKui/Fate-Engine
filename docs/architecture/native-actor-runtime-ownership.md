# Native actor runtime ownership boundary

The native Project loader still admits the primary character and at most one
independently identified additional scene character. This is a compatibility
limit, not support for an arbitrary actor count.

`NativeActorMotionRegistry` now builds the fixed session key set once from the
immutable loaded Project. The reserved primary key is `primary`; the peer
uses its exact signed descriptor ID. Missing lookup returns no state, malformed
or over-budget actor sets publish no states, and successful initialization
seals the set. Noncopyable Ozz state remains at a stable address for the
session. A project without a character has no registry entry; the old
empty-scene path can still use an inert local state.

Owned per actor: Ozz motion sampler, clip time, facing yaw, presentation
exposure clock, fixed-step spring clock and spring pose, previous spring
placement, facial clock, and held pose/expression/garment publication caches.
The peer preparation callback captures the state pointer by value; it does
not modify registry membership or the primary pose. The existing main-thread
publication/physics/render ordering and dual-actor async admission policy are
unchanged.

Not migrated in this step: the Jolt-backed cloth simulation owners and routed
support solver retain their role-local lifetimes; the primary-only controller,
hitstop, smear, ribbon and art pose systems retain their existing composition.
The physics world still has one player and one scalar navigator. The renderer
still uses primary and additional role adapters (`SetAdditionalActor`, pose,
expression and garment setters), including its existing stereo submission
order. No additional backend or desktop requirement is introduced.

Before increasing the actor limit, replace the scalar navigation/renderer role
adapters with ID-addressed handles, migrate owned simulation resources with
explicit destruction ordering, and validate scheduling, cross-actor contact,
facial/exposure isolation and same-frame stereo publication on real multi-actor
fixtures. Do not infer this acceptance from the CPU registry regression.
