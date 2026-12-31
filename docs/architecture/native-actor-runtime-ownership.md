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

## Bounded three-owner integration: immutable complete frame contract

This section records the later opt-in scopes and the reviewed design at
`0a646d6d`, not admission of a shipping multi-character Project. The legacy
pair path above remains unchanged. Actual selected CPU and raster evidence
exists, **but the tested scopes do not yet interoperate**:

- [CPU coordinator 4b8c37f](../restart-evidence/cpu-frame-coordinator-4b8c37f-actual/README.md):
  actual 13/13 selected tests, four in-memory owners from one exact signed
  legacy source, 96 ticks and 192 raw Jolt cloth substeps per owner, 20 pose
  exposures, real support and prior-display retention/poison negatives.
- [CPU scheduler 089cb0d](../restart-evidence/cpu-scheduler-089cb0d-actual/README.md):
  actual 11/11 CPU, real Rust Door/Trigger action and fixed time/owner
  composition; neither rendered cloth nor shipping session was tested.
- [Owned viewport 132c152](../restart-evidence/owned-trio-132c152-direct-actual/README.md):
  four direct diagnostics passed (three actual Vulkan, one pass schedule), including owned trio
  nonblocking mono front/scratch, actual resource/raster ownership, abort and
  recovery. The renderer binding explicitly rejects any garment. The external
  stereo diagnostic is not persistent owned stereo.
- `native_project.cpp::AuditNativeProjectV2` and
  `native_project_v2_audit_detail.inc::V2Schema/V2Actor` currently only audit
  `humanoid-routed` without garments. Normal v1 loader/stager remain as above;
  `VerifyNativeRoutedActorSupport` forbids routed support plus physical cloth.
  The CPU coordinator instead **requires** one supported legacy physical garment
  per owner. Thus passing the two separate tests cannot establish a complete
  rendered physical trio. Any future physical profile needs an explicitly
  versioned, separate reviewed admission, not weakening the dry profile.

### Proposed complete CPU frame bundle (first implementation slice)

`native_actor_cpu_frame_coordinator.cpp::Advance` stages actual corrected
poses, raw cloth and face, then swaps display buffers for all owners. The
current FrameReceipt contains tick and measured owner metadata but **not**
the actual pose/cloth/face. `NativeActorCpuScheduler::Advance` overwrites its
last receipt on successful ticks. Reading the registry later would read
mutable storage, not a historical snapshot.

Publish a single immutable, reference-owned `CpuPresentationBundle` assembled
from pending rows *before* all-owner display commit; renderer never reads
solver/registry storage. Its proposed content and semantics:

| Field/owner | Contract |
|---|---|
| Session epoch, exact scene/asset binding identity, physical tick, actor snapshot revision | Nonreused epoch; monotonic successful PhysicsWorld tick, exact immutable Project and per-actor manifest/GLB/material/identity/motion/cloth closure. Retain immutable asset ownership for consumer lifetime, never allow same-length arrays from a different asset. Actor cohort sealed at init: primary slot1, exact named peers stable slots2/3. |
| Per-ID final pose, actual actor origin/yaw, expression/presentation controls | Full corrected **model-space** pose each physical tick; actual physical input snapshot included separately, world placement applies once. Primary authored local model offset distinct from world player spawn; peers use actual measured route position/yaw, not guessed from descriptor or index. Explicit visual controls from the same render plan, no silent disabling unsupported features. |
| Pose generation vs exposure tick | Pose generation per complete physical frame, not merely a matrix-value change counter; held support can change pose each 60Hz tick despite exposure held at 12Hz. Explicit last actual exposure tick, face generation and exact frozen expression vector. |
| Physical garment row | Contact index, exact stream/size and signed ownership-map identity, full model-space raw mapped positions, immutable buffer from last actual exposure, cloth step-at-exposure and current live step count (2×physical tick). Never empty span for a physical owner. A dry no-cloth row is explicit and only in its separately validated profile. |
| World state and actual ordered events | Full authoritative Door state table with stable IDs and exact Recipe/collider order, starting from verified Rust initial state and changing only authoritative actual callback results. Snapshot and actor rows from same successful tick; ordered edge/action receipts for every successful step remain separate from render presentation and consumed once even if rendering skips ticks. No resampling mutable world to supply a missing row. |

Physical and visual time differ deliberately. The existing coordinator advances
Ozz current motion, then `NativeCharacterCloth::Advance` two 120Hz substeps
using the **pre-support** Ozz pose, actual placement and world wind. Only when
`PublishThisFrame` is true does it copy raw `DisplayMesh` and face; both
remain byte-identical on held ticks while the solver continues to step. The
final support-corrected skeleton may change even during a held exposure.
The bundle therefore must not claim cloth was simulated against that final
corrected pose or replace held cloth with latest live solver output. Signed
`jolt_follow_presented_pose` and underlayer combinations are currently refused
by this coordinator; do not broaden them here.

Stage bounded buffers/identity/complete required row sets before any public
swap; preferably immutable shared held buffers to avoid repeated full copies,
but no mutable aliases or spans to live registry. All allocations/validation
must complete before publishing the joint cohort. A failure leaves previous
bundle and display bytes intact; if any private live owner has advanced,
permanently poison and stop, not rollback/retry. Earlier completed catch-up
ticks remain real even if a later one fails. The existing explicit
`ActorSnapshotRevision` / `CompletedPresentationTick` guard invalidates
checkpoint/turn mutations, rejects replay/gap and external owner changes;
a failed/invalidated consumed tick cannot be revived by zero delta. This does
not version arbitrary static collider state. Current WorldKernel save and
player checkpoint do not persist every route/Ozz/cloth/held exposure owner:
refuse save/restore in this first product profile instead of silently resetting
NPC state. No concurrent writer or general transaction rollback claim.

### Renderer consumer and frame acknowledgement

`scene_renderer.h::OwnedTrioPose` and
`scene_renderer.cpp::BindOwnedTrioPeers/PublishOwnedTrioPresentation` currently
have pose/face/transform only, no physical garment row. A future explicit
physical binding must preflight the entire exact actor/slot/asset/cloth tuple,
expected dimensions, finite bounded positions for *all* stream entries,
generation and held stamps, correct role/ownership and budget before any
mutable GPU operation. Reject unknown/duplicate/missing/late owner, stale
epoch/tick or same tick with different content. Reusing the exact immutable
same complete tick for pause/camera/resize is legitimate without advancing
simulation; skip to a newer complete tick only if all required rows/world
state are present and chronological event receipts remain independently
consumed. Never use GPU PoseRevision as a CPU tick: its counter changes on
pose/cloth content or expression changes, not logical progression.

For each validated physical row call
`CharacterGpu::SetGarmentSimulation(contact,nonempty_exact_positions)` then
`UpdatePoseExpression(final_pose,face)`. Legacy setter accepts an empty
span to restore rig/hem, and validates only garment vertices. The bridge must
reject those shortcuts and independently validate whole signed stream.
`CharacterGpu::Update` skins the actual pose, inserts raw simulated garment
only on exclusive owned vertices, resolves surface contacts and adjusts
normals before draw. It can return success with nonzero
`GarmentContactResults.remaining_pairs`: enforce zero residual plus independent
actual MeasureSurfaceContacts/body-geometry immutability and appropriate
peer-body/garment measurements before accepting a full batch. Current strict
camera geometry refuses a morph on a garment stream; preserve that refusal
until a real compatible path is verified. No GPU feedback into raw solver.

Submission remains nonblocking, one owned route and actual caller frame.
Pending receipt binds epoch/tick/content identity, target dimensions, expected
GPU frame and viewport revision to candidate resources; immutable bundle
and assets live at least through actual ack. Failed geometry preparation may
have mutated internal resident buffers, not the previously committed front:
do not infer rollback from receipt reset. Abort entire cohort, retain exact
old front (including its previous dimensions/tick if resize failed), and
retire/rebuild from an immutable complete bundle before a subsequent accepted
draw if geometry publication failed. Resource-only preflight/resize failure
can retry a complete candidate with prior front intact. Resize only scratch;
no old borrowed target kept by caller. Apply all owner hard-depth and color
passes to that same accepted candidate. Existing
`AcknowledgeOwnedTrioFrame` requires actual next caller `bgfx::frame()` token
including idle/drain: stale/skipped/wrong ack refuses, adopt=false never
promotes, already queued work must be drained, not claimed canceled. Token
arithmetic does not itself prove GPU execution; trusted frame owner calls
actual frame, no synthetic acknowledgement. Keep last acknowledged front
unchanged for failed submit/abort, never draw mixed old/new pose rows.

### Sequenced acceptance / dependency matrix

| Slice | Positive actual requirement | Required refusal / limitation |
|---|---|---|
| CPU immutable bundle first | Reuse exact four-owner 96-tick coordinator and 38-tick scheduler fixture; capture actual snapshot+display, held face/cloth immutable while support/origin changes, real actual divergent owners, raw dynamics/pin/strain/clearance retained, earlier bundle exact after later steps. Validate complete world Door state and exact event order across catch-up. | Duplicate/missing ID, stale generation, failure after first owner retains prior bundle, checkpoint/zero-step/replay refusal, no renderer/loader widening. |
| Physical owned viewport consumer | Three physical owners of exact approved signed-source geometry, actual complete held and new exposures into existing resolve/skin/depth/color, zero residual, body unmodified and peer clearance, independent pixels plus actual 360 mono then owned stereo. | Missing/wrong/stale cloth, unsupported profile, invalid third owner, partial geometry or queued abort, actual transient/resize failure, wrong/late ack; prior accepted pixels/dimensions exact. Keep dry trio and old pair tests unchanged. |
| Versioned physical admission | Exact immutable three-actor closure and profile-specific validator, explicit separate spawn+local model offset and route orientation rules, compatible renderer/CPU profile, actual cold load/stage/relocated player with genuine session wiring. | V1 capacity unchanged; current V2 dry audit unchanged; no signed physical profile until matching real combined proof. No unsupported editor/exports until exact revision/ownership/undo/cold validated; no saves until versioned per-ID persistence. |

This section does not implement the bundle, extend admission, enable physical
trio rendering, or confer visual/artistic or hardware acceptance.
