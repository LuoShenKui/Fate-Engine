# Isolated 8e0fa7d actual nonhuman precision diagnosis

Exact isolated source `8e0fa7d9ae5b65946de9fd481a9362d18f29d7ca`, tree `85f02669b4f5320af6da7b3b96b536845c18bb83`. Diagnostic-only CMake and test addition, production source unchanged. Configure EXIT0 170 registered, six selected CPU tests/four targets. Actual dry-run and build exactly one new diagnostic TU/link, build EXIT0. CTest EXIT0 6/6 (0.28s), no graphics or Player, no V2. Previously failing nonhuman rig test not selected; its historical failures remain valid. No epsilon change.

## Actual first and independent cold results

```text
ExactKey GraspA local_direct_q=-2.15798954741e-05,-2.15798954741e-05,0.707007944584,0.707205533981 direct_angle=1.57051689317 blended_angle=1.57051689317 norm_angle=1.5705168932 raw_angle=1.57079632679 weighted_model_delta=0.000322754725111 actual_model_angle=1.57047367096 expected_model_angle=1.57079637051
PrecisionStage compressed-direct matrix_max=0.000754130014684 skin_max_m=0.000688135623932 local_angle_error_rad=0.000627575818571 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage compressed-weighted matrix_max=0.000754130014684 skin_max_m=0.000688135623932 local_angle_error_rad=0.000627575818571 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage compressed-exact-normalized matrix_max=0.000754010805395 skin_max_m=0.000688016414642 local_angle_error_rad=0.000627575743562 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage raw-offline-oracle matrix_max=1.19209289551e-07 skin_max_m=1.49011611938e-07 local_angle_error_rad=1.03238273118e-07 local_ts_max=0 matrix_fail=0 skin_fail=0 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
Diagnostic comparison weighted_vs_direct_model_max=2.38418579102e-07 historical_weighted_grasp_key_failure=1 samples=70 branches=7 raw_exact_ts=0 epsilon=0.000300000014249 production_admitted=false art=false
Diagnostic only: compressed legacy failure retained; independently sampled raw Ozz offline oracle + same runtime hierarchy passed.
```

The direct compressed sample reproduces the deviation before weighted blending. Exact-normalizing the blended quaternion does not resolve it. The independent raw offline oracle with the same hierarchy passes all original numerical gates. This is diagnostic evidence for the need to distinguish clip precision modes, not a production-quality precision replacement or arbitrary-rig admission. No unsupported-eight-weight runtime rejection is claimed from fixture bytes. No art acceptance.

First and cold logs are byte-identical. Frozen positive generated GLB and negative fixture bytes exact to prior source. Prior failed eight files, prior owned five outputs, prior scheduler10 and untouched prior stereo10 verified exact; older archive verified. Disk minimum workspace 2237861888 bytes, tmp 348946432 bytes, hard floors 2147483648 and 134217728 bytes respectively.

## Actual selected tests

- `fate_native_art_pose_scale`: passed
- `fate_native_nonhuman_precision_diagnostic`: passed
- `fate_native_same_rig_glb_motion`: passed
- `fate_native_skinned_character_import`: passed
- `fate_native_skinned_character_morph_import`: passed
- `fate_native_skinned_character_weights`: passed

## Exact SHA-256 proof

- configure_receipt_sha256: `3a72bda7bc94e9c2ad5067e7187597c9f96dc1f42e6c590248346bb34eaa20a9`
- build_log_sha256: `a41838c413d6c3dcf556261b59ffa99d78e6b0540588b76456c1c8a6d61f1889`
- ctest_log_sha256: `034de3e256eef862c0e0dd1e7a2f3ef1c15639f7a315357ba0153a73bfe6b980`
- ctest_junit_sha256: `a8d59e22600c1b36889572155464ba517b81bbeb6611ec949f73d436dc722832`
- ctest_verbose_sha256: `0d930f7ead0e9228f9d2e91e53dad2f0f321038304d76beac8d544dfb2428825`
- runner_sha256: `8241b005dcc237bd3382ae17ae3a535573ae22edf6ef573e748ab54c33fc5d3b`
- Actual phase receipt: `7c3231f1579886331d136f894dda73bd5dc5ec985f5771524f54554ce880bbcc`
- Output fate_native_art_pose_scale_test: `63bae73f276368dfd6be4683eaf4e0c3c047cc786b1216a06ded68609d88e471`
- Output fate_native_glb_motion_test: `44ecc93fc7a1c77e34f6ce2eee39d538a7d74b4405f58e2456cfe01c6f79590d`
- Output fate_native_nonhuman_precision_diagnostic: `f495f265469c09b0fbe36cb5fd2c728d193c3a3376e37e9d9ae47476b2bb0d5e`
- Output fate_native_skinned_character_test: `440b313d7ad9545acdaaf555dfcdd8caca0f1270b66449057a28dd7c34fa76c6`
- Generated fixture cold-replay.txt: `31722875eeffc0d9fa78e13a3f45f22ccbae377ca43e56172fd69799fc1c8e32`
- Generated fixture cold.log: `d816d487b7928c48ee899cddade2d678db9a2eb262a2a1b42981a22f365b6083`
- Generated fixture first.log: `d816d487b7928c48ee899cddade2d678db9a2eb262a2a1b42981a22f365b6083`
- Generated fixture fixture.json: `1ae2ecc74691fd44b2dc8306ec6bb0b829b98831ed4ae228f4b3304015f8f637`
- Generated fixture nonhuman.glb: `4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a`
- Generated fixture unsupported-eight-weight.glb: `e235e4f799ceb7df5eac2abdaf15561efb005e72871a3ceb52052f4e6dab3767`

Independent QA reverified source, actual six CTest results, live four output hashes, six fixture members, first/cold equality and diagnostic-only scope. Remaining 164 registered tests, previous failing acceptance gate and separate Rust/soak not run in this phase.
