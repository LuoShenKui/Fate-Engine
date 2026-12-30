# Reviewed opaque base-color GLB revision

The artist owns the original painted source and explicitly reviewed map.
This private technical-art tool moves exactly one clean reviewed base-color
map into exactly one canonical, independently bound GLB material slot.
It is not a renderer, automatic signer, full material editor, or visual
approval. It never changes the source Blender artwork, prior GLB, existing
Project descriptor, or signed material profile. The new GLB has a different
digest and requires a separate reviewed Project/material signing workflow.

## Workflow

1. In the technical-art Studio, export the original independent head
   geometry and explicit rig mapping. Separately use Artist Pigment to
   create/import original base color, paint, review, and export a clean
   base-color-only draft bundle.
2. Run the existing original DCC binder (or reviewed artist geometry
   workflow) against the intended original Fate template. Require
   `uv0_correspondence` v1 status `verified` for the exact source node.
3. Review the candidate; provide pinned SHA-256s for actual manifest and
   binder receipt, the exact node, and a **new** review receipt path:

```sh
python3 native/authoring/character/pigment/review_base_color_revision.py review \
  --draft /private/pigment --draft-sha256 MANIFEST_SHA256 \
  --bound /private/bound --binder-sha256 BINDER_RECEIPT_SHA256 \
  --node Fate_Head_Base_v01 --review-file /private/base-color-review.json
```

4. Inspect the recorded original/material/UV/PNG and candidate digests,
   then explicitly approve the exact `approval_sha256`:

```sh
python3 native/authoring/character/pigment/review_base_color_revision.py apply \
  --draft /private/pigment --draft-sha256 MANIFEST_SHA256 \
  --bound /private/bound --binder-sha256 BINDER_RECEIPT_SHA256 \
  --node Fate_Head_Base_v01 --review-file /private/base-color-review.json \
  --approve-review-sha256 APPROVED_REVIEW_SHA256 \
  --output /private/new-unsigned-candidate
```

This produces only `character.glb` and
`base-color-revision-receipt.json`; these are not a new binder receipt
for other pigment channels. The receipt identifies the original bound
GLB SHA, exact source/mapping/binder/paint digests, verified UV0 stream,
new image and material binding, fresh GLB digest and exact preservation
checks. Both stages regenerate the candidate independently from pinned
inputs; apply also rechecks those inputs before publishing to a freshly
reserved directory. Existing outputs and source files are not overwritten.

## Scope and preservation

- Exactly one original reviewed map and explicit source binding per
  revision. Independently verify actual indexed UV0 stream digest,
  source neutral-coordinate and named UV fingerprints, original role,
  unique canonical material name, and one mesh/primitive owner.
  Shared slots (e.g. both eye meshes), multi-UV assets and unsupported
  transformed bindings are rejected rather than incorrectly recoloring
  siblings. Split UV seam vertices are supported through binder proof.
- First slice supports only opaque material slots and all-opaque
  reviewed RGBA8 sRGB paint. Alpha-mask/blend semantics need a separate
  reviewed coverage-preserving contract. Existing material factor,
  alpha mode/cutoff and PBR scalar values are preserved; the runtime
  multiplies texture RGB by existing base factor (this is not a palette
  or factor reset). Existing sampler is retained on replacement; if no
  prior texture, omitted sampler uses glTF defaults.
- Append one embedded PNG, bufferView and texture. Never edit or remove
  old texture/image entries, because they may be shared by other
  channels/materials. Only the selected material baseColorTexture
  changes. Reparse result, remove precisely the allowed append/metadata
  delta, compare the entire original JSON and original BIN prefix, and
  rerun structural preflight. All original positions, UV0, indices,
  skinning, morph/expressions, rig hierarchy, non-target materials and
  images stay byte/semantically exact. No private reference inputs
  or authored shader graph ingestion.
- New GLB is unsigned. Do not reuse historical signed Project descriptor
  with a changed GLB SHA, or change old binder receipt to pretend
  re-review. Native Project signing, physical ticks, GPU, art
  acceptance and package deployment remain separate gates.

The optional existing B04 Blender fixture configuration enables
`fate_native_original_dcc_base_color`. The test regenerates a synthetic
seam mesh and actual original reviewed Blender pigment (not character
art), binds, reviews, applies, cold loads through the original native
loader and calls the original GLB Cook/reload. It compares original
rig/UV0/geometry/expressions/images/material streams before cooking,
then verifies that the exact new RGB PNG and HeadSkin texture survive
Cook. The pre-existing Cook's body-only MASK .5 transformation is
checked explicitly, not mistaken for a pigment change.
