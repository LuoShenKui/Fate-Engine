# Signed authored-precision scene clip: proposed isolated profile

**Opt-in read-only source implementation; actual signed precision test pending.
No production Project admission, sampler switch, arbitrary-rig/asset
approval, or change to legacy precision thresholds.**
The explicit source precision sampler and signed Project are separate
boundaries. [Physical three-owner Project profile](native-three-actor-physical-profile-integration-contract.md)
is a different capability and is not widened here.

## Current verified and pending scope

At source `6d4d74b7856608b9179e1ffd1799727da1548cff`, the existing
`NativeCharacterMotion` has an explicit standalone
`Initialize(character, clip, NativeClipSamplingMode::AuthoredPrecision)`
mode, strict authored affine/TRS bounds and existing named Ozz hierarchy.
The original two-argument API and locomotion remain compressed.
Ordinary signed Project readers and consumers have no authored-precision
profile selecting that overload. The [actual standalone runtime acceptance](../restart-evidence/nonhuman-authored-precision-5a40106-actual/README.md)
passed 10/10 selected CPU tests, including the 70 authored samples;
this is not signed Project or editor admission. The [actual 48ee dry-v2 audit](../restart-evidence/project-v1-v2-48ee450-actual-mixed/README.md)
passed 26 closure entries and 50 refusal cases; its original strict
v1 diagnostic failed separately.

The [actual compressed-vs-raw diagnostic](../restart-evidence/nonhuman-precision-8e0fa7d-actual/README.md)
isolated the deviation to the compressed sampling stage: whole-rig weighted skin
max error about 0.000688 m, matrix max 0.000754, 33 skin and 52 matrix
strict failures, independent raw offline oracle about 1.49e-7 m.
Actual 48ee450 standalone signed TailPivot strict first inspect subsequently failed
its skin oracle; no package closure ran. That original [v1 technical clip test](../../native/tests/NONHUMAN-PROJECT-V1-PROBE.md)
remains default compressed with its independent 3e-4 authored oracle,
exact unrelated actual phase-zero skin and cold closure. Retain its actual failure and a separately named legacy-compressed
compatibility diagnostic reporting measured errors/strict pass status,
without replacing the original threshold or silently selecting precision.

## Proposed signed capability

After the existing gates, the opt-in source now defines a *separate explicit* read-only Project v2 profile
`authored-precision-scene-clip`. Never add ignored new metadata to a v1
Project or select the sampler via an unsigned command-line override.
Ordinary v1 runtime/editor/Bundle/stager refuse v2; existing
`humanoid-routed` audit rejects unrelated profiles. The explicit profile
is itself part of the exact reviewed outer Project SHA.

- Exactly one scene-bound actor, finite authored world placement, one
  immutable skinned GLB and one exact authored signed rotation clip;
  no primary player, additional actors, player spawn, route, locomotion,
  garment contact, spring, IK, clip event/hitstop, physics or other
  unsupported capability. Initially no identity or animation
  retargeting changes. Arbitrary existing valid named rig, not
  humanoid-specific.
- Reuse actual `V2Closure`: independently reviewed outer SHA, strict
  JSON/duplicate keys, regular local files, exact consumed dependencies.
  Direct manifest SHA check; exact runtime GLB, material and named clip
  reference hashes verified by actual loader. Keep authored motion JSON
  v1 representation itself (unique named tracks, rotation keys,
  duration), but strict profile schema disallows ignored extra members
  at clip/track/link levels before dispatching the original decoder.
  Validate strict authored affine/TRS and raw track/clock bounds by the
  actual explicit precision overload, not a new sampler.
- Audit invokes explicit verified profile's actual
  `Initialize(...AuthoredPrecision)`; failure refuses, never silently
  fall back to compressed. Returns digest/mode/actual pose receipt only:
  no playable NativeProject or editor object, no ABI/cap widening,
  signing or user-art adoption. Package and normal editor/runtime
  remain blocked until separate approval and actual consumer compatibility.

## Narrow actual test after source approval

Use unchanged original 19-node / 18-joint synthetic technical fixture
(GLB SHA `4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a`),
exact signed native TailPivot JSON clip and real scene/material
closure from v1 probe. Create a fresh explicit read-only v2 descriptor.
Check actual named node resolution, Ozz precision samples
0/.25/.5/.75/1 and 270 independently analytical weighted vertices,
same original 3e-4 gate plus raw unrelated 1e-5 precision gate, exact
unrelated/zero-return actual skin and measured selected motion, raw vs
actual errors explicitly recorded. Cold independent exact receipt
includes profile/source/manifest/material/clip hashes and sampler mode.
Wrong outer/clip/manifest/hash, missing arbitrary node, malformed
rest/TRS, unknown/duplicate capability fields, misplaced player or
locomotion/cloth/secondary flags, missing/surplus consumed dependency,
invalid clock/atomic failure must reject; normal v1 and existing dry-v2
behavior stay unchanged. Retain real legacy compressed and explicit
precise results separately. No GPU, World Kernel or art claim.

Only after isolated audit passes, review every actual production
standalone consumer (`native_session.cpp` primary/peer Initialize,
`editor_workspace.cpp` scene/preview/audition, capture/cook utilities),
descriptor save/undo/cold, explicit stage/relocation and exact runtime
mode ownership. A future approved new mode must be honored everywhere
or rejected, never silently reinterpreted as compressed. This does not
admit locomotion/physics/three-owner rendering.

## Source implementation boundary (actual execution pending)

The existing optional `AuditNativeProjectV2` dispatches on the exact
reviewed profile, still uses the actual loader and V2 byte closure, and
returns five bounded pose/skin sample rows for independent numerical
review with no playable object. The first profile has an empty
Recipe/Brick lock, a single explicit scene actor with fixed exposure
rate, generic opaque material slots (strict signed material keys),
no active identity, expression, spring/cloth or camera-morph features, and
no active morph deformation sampling (the generic fixture retains a morph
definition but this audit measures base weighted skin only),
and a 4,096 unique stream/skin vertex sample budget; these are initial
review limits, not global skeleton/material restrictions. Strict clip
source version/duration/track fields are checked on the same actual
verified bytes the original decoder uses. No runtime/session ABI or
normal load/stage policy changed.

Build existing opt-in audit target and run
`fate_native_project_v2_precision_clip_audit` alongside existing
`fate_native_project_v2_audit`, scope and package tests. New small
Python fixture verifies all 5 actual pose samples and 270 weighted
positions against independently declared original rig topology/skin
weights, strict raw3e-4 and unrelated1e-5, exact unrelated and loop
return, actual selected movement, cold identical receipt and strict
hash/schema/motion/source-stage refusals. No automatic signer,
shipping bundle, numerical acceptance claim until actual execution.
