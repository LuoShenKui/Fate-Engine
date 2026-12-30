# Reviewed original primary CharacterAsset model revision

## Existing workflow gap

The editor can bind/import a first character, bind an additional scene actor,
select a pre-enumerated original Creator catalog member, or apply a tightly
scoped opaque HeadSkin base-color revision. First character binding explicitly
rejects an existing primary actor. None of those can install a separately
prepared original model revision in the currently open Project while keeping
its signed runtime dependencies and restoring the previous model. This change
adds that narrow missing workflow, not another asset schema or runtime.

## Product command

In the native editor's Actor menu (or compact toolbar), choose **Replace
Reviewed Primary Model…**. Select an existing Project-local cooked original
CharacterAsset. **Review exact candidate** displays both actual manifest and
existing GLB digest. **Apply reviewed model revision** explicitly requests
technical binding to that exact pair. Existing scene, Recipe, Fidelity,
material, motion, placement, pose clock and original non-model descriptor
links stay intact. All actual rendering preparation occurs before saved
descriptor publication. A failed review, renderer preparation or stale file
leaves the existing open editor/viewport and saved descriptor untouched.

The same modal offers **Undo model replacement** / **Redo model replacement**.
These are explicit reversible model link transactions scoped to this open
editor session and exact prior/next reviewed digests; Recipe undo remains
separate because it edits Recipe data. Reversal is the same validated
transaction in the opposite direction, not a bypass or raw descriptor copy.
The old prepared file is retained. Cold reopen reads the saved descriptor
normally. Model history is not a persistent new schema: another open
session can explicitly review and restore its existing previous asset.
Opening a different Project clears session-only replacement history.

This development is confined to previously prepared, original internal,
embedded cooked GLB CharacterAssets with no unresolved manifest dependencies.
Active signed identity or Creator/Cook catalog binding, foreign
license, modified base image/sampler, changed original named rest palette,
incompatible expression owners or authored numeric cloth/spring mapping
requires separate reviewed authoring and is rejected. It does **not**
sign model data, re-bind identity, approve art, publish a default production
asset, or copy private source elsewhere.

## Actual transaction

The existing NativeProject descriptor validator and cooperative atomic
PublishVerifiedDescriptor route remain the sole decoder/publisher. A narrow
overload allows this operation to use a file-access gate that captures complete
actual dependency bytes read by the existing loader. It refuses non-Project
paths and symlinks. Both old and proposed closures are validated; excluding
only the changed old/new manifest and payload, every consumed dependency
path and digest must be exactly the same. Both selected manifest and declared
GLB digests are independently checked. Original role compatibility includes
named rest/inverse bind hierarchy, per-material semantic role, exact existing
imported base image/sampler, existing expression semantic owner/target names,
same named original automatic cloth contact mask/rig guides and original
binding state. The loader rederives any actual contact index selection.

After editor renderer preparation, the existing Project and Recipe write slots
serialize cooperating editor saves. Recheck every actual old/new dependency
by size and hash under those slots immediately before atomic descriptor rename.
Old APIs preserve their existing behavior via the previous overload. This is
not a security boundary against arbitrary hostile OS writers between digest
check and rename; separate prepared asset files are intended immutable, and
all cooperating Project/Recipe writes are serialized.

## Reproducible actual private diagnostic test

Build fate_native_primary_character_revision_test with
FATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST=ON.
Use existing separately validated V03 and F02 cooked private diagnostics;
do not redistribute their private model inputs:

    python3 native/tests/stage_primary_character_revision_test.py \
      PRIVATE_V03_PROJECT PRIVATE_F02_PROJECT NEW_ISOLATED_PROJECT_FOLDER
    fate_native_primary_character_revision_test \
      NEW_ISOLATED_PROJECT_FOLDER/cooked.project.json \
      reviewed-character-revision/character.asset.json

This creates a private exact clone, preserving original Project/Recipe
dependencies and installing only a copy of prepared candidate model manifest
and GLB under a new separate directory. The test exercises explicit wrong
runtime/manifest, renderer refusal, candidate manifest and shared material
mutation after preflight, occupied writer slot, Recipe drift, unsafe paths,
stale session and active Cook catalog; actual Apply, cold reopen, reverse
Undo, cold reopen, Redo, cold reopen with exact unrelated links. Fixture
source remains unchanged. The actual native CPU result and actual renderer/UI
interaction must be reported separately; code presence is not acceptance.
