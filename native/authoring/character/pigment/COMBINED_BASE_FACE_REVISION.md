# Explicit private combined Base + Face revision

This is a bounded technical-art transaction for a saved editable single
owner-original character. It composes the exact same independently bound
HeadSkin UV0 source in two independently reviewed channels:

- the unsigned opaque base-color GLB candidate from
  `review_base_color_revision.py`, containing one new embedded reviewed
  PNG and texture, and
- the existing signed external full-UV0 Face field candidate from
  `review_face_field_binding.py`, containing the already reviewed R/G/B
  field and retained Face lighting controls.

It does **not** auto-sign on geometry bind, overwrite either previous
candidate, re-sign selected identity profiles, render art, or declare a
production character. A third, explicit combined approval is required.
The only publication mechanism is the existing native
`NativeEditSession::PublishVerifiedDescriptor` transaction, using a new
bounded reviewed asset revision operation on the private clone.

## Review

```sh
python3 native/authoring/character/pigment/review_combined_base_face.py review \
  --draft BASE_DRAFT --draft-sha256 BASE_DRAFT_MANIFEST_SHA \
  --bound ORIGINAL_BOUND --binder-sha256 ORIGINAL_BINDER_RECEIPT_SHA \
  --node Fate_Head_Base_v01 \
  --base-review-file BASE_REVIEW_JSON --base-review-sha256 BASE_REVIEW_FILE_SHA \
  --base-candidate UNSIGNED_BASE_CANDIDATE --base-receipt-sha256 BASE_RECEIPT_SHA \
  --face-project SIGNED_FACE_CANDIDATE/project.json --face-receipt-sha256 FACE_RECEIPT_SHA \
  --native-cli /path/to/fate_native_reviewed_base_face_revision \
  --review-file NEW_COMBINED_REVIEW_JSON
```

The exact file SHA-256s are not interchangeable with the approval digests.
The review regenerates the base GLB independently from the original
clean reviewed map and verified binder UV0, checks the old review and
candidate receipt/bytes, checks the same binder/old-GLB identity in
the prior signed Face candidate, and requires the exact signed Face
Project, profile, resource and native consumed-closure hashes.
The native review independently compares all GLB JSON/BIN with only
one canonical opaque HeadSkin base-color append allowed. No asset
manifest or Project is written by review.

## Apply

Run the same command with `apply`, add
`--approve-review-sha256 COMBINED_APPROVAL_SHA --output FRESH_PRIVATE_FOLDER`.
Apply repeats the complete review, then copies only the consumed private
Face Project closure to an owned temporary folder, creates a new
content-addressed asset GLB and asset manifest, and invokes the native
verified descriptor transaction. This preserves the original license,
asset identity/provenance, original source metadata and all signed
material profile bytes. Existing selected identity profiles tied to an
old GLB hash are explicitly rejected, not silently re-signed. This
first slice admits an editable single scene actor, not physical/player
or peer bindings. All other Project descriptor fields retain their
exact prior semantic values.

Native preflight and cold reload verify both reviewed image payloads
bound on HeadSkin, original rig/UV/expressions/geometry, all prior
image data and non-target material semantics, exact Face parameters
and material profile hash, prior scene/Recipe identity and consumed
dependencies. Only the asset manifest/runtime binding changes. A new
asset digest and Project digest are recorded alongside previous approval
and dependency closure digests. The tool rechecks inputs before publication
and refuses occupied destinations. Any failed private candidate is
discarded; the original projects and artist sources are never modified.

This is an explicitly authorized private asset digest revision, not
a cryptographic signing service. Native cold load is technical evidence;
Cook of the composed Project, Jolt ticks, native GPU output, visual and
production approval remain separate. The optional exact B25/N130
archive-gated native regression generates independent synthetic Blender
base and Face map reviews, creates each candidate, composes them, and
checks stale approval, wrong receipts, occupied output, changed GLB,
changed Face closure and a direct native binary delta rejection.
