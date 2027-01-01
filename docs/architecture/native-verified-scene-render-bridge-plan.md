# Reviewed physical CPU scene → strict owned viewport: next dependency boundary

Read-only audit of f2f73ca (corrected7749 B1/B2 actual reported, independent
receipt separate). No implementation, build or new acceptance. This is not
a production renderer enablement. The existing
`native-owned-trio-fidelity-implementation-plan.md` remains the source for
actual shadow/actor-cast/2x/MSAA feature requirements; static-shadow work is
independent and must finish its own actual gates.

## What the existing CPU/GPU routes actually establish

- `NativeVerifiedPhysicalScene` is created only in
  `native_project.cpp::OpenReviewedPhysicalSceneV2` from exact reviewed outer
  SHA + complete consumed dependency closure. Private const `NativeProject`
  owns actual decoded geometry, selected effective Fidelity and actors. Public
  readonly Geometry/SelectedFidelity, audit receipt, SHA, and explicit
  RenderAdmissionAllowed=false. No public Project getter. A retained source is
  immutable; fresh same bytes produce a distinct owner. Its implementation/
  decoder currently exists only with FATE_NATIVE_BUILD_PROJECT_V2_AUDIT.
- `NativeVerifiedPhysicalCpuSession::Open/OpenBasicDoor` owns that exact source
  and actual Jolt/Recast/Ozz/cloth/Rust scheduler lifetime. Each
  `NativeCpuScenePresentation` created by the scheduler has **verified_owner**
  and a unique **actors->owners** cohort, and NO technical_owner. Reopen same
  source owner creates a distinct actor epoch. Actual basic Door profile is
  initial locked/unlocked closed state only; no authored Trigger/actions or
  runtime use/toggle. Its full table matches actual Rust state and actual Jolt
  transforms before/every successful tick. CPU actor pose is support-corrected,
  raw cloth/driver/face held at exposure; no CPU final surface claim.
- Existing `SceneRenderer::InitializeOwnedTrioTechnicalSceneViewport`
  (scene_renderer.cpp:914+) specifically consumes a scheduler-owned copied
  `NativeTechnicalSceneOwner`, not reviewed source. `TechnicalSceneDoorPoses`
  validates initial full layout, exact prior keys/positions, current pose
  formula and trigger fields; `PublishOwnedTrioTechnicalSceneImpl` checks
  technical pointer/tick, stages Door vector before actual physical GPU
  publication, then swaps. `PublishOwnedTrioPhysicalPresentationImpl`
  checks exact resident asset pointers, actor cohort/revision, exposure/held
  pointers, actual corrected upload and own garment surface + six directed
  peer body contact results. Existing actor-only and raw legacy mutation paths
  reject when owned technical scene is active.
- `NativeOwnedFidelityGradeSource::Copy` accepts an arbitrary validated
  profile copy, deliberately NOT an authority. Technical1xNoShadowCompatible
  requires EMPTY signed preset/ramp digests, 1x and no nonzero shadow/actor cast
  in all effective moods. Actual grade test made an explicitly unsigned
  diagnostic copy. Resolve derives channels from prior *committed* grade;
  ApplyPreparedTechnicalGrade applies actual values to all three GPU actors.
  It does not establish full signed Classic. SubmitOwnedTrioViewport
  explicitly refuses unsupported samples, runtime supersample, nonnull
  shadows, stereo, effects and unsupported camera/targets (static-shadow
  support is now under separate development). Front/receipt commit only on
  caller acknowledgement of actual bgfx frame. Never turn an immutable
  verified source into a copied technical token to fit these APIs.

## Slice C0: narrow typed reviewed inspection only, no full selected admission

New opt-in named entry (e.g. InitializeOwnedTrioReviewedInspectionViewport)
takes **only** a real complete shared_ptr<const NativeCpuScenePresentation>,
caller last completed frame, and explicit enum selecting a documented
inspection policy. No caller Geometry, NativeProject, grade profile, SHA,
asset replacement or editable Door vector. A separate exact-full-selected
admission inquiry returns refused with the actual unsatisfied features
(ongoing static/shadow/2x changes may alter the list; re-audit pinned source).
Do not implement it by automatically downgrading into inspection, even if
no-shadow/1x profile appears superficially compatible.

Privately validate verified_owner nonnull, technical_owner null,
tick>0, actors/world present, same actual actor tick, exact signed source
binding. Add an internal readonly validation helper on the verified owner
(or SceneRenderer private friend to the const Project) that verifies the
actual sealed OwnerSet IDs, source asset and locomotion *pointer identities*,
runtime/material/identity digests, garment slots/stream/count, recipe/scene
hashes against the same exact private Project. It must not expose Project
or construct any new capability from a caller-provided digest. Verify the
signed profile's exact effective preset/ramp identity from that owner;
production eligibility remains false. This is a typed source audit not an
extra decode; no new mutable Project, recipe cloning or geometry override.
Use source Geometry() directly, retaining the strong owner through renderer
lifetime, including resources/destructor; keep exact actor bound snapshot
before GPU owners. Since Geometry/SelectedFidelity are audit-only definitions
today, place the optional entry and source-validation calls in an opt-in
translation unit/target or explicitly move only these const getters to a
common always-built implementation while decoder remains disabled. **Do not**
add unconditional unresolved audit-only symbol references to scene_renderer.cpp
or accidentally link optional CPU/WorldKernel/Jolt into default renderer.
Pure common route logic may consume prevalidated readonly data through
private functions; no public raw adapters.

For C0 inspection, derive a separate immutable *unsigned diagnostic* grade
from the actual selected effective Fidelity inside the trusted new entry,
never caller supplied. Preserve source key, actor/scene mood colors,
exposure, ramp, outline, eye/hair/face flags and authored alpha/depth semantics
where actually supported. Explicit policy `GradeOnly1xNoShadows`: strip
signed digest fields from the diagnostic copy, disable 2x/MSAA and shadows/
actor cast in base and moods only in that copy. Source remains exact and
unchanged; receipt keeps original selected preset/ramp SHA/ID plus explicit
omitted features and independently resolved unsigned grade pointer/plan.
No pretending original signed values are rendered in full. Reject if other
required semantics unsupported; no further unreported downgrades. If grade
API changes during static shadow work, use the latest tested explicit policy
rather than silently relaxing its restrictions. Diagnostic is never packaged,
defaulted, or stored as the selected Fidelity, and no signed admission.
Leave old technical diagnostic APIs and semantics unchanged.

## Whole-scene publication and ownership

Refactor only private shared structure to distinguish None, Technical,
ReviewedInspection (later ReviewedExact). Do not set technical_owner to fake
source; use separate bound/latest/prepared scene pointer fields or generic
complete scene slots with explicit enum. Add new receipt member for reviewed
scene + inspection grade/omission policy (legacy technical receipt stays
where it was); immutable original verified owner AND actors->owners retained.
Common route guards must protect *all* scene-owned modes, including public
actor-only bind/publish, Add/Set/Clear Door, Door feedback, ordinary profile/
mood setters, picking and any legacy raw world/actor override. Existing
camera-only permission and exclusive owned route/ack remain.

Initialize checks exact source before GPU resource mutation; acquire scene
geometry via verified owner, record both verified owner pointer and
actors->owners/presentation revision. Basic Door source has no Trigger,
<=64 reviewed basic 0.1.1 rows, exact recipe-order/index IDs (including legacy
anonymous identity where admitted), authored hinge and lock; enabled,
has_collision, has_trigger, closed. Validate current Rust full table
against exact decoded Brick source and `PoseFromDoorHinge`; world table's
scene/recipe hashes/ID must match source and actor seal. No dynamic toggle
is exposed; an unlocked authored Door still closed. Preserve exact layout
and all table fields from bound frame for lifetime. Actual Jolt collider
match already authoritative at successful session tick; renderer does no
new physics query or collider mutation. Build Door vector from same table,
reuse EnsureBoxMesh/DrawBox existing geometry and depth route, no arbitrary
editor pose. Legacy Door shadow semantics remain unchanged (never silently
add a different cast policy).

Before any resident actor update/grade, preflight matching bound source +
actor cohort, exact tick rule (forward gaps legal because scheduler may
skip visual frames; same tick only same immutable source pointer), same
actor_snapshot_revision, layout/poses and source validation; old route
physical/exposure/contact checks still apply. Resolve style from prior
*committed* matching grade; stage vector+grade before existing irreversible
physical upload; no partial publication. No-fail swaps prepare complete
world/actor/grade batch. Any failure after mutation poisons appropriate
actual physical owner route; no retry as if nothing happened. Before submit,
ensure scene->actors is exactly physical evidence's source and grade
source policy matches; receipt includes all same-frame metadata; candidate
color never aliases front. Acknowledge only actual caller bgfx::frame(),
adopt=false preserves previous completed color+scene+grade. Clear staged
refs on ack, preserve source/bound and committed refs. Same renderer never
rebinds to new epoch; teardown/reinitialize required. Retaining immutable
CPU frames after Jolt session teardown remains valid (no live solver read).

## Real acceptance sequence, not new product declaration

1. Optional source integration tests default-OFF link graph and exact V1
   ordinary room/player no audit/session requirement. Existing technical
   scene2/grade plus raw physical GPU gates unchanged. Source owner validation
   uses true private decoded data; no raw mutable test factory.
2. Exact B1 doorless and B2 locked Door fixtures from original private pin
   78dd7d43, using existing native_project_v2_physical_fixture.py separate
   test mode / reviewed SHA and existing CPU factory. Do not resynthesize
   World/Scene, actors, motion, route, assets, floor or signed Fidelity.
   Obtain actual successful ticks, with source/actor/world provenance; at
   least first and later held/exposed actual physical ticks. Two sessions
   sequential due Jolt global guard and retained snapshots. Camera is a
   diagnostic view only: prequalify actual visible three actors and actual
   Door, no relocating actors or changing signed scene to obtain visible
   evidence. Capture per-owner actual screen evidence, independent world
   and legacy solo/geometry witnesses where applicable, physical own final
   signed/full-body and six directed peer clearances, actual Door geometry
   color+depth and stable closed pose consistent with table. Verify Door
   by actual transform/expected box geometry witness, not a potentially
   occluded single pixel. Strict no false positives from zero/occluded
   actors/door; test explicitly records a visibility failure, not fixes
   acceptance by omitting an actor. Same reviewed original source bytes and
   signed profile SHA unchanged before/after. Only actual executed feature
   support claimed; 1x diagnostic not selected Classic.
3. Foreign tests from genuine separate epochs: same digest fresh V2 owner
   different pointer; same retained verified owner reopened session with
   different actors->owners (B1/B2 actual already prove this); mixed
   doorless/Door closure, technical owner snapshot, old actor-only path,
   old tick, malformed/unknown grade selection and exact selected refusal.
   Same snapshot repeated permitted; newer actual frame and held/exposed
   pairs permitted, no forged snapshot constructor/const_cast. Test cold
   re-open stale signed dependency and outer SHA existing V2 audit,
   previously retained valid frame remains unchanged. Aborted new scene/
   grade, bad camera/resize/queued mutation, wrong ack: prior front raw
   pixels/scene/style remain exact, proper replay obeys poison semantics.
   Verify actual source and actor epoch pointers in every accepted receipt
   and distinct actual GPU instance resources. B2 static locked acceptance
   does not imply interaction, unlocked motion, game save or Trigger support.
4. C1 full selected Fidelity: after independent static/three actor shadow
   and 2x/resolve tests pass, resolve exact selected profile privately
   from verified owner, immutable signed plan distinct from unsigned grade.
   Validate all applicable features, no omitted blockers, same B1/B2
   provenance and ack. Base+four exact signed moods; actual shadow map/cache/
   three actor casts and full 2x linear resolve evidence, all actor exposure
   and camera color/depth order; no fallback, wrong grade source rejected.
   No admission flip until all exact current source gates green. Stereo,
   final integrated user-facing session/editor, save, stage/export,
   platform/performance and artist acceptance separate.
