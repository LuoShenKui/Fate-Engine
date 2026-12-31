# Project v2: first explicit read-only capability profile (source pending actual test)

This is an opt-in decoder review gate, **not production Project v2
admission**, player/editor/export support, art approval, or an arbitrary
skeleton restriction. Project v2 uses a general actor inventory; the first
bounded profile is named `humanoid-routed`. Other profiles fail closed
until their actual decoder, pose and physics paths are reviewed. No new
asset schema, no conversion, signing, scene mutation or actor cap change.

Existing ordinary runtime, bundle, editor and descriptor/Recipe validation
entry points retain the v1-only project version check. The opt-in
`AuditNativeProjectV2` returns only a JSON digest receipt, never a playable
NativeProject, and requires an independently reviewed outer Project SHA
provided by the caller. It validates the exact bytes of the outer document,
then calls the original decoder with those same bytes and explicitly
bounded two-peer traversal. Project version2 plus profile, exact primary
player and two distinct explicitly routed peer IDs, role/placement/signed
support/cadence/motion, and per-actor manifest digest are required. The
initial profile requires both humanoid three-node support chains and the
existing material and Ozz motion decoder; optional identity may be absent
and is then reported as null. Unknown top-level and actor/locomotion/support
members refuse. For this first slice Recipe supports the basic scene/spawn
and existing Door Brick only; advanced Recipe/Fidelity/static/physics
features must be separately admitted. No presented-collider, spring, **any decoded garment contact (including
non-Jolt correction)**, alternate character role, or advanced motion
support policy is enabled by this gate. Existing routed support checks remain unchanged.

All project-local **consumed** dependency bytes are independently sealed
by `dependency_sha256` in the reviewed outer document: Recipe, Brick lock
and selected manifests, scene, actor manifests, GLB, material and external
fields, identity (where present), Idle/Move/Air clips, optional ramp. The
map excludes the Project itself (external reviewed SHA). Duplicate JSON
keys, out-of-root/non-regular/symlink dependencies, unlisted or unconsumed
files, wrong actual byte hashes/ref hashes and byte/count bounds refuse.
Only paths read by the loader count; unrelated local files or unselected
Brick entries are not considered assets. Manifest hash verification uses
the actual bytes parsed by LoadCharacterBinding, not a sidecar assertion.
The gate is a snapshot-byte audit on trusted, quiescent local
inputs, not a filesystem lock, defense against hostile concurrent path
replacement, or signature authority; later publication still requires a fresh trusted review and
exact closure transaction. Existing asset and Brick metadata schema rules
remain the original decoder's rules. Stage tool rejects version2 before
collecting dependencies or publishing a destination.

## Opt-in native acceptance (not yet executed)

Configure existing source with `-DFATE_NATIVE_BUILD_PROJECT_V2_AUDIT=ON`
and `-DFATE_NATIVE_TEST_SHINO_VRM=<exact locally authorized pinned CC0
technical fixture>` (SHA 1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5).
Build only `fate_native_project_v2_audit_test` and run CTest
`-R '^fate_native_project_v2_audit$'`. Fixture creates one disposable
Project-local directory using existing Navigation Ring, Door lock/manifest,
Shino actual material slots/face field and original native motion receipt,
with three independent manifest/profile/motion refs and one shared exact
GLB, neutral identity profiles (not new morphs), explicit rigid heel/toe
surface selector and fixed pose cadence. Existing unsigned first Profile
route positions are data for audit only, not navigation path/physics or
visual acceptance. The pinned unmodified Shino in this fixture has no
authored garment correction. The historical separate non-Jolt Shino
contact authoring source requires different exact GLB hash 80c9eb9e…;
we do not transplant that profile or claim a genuine non-Jolt decode
negative on this pinned 1e177c1a… asset. The new post-decode empty
contact inventory rule is independent of the old Jolt flag. A real valid
non-Jolt closure fixture remains an additional acceptance item.
Independent audit verifies exact consumed hashes for
all three IDs, original runtime/editor/bundle refusal of v2, v1 before
and after, tamper/escape/refusal and original files unchanged. Separate
Python staging regression explicitly refuses v2 before output.

Later gates must cover actual normal persistent renderer and CPU scheduler
from this same exact Project snapshot, keyed runtime ownership, as well as
editor Open/authoring/save/Undo/Redo and full closure refresh/export and
relocated package/player with all three actors. Old v1 must remain
unchanged. Do not advertise v2 as usable until all those gates pass.

### Bounded build scope and negative linkage (proposed proof)

The private compile switch occurs only in `native/src/native_project.cpp`.
The detail include is private to that translation unit; no conditional
public class layout, inline declarations or other consumers compile this
macro. The production CMake module sets it on that one source (only
`fate_native_project` owns it), not every project library source or
dependent. Default OFF retains the ordinary v1-only loader and no audit
test executable. The configure-only `fate_native_project_v2_build_scope`
regression (single-config compile-database generators) exercises the
actual option module, default OFF → ON → OFF in the same tiny CMake build;
checks compile database, private link direction and actual CTest
registration. No fixture or native code executed there.

For actual source-matched builds, verify OFF `libfate_native_project.a`
(or platform equivalent) lacks a definition of
`AuditNativeProjectV2`, and ON archive has exactly one definition in
the native_project object. On Linux use `nm -C --defined-only`
for the archive/symbol manifest; compare actual compile commands to
ensure only native_project.cpp has `FATE_NATIVE_PROJECT_V2_AUDIT=1`.
Do not claim this from a CMake source check alone. ON real audit
fixture tests ordinary runtime/editor/Bundle decoder refusal while
the explicit audit can succeed; standard legacy regressions and
default OFF remain independent. No production admission or artifact
ABI mixing.
