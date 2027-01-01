# B3 — explicit reviewed basic Door interaction CPU path (source audit only)

Pinned source 1235033. Existing verified B1/B2 closed state and typed C0a/C0b
inspection are independent and remain unchanged. No renderer, Project schema,
asset source, save, audio, Trigger or signed product admission change proposed.

## Existing authority and concrete hazards

- `native_project_v2_audit_detail.inc::V2PhysicalRecipe` accepts only
  basic Door in Recipe steps, optional instance_id, locked parameter only.
  Each reviewed private immutable owner retains exact decoded source, including
  Door id, version, hinge and initial lock. No authored action link/permission
  model. Existing explicit B2 `OpenBasicDoor` is static/initial-only; do not
  silently change it. The canonical manifest fate.door.basic 0.1.1 already
  declares interaction.open_close; no need new parser or custom Brick.
- `runtime/door_core/src/bin/fate_world_kernel.rs::Session::dispatch`
  supports `Interact{door,actor,distance_m}`, `ToggleLock{door}`, Snapshot
  and Restore. `DoorBrick::interact` (runtime.rs:272+) emits actual
  OnDenied/locked before range denial, or OnUsed with toggled open state.
  `DoorSceneComponent::can_interact` (scene.rs:67+) uses measured distance
  <=1.5 m; optional omitted distance defaults 0 at kernel request boundary,
  so **never omit or accept caller-supplied distance**. Native legacy
  `native_session.cpp::distance_to_door` measures actual player feet to
  (hinge.x + door_half_size.x, hinge.y, hinge.z); use exact same formula.
- **Lock is not a privileged policy in existing Rust**: ToggleLock merely
  inverts locked and emits OnStateChanged key=locked,value=...; no actor or
  distance. `DoorBrick::set_state` updates presentation locked state but
  does not clear state.open, so locking an open Door would create
  locked=true/open=true, rejected by current scheduler `ReadDoorState`.
  B3 therefore accepts closed-only explicit desired lock state, actual
  player's range as a documented host restriction, and no implicit auto-
  close, player permission system, arbitrary script or remote lock claim.
  Same-state request is explicit no-op (do not call ToggleLock); invalid
  request returns host refusal, not fabricated Rust event. Legacy debug L
  path stays unchanged. If privileged gameplay authorization is desired,
  separate reviewed rule later.
- Current `NativeActorCpuScheduler::ReadWorldTable` re-reads actual Rust
  snapshot each tick, compares previous complete world + validated measured
  Trigger actions against actual Door state/table and Jolt transforms.
  B2 no triggers/actions; scheduler rejects hidden collider mutation.
  `PhysicsWorld::AdvanceOneFixedPresentationTick` executes an optional
  post-Jolt callback before completing presentation; SetDoorPose called
  in that callback records actual collider change and refreshes **all**
  virtual capsule contacts (player and every routed peer) before next
  fixed step. Outside callback SetDoorPose does NOT do this refresh.
  Do not invoke Rust/collider changes from an outer-frame input handler.
  Existing actual substep regression proved stale Jolt contacts prevent
  next-step locomotion even after ray shows open; reuse the working callback.
- Current Jolt `SetDoorPose` teleports an oriented static box, and
  CharacterVirtual has no broadphase simulation body. Blindly closing/
  opening a panel into any actual capsule can penetrate it. The legacy
  DoorBlocksPassage ray tests only a narrow path and cannot certify actor
  clearance, nor should an occluded ray stand in for collider identity.
  No swept door animation currently; B3 supports only instantaneous
  final pose and refuses candidate overlapping any actual capsule. Do not
  promise a continuous swing-volume solver.

## Proposed smallest actual source slice

Add separate explicitly named `NativeVerifiedPhysicalCpuSession::OpenInteractiveBasicDoor`
(with exact same reviewed owner only, named stable Door IDs unique, nonempty
bounded basic 0.1.1 only, no Trigger/audio). Keep Open and OpenBasicDoor
behavior and old technical scheduler modes exact. Internal private scheduler
flag wired only by verified factory, no external raw Project/distance/kernel
access. Door layout remains exact source forever; initial lock source values
never rewritten. Add immutable scene profile marker for interactive mode
issued by actual scheduler (do not infer from world open). Current C0a/C0b
explicit closed-state validated source **must refuse B3**, even when first
frame closed; leave rendering of interactive Door until separate typed
dynamic-world contract and tests, no silent acceptance of just first tick.

Typed request API on session: request enum Interact / SetLocked / SetUnlocked,
stable id (no caller index, actor identity, distance or Rust JSON), caller
expected last complete scene token for epoch/tick + strictly increasing
request sequence in this session. Request only when session initialized and
unpoisoned, source+actor epoch same, expected snapshot pointer exactly last
complete scene, unique id exact signed named Door, one outstanding edge,
valid enum/sequence (no duplicate/replay/stale/cross-session). No request at
tick zero initially; first ordinary fixed tick gives a real scene. On
invalid input no queue mutation/no debt/no publication. Queue one explicit
edge; pause/fractional/no step retains pending; first successful physical
substep consumes once, no held repeats in remainder of same catch-up or next
call. A failed callback/physical step is consumed and poison, never replay.
No held key boolean or arbitrary queue/callback scripting in B3.

At first eligible fixed tick's existing post-physics player callback:
1. Validate exact prior committed Door layout/state and actual Jolt
   collider before touching Rust, measure actual player feet with same
   center/range as legacy. Explicit host refusal for closed-only lock
   restrictions and out-of-range lock, same-state no-op; distinguish
   those typed host outcomes from Rust OnDenied. Interact always sends
   actual finite distance (locked/out-of-range Rust precedence retained),
   unless an otherwise eligible physical change would overlap an actor.
2. Readonly actual collision preflight against candidate OBB for *all*
   current actual virtual capsules. Prefer pinned Jolt direct shape-vs-
   shape using actual capsule shape transform and actual candidate BoxShape
   (verify pinned dispatch APIs before implementation); if no safe API,
   use independently proven closest distance of actual upright capsule
   segment to yaw-aligned Door box using existing actual capsule dimensions/
   padding and actual modeled centers. Validate finite/bounded inputs, only
   canonical open/closed yaw/shape, no guessed capsule geometry. Test both
   closed and open candidate, any peer can block. Host refusal
   `BlockedByActor` occurs before Rust mutation and yields no fake Rust
   event. Exact current transform untouched. Do not apply a random new
   collider then test collision and leave penetration. If uncertain,
   refuse rather than bypass. Scope final static pose only.
3. For actual legal commands issue existing WorldKernel Request:
   `interact` with actor="player", measured distance; `toggle_lock`
   only on closed verified opposite desired state and actual in-range.
   Capture prior *actual Rust snapshot* before request, check against
   prior scene. Validate response shape exactly (ok boolean, event
   type/payload and full 5 state flags), transition consistent with prior
   (Interact denied remains identical; used toggles only open and
   requires unlocked/in-range; lock OnStateChanged changes only locked).
   Verify actual full Rust post-request snapshot equals prior with precisely
   this target row changed, every other row exact. Existing Rust event is
   retained verbatim; no synthesized OnUsed/Denied.
4. Sync existing Jolt body only if canonical pose changes, inside callback;
   verify actual DoorPoseMatches on all rows, using existing refresh before
   following tick. Keep separate typed per-tick player Door outcome/sequence/
   target/measured distance/host status and actual Rust response (if sent);
   do NOT disguise manual command as Trigger edge or inject fake action into
   existing Trigger receipt. Add bounded actual player outcome field to
   TickEvents; old empty fields/old Trigger actions unchanged.
5. Extend ReadWorldTable comparison only for interactive verified mode:
   replay one validated committed player request receipt against prior table
   separate from Trigger logic, compare actual Rust full snapshot + actual
   collider. Allocate complete next immutable scene, existing coordinator
   actual motion/support/120Hz cloth publishes all owners or fails, then
   commit actor/world+outcome together. Same source and actor epoch/tick,
   latest old scene retained on failure. Held exposures may share immutable
   raw cloth/driver and face, not stale Door world.

Failure semantics: safe pre-mutation host denial (bad/stale request, actor
block, same lock) never mutates Rust/collider. If mutation issued but reply/
post-state/collider validation fails inside callback, best-effort restore
exact actual pre-request Rust snapshot via existing Restore and exact prior
Jolt Door transforms, validate returned snapshot + all poses; refresh
contacts via existing callback path if changed. Report distinct rollback
success/failure in bounded diagnostic, always return callback false, mark
scheduler permanently poisoned and retain prior complete immutable
publication; the consumed physical tick is NOT rolled back. Transport
failure may have changed Rust and cannot guarantee restore. Failure later
in coordinator (after callback) cannot claim atomic whole-world rollback
(physical and cloth already advanced); poison no further ticks, retain
prior complete scene, destroy/reopen. Distinguish no-write refusal from
actual rollback proof; no fake transaction guarantee. Avoid new public
failure-injection hooks; a narrow trusted test-only transport/collider
failure witness may be needed before any rollback claim; if unaffordable,
document implementation fail-closed scope and do not claim actual rollback.
Do not expose current live world through renderer while poisoned.

## Actual test plan (separate signed technical fixture, no new user art)

Preserve original B1/B2 and 085/089 legacy technical Trigger actuals. Use
existing reviewed V2 exact original signed physical project closure pinned
78dd7d43, full 14 static placements/3 Fidelities/3 actual actors. Existing
B2 locked diagnostic-door at [4.5,-.15,2.4] (center5.25,z2.4) begins roughly
3.5m from player [2.65,-.1,0]; actual route reachability must be proved
before claiming positive interactions. Inspect real signed collision
geometry and run actual Jolt navigation. If that Door location is not
reachable or physically clips environment, retain failed attempt and create
**separate reviewed B3 test-only Recipe/lock closure** with a canonical
named basic Door in verified accessible street corridor, explicit changed
Recipe/outer SHA before open; do not change the existing B2 fixture or clone/
mutate decoded Project. No authoring/signing/renderer default. A second
named Door separated on same source useful for independent locked rows,
and explicit separate variant for actor-blocked closure if needed.

- Actual fixed schedule: initial table authored locked, no tick-zero actors;
  unknown/empty/id/index/enum, no stale/foreign scene token, duplicate seq/
  pending request, tick-zero rejected; first complete actual scene then queue
  Interaction; actual locked Rust OnDenied even when distant. Advance
  fractional/paused retains pending, on next actual physical tick exactly
  one outcome, no repeated event on held or max4 catch-up. No Door/actor
  ownership mutation by invalid requests. Use actual player measured feet
  move within threshold with no checkpoint/teleport; assert explicit
  out-of-range unlocked denial (unlock near then move away), actual closed
  lock toggle/unlock state, accepted Rust OnUsed open/close, actual Jolt
  DoorPoseMatches every complete tick and physical pass/blocked control.
  No accepted lock-open inconsistent state; same desired lock no-op; source
  locked bytes unchanged. Test obstacle candidate blocked by actual player
  and at least one routed peer (no fake feet), current world/collider exact.
  Verify post-callback next tick physical movement relative to blocked
  baseline, not just ray; reuse proven legacy collision fixture with actual
  measured Jolt capsule and same accepted threshold. If geometry cannot
  create these outcomes without changing reviewed fixture, state blockers
  and stage separate externally reviewed test closure, not fudge.
- Track per complete frame world layout/source/actor epoch, previous frame
  immutable, exact exposure/held raw and actual 120Hz cloth, grounded/routed
  motion and old raw metrics, per-door state/event count and no peer action.
  Fixed/split/long catch-up equivalence of same actual schedule and confirmed
  outcomes; no held duplicate. Successful initial same-owner reopen still
  resets authored initial lock/closed and distinct actor epoch; same digest
  fresh source foreign token refusal, no second process Jolt owner overwrite.
- Actual rollback negative only if legitimate injectable failed callback
  proves full real Rust and Jolt restore (snapshot+transform equality,
  prior immutable publication, consumed physical tick and poison). Otherwise
  separate explicit failure/poison proof, do not present rollback as tested.
  Fresh process/reopen read-only closure exact before/after; existing V2
  stale dependency/outer digest negative remains. C0a/C0b static route
  refuse mode-typed interactive scene before any GPU work in later test.
  No renderer/photo/visual/performance or game shipping acceptance.

## Independent source-review addendum

Use exactly the legacy arithmetic order for the player's feet-to-center distance
and the actual float value delivered to Rust at the 1.5 m boundary. Validate
initial signed Door poses against all actual actor capsules before accepting
interactive mode. Rust Restore reconstructs Brick instances; rollback evidence
covers serialized snapshot and collider transforms only, not ephemeral actor
distance, an entire physics tick, or all internal state. Locked/out-of-range
Interact goes through actual Rust; a collision-blocked eligible pose is refused
before mutation and has no fabricated event. Bind mode to private issuance,
consume even failed steps, and prohibit any poisoned replay.
