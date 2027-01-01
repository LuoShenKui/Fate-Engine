# Generic articulated Creator: verified V2 review-only semantic sidecar plan

**Design only.** At source baseline `0242fd8facfc2f5b057c7b69e291f9a09a8412f0`,
the generic semantic map source is separate and its actual native CTest must
pass before implementing this integration. This is not a new engine, general
runtime controller, Creator admission, signing tool or artist approval.

## Actual boundary and reason

- The existing `authored-precision-scene-clip` V2 audit already verifies a
  standalone scene actor's exact signed Project closure, GLB, Generic material,
  named v1 absolute quaternion clip, and explicitly samples it with
  `NativeClipSamplingMode::AuthoredPrecision`. Existing real Blender direct
  Action and independently constrained/baked Action receipts cover four-arm,
  tail and wing fixtures. No old default-compressed tolerance is relaxed.
- `native_generic_rig_semantics.h/.cpp` validates the existing Stage1 DCC
  plan against actual decoded skin/node/parent/weight/morph inventory. It
  maps stable artist IDs to real runtime nodes, checks complete disjoint
  groups and exact protected complements, and uses artist `kind` as opaque
  semantics rather than a humanoid enum. This is currently a test-only module,
  not byte authority or runtime admission. Its own actual gate must pass first.
- Conversely `NativeEditSession::CharacterIdentityControls` and
  `PreviewCharacterIdentity` use `FATE_ID_*` and original face/appearance
  contracts; Creator open requires nonempty controls and its preview requires
  a unique face-field head anchor plus fixed human framing. The existing
  Project `presentation_art_pose_scale` requires a supported player Move,
  WalkSupport, physical garment and four canonical forearm/hand nodes.
  Do not delete those restrictions or reinterpret generic morphs as face
  identity controls. Runtime locomotion/IK/physics remain separate capabilities.

## Proposed explicit review profile and byte ownership

Add fourth opt-in **read-only** `generic-rig-creator-preview` V2 profile. All
existing `authored-precision-scene-clip` outer/actor fields and semantics
are retained, except that the new exact actor keyset requires one additional
`rig_semantics: {"path": "rig-semantics.json", "sha256": "..."}` link.
No field is added to ordinary V1. Existing three V2 profiles still reject
unknown fields; they must not implicitly enable the new one.

The new wrapper is a separately reviewed UTF-8 JSON resource:

```json
{
  "version": 1,
  "asset_sha256": "<actual decoded runtime GLB SHA-256>",
  "plan": {"path": "rig-plan.json", "sha256": "<exact original DCC plan SHA-256>"}
}
```

`plan` resolves relative to the wrapper file. Both wrapper and actual existing
`fate.artist.generic-deform-rig.v1` plan are distinct signed dependency files
inside the Project-local exact closure. No new duplicated authoring plan
schema or rewriting of original source; the actual GLB/plan pair is bound by
this wrapper. Reuse `V2Portable`/`V2Link`, existing strict typed digest checks,
regular non-symlink file and relative path rules, `ReadVerified`, `V2Closure`,
file/total limits and exact external reviewed Project SHA. Avoid aliasing the
wrapper and plan. The outer SHA is prior explicit byte review, not a claim
of public-key publisher authentication or hostile concurrent filesystem
race protection; read trusted, quiescent local inputs.

Implementation boundary (after pure actual validator passes):

1. Add `V2AuditProfile::GenericRigCreatorPreview` to
   `native_project_v2_audit_detail.inc`; share precision actor checks through
   a helper while allowing `rig_semantics` only in the new explicit profile.
   `LoadNativeProjectImpl` uses existing precision-v2 strict scene/material/
   motion/Recipe/Brick semantics for it: exactly one scene actor, empty Recipe
   steps and Brick lock, Generic opaque material profile, signed precision
   v1 clip/cadence, no player/route/locomotion/WalkSupport/identity/secondary
   simulation or physics/camera/act-specific features.
2. In private `DecodeReviewedV2`, after actual shared decoder succeeds but
   **before** `V2Closure::Complete`, read wrapper and exact plan bytes using
   `ReadVerified` against the same active file gate. Require exact wrapper
   keyset, integer version 1, proper strings, verified asset hash equals actual
   `NativeActorBinding::character_runtime_sha256`, exact plan hash and strict
   source plan schema. Invoke actual `InspectNativeGenericRigSemantics` on
   the imported object and exact plan bytes; each decoded signed clip track
   must resolve to an admitted deform node, not the rig or mesh object.
   Failure yields no receipt. Add the private typed map plus exactly consumed
   wrapper/plan digests to `ReviewedV2Decode` only on success. No caller-provided
   metadata or digest alone can issue a verified claim.
3. Dispatch the new profile in `AuditNativeProjectV2` through the same actual
   `V2PrecisionReceipt` sampler and gates. Change the profile string and add
   only new-profile semantic receipt fields: actual resolved rig/mesh nodes,
   stable bone IDs, actual unique names/node indices/parent stable IDs,
   group IDs/kinds/root stable ID/complete member IDs and exact protected
   complement (including rig/mesh object nodes separately), neutral morph
   names, resolved clip track stable IDs and exact source wrapper/plan digests.
   Preserve existing receipts and record `creator_admitted:false`,
   `production_admitted:false`, `render_executed:false`,
   `branch_scale_editing:false`. Returned JSON is not a mutable Project,
   executable session or renderer token. Physical verified owner rejects this
   profile; ordinary V1 runtime/editor/bundle/stager still refuse all V2.
4. Factor the existing pure implementation into one small library target
   `fate_native_generic_rig_semantics`, shared by its independent component
   tester and the V2 Project link **only if** the existing opt-in audit option
   is ON. No unconditional renderer/editor/production dependency or public
   macro propagation; extend the configure-only OFF->ON->OFF link/source
   scope proof, including its stub target. Avoid duplicated translation units.

## Actual test matrix for the proposed integration

Use repository-owned true Blender technical GLB
`f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8`
and exact preexisting DCC plan
`18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513`,
plus actual independently constrained/baked wing clip
`c1d0b98ff48d9c98ec5f16aa01608b59984b36a09fa08643677d1841c62249f3`
and its existing raw Blender witnesses. Small fresh temporary local versioned
Project, prior eight consumed dependencies plus wrapper and plan (exactly
10); no private or third-party product assets. Reuse existing precise test
oracle for the actual five native authored keys versus the original
constrained/baked Blender rows and independent GLB FK/LBS. No native midpoint,
art or complete generalized animation semantics claim. Verify exact actual
20 nodes/18 deform IDs, four arm + tail + two wing groups, complete subtree
and complement, neutral `TailAccent` inventory, exact WingA and two Ray
track IDs, no inferred anatomical naming. Cold independent and relocated
exact receipt, no input mutation.

Required refusal cases, with actual independent valid fixtures where relevant:

- Old reviewed outer SHA after valid rehashed wrapper/plan/closure substitution.
- Wrong direct wrapper SHA, wrong plan SHA; wrong GLB SHA inside a rehashed
  wrapper even with newly reviewed outer digest. Missing/extra closure,
  missing wrapper or plan, unconsumed dependency, wrong reference type.
- Wrong wrapper version (including noninteger numeric version), unknown or
  missing field, duplicate JSON keys in wrapper or plan; malformed nested link.
- Absolute/traversing/off-root/symlink references and wrapper-plan alias.
- Actual wrong stable IDs, duplicates, unknown/non-joint runtime names,
  incomplete or overlapping group, leaked excluded controller, neutral target
  not present. Preserve component validator failures for invalid actual skin
  and rig; do not weaken them or generate synthetic successful mappings.
- Valid native v1 rotation JSON that addresses the mesh/rig object instead
  of a declared deform bone; rehash all links and prove new semantic rejection.
- Adding `rig_semantics` to an otherwise valid old precise profile must refuse
  it. Actual old three profiles and legacy V1 tests retain previous results;
  physical-owner factory refuses generic. All ordinary runtime/editor/bundle
  entry points and `stage_native_project.py` still refuse V2 before output.
- A legitimate new opaque artist group label on the same actual subtree is
  a distinct explicitly reviewed version; with new plan/wrapper/outer hashes
  it may pass, but the old reviewed outer digest must refuse it. No rigid
  runtime vocabulary or hidden semantics inferred from the label.

Only after the actual read-only audit passes should a separate exact immutable
Creator audition owner be designed. Same native Fate Character Creator
would select the supported profile explicitly; humanoid Identity stays
unchanged, while generic rig review uses true bounds-fit camera/orbit, actual
named hierarchy/branch inspection and existing authored-precision renderer
preview. Generic display-scale editing, morph identity authoring, collision,
physics, locomotion, save/export, product visual quality and runtime admission
remain separate verifiable layers. A technical arbitrary skeleton is not a
finished creature or replacement for an artist-authored model.
