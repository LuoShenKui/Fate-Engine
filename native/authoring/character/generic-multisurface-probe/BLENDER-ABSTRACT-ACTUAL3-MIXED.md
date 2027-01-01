# Actual abstract Blender multi-surface trial 3 — source and export actual, raw strict rejected

Exact candidate `d1e6a159067a147d5dd31be04919b9287daf4415`, tree
`37272ab11a1ace37aea2aa07bb4e168ea77ae848`. Cloud Linux Blender 4.3.2,
isolated factory background/no-autoexec, one thread, each invocation
bounded to 90 seconds. Original generated abstract fixture only, no
human data.

Exact script SHA-256:
- DCC script `0ccbb6fc74aaa77ce40944ba91fa26d1adf8d005bff889a3bff200bac4a52d77`
- raw validator `0168a25234cb8c23284c7ae23a77ee30a75ddb325a65a0817a973987f1df46d9`
- existing GLB reader `3b1c70d82f571118a9ca36bc2db95cbf10c9b5a051510da73e890c5fa30313bd`

**Actual create EXIT0.** Raw create log SHA
`29e82779812c91bc35c1174f62d6d0cd5799d2a9263b5a6749f59d0e9900f396`;
actual saved source 85,673 bytes SHA
`d547a6fe0b04b68ac35d002756762eabc7f0a259f33ece684f037bb1b747d03b`.

**Actual independent stage EXIT2** after exact source reopened, measured
source witness passed source-side validation and was saved before actual
stock Blender GLB export. Export completed all three primitives. Source
file SHA and measured source witness unchanged across export. Stage log SHA
`5c2273f9af28ac17a51571722ea85704031383ce2348399f451176535c965d95`.
Actual measured source witness SHA
`1ea1ca6da9d2b1ebfed27dba62778d80c00ffc41e41a6abf2d6279237a40004c`.
Raw GLB 4,572 bytes SHA
`536282955b5a158d09b3f31e0f4aa919667e507f3abb26cc0c4c663e678cab9f`.
Persisted raw strict failure receipt SHA
`af53d1baf295f481491751999fb44b08160f498f69808d7c6c0f49ded9b57a66`.

Strict raw verifier line172 rejects `Actual exact node inventory`.
No cold receipt (stage not successful), no native execution, no signing,
admission or visual claim. Original actual1/2 pre-create failures remain
separate. No raw gate relaxation, re-export or source metadata rewrite.

## Read-only post-failure diagnosis of exact retained bytes

Independent Blender witness has nine nodes: rig object plus nondeform
structural root, four deform joints, three independent surface nodes.
Actual stock GLB has eight nodes: it **omits only structural:root**;
the existing joint:trunk is parented directly to rig instead of that
measured nondeform ancestor. No extra nodes. Three surfaces remain
distinct exact independent mesh roots, one primitive/material each,
three selected root surfaces and rig root. One shared actual palette,
exact four deform joints in order trunk, branch, left, right. No
structural positive weights or phantom surface. Three distinct neutral
opaque base materials with expected names/white colors, actual 0/.5
PBR factors. No textures, extensions or animations in JSON root.
Actual 17 accessors/17 bufferViews, dense separate views with semantic
targets, shared identical scalar index accessor across three mesh
primitives. First failure is not an indexing, palette ownership,
material or vertex weight mismatch.

Read-only numerical comparison using existing pure GLB reader and
independent measured source witness, not a substitution for the
failed strict result:
- All eight retained nodes' world matrices match independently
  measured source; maximum absolute difference 7.55e-15.
- Each actual surface palette exactly matches expected four IDs;
  maximum absolute difference of each joint world * actual inverse
  bind against owner mesh world is 7.55e-15.
- All three oriented indexed triangle position+normal+UV corners
  exactly match source, all nine actual positive named weight rows
  exactly match; body mixed row .5/.5, left and right exclusively
  unit weighted their respective joint, remaining body rows unit trunk.
- This is partial independent diagnosis, not an alternate raw gate
  result. The unchanged strict raw review failed.

## Proposed separate future technical review (not executed)

Because stock export with deform-only bones legitimately pruned an
actual nondeform structural ancestor and reparented trunk while
maintaining retained world matrices and exact surface data, the next
possible narrow path is a separate metadata-only normalized derivative:
keep original stock bytes/failure immutable, independently pin source
witness and raw GLB; require explicit actual missing structural node
(supplied from measured source, never inferred), zero deform palette
membership/attachments, exact known reparenting and all retained
worlds/corners/weights/indices. Restore solely the declared structural
node and its exact measured rest transform, reparent its retained child
with compensating local transform preserving actual world. Keep raw
BIN bytes, mesh/skin/material/primitive/accessor/index/weights and
inverse binds exactly unchanged; no geometry or weight transfer.
Re-run existing unchanged strict raw validator on explicitly named
normalized derived bytes, independent cold source witness verification,
then only separately authorized actual native indexed skin proof.

If source structure/ownership or independently computed matrices do not
match, refuse; no automatic default exporter/normalizer or general
admission. No normalization attempted by this trial.
