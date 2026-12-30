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

## Opened dependency baseline (stale editor defense)

Model revision cannot silently adopt unreviewed changes made after the editor
opened. The actual editor Open uses the existing native decoder with a
passive file-access observer, records its complete consumed local paths and
byte digests, and checks that the actual descriptor/Recipe bytes agree with
the opened source. Legacy/nonlocal ordinary editor opens still work, but
the narrow revision command refuses an unavailable local dependency seal.
No second decoder, guessed closure, runtime schema or persisted history.

Review checks the full opened baseline, and Apply compares the entire
actually reloaded closure against that opened seal before candidate
validation. It additionally checks cached vs actual loaded primary actor,
peer, scene/Brick/static placement/Fidelity, named material/expression
roles and exact physical garment settings including every existing Jolt
material/skin-distance/radius/presented-pose/hem policy value. Numeric
topology contact indices may be freshly derived, never a copied cage.
All shared dependencies are byte exact, including if an unrelated peer
still references the previous asset or already uses the selected asset.
Prior and candidate seals are checked again under existing cooperating
atomic descriptor slots; the candidate session receives its complete new
seal before successful publication (actual proposed loader reads + exact
proposed descriptor), allowing same-session reverse Undo and Redo. Other
Project/Recipe saves intentionally invalidate the model review baseline;
explicit Reload/Open establishes a fresh baseline before model replacing
rather than silently adopting unknown dependency bytes.

An independent real private fixture contains two valid generic native
CharacterAssets with deliberately incompatible non-hair owner and
expression-binding-owner names. Their original runtime source is
unchanged; test-only manifest/hash pairs are prepared in the cloned
directory. Both passed existing native generic Project load using exact
497d native runtime, while the new replacement-specific guard is
expected to reject them. Actual original Door Brick default false
fixture with a separate local lock, and actual alternate signed garment
policy descriptor (material profile, not GLB extras) both passed existing
generic loader. The expanded isolated CPU test deliberately changes
primary manifest metadata, actual signed material profile descriptor,
hash-consistent peer manifest+GLB, and actual Door manifest+lock
checksum after opening, verifies descriptor/Recipe and cached state
unchanged and no renderer callback, then explicitly reopens and reviews
the changed peer/Brick before a new replacement. This is in addition
to invalid owner, stale, path, drift, renderer and write-slot rejection
checks and same-session Apply/Undo/Redo with cold reopen. The new
source/actual Open TU/test syntax checks passed; full newly built
session-size ABI and executable acceptance are still separate,
not claimed here.
