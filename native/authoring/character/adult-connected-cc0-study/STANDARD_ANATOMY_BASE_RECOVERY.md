# Standard adult CC0 Base v0 — recovery recipe (source-only)

The historical Base v0 was created and cold reviewed with exact previously
verified derivative bytes and workflow V3. See
`actual-cc0-standard-anatomy-base-v0-review.json` for actual evidence.
This additional source-only recovery workflow has not been executed.

The official Blender Studio/community Human Base Meshes v1.4.1 CC0
archive and exact extracted upstream .blend are pinned by SHA256 in the
script and the historical report. The source remains licensed upstream
anatomy, not new Fate-authored geometry. Do not put upstream or generated
`.blend` files, user references, or capture images into public Git.

## Recover from a fresh official extraction only

The explicit `recover` mode accepts the exact official archive/extracted
upstream, exact repository historical derivative receipt
`actual-source-derivative-receipt.json`, and exact repository extraction
script `prepare_cc0_adult_derivative.py`. These are trusted quiescent local
inputs, not arbitrary self-pinned user Blender workfiles. The wrapper
runs the exact existing extractor in a fresh background process with
Auto Run disabled and a fresh private output directory, checks all source
hashes and the generated file inventory, and compares all historical
non-save metadata. It then checks exact actual raw mesh, UV, rest matrices,
Multires *settings* and existing head camera state against witnessed Base
v0 pins before generating the private candidate metadata/cameras.

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_cc0_standard_anatomy_base.py -- recover OFFICIAL.zip UPSTREAM.blend actual-source-derivative-receipt.json prepare_cc0_adult_derivative.py NEW_PRIVATE_RECOVERY_DIR

Save the resulting `recovery-manifest.json` SHA256. Cold recovery requires
that same manifest digest and the exact generated source/candidate/receipt
files within the private directory. It also creates head-only neutral clay
and flat full-body silhouette review frames; the latter deliberately show no
anatomical surface detail below the head.

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_cc0_standard_anatomy_base.py -- cold_recovered OFFICIAL.zip UPSTREAM.blend actual-source-derivative-receipt.json prepare_cc0_adult_derivative.py EXISTING_PRIVATE_RECOVERY_DIR EXACT_RECOVERY_MANIFEST_SHA256 NEW_PRIVATE_REVIEW_DIR

Exact historical derivative bytes remain supported by `prepare` and
`cold_render` modes only; a different derivative must not enter these modes.
A regenerated Blender container may have a different file digest.
The recovery witness verifies exact raw geometry, UV, rest matrices and
modifier settings/cameras, **not** a cross-save identity of Multires sculpt
displacement grids or evaluated geometry, nor a bit-identical `.blend`
container. The recovered source is a draft; any visual and later rig/skin
admission must be reviewed separately. No fallback, art or native acceptance.
