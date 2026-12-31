# Isolated 5a40106 actual opt-in authored precision runtime proof

Exact isolated source `5a40106baf85e197a192aed517c9176f51c1f6b1`, tree `a452da501811cdff4517d5e22b5a89cd13f9ab21`, parent 8e0fa7d. Actual change is explicit opt-in authored precision sampler and strict TRS test; old default compressed route retained. Source-matched Project/Motion ABI rebuild. Configure actual EXIT0 (171 registered, exact 10 selected, 8 named targets, zero private fixtures). Actual dry graph after metadata only: 11 relevant TUs, two static libraries and eight links, no dependency/Room/Player/Jolt/renderer build. Actual build EXIT0, serial CTest EXIT0 10/10, 0.35s. The legacy acceptance test remains unselected. Raw precision diagnostic remains separately selected and retains historical failure.

## Actual authored oracle and exact cold replay

```text
Technical nonhuman actual authored-precision API/Ozz/skin: nodes=19 joints=18 nonidentity_dfs=true all_four_slots_checked=true max_nonzero_slots=2 four-arm+tail+two-branched-wings clips=7 samples=70 weighted_vertex_oracle_checks=3780 generic_morph=pass generic_branch_scale=pass legacy_negatives=6 precision_mode_rollback=pass strict_affine_rejection=pass proper_nonidentity_trs=pass shortest_seek=pass bounded_clock=pass legacy_compressed_parity=pass art=false
Actual neutral/rest diagnostics: raw_bind_max_component_error_m=0 ozz_neutral_raw_max_component_error_m=0 neutral_max_vertex=0 old_unrelated_raw_max_component_error_m=0 old_raw_1e-5_guard_exceeded=false exact_unrelated_vertex_checks=3270
```

70 samples over seven clips, including boundaries and independent cold process; source test checks explicit shortest seek, bounded clock, generic branch transforms, positive proper nonidentity TRS and invalid affine transform rejection, mode rollback, legacy compressed parity, generic morph and skin. No tolerance increase. Historical earlier 9d19/4f086/132c failing evidence is retained, not replaced.

Actual diagnostic-only raw oracle re-executed and reproduced 52 matrix /33 skin gate failures for compressed direct/weighted/exact-normalized; raw offline same hierarchy zero gate failures. Separate exact raw first/cold output:
```text
ExactKey GraspA local_direct_q=-2.15798954741e-05,-2.15798954741e-05,0.707007944584,0.707205533981 direct_angle=1.57051689317 blended_angle=1.57051689317 norm_angle=1.5705168932 raw_angle=1.57079632679 weighted_model_delta=0.000322754725111 actual_model_angle=1.57047367096 expected_model_angle=1.57079637051
PrecisionStage compressed-direct matrix_max=0.000754130014684 skin_max_m=0.000688135623932 local_angle_error_rad=0.000627575818571 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage compressed-weighted matrix_max=0.000754130014684 skin_max_m=0.000688135623932 local_angle_error_rad=0.000627575818571 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage compressed-exact-normalized matrix_max=0.000754010805395 skin_max_m=0.000688016414642 local_angle_error_rad=0.000627575743562 local_ts_max=0 matrix_fail=52 skin_fail=33 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
PrecisionStage raw-offline-oracle matrix_max=1.19209289551e-07 skin_max_m=1.49011611938e-07 local_angle_error_rad=1.03238273118e-07 local_ts_max=0 matrix_fail=0 skin_fail=0 exact_unrelated_matrix=1160 exact_unrelated_skin=3270
Diagnostic comparison weighted_vs_direct_model_max=2.38418579102e-07 historical_weighted_grasp_key_failure=1 samples=70 branches=7 raw_exact_ts=0 epsilon=0.000300000014249 production_admitted=false art=false
Diagnostic only: compressed legacy failure retained; independently sampled raw Ozz offline oracle + same runtime hierarchy passed.
```

Actual shared CMake harness checks identical stdout across processes. The external phase wrapper conservatively checked full log bytes (includes intentionally variable microbenchmark stderr), returned 2 solely because these timing rows differed. Raw wrapper receipt remains unchanged. Independent supplemental parser verifies exact entire stdout against cold-replay receipt and both stderr rows finite/nonnegative, same nodes19 and samples2048. No rerun or test change. Actual CTest passed; no production benchmark claim. First legacy/precise 0.305429/1.16236 us per sample, cold 1.09634/1.01778 us per sample. These are tiny isolated host measurements, not FPS or speed-ratio conclusions. No signed Project precision profile, Player, hardware, arbitrary asset/product or art acceptance.

## Exact selected membership
- `fate_native_actor_motion_registry`: passed
- `fate_native_art_pose_scale`: passed
- `fate_native_nonhuman_authored_precision`: passed
- `fate_native_nonhuman_precision_diagnostic`: passed
- `fate_native_same_rig_glb_motion`: passed
- `fate_native_skinned_character_import`: passed
- `fate_native_skinned_character_morph_import`: passed
- `fate_native_skinned_character_weights`: passed
- `fate_native_sprint_pose`: passed
- `fate_native_turn_layer`: passed

## Actual SHA-256 proof
- configure_receipt_sha256: `34c250000c8d3901b7d1d46ba7d249acdfdb55d3f3b296f9f989ba406dd15432`
- build_log_sha256: `ee2adc7ce3a46ae8bff2dd2c4d678c885c89798fc665fac751f1bf0bb50b8f7a`
- ctest_log_sha256: `b3b773ddc215cd6aee146f44ff1c6849edd2b35fab9a73b072b977e992b3aefc`
- ctest_junit_sha256: `ee414e6184c0efebe7d88958fbb98071b75b9ea750b86ffe7a51d1d3f62e9f97`
- ctest_verbose_sha256: `9dfd69e6ae82fa70748e054d108805ce0a2b9605b6f33d16b271e0ed892b0be3`
- runner_sha256: `29cbdb751c1e0408a42cf9028b79490df056e2e9722509e5bceb71473a9b741b`
- Raw phase receipt: `8d26740f1c798bf7329cf274934b51f3e8322fa359181f777e90efd225a73ba1`
- Exact stdout/timing supplement: `79535793e7bc93d659ad43843f027e9cc5e2ada4c9566e6b91cbf840b15bd218`
- Whole exact stdout SHA-256: `b1fca2c4d16e3febcc48cae8c3f551181159674ffd7a00fcb58291165ab2302d`
- Output fate_native_actor_motion_registry_test: `f808523a5a2417f6c51ea7984354505e244b91dd670c2accf770ab3a09634578`
- Output fate_native_art_pose_scale_test: `63bae73f276368dfd6be4683eaf4e0c3c047cc786b1216a06ded68609d88e471`
- Output fate_native_glb_motion_test: `72a2f866702d62ab8f2b04bf7b4be0388081eb3aa9c490bb049a2f923fd2cfe8`
- Output fate_native_nonhuman_authored_precision_test: `3ae3d8aec62a4acb9318aac967f61b6ea2dfb89dba6e9881f03c2ddce5d3a71f`
- Output fate_native_nonhuman_precision_diagnostic: `251bbd7b2f29acd5219f7df5a821777514be5fba422c223ff251508e747bc30b`
- Output fate_native_skinned_character_test: `440b313d7ad9545acdaaf555dfcdd8caca0f1270b66449057a28dd7c34fa76c6`
- Output fate_native_sprint_pose_test: `6da8f70c59bdbd7af3236a7f9119b1cbba9ebfb6c6d5df522750f4e1b27814e7`
- Output fate_native_turn_layer_test: `a220c3e3e95fcf96f122a28fc5fef4c4982f1e3474b0d647b76c3b1c61490bc8`
- Output libfate_native_character_motion.a: `8ddd46e9dfbcf90f8cefb3fcc976430cf5fac9a45d11f5f4fe305dedfdc7c497`
- Output libfate_native_project.a: `7c9dda149e3544113a304869b62b10858ea33d95a711ff618ba816a689d45633`
- raw generated fixture cold-replay.txt: `31722875eeffc0d9fa78e13a3f45f22ccbae377ca43e56172fd69799fc1c8e32`
- raw generated fixture cold.log: `d816d487b7928c48ee899cddade2d678db9a2eb262a2a1b42981a22f365b6083`
- raw generated fixture first.log: `d816d487b7928c48ee899cddade2d678db9a2eb262a2a1b42981a22f365b6083`
- raw generated fixture fixture.json: `1ae2ecc74691fd44b2dc8306ec6bb0b829b98831ed4ae228f4b3304015f8f637`
- raw generated fixture nonhuman.glb: `4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a`
- raw generated fixture unsupported-eight-weight.glb: `e235e4f799ceb7df5eac2abdaf15561efb005e72871a3ceb52052f4e6dab3767`
- authored generated fixture cold-replay.txt: `95fd65a6233f99659a4e29177ef5f813c25aa67cbe6f8b50fba84d8c18291f79`
- authored generated fixture cold.log: `b9dc4d5630ea414fe25c72a8404186b2a72764894717a73d98cae1a2616c9f60`
- authored generated fixture first.log: `a3d330866def8a760184aaef35de48fd1795c924fe6dd1a0150c59857f226834`
- authored generated fixture fixture.json: `1ae2ecc74691fd44b2dc8306ec6bb0b829b98831ed4ae228f4b3304015f8f637`
- authored generated fixture nonhuman.glb: `4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a`
- authored generated fixture unsupported-eight-weight.glb: `e235e4f799ceb7df5eac2abdaf15561efb005e72871a3ceb52052f4e6dab3767`

## Durable preservation and limits

Actual durable 28 entries: ten native outputs (including two changed static libs), twelve generated fixture members, four actual execution logs and raw phase plus supplemental receipts. All mode/size/SHA exact whole-stream verification and fresh per-member restore; originals retained. Archive bytes 1341828, SHA-256 `6e19ff9162f822a3041257559068daa88108df40818d8ecd4ffad6f706bc3d7e`; manifest `2c6185cde4d3016efa11253bb720e344ddc2971cbd1b8cde9f1811469c5bebed`; source receipt `0efff617856d4ccc5c3e5bac85a49191347daf4b69d88a132bb74b7fbcf55f53`; durable receipt `31df559e6ab54da3803a571c6df6a25c13de120919b643e5205fb4bcc07f76a6`. Prior precision15 immutable archive retained and historical failing evidence unchanged; unselected scheduler/owned viewport/stereo artifacts verified exact. Workspace observed build/CTest minimum 2272784384 bytes, tmp 280465408 bytes; durable-copy remaining workspace 2271391744 bytes. Both hard floors intact. Remaining 161 tests, separate Rust and soak, signed Project precision mode and graphics not run.
