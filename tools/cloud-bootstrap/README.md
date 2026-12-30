# Fresh Debian cloud recovery

Use only a new empty workspace on Debian 13 Linux x86-64. The bootstrap clones the exact commit and prepares a workspace-local CMake/Ninja/Rust toolchain and verified Debian snapshot dependencies; it does not alter system packages, publish Git refs, or reset an existing build.

```sh
bash tools/cloud-bootstrap/bootstrap-debian-cloud.sh /path/to/new-empty-workspace EXACT_40_HEX_COMMIT [--with-compat-shino]
```

The optional Shino fixture is compatibility evidence only, not production art. The script was assembled from the actual 2026-12-31 cloud setup. Bash syntax and all 29 downloaded Debian package digests were verified against the actual setup; the combined script has not independently rerun end-to-end, so inspect its first fresh configure result instead of assuming success. It performs configuration, not compilation or acceptance. See [the build receipt](../../docs/npr/reports/native-restart-2026-12-31-build-receipt.md). If an existing workspace survives, do not reset it; use its original build and exact source receipt instead.

The first integrated build initially stopped at SDL DBus headers even though both public and architecture headers existed. The extracted `.pc` file had `/usr` prefixes and required the missing pinned `libsystemd-dev`; an earlier CMake pkg-config cache misleadingly recorded DBUS_FOUND with empty include paths. The pinned package manifest now includes libsystemd-dev, activation explicitly sets `PKG_CONFIG_SYSROOT_DIR` to the extracted private sysroot, and the isolated configure was rerun after clearing only the DBUS pkg-config cache. Actual SDL preprocessing/configure and incremental renderer compilation passed; this does not imply a clean independent fresh bootstrap was rerun.

## Resume exact cached acceptance (without downloading dependencies)

The source-only `run-integrated.py` continues the same cloud workflow on a
successfully bootstrapped Debian Linux x86-64 workspace. It **does not fetch or
checkout** source, modify system packages, install tools, reset build caches,
or upload anything. First place the exact reviewed commit in the existing
workspace's `repo` checkout, verify it is clean, and obtain its separate tree SHA
(`git rev-parse HEAD^{tree}`). Source and dependency identity are checked
again by the runner before disconnected configure. Use a new receipt directory
outside `repo` and `build`; logs and JSON may contain user-private local fixture
paths and must not be committed verbatim to a public repository.

```bash
source "$WORKSPACE/tools/activate.sh"
python3 -B "$WORKSPACE/repo/tools/cloud-bootstrap/run-integrated.py" \
  "$WORKSPACE" "$COMMIT" "$TREE" "$WORKSPACE/evidence/new-receipt" \
  --group core-player --group trigger-world --jobs 3 --test-jobs 2 --rust
```

Use `--configure-only` to check clean source, all 12 exact cached dependency
checkouts, toolchain identity, disconnected configure, and registered test
membership without any build or test execution. No passing test claim follows
from a configure-only receipt. Omit `--rust` when configuring only. The same
named subset may be repeated with another receipt directory after updating
the source. The previous failed or incomplete receipt must be retained.

The 47 selected gates from integrated source
`4caedc791d55e322d985e0dce372ec26a609f875`
are split into six named subsets: `core-player`, `compat-vulkan`,
`original-authoring`, `original-physics`, `real-actors`, `trigger-world`.
Specify one or more, or use `--all-focused`; no implicit full-suite pass.
The full focused run requires all explicit fixture arguments:

```bash
source "$WORKSPACE/tools/activate.sh"
python3 -B "$WORKSPACE/repo/tools/cloud-bootstrap/run-integrated.py" \
  "$WORKSPACE" "$COMMIT" "$TREE" "$WORKSPACE/evidence/new-focused-receipt" \
  --all-focused --jobs 3 --test-jobs 2 --rust --blender /usr/bin/blender \
  --fixture SHINO_VRM="$COMPAT_VRM" --fixture SHINO_WALK="$COMPAT_WALK" \
  --fixture DCC_HEAD_TEMPLATE_BLEND="$HEAD_BLEND" \
  --fixture DCC_HEAD_TEMPLATE_GLB="$HEAD_GLB" \
  --fixture DCC_B25_ARCHIVE="$PRIVATE_B25_ARCHIVE" \
  --fixture DCC_N130_ARCHIVE="$PRIVATE_N130_ARCHIVE" \
  --fixture STUDIO_BUNDLE_TEMPLATE_GLB="$STUDIO_TEMPLATE_GLB" \
  --fixture STUDIO_BUNDLE_BOUND_GLB="$STUDIO_BOUND_GLB" \
  --fixture ORIGINAL_PHYSICAL_CLOTH_PROJECT="$PRIVATE_PHYSICAL_PROJECT" \
  --fixture REAL_ACTOR_PROJECT="$PRIVATE_ACTOR_PROJECT" \
  --fixture REAL_PEER_ASSET="$PRIVATE_PEER_DIRECTORY" \
  --fixture REAL_STATIC_GROUND_PROJECT="$PRIVATE_GROUND_PROJECT"
```

Every fixture value must be an existing absolute path; its digest (or
directory manifest) is recorded before and after the test run. No
fixture is downloaded by this runner. The Shino sample must match its pinned
compatibility SHA: using it is *not* acceptance of the original art. Optional
subsets require precisely their listed inputs. Missing tests or fixture inputs
fail rather than being omitted silently. Other registered tests are listed as
unselected, not counted as successful. The build targets and selected CTest
names are exact; CTest's actual JUnit membership and each failed or skipped
status are verified. The runtime symbol check is an additional guard, not a
replacement for the registered architecture test. The receipt also records
toolchain versions, pinned source/dependency hashes, build and test command
exit codes, executable hashes, and input identity. Existing private caches
are not reset. Any generated untracked Blender Python caches must be
inspected by the operator before the next clean-source run; tracked source
changes are errors.

At 4caedc79, the actual original complete focused run compiled 32 targets and
ran 47 selected CTests with **46 pass and 1 fail**, ground SDL UI return 3.
This historical failure remains a failure independently of later isolated
fixes. The Rust suite passed 29 regular tests plus the explicit 30-second
ignored soak. The runner's separate configure-only validation at the same
source selected exactly the 47 names that had been executed, found 214
registered tests and 167 unselected, verified all 12 actual dependency
checkouts, and executed no tests. A tiny independent CTest/JUnit negative
probe verified real pass, failure and skip distinction. This does not claim
whole-engine acceptance, art approval, hardware FPS, or a full fresh
bootstrap rerun.

At the succeeding exact integration
`9b15e70b7c3cb4efda320d12cffeeb1fee8ed7e6`
(tree `c3db778452de6effdb0fb3dddfe5120def5c3b6c`), the same workflow
extends to two explicitly selected groups: `trigger-editor` and
`skin-known-rejections`. For this 50-test integration replace
`--all-focused` in the full fixture example with the following groups and
three additional fixture paths:

```bash
--group core-player --group compat-vulkan --group original-authoring \
--group original-physics --group real-actors --group trigger-world \
--group trigger-editor --group skin-known-rejections \
--fixture ORIGINAL_SKIN_BASELINE="$PRIVATE_ORIGINAL_BASELINE" \
--fixture ORIGINAL_SKIN_V1="$PRIVATE_KNOWN_REJECT_V1" \
--fixture ORIGINAL_SKIN_V2="$PRIVATE_KNOWN_REJECT_V2"
```

`--all-focused` intentionally remains the six historical 47-test subsets.
The extra skin gate is a known-rejection regression, not artistic approval:
it requires the original B25 baseline to pass and both previously rejected
V1/V2 candidates to remain rejected under the strict native geometry audit.
Blender is required explicitly for either the original-authoring or the
skin-known-rejections subset. In current source the original-authoring subset
also explicitly builds the full-head expression fixture test required by the
original archive Cook gate.

The actual runner at 9b15e70 completed with 36 explicit build targets, 50/50
selected CTests passed (15 software Vulkan), 29 regular Rust tests plus
30-second explicit soak passed, and 15 explicit input fixture digests
unchanged (including one four-file peer directory). There were 217 registered
CTest tests, 167 deliberately unselected. The corrected SDL Ground Snap
interaction passed in the full integrated run; this does not retroactively
change the failed receipt from 4caedc79. All of these are technical results,
not acceptance of character artwork, physical GPU performance, or the full
engine test suite.

The subsequent b70e880 integration includes two additional selectable
groups. Keep the 50-test selection above and add:

```bash
--group trigger-door-actions --group original-body-diagnostics \
--fixture ORIGINAL_BODY_V02_BASELINE_PROJECT="$PRIVATE_ORIGINAL_EDITABLE" \
--fixture ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT="$PRIVATE_V02_EDITABLE" \
--fixture ORIGINAL_BODY_V03_BASELINE_PROJECT="$PRIVATE_V02_PHYSICAL" \
--fixture ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT="$PRIVATE_V03_PHYSICAL"
```

The resulting selection is 54 CTests and 38 explicit native targets. The
trigger-door group runs real shipping player action composition and actual
SDL editor Door-ID/action-link interactions. The body diagnostic group runs
the existing native identity endpoint comparison of the original and V02
editable Projects, and the actual cooked V02/V03 native contact region
comparison, including newly selected triangle indices and preserved UV0
mask/garment ownership. These gates do **not** admit a body or animation
as globally skin-valid or artist-approved. The old original arm-skin known
rejection gate remains in the selection. The 47-test historical
`--all-focused` choice is deliberately unchanged; selection of all newer
groups must remain explicit.

Supply each `*.project.json` input from its own explicitly authorized,
isolated materialized Project directory. The receipt fingerprints its entire
directory before and after, including assets, recipes and locks, because
different signed bodies can deliberately use byte-identical relative-path
Project descriptors. The full directory manifest is a conservative input
fingerprint, not an alternative to the native loader's verified dependency
closure. Avoid unrelated files and symlinks in the provided fixture directories;
those will make the exact receipt fail or become unnecessarily broad.

At d9576a2 (tree `f9a7e79d7ebf0e7c52a5c2dce874e6bf987f5430`),
the trigger-world subset's existing compose tests additionally execute
the new bound two-fixed-tick action proof; there is no new registered CTest
name for that nested proof. Keep the prior 54-name selection and add:

```bash
--group presented-body --fixture PRESENTED_BODY_PROJECT="$PRIVATE_REVIEWED_V03_V2" \
--group hair-l04-pose-audit \
--fixture HAIR_L04_SOURCE_GLB="$PRIVATE_EXACT_L04_SOURCE_GLB" \
--fixture HAIR_L04_ROOT_MAP="$PRIVATE_EXACT_L04_ROOT_MAP" \
--fixture HAIR_L04_PRIOR_BASELINE_PROJECT="$PRIVATE_V03_BASELINE" \
--fixture HAIR_L04_PRIOR_V1_PROJECT="$PRIVATE_V03_V1" \
--fixture HAIR_L04_PRIOR_V2_PROJECT="$PRIVATE_V03_V2" \
--fixture HAIR_L04_BASELINE_PROJECT="$PRIVATE_L04_BASELINE" \
--fixture HAIR_L04_V1_PROJECT="$PRIVATE_L04_V1" \
--fixture HAIR_L04_V2_PROJECT="$PRIVATE_L04_V2" \
--fixture HAIR_L04_PRIOR_BASELINE_DUMP="$PRIVATE_EXACT_V03_BASELINE_DUMP" \
--fixture HAIR_L04_PRIOR_V1_DUMP="$PRIVATE_EXACT_V03_V1_DUMP" \
--fixture HAIR_L04_PRIOR_V2_DUMP="$PRIVATE_EXACT_V03_V2_DUMP"
```

`presented-body` explicitly enables the strict actual editor-only final
body geometry CTest plus shipping-player negative. It must be allowed to
fail on actual whole-body native geometry, and the test driver's private
failure evidence must be retained; the previously known original arm-skin
reject regression remains a separate selected gate. No pure-Move proof
substitutes for final submitted skin. The new `hair-l04-pose-audit` group
enables the opt-in native dump target; CMake does not register a CTest for
it. The runner explicitly executes three matched variants, each with
actual native Ozz dump, independent Blender BVH audit and prior/current
body preservation comparison. The root map, authored GLB, and three
prior strict body dump hashes are explicitly pinned to the reviewed L04
study. Direct outputs and exact command statuses are recorded separately;
they do not inflate the CTest count. The hair-only subset does not run
any CTests. These are technical diagnostics, not visual admission.

A separate actual configure-only run at exact d9576a2 selected 55/222
registered CTests (167 unselected), 39 native targets, and the three
pending direct L04 diagnostics. Ninja target registration was checked
without building. All 31 explicit fixture fingerprints (17 full
Project-directory manifests) were unchanged during configuration, and
all 12 dependency checkouts matched their pinned commits. The receipt
contains only one command, configure exit 0. No compile, actual CTest,
hair audit, final presented-body, or GPU/visual pass is claimed for
this configure-only candidate. The prior b70 52/54 failure receipt is
unchanged and must remain an actual failure.

For exact 497d957 (tree `1f4db08e403cf3b591a856ded455d654d4db98af`),
the previous 55 selected CTests can be extended with the actual signed V03
reviewed support pivot and separate F02 technical contact diagnostics:

```bash
--group reviewed-support-pivot \
--fixture REVIEWED_PIVOT_PROJECT="$PRIVATE_ACTUAL_V03_PHYSICAL" \
--group hair-f02-pose-audit \
--fixture HAIR_F02_SOURCE_GLB="$PRIVATE_EXACT_F02_SOURCE_GLB" \
--fixture HAIR_F02_ROOT_MAP="$PRIVATE_EXACT_F02_ROOT_MAP" \
--fixture HAIR_F02_BASELINE_PROJECT="$PRIVATE_F02_BASELINE" \
--fixture HAIR_F02_V1_PROJECT="$PRIVATE_F02_V1" \
--fixture HAIR_F02_V2_PROJECT="$PRIVATE_F02_V2"
```

Keep the preceding L04 group and its exact fixture arguments. Two new
registered CTests are selected: `fate_native_reviewed_support_pivot`
and `fate_native_reviewed_support_pivot_geometry` (actual signed V03
mesh and full native in-memory Project parser positive/negative
validation, enabled by the explicit physical Project fixture). They
test the reviewed support contract, not admission of a new gait.
F02 is a separate optional direct diagnostic using the same native hair
dump target, not a CTest. Each of the three matched original/V1/V2
variants executes one exact actual native dump, independent L04 wrap
and F02 fringe BVH contacts using the separately pinned respective
root maps, and original V03 body preservation. Both contact results
remain distinct even if one fails. Prior three direct L04 audits
remain independently selected. Direct commands and output hashes are
recorded separately from the registered CTest result.

The 497d957 actual build initiation registered 224 CTests, selected 57
with 167 unselected, generated all 40 named targets, and found no
missing test or target. All 12 dependency source checkouts matched
their lock. 37 explicit fixture fingerprints (21 full isolated
Project-directory manifests) and six direct variant selections were
recorded before building. This configuration step is not a test or
artistic acceptance result; retain the completed run's separate final
receipt.

At exact d43e777 (tree `0861b9cfb32f5aa71ed349d15fb7e02384f3cd0d`),
the previous 57 selected CTests can be extended with:

```bash
--group primary-character-revision --group reviewed-rolling-sole \
--fixture PRIMARY_REVISION_UI_BASELINE="$PRIVATE_V03_PHYSICAL" \
--fixture PRIMARY_REVISION_UI_CANDIDATE="$PRIVATE_F02_PHYSICAL"
```

Retain the prior explicitly selected reviewed-support-pivot group and
`REVIEWED_PIVOT_PROJECT` actual signed V03 baseline. The new
`primary-character-revision` group enables and builds the private native
CPU transaction target and the registered actual SDL/Vulkan revision UI
CTest. Before CTest, the CPU helper stages a completely new writable
diagnostic clone from the two separately signed original Cooked Projects;
only its cloned negative peer/owner/Brick/policy fixtures may be mutated.
The actual CPU transaction exit and full before/after clone inventories
are recorded separately. The original Projects remain independently
fingerprinted and must not change. CPU failure is propagated without
preventing the selected registered CTest checks.

The new `reviewed-rolling-sole` group selects the independent synthetic
sole verifier CTest, then after registered CTest executes the actual
old-Move reviewed diagnostic with exact linked editor/player/kernel
hashes. The staging helper creates a new isolated Project with only
the signed reviewed support descriptors and known stale-Move negative.
The actual direct trace script preserves both complete and rejected
native results, and separately classifies structural and strict contact
acceptance. Exit 1 means completed contact measurement was rejected;
exit 2 means structural/runtime/negative/shipping failure. Neither is
converted into an artificial green result, nor counted as an extra CTest.
The old Move remains unapproved even if a strict diagnostic passes.
Prior L04/F02 direct audits remain in the selection.

Actual d43e777 configure initiation selected 59/226 CTests (167
unselected), generated 42 explicit build targets, verified all12 locked
dependency source checkouts, and recorded 39 explicit input fingerprints
including23 whole isolated Project directories. No selected test or
target was missing at configure. This initiation is not a claim that
the build or new native tests passed; retain the final actual receipt.

### Primary revision private fixture hardening

The CPU revision stager validates ordinary portable relative asset manifest,
exact `character.glb` payload (the test's explicit peer fixture filename),
Recipe and signed material paths before any clone writes. It refuses symlink
sources, reserved clone fixture names, output inside either original Project,
and stale payload/material hashes. Both known owner-private V03/F02 inputs
remain separate from the active test clone.

On CPU exit 0, the direct integration runner now requires the exact six
changed files: primary Project descriptor, peer-current manifest/payload,
Brick Project descriptor, Brick lock and Brick manifest. No other file may
be added, removed or changed. The hash-consistent peer and Brick alternatives
must exactly match their pre-staged alternate files; final Project semantic
documents must respectively preserve the original primary plus exact new
scene peer and preserve the Brick Project except the reviewed primary link.
Guard failure remains a nonzero direct integration result; CTests continue
for independent evidence.

Actual source-only tests:
`python3 -B tools/cloud-bootstrap/test_primary_revision_staging_and_clone_guard.py`
exit 0, synthetic proof log SHA
`852dc64118f2d27ed62f53212d7762fe1d8c63771af06a0583556272f1ac3653`.
A fresh actual explicit V03/F02 staging run also exited 0, 67 files in
isolated clone; no native CPU or GPU execution was performed by this source
hardening checkpoint. The next actual integrated run must exercise the
end-state guard with its real transaction output.

At ba3c835 (tree `d87641a8883be9d182ef92bf288e873cbf613f55`)
the reviewed rolling-sole group additionally selects the independent
synthetic visual-root verifier CTest. Keep the prior 59 selected tests
and direct diagnostics, then include the new explicit native probes:

```bash
--group unsigned-fullrun-ozz --group garment-draft-review \
--fixture FULLRUN_PROBE_PROJECT="$PRIVATE_EXACT_V03_BASELINE" \
--fixture FULLRUN_PROBE_REVIEW="$PRIVATE_UNSIGNED_DCC_REVIEW" \
--fixture FULLRUN_PROBE_REFERENCE="$PRIVATE_EXACT_BLENDER_ORACLE" \
--fixture GARMENT_DRAFT_PROJECT="$PRIVATE_EXACT_V03_BASELINE"
```

These two groups enable the opt-in `fate_native_reviewed_fullrun_ozz_probe`
and `fate_native_reviewed_garment_draft` / `fate_native_original_garment_draft_fixture`
targets. The first uses the exact extracted production Motion v1 decoder
on the unchanged signed source and unsigned 38-track/17-key candidate, with
the exact private reviewed reference hashes pinned. It is a native Ozz
conversion check only, not motion admission, signed Project publishing,
physics, or visual acceptance.

The second creates a fresh cage from the actual signed V03 source using
the native fixture generator. It exercises the existing strict
168-logic/336-Jolt physical gate through the no-publication draft wrapper,
records exact generated draft/binary/receipt hashes and checks every
sample. It also executes four expected refusal cases: invalid pin source,
invalid triangle index, malformed JSON, and wrong digest. A verified
negative retains its actual nonzero command exit; the aggregate diagnostic
only passes if the expected rejection and unchanged inventories are
verified. The exact original source Project is not edited. These direct
diagnostics are not registered CTests and remain separately counted.

The actual ba3 configure generated 227 registered tests, 60 selected
(167 unselected), and all45 explicit targets with no missing selection.
All12 cached source dependency pins verified. 43 explicit fixture
fingerprints, including25 whole Project folders, were recorded before
building. Native build then failed with missing `json.hpp` on the new
optional garment fixture target. No CTest, native direct diagnostic,
or Rust acceptance was executed for that source. Preserve the actual
failed receipt; the isolated one-line pinned JSON include correction
passed syntax and configure/generated-command verification but requires
a separately pinned full build. Prior successful d43 evidence remains
independent.
