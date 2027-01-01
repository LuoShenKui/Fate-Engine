# Saved direct hair catalog closure review (read-only)

The existing `ForkSavedProjectRevision` remains **bound assets only** and
still refuses all editor catalogs. The separate `ReviewSavedHairCatalogClosure`
authoring API is a first opt-in inspection of the existing original v1
`editor_hair_modules` category, not a fork, asset switch, automatic sign,
new catalog schema or full-project backup. All other editor catalog/template
descriptor keys are refused. It is confined to a saved opened local v1
project with one original editable scene character. Reopen after edits.

The actual active Project/Recipe dependency seal is reproduced before
review. The existing hair catalog parser uses an optional actual file
observer for its signed catalog and manifest/material reads, in review
mode only checking portable path components, actual local nonsymlink
references and owner-original private CharacterAsset provenance. For every
catalog member, including inactive members, the normal native descriptor
validator runs with an in-memory neutral descriptor (only identity
removed and exact selected variant changed). An actual loader observer
captures the complete runtime dependencies, including each inactive
character's actual GLB, verified material profile and any face/ink image,
plus shared scene/Fidelity/Recipe/Brick dependencies. The source Project
descriptor and committed identity remain included in the original active
seal. No file, asset or identity profile is written.

Every actual neutral member is checked with the original strict
`SameHairFamily` compatibility gate (no physical/spring/expression
remap), and the same identity-name/target-ownership mapping helper
as ordinary catalog selection. This helper is factored from that existing
selection code without changing its behavior. It verifies the identity
mapping is available; it does **not** apply inactive identity changes or
claim all inactive posed deformations were tested.

The typed receipt contains exact active Project/catalog hashes, member
IDs/asset/material digests and active flag, all actual relative dependency
paths with hashes/byte lengths, and a deterministic content-addressed
review token. Repeat with the exact expected token to refuse a changed
complete dependency set even where the old catalog only declared an inactive
manifest's runtime hash. All captured files are rechecked before success.
Bounds: at most 4096 distinct files, 512 MiB aggregate, 128 MiB per file.
Review-specific observer reserves/checks the actual file size before
any read, once per distinct path, checks actual bytes/size after every read,
and finally refuses if any pre-read reference was unconsumed.
Trusted quiescent local filesystem only, no hostile concurrent mutation
or power-loss guarantee. No unconsumed sibling files are enumerated.
This review is not production admission, native runtime/visual tests,
geometry authoring, or proof that a catalog fork has been implemented.

## Optional CPU CTest, source-only until actual execution

The existing exact owner-private B25 and N130 archive configuration adds
`fate_native_saved_hair_catalog_review`. It recovers the previously
verified N130 scene dependencies, then materializes only the actual
selected direct catalog referenced by exact B25 body-regression project.
For this private isolated diagnostic only, the two unrelated
base-family/Cook-template descriptor links are explicitly removed; the
active identity, three signed hair variants, scene, Recipe and Fidelity
remain exact from the authorized archival inputs. No original archive or
production source is changed. B25 direct catalog SHA-256
`b936a49abdfdb7e882c93e386ebd35eae307997d231732a8af21602118b169cf`
contains bob, pixie and ponytail.

The test verifies each actual member's loaded GLB and all required external
bytes, exact active identity values and repeated review equality, strict
old bound-only fork refusal, unchanged source inventory and exclusion of
an unconsumed note. Actual isolated negatives challenge an inactive GLB,
material profile and Face field tamper, sparse oversized inactive GLB
pre-read refusal (no giant test allocation), valid modified inactive manifest
with stale reviewed token, same-open active manifest stale seal, invalid
catalog path, local symlink and unrelated editor catalog. All test fixture
mutations are restored in the independent private clone. Existing historical
hair selection code/tests remain; actual fork including reviewed catalog
and later real selection in that relocated fork are separate future work.

## Separate explicit reviewed hair catalog fork

`ForkSavedProjectRevisionWithReviewedHairCatalog(destination, reviewed, error)`
is a distinct CPU authoring API. The caller must supply the complete typed
prior direct-catalog review, including its exact content-addressed token,
members and dependency records. The earlier bound-only overload still
refuses **all** editor catalogs. This new overload still refuses other
catalog/template categories, dirty/unsealed source and nonlocal/occupied
or nested destinations.

Before any staging, the API independently rederives the bounded actual
catalog review with the exact expected token, compares the complete typed
result, and verifies that its dependency union includes every exact active
opened dependency. It copies only those reviewed bytes preserving portable
relative paths, using the existing bounded source/copy checks and same
exclusive staging/atomic no-replace implementation as bound-only fork.
The staged destination and final published directory must both cold-open
with the exact active editor seal and independently reproduce the full
reviewed catalog closure and token. Source re-review precedes publication.
After atomic publication, the staging owner has already relinquished its
ownership: any final validation refusal explicitly retains the visible
folder and returns no usable session. No unbound asset library, arbitrary
folder, source asset or extra catalog is copied. No automatic signing,
identity changes, hair selection or editor switch occurs in the fork API.

The existing private B25/N130 CPU CTest is extended separately: exact
typed review-token mismatch and tampered dependency list, missing inactive
GLB, altered inactive material, valid stale inactive manifest, dirty
source, occupied destination/staging and incompatible sibling catalog
all refuse. Source-hidden independent use moves only the disposable test
source folder out of the source path. The actual fork contains exactly the
union of reviewed files, excluding the unconsumed note. On that fork,
the existing ordinary native editor selection transaction chooses pixie,
ponytail and bob with the exact reviewed asset/material hashes, preserves
actual committed identity control names and values, and cold-opens each
selection. An independent Recipe wind edit is then saved and cold-reopened.
The fixture checks that only the fork descriptor/Recipe and newly generated
content-addressed identity profiles change; the original private source
inventory and all unchanged fork closure bytes remain exact.
These are source-level tests pending the next actual native build.
No production/visual acceptance or GUI wiring is claimed.

## Optional File-modal action (create-only, source wiring)

The existing File > Fork Saved Project Revision... modal now offers a
separate **Include reviewed hair catalog** checkbox, disabled/off by
default for every new modal invocation. The normal bound-only helper and
its refusal behavior remain unchanged. Selecting or deselecting the
optional scope clears any previous review and acknowledgement. The user
must explicitly run the read-only full catalog review. Only after a typed
verified receipt is returned does the modal show actual member count,
complete bound-plus-catalog dependency count and exact review digest, and
permit the optional create action with an explicit saved-only scope
acknowledgement. Creation passes that exact typed receipt to the actual
reviewed fork API, which independently rederives the token and complete
closure. A refusal, including a retained destination after final validation
failure, is not success and requires a new explicit review before retry.
Unsupported other catalogs are refused rather than silently omitted.

The action is intentionally create-only: the active original workspace,
all local drafts and Undo/selection state stay intact on success and
failure. Only a verified independent Project descriptor path is reported;
the user separately chooses Open Project. No automatic catalog inclusion,
hair selection, source mutation or signing occurs.

The existing real owner-private headless fixture now also calls the exact
CPU action helpers for the default bound-only refusal, explicit include
and acknowledgement, missing typed review, busy review, stale review
token and successful typed optional fork, followed by the same source-hidden
real catalog selections and Save/Reopen. Existing direct API negative
cases remain. This GUI/action patch is **source-only** until actual
compile and execution; no native display or GUI acceptance is claimed.
