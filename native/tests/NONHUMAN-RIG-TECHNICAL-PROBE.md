# Actual nonhuman rig CPU probe (source prepared; native execution pending)
Generated in isolation from original fixture recipe. One embedded 8.1 KiB
GLB, 19 arbitrary glTF nodes including mesh, 18 actual deform joints,
18 indexed test triangles, reversed skin palette and truly permuted
actual glTF node IDs. Independent expected Ozz DFS differs from glTF index
order; C++ confirms exact nonidentity traversal and actual imported mapping. Four 2-joint arm chains, one 3-joint tail chain,
two wings with genuinely branched child trees. Explicit rigid and 50/50
parent/child influence, no fixed humanoid names, no VRM/source character.
Dyadic bind translations chosen to avoid baseline float compression
ambiguity. Seven real GLB LINEAR rotation clips. One generic tail
POSITION morph and generic opaque material. It is a geometric oracle,
not an attractive creature, not a scene/physics/production asset.

C++ test uses existing actual LoadSkinnedCharacterBytes,
ReadSameRigGlbMotion, NativeCharacterMotion (Ozz), SkinPosition,
BlendCharacterVertex, NativeArtPoseScale. Independently declared expected
node/parent and rest positions, reverse skin palette and all four actual index/weight slots including zero weights.
Analytical rotation around selected branch root at 5 actual time samples
per clip (0,.25,.5,.75,1 wraps); expected descendants and unrelated
branch exact neutral world matrices, weighted vertex oracle.
35 samples × 54 weighted vertices (1890 checks) expected, not yet passed.
Separate generic tail morph before actual posed skin; separate wing
branch display scale callback/atomic rollback. Negatives: actual
rotation/cyclic parent, Ozz total-node >1024, invalid animated name,
unsupported JOINTS_1/WEIGHTS_1, overlapping art-scale branch, atomic
constraint reject. Ozz's current total node ceiling (not only deform
bones) and 4 weights/vertex explicitly preserved. No native signing,
no actual NPC/animal controller/IK or dynamic tail/wing simulation,
no GPU result.

The source recipe was actually run and tiny GLBs generated:
positive 4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a;
unsupported-eight-weight negative e235e4f799ceb7df5eac2abdaf15561efb005e72871a3ceb52052f4e6dab3767.
Actual native compilation/execution has **not yet occurred**.
The actual registration is native/cmake/nonhuman_rig_probe.cmake with
the additive registration applied in the integrated source candidate. It has not been configured or compiled. Use the new registered CTest or
existing exact private static project/motion/Ozz libraries and a small
single test TU. CMake runner generates a fresh isolated fixture directory,
runs separate process twice, checks exact stdout and retains evidence.
Preserve existing human tests unchanged. Only after actual pass,
separate actual native GPU/pose cadence/morph/360 visual diagnostic;
no claim of animal gait, retargeting or art.
