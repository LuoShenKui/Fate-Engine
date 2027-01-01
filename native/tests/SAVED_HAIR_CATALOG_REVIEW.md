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
