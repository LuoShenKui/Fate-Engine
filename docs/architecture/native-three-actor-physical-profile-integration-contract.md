# Native three-owner physical Project admission contract (design only)

Source audit at remote `e52dffda8863a3282bb4277d2bc9f25793388872`,
local `0a646d6d878270fb96f246ef207c9dd884bed56b`, identical tree
`6d20c5e01553f3bb9d577dba10f5e0bc6d919638`.
This is a proposed separate capability profile, **not accepted Project
v2 support, runtime/product admission or visual art approval**. Its
companion [runtime ownership and immutable complete-frame contract](native-actor-runtime-ownership.md)
specifies the CPU-to-renderer payload, atomic render acknowledgement,
Door state/generations, and actual frame validation. This document
specifies disk admission and the corresponding concrete physical source.

## Current disjoint capability scopes

| Scope | Actual source/evidence boundary |
|---|---|
| Legacy Project v1 | Ordinary loader, editor and bundle use v1; additional actor list limited to one. Existing routed support refuses Jolt cloth/springs, while the supported primary physical garment remains separately valid. |
| `humanoid-routed` Project v2 | [Read-only audit source](../../native/tests/PROJECT_V2_READ_ONLY_AUDIT.md), actual compiled fixture gate still pending at this pin. Exactly primary + two distinct routed peer IDs; explicit humanoid support; no decoded garment contacts, including non-Jolt. Receipt only; ordinary v1 loaders and stager refuse v2. |
| Multi-owner CPU | [Coordinator](../restart-evidence/cpu-frame-coordinator-4b8c37f-actual/README.md) and [scheduler](../restart-evidence/cpu-scheduler-089cb0d-actual/README.md) actual signed-source tests use in-memory placement/actor composition, each owner exactly one supported Jolt garment. These are not three-actor persistent Project or final rendered-cloth tests. |
| Owned trio rendering | [Owned mono viewport](../restart-evidence/owned-trio-132c152-direct-actual/README.md) actual isolated persistent viewport/resource ownership; its explicit `SetCharacter`/`BindOwnedTrioPeers` reject **any** garment contact. Existing independent active stereo diagnostic is not persistent owned stereo with physical cloth. |

No current common accepted profile contains persistent three-owner signed
Project, real routed/cloth CPU scheduler and owned physical GPU rendering.
A new bounded profile must bridge them; do not remove the cloth guard or
silently drop signed features to get a successful load/raster. The future
general actor inventory is not restricted to humanoid rigs; this first
physical capability is explicitly named `humanoid-routed-physical`.

## Exact proposed placement semantics

A concrete source mismatch matters before production.
`native_actor_cpu_frame_coordinator.cpp::Initialize/Advance` adds
primary `character_position` to *measured physical player feet*.
It is a model-local offset, not a world spawn. The existing read-only
dry v2 gate requires primary `character.position_meters` equal to
Recipe `player_spawn_meters`: that audit-only number describes a world
anchor and must **not** be cast directly into that legacy runtime field.
A separate downstream correction/test is required before enabling dry
v2 runtime. Do not change existing signed v1 placement meaning.

For the new physical profile only, choose explicit tagged placement
objects inside each character binding. Proposed disk vocabulary:

    "placement": {
      "kind": "player",
      "world_spawn_meters": [2.65, -0.1, 0],
      "model_offset_meters": [0, -0.02, 0],
      "heading": "recipe-spawn-facing"
    }

    "placement": {
      "kind": "routed",
      "start_meters": [-8, -0.1, -1.4],
      "goal_meters": [-10.8, -0.1, -1.4],
      "heading": "route-derived"
    }

Use exactly one primary actor and two distinct routed stable IDs (existing
ID grammar, primary reserved), not additional players or implicit peers.
The exact primary world spawn redundant copy must agree with the Recipe;
model offset is independently authored, finite and bounded. The shared
decoder's internal legacy adapter sets `binding=player`,
`position_meters=model_offset_meters`; visible origin is physical player
feet plus that offset exactly once. The Recipe remains authoritative for
spawn and optional facing. No conversion changes reviewed source bytes.

Routed placement normalizes internally to scene binding,
`position_meters=start_meters` and `route_goal_meters=goal_meters`.
Initial heading and runtime heading come from the actual route/direction
and signed asset forward under the existing coordinator. The current
coordinator derives heading from the route rather than consuming the
legacy peer `yaw_degrees`; this profile deliberately has no independent
yaw field or guessed local offset. Reject zero horizontal route,
nonfinite/out-of-bound placement, duplicate starts/goals and unsupported
orientation policy. Separate actual Recast path, initial grounded
capsule clearance and reachable route admission are required; distinct
coordinates alone do not imply valid routes. The legacy ambiguous
`position_meters`, `binding`, `route_goal_meters` and arbitrary peer yaw
must not coexist with the new placement object on disk.

## Signed asset capability and complete dependency closure

Use an explicit opt-in physical audit mode/profile through the same
decoder, not a new parser or a relaxed existing dry-v2 guard. The
`V2Closure` actual read observer, strict duplicate-key parsing,
regular local non-symlink paths, exact dependency map and bounded reads
remain required. Caller supplies the independently reviewed *outer
Project SHA*. Every actually consumed file is pinned (Project itself by
the outer SHA, not by a circular closure entry). Verify the exact bytes
parsed, not a separate unchecked file or guessed manifest inventory.
This is a trusted, quiescent local snapshot-byte integrity audit, not
an adversarial concurrent-filesystem signature service. Return an
audit receipt, not a playable object, initially.

| Field group | Initial physical-profile admission (new profile only) |
|---|---|
| Identity and immutable asset | Exact actor ID, actual CharacterAsset manifest SHA directly checked by `ReadVerified`, exact GLB SHA/embedded skin and texture data, signed material, optional exact identity SHA or null, exact Idle/Move/Air motion SHA by named role. Independent actor ownership even when immutable GLB bytes are shared. |
| Humanoid support and motion | Explicit signed real skin/bone chain and sole material selector for each routed owner; validated constant ankle-local offset, phase/slip/correction settings, fixed reviewed pose rate and stride, periodic Move root-Y curve, primary-only authored player speed. No inference from humanoid names, arbitrary bone-index copying, or unreviewed pose profiles. |
| Physical garment | Exactly one actual decoded `CharacterGarmentContact` per owner with `jolt_cloth=true`, `jolt_follow_presented_pose=false`, no underlayer; initial real fixture uses legacy automatic cage and authored waist follow. Existing decoder must validate signed textured masked Skin source, distinct exclusive Cloth indices, same un-morphed skin stream, UV0, rig pelvis/thighs, body selection, signed collision/solver settings and mask bytes. No inert metadata, non-Jolt garment, two garments, arbitrary authored cage without its own actual admission, or hidden fallback to bare skin. |
| Supported face and materials | Preserve exact signed palette and fixed blink/static-expression semantics of the actual fixture, no new motion-expression overlay or secondary spring root. Keep existing material/texture/surface semantics; do not disable camera/morph/alpha behavior to obtain acceptance. |
| Unsupported profile features | Reject standalone clip, extra player, primary route, per-state cadence, pivot/turn/sprint/hitstop/smear/exposure refinements, spring reprojection, guarded/art-scale, unsupported visual swing or other capabilities refused by the actual `NativeActorCpuFrameCoordinator::ValidateBindings`. No global humanoid-only asset restriction. |

Use the existing `LoadCharacterBinding`, `ReadNativeMotion`,
`VerifyNativeRoutedActorSupport` and `NativeRoutedSupportPresentation::Bind`
validation logic, not inferred bone/foot names. The existing routed
support guard rejects Jolt cloth and springs. Introduce a separate new
physical-only policy after the exact garment capability check; retain its
other restrictions and leave its v1 and dry-v2 callers unchanged.
Actual `NativeCharacterCloth::Initialize` and real support binding
must succeed for every owner before runtime admission. The audit
receipt records per available actor ID manifest/runtime/profile/role
digests, explicit placement, decoded cloth/body semantic owner,
actual stream/topology/mask digests and settings. These derive from
the existing decoded asset, not an unverified extra JSON index map.

The closure includes exact Recipe and Brick lock, selected Brick
manifest, scene GLB/manifest, every consumed static instance and its
manifest/payload, Fidelity preset/ramp and external material resources,
the Actor records above. Reuse the existing signed static/Recipe/Brick/
Fidelity validation, with an explicit field allowlist for what this
profile actually executes. No omission of existing collision partitions,
static props, background or mood settings. Unlisted/extra consumed
dependencies, swapped hashes, missing assets, invalid texture semantics,
unexpected capability fields, invalid scene/static placement and changed
reviewed bytes must fail closed. Preserve authoring/export ownership
permissions; private original test inputs remain private.

## Concrete authorized existing physical fixture

Use the same existing original legacy single-player signed physical/cloth
technical source from CPU-coordinator/scheduler proof, not Shino or a
new art asset. Independent actual GLB inspection confirms it includes the
synthetic six-vertex independent head replacement
(`Fate_Head_Base_v01_IndependentMesh`, POSITION accessor 330, count 6),
not the later full original-head visual asset. This is a physical
technical fixture only, not anime model or visual acceptance.
Read-only observed hashes:

| Source file role (SHA256) | Exact revision |
|---|---|
| Project | `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6` |
| Character manifest | `0657c9421fb8012a28e62484c6d481c03bf9d430b2f11594dd9565ed517c3a10` |
| Character GLB | `b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4` |
| Material | `6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f` |
| Recipe | `793d58c88d251579081b24e7e5e4e7166a4a7b8e0ef1e0ccb27fbec48f36a027` |
| Brick lock | `76d7183f22eb02269ac0421197a7d1b017016db63e307cdf1c6858b19208cd1e` |
| Idle/Move/Air | `7082391f6f9d…` / `82b8daba5b25…` / `602cdac41e84…` (full declared digests checked by loader, never reconstruct from prefixes) |

Source has one Jolt `Fate_Original_Pleated_Skirt` with authored waist
bone guide and radius, no underlayer/presented-pose. Model offset
[0,-.02,0] and world spawn [2.65,-.10,0] distinct; 12 Hz presentation,
1.25 m stride, 1.875 m/s primary input speed, existing signed Move
root-Y curve, two three-node foot chains with constant contact
offsets. Exact signed original blink + static smile/hue. The scene has
14 signed static instances including two walkable collision partitions
and visual-only sky/background, three Fidelity presets and scene light
overrides, follow camera. All are actual dependencies, not dressing
which can be discarded in a load test. Independent NPR audit also
found the selected Classic Fidelity requests actor-cast shadow and
runtime supersampling, outside current owned 1x viewport technical
scope. A first physical bridge must either support the actual signed
Fidelity features or use a separately explicit reviewed diagnostic
Fidelity (for example existing ramp, no actor-cast, 1x), preserving
original preset files. That narrower diagnostic is **not** acceptance
of the original selected full-Fidelity Project; do not silently
disable those signed settings. Full selected Fidelity must be
retested before normal Project admission.

First actual disk fixture: stage only the exact consumed original closure
into a new private diagnostic root, keep every source/hash unchanged.
Create a separately reviewed v2 physical descriptor with the complete
source's scene/Recipe data and exact three actor refs, allowing shared
immutable GLB bytes but independent actor state. Use the explicit
routes from existing actual scheduler proof (beta -8,-.10,-1.4 to
-10.8,-.10,-1.4; alpha -4,-.10,1.4 to -6.8,-.10,1.4). Route start
and goal are world coordinates. Review primary-local offset and
preserve exact skin/material/motion/cloth references; player-speed
field remains primary only. This authored conversion is a fresh
technical candidate, not a mutation of the old Project or automatic
art/signing operation. Recompute only the new descriptor's closure
and outer digest for explicit review. No unapproved binary redistribution.

The current scheduler test makes an in-memory source clone and appends
two actors; separately borrows real signed Door/Trigger configuration
and adjusts height. That is valid bounded CPU evidence, **not** an
already reviewed combined disk descriptor. First validate original
doorless scene closure and routes. For a second scenario, explicitly
author a new Recipe/Brick lock with exact supported Door/Trigger
placement and selected manifest, stable IDs, real trigger links and
expected world behavior. Test actual loader and scheduler from those
same bytes; do not inject Brick state or actor placement after review.
Existing player-only Trigger sampling and real Rust collider feedback
remain the first supported scope.

## Admission sequence and stop conditions

1. **Read-only physical fixture gate**. Explicit profile and placement,
   full signed Project/Recipe/asset closure, three stable IDs and all
   existing binding semantics, exactly one decoded compatible garment
   each, named support/surface. Normal v1 remains unchanged; old dry
   v2 refuses physical contact. Verify initial route/offset/heading
   against real world/nav setup separately. Negative cases include
   double world-offset interpretation, old mixed placement fields,
   duplicate IDs/starts/goals, zero or blocked routes, missing/wrong
   actor or sole material, wrong rig/motion/skin/cloth mask, zero or
   two/non-Jolt garments, unsupported secondary mechanisms,
   hash-consistent local revision against old outer digest, omitted/
   extra closure entries and scene/Brick/static tamper. No session or
   signing activation.
2. **Complete effective actor/runtime ownership**. Exact audited immutable
   descriptor, not a post-load CPU clone. Execute actual movement,
   support, cloth and Door timing, held frames, distinct owner
   buffers and raw/pose generation tests in the companion frame contract.
   Initial player presented origin must be actual feet + authored local
   offset, never twice the world spawn; peer starts/headings correspond
   to actual navigator path. Use same original physical thresholds
   (pin <.002, cage/mapped strain <.5, clearance >-.04, displacement <.5)
   and final surface residual zero, nontrivial movements and failed
   route/owner cases under actual scene collision, no thresholds relaxed.
3. **Owned GPU bridge** on those exact loaded refs and complete frame
   bundles only. Follow companion render handshake and actual final
   geometry/peer contact gates; no bare fallback or dropped cloth.
   Separated legal routes first; all six directed garment-versus-other
   body measurements and deliberate overlap refusal; do not claim
   inter-actor cloth/cloth collision solver yet. Actual same-source mono,
   then persistent stereo/360 captures and independent visual review.
4. **Editor and package admission** last. Explicit profile only after
   combined actual gates, stable-ID edits/undo/redo/cold reopening all
   three, version-aware atomic revision/closure updates and full
   Recipe/scene/route dependency validation. Ordinary Editor/Open/
   Save/export remain blocked until they preserve all three actors,
   no partial player-only output. Stage exact new profile and run
   actual relocated player from exact consumed `NativeBundle` closure;
   source hidden, no ambient old asset paths. Keep old v1 and dry audit
   regressions. Distinguish real engine technical acceptance, device/
   performance and artistic product acceptance.

The immutable presentation consumer must seal exact actor source/asset
and solver ownership, plus independently tracked exposure tick (not merely
last-tick `published` flag after scheduler catch-up). No automatic switch
to a noncloth material or alternate Fidelity during renderer failure.
The companion frame contract is the authoritative design for atomic
GPU acknowledgement, generation and Door state. The actual physical
source GLB has 9,222 vertices in its shared body/skirt position
accessor and 88 nodes (GLB metadata); a three-owner raw mapped cloth
snapshot is approximately 0.32 MiB, not a full mesh or simulation
copy. This is a memory estimate only; measured actual correction and
graphics cost still required, no hardware FPS claim.

This design changes no code, profile, source asset, production cap,
current test threshold or default.


## First read-only physical closure implementation (actual gate pending)

An opt-in third `humanoid-routed-physical` audit now uses separate strict
descriptor/placement dispatch in the existing private decoder. It does
not change normal v1 or existing dry/precision audit rules. Only temporary
internal normalization maps player model-local offset and peer start/goal
to the legacy binding fields; reviewed disk bytes stay unchanged. Initial
scope is the reviewed fixed 12Hz legacy neutral body (no active identity
profile), constant ankle offsets/stride/root-Y, signed blink/static smile
and iris palette, actual existing static environment/Fidelity/Recipe,
only basic Door steps (Trigger admission remains separate). Route yaw
comes from source asset forward and actual route direction, with no
authorable peer yaw. All current source-specific limits are profile
capability limits, not universal skeleton/cloth policy.

The signed material loader rederives contact/body/mask/skin ownership.
The exact pure `CharacterGpu::SupportsOwnedPhysicalGarment` geometry
predicate is mechanically extracted into a shared header, used by both
existing physical renderer and new audit without linking renderer or
Jolt. No renderer algorithm change. Physical audit additionally requires
exactly one actual Jolt garment, no authored cage, underlayer or
follow-presented-pose; original legacy and dry-v2 routed-support refusals
remain intact (new physical-only decoder policy). The actual scene
Recast bake and route query/endpoint walkable height are checked in
this read-only audit using already linked navigation, not a Jolt
capsule/contact/dynamics run. Receipt returns actual signed IDs, decoded
position/heading, support and cloth stream/body/mask digests and settings,
static/Brick/Fidelity inventory, complete exact consumed byte closure.
`decoded_profile_valid` means this bounded decoder/capability audit
only; `jolt_executed=false`, `render_executed=false`,
`production_admitted=false` are explicit. Original Classic signed
actor-cast and runtime-supersample produce `blocked_unsupported` render
capability with reasons; no switches are discarded, no full scene/Fidelity
rendering acceptance. Existing actual CPU and physical GPU inspection
tests remain distinct from this full source closure.

Actual optional CTest `fate_native_project_v2_physical_closure_audit`
uses existing `FATE_NATIVE_BUILD_PROJECT_V2_AUDIT=ON` and
`FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT` exact private source
78dd7d43… (owner-internal, no redistribution). Reuse the small existing
audit loader target, not full graphics/player. Actual fixture will
enumerate source closure via existing v1 private owner collector and copy
only exact consumed files once (48 original local files upper bound
27,699,182 bytes; fixture cap 30MiB), preserve original bytes and test
legacy v1 load before audit. Explicit separate physical descriptor
uses all unchanged original static/Fidelity/actor assets and actual
Recast routes. Second small variant adds the existing actual selected
basic Door manifest and signed Recipe/lock bytes; no trigger/collider
execution claimed. Tests assert exact three-owner closure, blocked
selected renderer Fidelity, source unchanged/cold exact, offset/yaw
and wrong route/digest/role/metadata/static/Fidelity/closure refusals.
Separate actual v1 decoder witness must validate an independently
rehash-consistent non-Jolt and zero-garment profile before new physical
audit refuses each; if either does not actually cold-load, test fails
rather than pretending it is a valid unsupported asset. Ordinary
runtime/editor/Bundle/stager still reject v2. No product signing.
