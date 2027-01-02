# Ordinary scene motion Stage / Bind — core authoring

Source-only first stage. The existing Editor can place a scene character and
author a standalone clip's hitstop/smear/cadence after the motion is already
bound. Its current same-rig GLB import panel is player-slot-only, and the
legacy standalone fixture seeds the motion descriptor outside the UI. This
small core transaction closes that missing asset-authoring path, before the
separate actual Scene Motion panel.

Supported first scope: ordinary Project v1, exactly one stationary
scene-bound primary character, no routed/player locomotion or additional
actors, saved Recipe/Project, saved Fidelity, no active unsaved
presentation previews and no retained Undo/Redo history (even if otherwise clean). A complete *local consumed dependency seal* from a
fresh native cold Open is required; legacy projects with dependencies
outside their Project directory remain ordinarily loadable but cannot use
this new reviewed transaction. A Project from the existing authoring flow
without a retained seal must be explicitly reopened. No automatic copying,
save, fallback, player/route rebinding, profile changes, new runtime format,
general retargeting or nonrotation channels.

- **StageSceneGlbMotion** reuses the existing immutable
  `NativeGlbMotionSource` same-rig rotation-only Stage on the actual current
  rig. It rechecks the complete opened source seal before/after staging,
  returns an opaque in-process `SceneMotionStage` receipt with read-only
  path/hash getters, and pins the exact saved Project path, descriptor,
  Recipe, rig and complete consumed-dependency seal. The output is existing
  content-addressed v1 motion JSON. Stage does not modify Project/Recipe
  or bind a clip. A complete unbound digest asset may remain if Stage later
  rejects source drift; never overwrite another asset to clean it up.
- **ConfigureSceneClip** accepts only that genuine Stage receipt on the exact
  same current saved revision (no arbitrary digest-named JSON import or
  cross-revision token reuse), verifies canonical regular nonlinked staged
  path and exact filename/content digest, requires a different motion SHA
  and refuses replacement until both existing clip hitstop and smear
  markers have been explicitly cleared by their original author controls.
  Restage after a marker clear/reopen; identical digest bytes reuse the
  already staged file. No automatic time conversion or marker deletion,
  and this stage intentionally has no clip removal command.
- Uses existing `PublishReviewedDependencyDescriptor` to validate exact
  proposed actual loader-consumed closure, allowing only the prior motion
  dependency removal (when no other consumer needs it) and new staged
  motion dependency. Shared paths/bytes unchanged, actual native
  `NativeCharacterMotion::Initialize`, explicit renderer preflight when a
  real UI supplies it, and complete prior/candidate dependency recheck
  while publication slots are held. Only `character.motion` in the saved
  descriptor changes. Old source motion remains on disk for further reuse.
  The input GLB animation is not a bound dependency or copied into the
  Player package. No implicit permission to share an imported asset.
  These are the existing trusted local/quiescent authoring transaction
  semantics, not a hostile concurrently writing filesystem sandbox.

## Planned CPU acceptance

On Linux, build `fate_native_scene_motion_bind_test` at an approved exact coherent
source pin (existing C++ authoring/project/Ozz dependencies; no renderer).
Run `ctest --test-dir BUILD -R '^fate_native_scene_motion_bind$' -V`.
The new Python fixture creates only disposable generated inputs using the
repository navigation scene and existing skinned triangle rig plus existing
two-clip fixture generator's rotations/times, aligned to the real fixture
Root/Child rest. No model/art generation. Real initial ordinary scene
character binding uses existing API, then native cold Open establishes
complete local closure. The direct test accepts only an exact owner-0700
canonical temp root and independently SHA-pinned bounded full input inventory,
fixed generated Project/Recipe/environment/lock/Fidelity/rig/clip paths and
confined native loader before mutable Open. An independently repinned absolute
Recipe target negative must refuse before any write or open. Source project/assets
outside disposable fixture remain unchanged.

Positive Stage of two distinct clips, deterministic file reuse and immutable
inspected source snapshot despite a test-only change of the generated GLB;
no descriptor change before Bind. Actual first scene clip Bind, independent
cold native samples compared exactly against existing independent importer
source sampling at four times, actual moving pose witness. Existing marker
author API, guarded replacement refuses hitstop alone, both, and smear
alone; clear two markers explicitly and cold reopen/restage, actual
replacement and cold native clip comparison. Independent Python exact
descriptor/Recipe/input inventory, old unbound digest file retained,
existing independent packaging closure collector selects only the bound
clip (not source or superseded clip). No actual package/Player/GPU/SDL claim.

Negatives include wrong hierarchy/clip index, dirty Recipe, clean retained Undo and Redo history, separate
presentation and Fidelity preview, player/routed actor, stale source
Project/Recipe, cross-Project and stale Stage token, unchanged binding,
linked/tampered staged file, renderer-preflight refusal and exact staged
file/shared dependency drift inside a cooperating callback. Each refuses
publication and checks no unexpected inventory changes. Controlled mutations
affect only generated disposable fixture bytes, through owner/canonical
no-follow exact inode+expected-byte writes; same inode and bytes restored.
Generated role/cross-Project negative descriptors are retained by exact owned
rename, the deliberately created hardlink alias is independently identified
and removed to restore the source inode. Raw logs and receipt retained. The real user-facing UI and actual
finite Play/relocated Player path follow separately, using the existing same
rig workflow and independent event/cadence gates. UI must also reject active
motion audition, preview playback, export, drag or camera-capture state
before staging/binding. No new scene geometry, art, live OS or hardware
performance acceptance.
