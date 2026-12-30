# Artist Studio to reviewed original native Cook

The tools below make the original DCC integration steps a concrete,
explicit workflow rather than hidden script sequencing. They do not
approve art, generate a body, silently sign a material or Project, invoke
asset publication, or run a different engine. The owner chooses the
template, independent source geometry, exact mapping(s), existing signed
Project, physical template and destination in three separate actions.

## 1. Bind (geometry only)

In the Fate artist Studio export a clean geometry-only `source.blend`,
`mapping.json` and `studio-receipt.json`. Choose the **same original rig
template** used by Studio. Run:

```sh
python3 native/authoring/character/fate_artist_head_workflow.py bind \
  --blender blender \
  --template-blend /private/rig-template.blend \
  --studio-export /private/artist-export \
  --output /private/bound-new-head
```

For a manually prepared independent source, explicitly choose
`--source /private/independent-source.blend --mapping /private/mapping.json`
instead of the Studio directory. Blender auto-execution is disabled;
the existing original binder applies the explicit head rest transform,
canonical material role, rigid skin, and versioned authored expressions.
No old vertex indices are used. The tool checks the Studio receipt's
geometry-only/no-private-reference-pixels flags and exact selected
template SHA, then independently checks input and output hashes and GLB
preflight.

Output is a **new**, unsigned geometry directory containing only
`character.blend`, `character.glb`, actual `receipt.json` and
`workflow.json`. The workflow receipt includes the exact template,
source, mapping, GLB and Blender artifact hashes, the Studio receipt hash
(if provided), and explicit false flags for native load/Cook/art/signing.
No Project or material profile is created. Existing output is rejected;
failed validation rolls back the temporary directory. Original source and
template are untouched.

The bound artifact does not automatically become accepted art. Pigment
authoring/review and signed material/UV0 semantic mapping are separate.
Review the actual artwork, then **separately** prepare an owner-authorized,
signed editable original character Project with the exact bound GLB and
reviewed role/material profile. Do not simply rename another asset's
manifest, reuse the wrong face map as art approval or use the synthetic
physical source staging helper as a general automatic signer. The reviewed
workflow accepts an already prepared source Project; it never performs
that signing step for you.

## 2. Review (read only)

Build the existing Fate native reviewed Cook command:
```sh
cmake --build build --target fate_native_dcc_reviewed_cook
```

Choose the existing signed editable original Project and exact reviewed
original physical template (with Jolt/WalkSupport/locomotion). Generate a
new review receipt:

```sh
python3 native/authoring/character/fate_artist_head_workflow.py review \
  --native-cli build/fate_native_dcc_reviewed_cook \
  --bound /private/bound-new-head \
  --source-project /private/editable-source/character.project.json \
  --physical-template /private/physical-template/project.json \
  --receipt /private/new-review.json
```

The C++ command uses the original native Project loader with a file-access
gate. It records the exact byte digest of **every consumed dependency**
in each Project's private root (not only its descriptor or GLB). The
review checks exact bound GLB identity, private owner-original manifests,
scene equality, editable nonphysical source and actual physical template
prerequisites. The original Cook remains authoritative for compatible-rig,
material, garment and reload gates. A review therefore means the exact
inputs were loaded and their closure pinned, not that Cook, GPU, physics
or art acceptance already passed. Review does not write any native source
or template file; the Python layer exclusively creates the requested
review receipt and never overwrites one.

The receipt includes source/template Project and entire closure digests,
the bound GLB digest, original scene and template character digest, file
counts, and the native review token. The Python wrapper additionally pins
the exact bound workflow receipt and emits a content-addressed
`approval_sha256`. Inspect the actual artifact and receipt. This is a
technical revision approval, **not** an artistic-quality certification.

## 3. Cook (explicit reviewed input)

Only after choosing that exact reviewed revision, supply its
`approval_sha256` deliberately, not from an automated "approve all"
setting:

```sh
python3 native/authoring/character/fate_artist_head_workflow.py cook \
  --native-cli build/fate_native_dcc_reviewed_cook \
  --bound /private/bound-new-head \
  --source-project /private/editable-source/character.project.json \
  --physical-template /private/physical-template/project.json \
  --review-receipt /private/new-review.json \
  --approve-review-sha256 <exact-receipt-approval-digest> \
  --output /private/new-cooked-project
```

The wrapper rejects a stale/tampered receipt or changed bound files.
The native command recomputes the reviewed dependency closure token,
invokes the **existing** original `CookOriginalCharacterProject` with
the expected physical template digest in a new private staging directory,
revalidates both original closures again, and cold loads the cooked
Project within its own captured root. Only then does it publish the
candidate directory. Any failed prerequisite/approval, digest change,
Cook rejection or destination collision leaves the requested final output
unpublished; only staging it owns is cleaned. No existing Project file
is overwritten and no remote write is performed.

The output includes the original Cook receipt and an additional
`reviewed-cook-receipt.json` containing the exact native review token,
cooked Project/GLB/closure digests and native loader/Cook status. The
existing source's owner-private original asset license is retained.
Cook does not invoke package export or a runtime graphics/physical test.

## Actual cloud test (2026-12-31 China time)

Targeted C++20 compile/link of the new native command against the
compatible original v3 Project/Cook library succeeded. The current
artist Studio peer export path was exercised with its own clean
geometry-only source and mapping (not a stand-in art concept).
Source SHA-256
`6b137683b37abfeeff10769a0c81384588967f0731694f6bb79fd826c79a63b6`,
mapping SHA-256
`65a995c445b637f855ba208391620bbf104369215be937511f9f6c9df289369c`,
selected B04 .blend exact template digest
`4a8a3ad2cf80d3c499366114948793553587bf3e141d8c730b5b3413dd699c7b`.
The workflow reproduced actual GLB SHA-256
`efe816e132855ee80ce4a01ae999c9d661efa186e43d1c2da18021e6c293219f`;
no signed Project was created. This is a synthetic studio fixture only.

A separate explicit-input B05 UV-bearing six-vertex independent test
head binding produced GLB SHA-256
`7ab06cbdf76d95139f6e6dfef1620ea193b90f9c766c30226f9d64e8770e68e4`
matching the already prepared signed editable Project in the original
physical recovery proof. The real native review consumed 43 source files
and 46 physical-template files in their separate private roots. The
explicit approved synthetic fixture then passed original Cook, post-Cook
closure revalidation and cold load with 46 referenced files, producing
the exact previously proven native GLB SHA-256
`b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4`
and Project SHA-256
`78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`.
No actual product artwork, GPU, cloth ticks or runtime performance is
claimed by this workflow test.

The opt-in native physical archive integration CTest documented in
`DCC_PHYSICAL_RECOVERY.md` also invokes the workflow regression with the
synthetic source and physical fixture it just regenerated; it requires
no additional asset beyond the two pinned owner-private archives.
The workflow test can also be invoked independently against those
already staged fixtures.

The independent actual synthetic workflow regression passed both explicit
and Studio-option geometry binds, verified read-only review and explicit
approved native Cook, and rejected all ten negative actions without
overwriting outputs: occupied bind directory, wrong Studio template
digest, occupied review receipt, wrong approval digest, modified review
receipt, tampered bound GLB, changed template-manifest revision, changed
source-manifest revision, non-private source license and occupied Cook
destination. The two manifest mutation cases changed only a consumed
provenance field (not the Project descriptor); the exact closure token
still rejected both stale approvals. A copied identical closure initially
produced the same native review token, proving the token does not depend
on temporary absolute paths. Original selected inputs remained
byte-identical. No failed input published its requested result.

Independent replay with the already staged synthetic fixtures:

```sh
python3 -B native/tests/native_artist_head_workflow_test.py \
  blender /private/B05/fate-original-body-v01.blend \
  /private/mock/source-with-uv.blend /private/mock/mapping.json \
  /private/editable-source/dcc-source.project.json \
  /private/physical-template/physical-template.project.json \
  build/fate_native_dcc_reviewed_cook
```

The test's generated approval is restricted to those independently
generated synthetic fixture inputs. In actual artist use, a person
chooses the exact reviewed receipt before invoking Cook.
