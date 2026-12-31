# Signed generic nonhuman v1 standalone Project (source; actual test pending)

Audited exact baseline `9d19ee42`: existing v1
`LoadCharacterBinding` verifies the actual GLB and signed material/motion
bytes; `DecodeNativeMotionV1` resolves named nodes uniquely. A scene-bound
standalone clip has no humanoid locomotion/route/support/IK dependency.
The existing technical 19-node GLB generator is unchanged. No v1/v2
schema, authoring, motion registry, engine or asset modification.

The opt-in small C++ test loads the actual signed standalone scene clip
via normal `LoadNativeProject`. The 18-deform-joint rig's signed JSON
TailPivot quaternion clip matches its existing authored GLB track.
Actual Ozz samples 0/.25/.5/.75/1 and all 54 weighted vertices at each
sample are checked against an independent analytical positional oracle;
unrelated branch matrices stay exact. Per independent QA on the previous
raw generic probe, Ozz compression may displace raw bind vertices by
more than the old 1e-5 movement threshold even at zero phase. The
analytical authored/raw oracle tolerance remains 3e-4. Motion is now
counted only on genuinely influenced vertices relative to the independently
validated actual phase-zero skin. Unrelated skin and exact loop-neutral
return must equal that actual neutral array. The receipt separately
reports max raw-to-neutral component difference and number of vertices
over the old threshold; no claim that this test has measured them yet.
Exact pose/skin receipt is
replayed in independent processes, no implicit humanoid fallback.

Existing `stage_native_project.stage(verify=True)` packages the unchanged
tiny generated GLB, material/motion/profile links, pinned Navigation Ring
scene, Recipe and empty Brick lock. It invokes the purpose-built tiny C++
verifier's `--check-bundle`, which calls **actual NativeBundle,
LoadNativeProjectWithFileAccess and CheckProjectClosure**. A real compiled
existing World Kernel file is included only as hashed package data. No
fake callbacks, no full room/player copy or graphics, no actual World
Kernel launch or game runtime execution. Source tree hidden after
staging; change bundle location, cold verify exact receipt twice. Test
actual signed GLB/material/motion byte tamper, rehashed missing named
node, bundle actual motion tamper and outer rehashed mismatch with
inner motion digest, omitted and surplus actual bundle dependencies.
Original source and restored bundle inventories unchanged. This is
technical digest integrity/CPU scene clip proof, not cryptographic
signature authority, creature art, independent navigation/animal
locomotion, animation retargeting, production package or GPU evidence.

Configure existing CMake build with
`-DFATE_NATIVE_TEST_NONHUMAN_BUNDLE_KERNEL=<existing compiled exact kernel>`
and build only `fate_native_nonhuman_project_v1_test`. Run
`ctest -R '^fate_native_nonhuman_project_v1$'`. Temporary files are
small and isolated (only tiny verifier + existing kernel copied once).
No original character art, persistent generated assets or large
production bundles.
