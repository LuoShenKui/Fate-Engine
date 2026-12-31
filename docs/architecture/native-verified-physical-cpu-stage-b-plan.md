# Stage B — verified V2 physical owner → exact bounded CPU session (design only)

Source reviewed at d0d5fc9. Stage A immutable owner exists; actual acceptance is
separate. No source/build changes in this plan. No runtime/editor/stage/export,
renderer, persistent save or product/visual admission.

## Internal composition, no alternate Project

`native_verified_physical_scene.h` owns a private `unique_ptr<const
NativeProject>`, exact reviewed Project SHA and receipt. Only actual
`native_project.cpp::OpenReviewedPhysicalSceneV2/DecodeReviewedV2` produces the
owner after complete consumed closure/profile checks. Use a separate optional
`NativeVerifiedPhysicalCpuSession` factory accepting ONLY
`shared_ptr<const NativeVerifiedPhysicalScene>`, no public Project/geometry,
digest or replacement assets. Private friend access to the *one* const
decoded Project; no second parse, clone, write or public mutable reference.

Noncopyable/nonmovable PIMPL, constructed in dependency order:
verified token → NavigationMesh → PhysicsWorld → NativeActorMotionRegistry →
NativeActorSimulationRegistry(physics) → NativeActorCpuFrameCoordinator(exact
Project,physics,motion,sim) → NativeActorCpuScheduler(exact Project,
physics,coordinator,technical=false). Destruction reverse: Rust child and
unused pending receipts before borrowed owners; cloth before Jolt unregister;
route's borrowed mesh outlives PhysicsWorld; token outlives everything.
External immutable frame copies retain token independently of session lifetime.

`PhysicsWorld::JoltRegistration` currently registers/unregisters a process
global Factory. Before constructing PhysicsWorld, refuse if
`JPH::Factory::sInstance != nullptr`; never overwrite another registration,
delete it, or do parallel/second live session. Verified factory and test are
single game-thread and sequential; this is not a new process-wide synchronization
or guarantee for unmodified legacy callers. Failure destroys the entire
partially initialized private session, no retry of live state.

Use existing exact native methods:
1. Check bounded profile/primary + exactly two peer bindings; actual signed
   complete geometry and selected Fidelity stay immutable; no render admission
   call. `NavigationMesh::Bake(geometry.CollisionPositions(),
   geometry.CollisionTriangles())`; no fallback geometry.
2. `PhysicsWorld::ConfigureNavigatorCapacity(2)` **before** any actor.
   `AddPlayer(geometry,*project.player_spawn)` uses actual world spawn;
   `ConfigurePlayerMoveSpeed(project.player_move_speed_mps)` exactly.
   For each stable peer ID `AddNavigator(id,geometry,mesh,binding.character_position,
   *binding.character_route_goal)`; same borrowed mesh, signed route, actual
   Recast floor snap, admission/overlap checks. Check
   `StaticGeometryMatches` exact collision digest and partitions.
   Primary authored model offset is not spawn and is applied only once by
   coordinator; route-derived heading, not externally assigned yaw.
3. `motion.InitializeForMultiActorCpu(&project)`, `sim.Initialize(&project,motion)`,
   `coordinator.Initialize`, then `scheduler.Initialize`. Existing coordinator
   exact source/binding/one physical garment/support guards still execute.
   Scheduler uses actual decoded Brick rows (only basic Door in
   `V2PhysicalRecipe`), Rust authoritative initial state and actual Jolt
   collider/table; no mutating or synthesizing Brick IDs/links/state.
4. Add a private-only verified scheduler attachment or constructor callable
   by factory, verify token's private Project address equals scheduler's
   exact borrowed Project, enforce mutual exclusion from technical mode,
   initialize against `StaticGeometryMatches`. Avoid type/layout macros in
   public headers. Each `NativeCpuScenePresentation` additionally retains
   `shared_ptr<const NativeVerifiedPhysicalScene>` as exact owner epoch,
   technical_owner null; actor seal strong pointers and digest fields must
   match decoded source. Scene tick, actor snapshot and actual Rust world
   table still committed together; old technical/legacy paths stay null.
   Same SHA newly decoded token is a distinct epoch, not interchangeable
   frame owner. No free hash or caller-produced scene token.
5. Public CPU-only Advance: finite delta and bounded normalized-domain
   horizontal input (existing SetPlayerInput semantics), pause/no-step
   behavior, no unsupported hitstop/jump/controller changes or checkpoint.
   Validate before mutable input, do not write while paused; existing
   scheduler owns 60Hz debt/Rust, all-or-none immutable scene receipts,
   held 12Hz exposure and actual 120Hz cloth; poisoned state stops.
   Expose only existing immutable complete scene/measurement receipts,
   do not hand out PhysicsWorld/NavigationMesh/registry/Project references.

CMake: use existing default-OFF `FATE_NATIVE_BUILD_PROJECT_V2_AUDIT` option
(private native_project.cpp macro in same fate_native_project archive). Add
new optional CPU-only factory target **after** scheduler target is declared;
do not duplicate native_project.cpp or link it into default Room/Player/editor.
New diagnostic executable links current scheduler/project/Jolt/Recast/Ozz/
bimg/bx/SDL3/picosha2, uses existing physics_world.cpp/world_kernel.cpp/
app_paths.cpp, depends on actual fate_world_kernel_build. No renderer
library/graphics flags or production stager. Existing default-OFF build scope
test & ordinary V1 load, edit, package V2 refusals retained.

## B1: actual source-matched owner-only CPU test (first independent slice)

Reuse existing bounded fixture generator `native/tests/native_project_v2_physical_fixture.py`
from private exact source pin 78dd7d43…, not an in-memory altered Project.
Existing generator copies consumed <30MiB files and constructs reviewed V2
closure, exact source geometry, 14 static instances, 3 signed Fidelities;
Classic remains selected with runtime supersample, actor cast etc blocked.
Source actual fields checked read-only: original Recipe has **no steps**,
lock packages empty, world spawn [2.650000095,-.100000001,0], local character
offset [0,-.02,0], signed move speed 1.875. Existing generated actual signed
peer routes beta [-8,-.1,-1.4]→[-10.8,-.1,-1.4], alpha
[-4,-.1,1.4]→[-6.8,-.1,1.4]. Recast audit passed; previous technical 38-tick
actual route with these same lanes gives real motion, and previous four-owner
96-tick physical geometry gates passed, but *new owner-only runtime still
unexecuted*. No claim that endpoint/cloth gates have passed this composition.

Single optional CTest `fate_native_project_v2_physical_cpu_session`, exact
existing generator mode/one private clone, new CPU driver (no duplicate
recursive asset copy); existing audit/owner-retention test unchanged.
Run actual 96×60Hz fixed steps, movement input -X during ticks6..61 and rest
before/after (known original sequence), no physical jump, no source/Recipe
mutation during run. Every tick exactly one 60Hz step, each actor 192 actual
120Hz cloth steps total, 20 actual 12Hz exposures (retain existing cadence),
same sealed identity and actual origin including offset, real movement
(>1m), grounded>80, peer target arrival/actual endpoint <.1m and idle
transition (if actual fails diagnose rather than lower gates). Raw cloth
pin<.002, cage/mapped strain<.5, clearance>-.04, displacement<.5, moving
owners dynamic>.015; support actual, held pose/face/raw cloth driver exact,
two earlier retained frames remain immutable. No fake final GPU/contact gate.

V2 B1 has no Doors or Triggers. Every successful actor/scene tick must carry
actual authoritative Rust v1 table with exact Recipe ID and empty rows, no
phantom edges/actions; pause/fractional no-step preserves prior full scene.
The scene token must be the supplied verified owner, not technical token;
actor assets correspond exact owner source. Selected Fidelity identity/receipt
still Classic/read-only; renderer explicitly blocked. Actual signed source
inventory unchanged before/after driver.

Lifetime/negative test: open two distinct actual reviewed tokens from same
exact SHA (optionally existing safe relocation protocol), assert pointers/
geometry identities distinct and decoded receipt equal. Null owner and
unavailable profile refuse; ordinary V1 remains unchanged. Create actual
session from token A, attempt create B while A live => refuse before touching
global Factory, then continue A real ticks normally, invalid delta/input and
pause leave previous aggregate valid. Retain immutable first and last scene
and exact owner pointer/content; destroy A, then create B successfully and
repeat same source and input sequence, compare per-ID/door table/pose/cloth
actual outcomes, different epoch owners. A retained frame still valid and
unchanged after A destruction and B execution. Existing actual owner stale
source/closure and ordinary load/stage refusal negatives retained separately;
no rerouting / mutation or fake fixture result to obtain a pass. Existing
technical scheduler actual partial-physics/rollback-poison and collider
negatives remain, with owner-only private state preventing external mutation.

## B2: separate reviewed ordinary Door-bearing positive

B1 source is doorless; do not claim it checks actual signed Door pose/state.
After B1 acceptance, use a fresh disposable reviewed fixture with explicit
Door steps in Recipe, actual public `systems/brick/packages/door/manifest.json`
and existing MIT package lock record `native/fixtures/navigation.brick.lock.json`
(v0.1.1, sha256 fca3706e…). Stage the manifest as project-local
`brick/door/manifest.json`, lock URI `file://brick/door` (relative to local lock;
no outside path), copy exact manifest bytes/checksum, add exact modified
Recipe/lock/manifest closure and reviewed outer digest. Use genuine basic
Door named IDs (and legacy anonymous order if selected) and explicit
locked/unlocked attributes at independently chosen nonblocking locations.
No override during session. Verify actual Rust initial and every-tick Door
table, exact stable Recipe order, flags/hinges and actual Jolt
`DoorPoseMatches`; avoid an occludable ray as full-body identity. No external
Door transforms or unsupplied action injection in verified factory. Actual
Trigger action tests from earlier technical scheduler remain separate:
current `V2PhysicalRecipe` forbids Trigger/link steps, so no signed Trigger
interaction claim unless another explicit reviewed capability admits them.
Failure of true signed-door fixture must remain visible.

Stage C remains independently gated: exact verified owner and whole selected
Fidelity application, shadows/cast, supersampling/MSAA/mood controls, actual
same scene presentation/stereo/product integration. Never simplify Classic
to make CPU/graphics pass. No saved state until explicit per-ID persistence.
