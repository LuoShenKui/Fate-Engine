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

The single physical navigator now captures its actor owner key at successful
`PhysicsWorld::AddNavigator` creation. `ReadNavigator(id)` returns a coherent
snapshot of measured feet, motion, arrival and detours only for that exact
owner; absence or unknown keys return no data. A second or replacement owner
cannot change the existing route or capsule. The session takes matching route
snapshots after the physics update and before launching pose preparation; it
rejects an over-budget in-memory routed composition. Primary route ID is
`primary`; the peer route ID is its exact descriptor key. Camera-peer physical
clearance and Jolt contact algorithms still use their existing scalar role
adapters, not actor pose publication.

`NativeActorFrameInputs` captures a fresh immutable set after the fixed
physics update and before either actor begins preparation. It resolves
primary player or routed primary and routed peer by their actor keys; the
player snapshot carries measured movement, feet, sprint sequence/active
state and turn-drive sample, while the route snapshot carries measured
movement, feet, arrival and detours. The runtime's adaptive exposure, turning,
support, cloth/body pose and ribbon code consume this same snapshot rather
than reading the physical controller again mid-preparation. Camera-only
players, clip-only actors and unknown IDs are not assigned physical actor
inputs. No physics stepping or camera/door queries are changed.

`NativeActorSimulationRegistry` owns each signed actor's optional Jolt garment
and its existing autonomous peer routed support state, keyed from the sealed
motion registry. It is constructed after the session's PhysicsWorld registers
Jolt and destroyed before that registration is released, with explicit peer-
then-primary cloth destruction. Actor jobs access stable borrowed solver
pointers; no cloth ownership is shared, no solver may be replaced, and failed
initialization does not reserve a resource. The legacy primary-specific
support system, controller, hitstop, smear, ribbon and art pose composition
retain their existing behavior. No clock, solver parameters, support or
contact mathematics, publication order or authored exposure is changed. The
physics world still has one player and one navigator capsule. The renderer
still owns exactly one primary GPU resource and one peer GPU resource. `NativeRenderActorSlots` resolves the fixed primary ID and a copied,
immutable peer ID only after successful GPU creation; unknown/missing/reserved
peer IDs cannot mutate pose, expression, garment, placement, or exposure, or
read peer garment contacts. Native session and editor pass the signed
descriptor ID for binding and all peer publications. Global presentation mood
still applies to both existing resources, and primary-only operations use the
legacy fixed primary role; no shadow, hard-depth, draw or stereo submission
order has changed. The external caller-owned pair preview is unmodified.
No additional backend or desktop requirement is introduced.

Before increasing the actor limit, replace the one-slot navigation resource
with a keyed multi-resource owner and generalize the renderer’s fixed resource slots,
owned simulation resources and destruction ordering. Validate scheduling,
cross-actor contact, facial/exposure isolation and same-frame stereo
publication on real multi-actor fixtures. Do not infer this acceptance from
the CPU registry and one-navigator ownership regressions.
