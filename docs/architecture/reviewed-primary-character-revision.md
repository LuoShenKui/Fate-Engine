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

## Executed negative-fixture validity receipt (existing native loader only)

The repeatable source-only verifier
`native/tests/verify_primary_character_revision_fixtures.py` stages a
**new separate private generic-only clone** using the same test fixture
generator. It pins the real native binary SHA, calls its existing
`--check-project` command, validates clone-only manifest/payload/lock
hashes, asserts descriptor and Recipe bytes identical for stale peer
and stale Brick cases, and rechecks both prior/candidate source inventory
hashes. No GPU, no replacement transaction, no UI, and no default
asset mutation. Do not reuse this intentionally mutated generic-only
clone for the transaction test or the actual editor UI test.

```sh
python3 native/tests/verify_primary_character_revision_fixtures.py \
 EXACT_EXISTING_NATIVE_ROOM BINARY_SHA PRIVATE_V03_PROJECT PRIVATE_F02_PROJECT \
 FRESH_GENERIC_PROOF_DIRECTORY
```

Actual existing integrated 497d957 native executable
2c872ec324afde5764becc3bcfc7d24b4b804d428cb6d5b79412b7e958451730,
9/9 native generic loader cold checks EXIT0.
Complete generic-fixture receipt SHA
158286ac6ff01cb9926597afe4c546b6543a11ff735923de5a92527a5a394c1f.
Private input inventories unchanged, hashes prior
57b07b6c21d660ea9da11a49719c4839ca2b7df3ccebab7d7be0fe06c4614053
and candidate
392fb92157ea889c90c383f99a5464f801fd15663670981e6cc6872ed2a9f3b9.

| Actual verified owner input | Existing immutable manifest SHA-256 | Runtime GLB SHA-256 |
|---|---|---|
| Prior V03 | 02b7df67a88f3cfa4fe37183905a8d3b9916519beddd1ca3791ca707e355aaf6 | dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9 |
| Prepared F02 | 5007016465bba266b2a67615944333dfe98ecda7a32cd170411779cdc29d63d3 | 2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2 |
| Intentional non-hair owner rename | 1a913382f8706e6b01f9539b042f5f3a339c65aa9456be143c0758280b88210e | f3848054e37811a62ec23694a9477fc6876642e63335f4284f9eae72c4d02bbf |
| Intentional v3 expression owner+binding rename | 2e6faac32ef4e3cf11ede8470c5f800976f7ad1f7011258a75ce6e41a50d9409 | 39be1c5750a0ec37f7fc91520d68fa0f24c201146ee66ba741b4d129e826c61d |

Both deliberately incompatible label variants remain **valid generic
native GLBs**, with actual declared runtime digest rechecked and cold
generic Project loader EXIT0. The new narrow replacement transaction
must reject them; this proof does not infer that rejection from generic
validity.

Actual generic stale-peer before/after: same descriptor SHA
97275b894d90dc1c5d9860e54bfa0366a2061908fe230355d64648462af17f92,
Recipe SHA 793d58c88d251579081b24e7e5e4e7166a4a7b8e0ef1e0ccb27fbec48f36a027
unchanged, actual peer path held unchanged while valid V03 manifest/payload
replaced with independently verified F02 pair above. Generic native
`qa_peer` loaded successfully both times; identical generic log
dc684719e41ee9ba0b5a2e6f41a986d115c51ab5bb0a3f1776db683ecf4c8e00.
This is a real external dependency drift, not a broken candidate.

Actual generic stale-Brick: same descriptor
52da8c30a73a868702f86b703c7e73753a48a97616585eeec3dd4c5abbd4bac0,
Recipe b17c9390156fd0ccfc4250f8434c95c61a98063fd0bc875f3b027ce1c31df008;
actual local Door manifest + matching lock checksum changed:
manifest fca3706e5dc4de68b14e00561d045d6a415c57c306a1a5fd37062441ab3b1af8 →
968f0caebd1b4f45551ea762d5d5957aaca132dacb1a7013ed4b0f2877e6992d,
lock 3ce9dbabb597cdf2975b25b1b75b943f464ebc2924c2232c0836c254f6f7ce19 →
56c3251f908e854a1a19e87fbaa9a4c4dc8ef3970dd77fdec090a8812f56871f.
Actual native output confirmed `locked=false` → `locked=true`, both valid;
log e6919640a1d650120dc56f7711edc0beb371ef3c6b347214d43fb1ce90b2fb33 →
4821454f0a42f1ab87347f48f485fd8909a967502f284f6a25739f7b56a0706e.

Actual generic stale primary metadata: same Project SHA
78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6,
same V03 GLB digest, actual manifest name-only digest change
02b7df67a88f3cfa4fe37183905a8d3b9916519beddd1ca3791ca707e355aaf6 →
aa64bac162b8f478d437f33967a7e7ec67917528deb4b623dbbfd77b4433e4f5.
Generic native load EXIT0 both. Actual alternate signed material profile
existing Jolt radius field .004→.007m, profile hash
6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f →
3906fce5f7cc0ccb56707bea34cbb8c2bf1a73a9408c9b82dae27e050eaf93b6,
matching alternate descriptor SHA
5db3b7581dfe57902e9399af1b18f99d2034c2e19ac235bf351bd044efc3c4ba.
Generic loader accepts the new signed profile, not a GLB-extra simulation
claim; actual loaded numeric policy/state refusal is tested by the new
full rebuilt transaction executable.

Recorded source syntax checks of revised new primary-revision TU,
modified Open TU and expanded CPU test all EXIT0 (existing path
deprecation warnings only); logs SHA
e47228ee5ca1566da8b25e329babc29467a45c13f20165474b60aac6bfe72446,
e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855,
914e13646c30c43701774de8e97ca75e70ab186558132fb174db7283d790e863.
The new editor session ABI intentionally requires full rebuilt code;
do not combine the old production authoring archive with new session
class layout.

Next exact integrated acceptance is separate:
- Build CPU test with `FATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST=ON`;
  stage a fresh clone for every actual transaction run, not the separate
  generic-only proof directory.
- Actual SDL/Vulkan CTest `fate_native_vulkan_primary_character_revision_ui`
  enabled with `FATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE` and
  `FATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE` pointing directly to the
  immutable original V03 and F02 cooked Project descriptors. The UI harness
  stages its own fresh clone and asserts all unrelated file bytes exact.
  Independent source check: Actor menu, modal, input ID, reviewed digests,
  Apply/Undo/Redo/Close labels correspond to actual editor model command.
- Transaction, actual UI and visual art acceptance remain **unverified** in
  this generic fixture evidence.
