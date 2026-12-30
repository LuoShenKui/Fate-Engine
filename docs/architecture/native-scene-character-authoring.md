# Scene character instance authoring contract

The native Project previously loaded one primary character and an optional
peer actor from a manually edited descriptor. The authoring API could change
an existing peer's transform or support/route tuning but could not create or
remove that binding. This forced a second artist's cooked character through
hand-edited project JSON.

`NativeEditSession::BindAdditionalSceneCharacter` and
`RemoveAdditionalSceneCharacter` now create and remove the existing signed
descriptor entry atomically. They do not introduce a parallel scene format.

- The author supplies a stable scene ID, a cooked project-local CharacterAsset
  manifest, coordinates/yaw, and optional reviewed material/identity profile
  path+SHA-256 pairs. The standard loader checks the exact GLB and profile
  digests, rig, material slots and identity target contract. New bindings
  reject escaped or symlinked project files and nonportable reference names,
  including linked material masks.
- The editor can supply the existing preflight callback to prepare/check
  the candidate renderer and runtime before publication. Rejected preflight,
  invalid assets, wrong profile digests, stale descriptors/recipes and dirty
  Recipe edits leave the committed project unchanged. The selected manifest,
  GLB, profiles and linked masks are rehashed after the preflight callback to
  catch cooperating authoring changes before publishing. This is not a general
  filesystem transaction or a guarantee against a hostile writer racing the final
  rename; runtime/bundle checks still verify the signed bytes before loading.
  Existing primary/legacy source resolution policy is unchanged.
- The primary character, environment, and Recipe retain their existing
  bindings and verified revisions. Removing a peer removes only its descriptor
  entry: assets remain in the project for reuse, and packaging closure no
  longer includes that unbound peer.
- This is deliberately **not** more-than-two-actor runtime support. The
  current native-session physics/navigation/render orchestration selects
  `additional_actors.front()`; signed loader and packaging limits must not
  be weakened until those systems are genuinely instance-indexed.
  No new ImGui panel or arbitrary crowd performance is claimed.

The repository-only synthetic rig fixture exercises the real C++ session
and the same package closure collector, without requiring an external
character. Run after compiling the existing native editor bind driver:

    python3 -B native/tests/native_peer_authoring_test.py \
        <build-dir>/fate_native_editor_bind_character_test <repository-root>

The existing graphical editor-bind regression also invokes this scenario;
graphics acceptance remains separate from this source/data-contract test.
