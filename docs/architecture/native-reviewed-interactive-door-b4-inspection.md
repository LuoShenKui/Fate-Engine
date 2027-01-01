# B4: reviewed interactive Door diagnostic viewport

Design-only checkpoint, source audited at `71f18c7` (actual B3 report),
with docs-only tip `1f33336`. No implementation, compile, GPU run,
renderer admission, or change to the master branch.

## Scope and authority

B3 already executes the actual signed basic Door request in
`NativeActorCpuScheduler::ApplyPlayerDoor`, validates its exact Rust reply
and post-request serialized state, applies the canonical Jolt collider pose,
and refreshes contacts before the next fixed substep. `ReadWorldTable`
then checks every Door row against the prior authoritative state plus the
actual request outcome and checks every collider with `DoorPoseMatches`.
`Advance` publishes the complete world + actual actor epoch only after
the coordinator succeeds. B4 consumes this sealed instantaneous scene;
it does not execute any action, simulate a Door, unlock one, or replay
a CPU event. B3 actual 3/3 is the baseline, not B4 evidence; B3 rollback
injection remains unproven.

Current `NativeReviewedInspectionBinding::Validate` and `Prepare`
explicitly reject the interactive marker, require authored closed/locked
values, and require the complete world to equal the bound static world.
Preserve that existing C0 policy and every old rejection. Add one distinct
explicit policy, e.g. `InteractiveBasicDoorGradeOnly1xNoShadows`. A
binding is immutable and exposes its policy in the existing receipt.
It must bind only actual B3-mode complete scenes (1–64 named basic 0.1.1
Doors, no Trigger/action links/audio, exact verified actor and project
ownership). Conversely the new policy rejects all B1/B2 and technical
scenes. No public raw world, pose, Door, grade or event override.

The dynamic policy validates the same source pointer, exact actor OwnerSet
pointer, actor revision, complete tick, recipe/runtime digests, every
signed actor asset/locomotion/cloth owner and stable order as C0. For each
world row it additionally checks exact signed recipe/door index, named
identity, hinge and enabled/collision/trigger flags, finite bounded values,
no locked+open state, and exact
`PoseFromDoorHinge(row.hinge,row.open)` center/yaw. Lock/open are actual
B3 runtime values, not forced back to authored initial values. The existing
scheduler is the authority for per-tick transitions; a renderer can skip
ticks, so comparing the new table with the last displayed table is not a
substitute for checking CPU events. Reject stale ticks, another object at
the same tick, foreign verified source, reopened session (even the very
same source pointer), and foreign prior candidate. A repeated exact
snapshot may be rendered for a different valid grade/mood, but executes
zero gameplay effects.

## Event evidence is separate from instantaneous state

At present `TickEvents::player_door` owns the actual typed result and
Rust JSON; `NativeCpuScenePresentation` owns the full actual world but
does not own that outcome. If B4 exposes a per-tick outcome in its
presentation receipt, it must be sealed by the scheduler from that
specific successful tick, not appended by a renderer caller. Small
source slice: a lightweight immutable typed outcome in the presentation
header (sequence, Door id/index, intent/result, finite measured distance,
actual canonical Rust reply JSON text; no Rust/Jolt/JSON library header).
Create the receipt from the validated `events.player_door` before
`coordinator_.Advance`, attach it to the privately constructed scene,
and expose only through the existing const completed scene. Null when
no request. Preserve the original typed TickEvents API, with an exact
test correspondence to the sealed outcome (including null host-only
Rust reply, not a synthesized reply). A failed or poisoned tick does
not replace the scene, event witness, or graphics front. Existing
renderer receipt refers only to its actual scene's current-tick outcome.
If an open event occurred at a skipped tick and the new displayed tick
had no request, the new receipt correctly has no outcome even though
the Door is open. Event dispatch/history belongs to the complete
`UpdateResult.completed` stream, not the viewport.

## Minimal renderer dependency

Reuse the optional `scene_renderer_reviewed_inspection.cpp` entry:
`InitializeOwnedTrioReviewedInspectionViewport` binds the explicit
policy and exact immutable verified geometry; the common
`PublishOwnedTrioReviewedInspectionScene` allocates the prepared
grade and complete canonical Door vector before actual actor uploads,
then stages the Door vector and grade in the same complete-scene batch.
The existing `OwnsCompleteScene` fences public legacy setters, and
only the real matching caller bgfx frame acknowledgement adopts the
candidate color/receipt. Candidate uploads/door vector are scratch
state, not a committed front; failed upload poisons existing route.
Aborted/wrong-ack/resize failure must keep the prior committed receipt
and color. Do not add a new scene renderer, view or shadow pass, raw
mutable project path or GPU event callback. No Jolt/WorldKernel
dependency in the default renderer. C0 grade still derives the explicit
unsigned 1x/no-shadow copy, records its exact signed source and every
omission, never silently upgrades to full selected Fidelity, static
shadow or actor-cast. Stage C remains independent.

## Actual acceptance, after source review and resource approval

1. Pure binding + actual B3 session test on the existing exact reviewed
   physical fixture produced by `native_project_v2_physical_fixture.py
   --interactive-door-session` (same reviewed original asset/rig/scene,
   two explicit signed diagnostic Door rows). Keep existing B1/B2/B3
   unchanged; test static and technical refusal of B3 even closed,
   new policy refusal of B1/B2 and unknown policy, foreign verified
   source (fresh same-SHA owner), reopened exact same owner/new actor
   epoch, stale/foreign prior and retained snapshots. Actual B3 locked
   denial, range denial, explicit unlock, accepted first fixed tick
   open and real next-substep movement, blocked close (actual player
   capsule), clear close and relock. For every captured complete scene,
   compare any attached outcome exactly to the matching actual TickEvents
   row; verify no-requests after catch-up have null outcome and world
   persists, including skip across action tick. Keep old static exact
   table gate and prior CPU physical thresholds. No injected rollback
   claim.
2. Separate actual Vulkan test using the same unmodified reviewed B3
   fixture, genuine CPU scene snapshots, and existing C0b GPU harness.
   Exercise closed/locked, open, denied close, closed/relocked and
   skipped event-free held tick; render via the explicit dynamic policy.
   For chosen snapshots use actual signed street geometry and exact
   independently rendered world + solo actors, same [camera/grade] for
   each comparison. Require independently measurable Door contribution
   and actor visibility in all three slots (existing >=16 pixel gates),
   disjoint solo supports where expected, exact whole-frame comparison
   against independent composition, and a nonzero visible world-only
   change for actual open vs closed (separate from changing actor pixels).
   Start with existing verified C0b camera; if actual occlusion prevents
   measurement, preserve failure and diagnose camera/geometry; no moving
   signed assets or lowering gates. All three final garment and six
   directed peer contact witnesses, actual distinct resident GPU
   resources and held exposure remain mandatory. No-op/denied state
   checks compare Door/world pixels separately rather than assuming
   moving actors are identical across ticks.
3. Actual wrong-mode, stale, foreign/reopened owner, wrong ack of valid
   pending, abort, failed/resize staging preserve prior front and exact
   receipt. Commit only on real matching bgfx frame. A later valid
   snapshot may skip CPU ticks and must show actual current state; no
   replay/event inference. Keep C0a/C0b, B1/B2/B3 and ordinary technical
   route regressions registered. New CTest name/target after configure;
   source review never counted as execution.

This is an explicitly limited verified-source interactive diagnostic
viewport, not shipping Player, editor, generic world action system,
full selected signed rendering, continuous swept-door collision,
physical hardware, or final visual/artistic acceptance.

## Independent review
The sealed outcome has an explicit tick equal to the immutable scene tick;
canonical Rust payload is present only for an actual RustReply. A rerender or
skipped presentation must never dispatch effects or imply replay of prior
commands. Keep the existing TickEvents correspondence.
