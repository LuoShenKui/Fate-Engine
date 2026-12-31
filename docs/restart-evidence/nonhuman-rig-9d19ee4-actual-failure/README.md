# Exact 9d19ee4 nonhuman rig diagnostic actual result

Source `9d19ee42b33def587dedda5ea829c07ac6e2c64b`, tree `53cb339b9632b68d11a0bf3cefa546905c4dd41b`. Actual exact disconnected Release/Ninja configure EXIT0, 169 registered, six selected, four named CPU targets, zero external fixture keys. Actual dependency-scan-only metadata generation followed by exact read-only Ninja graph dry-run shows four test TUs and four links; actual one-job build EXIT0 same four TUs/four links. No Project/Motion core, Ozz/Jolt, renderer, room, Player or V2 build. Serial actual CTest EXIT8: five old regressions passed, one new nonhuman diagnostic failed, total0.27s.

| Actual selected CTest | Status | JUnit seconds |
|---|---|---:|
| fate_native_same_rig_glb_motion | PASS | 0.093963 |
| fate_native_nonhuman_rig | FAIL | 0.0842698 |
| fate_native_art_pose_scale | PASS | 0.00277372 |
| fate_native_skinned_character_weights | PASS | 0.00312634 |
| fate_native_skinned_character_import | PASS | 0.00592827 |
| fate_native_skinned_character_morph_import | PASS | 0.0634691 |

## Actual generated fixture and first-process failure

Actual generated synthetic rig has 19 nodes, 18 deform joints, 18 triangles, seven branch clips and deliberately nonidentity node/DFS order in the generator receipt. This is fixture evidence, not successful native acceptance. Actual generated positive GLB matches expected SHA-256 `4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a` (8,272 bytes); unsupported-eight-weight fixture matches `e235e4f799ceb7df5eac2abdaf15561efb005e72871a3ceb52052f4e6dab3767` (8,300 bytes). The actual generated fixture receipt SHA-256 `1ae2ecc74691fd44b2dc8306ec6bb0b829b98831ed4ae228f4b3304015f8f637`.

New actual first execution stopped at `Nonrelated vertex moved` (first log SHA-256 `35791b85803175019f5b60067b5992165ad3c5950765ca5282d549a0af6a7ff4`). Source test location is the unrelated-vertex 1e-5 assertion inside the weighted skinning sample loop. The looser preceding matrix/weighted oracle checks did not throw before that actual failure. Root cause not yet established; no threshold or source changes. No independent cold run, cold replay, complete sample or later negative/morph/scale assertions were reached/verified. The fact that the unsupported fixture generated correctly does not prove the runtime negative was rejected.

All five old same-rig/art-scale/weights/import/morph regression tests did pass. No renderer, physics/nonhuman navigation, arbitrary skeleton product or visual/art claim. 163 registered unselected tests and separate Rust/direct tests deferred. Actual generated fixture files and first log retained intact.

## Actual output SHA-256

| Output | SHA-256 |
|---|---|
| `fate_native_art_pose_scale_test` | `63bae73f276368dfd6be4683eaf4e0c3c047cc786b1216a06ded68609d88e471` |
| `fate_native_glb_motion_test` | `44ecc93fc7a1c77e34f6ce2eee39d538a7d74b4405f58e2456cfe01c6f79590d` |
| `fate_native_nonhuman_rig_test` | `dd1b840c8211f9de1b22f008c900e4ec5f4f79e46b32eb7871ebc63f8d431c98` |
| `fate_native_skinned_character_test` | `440b313d7ad9545acdaaf555dfcdd8caca0f1270b66449057a28dd7c34fa76c6` |

## Actual hashes and guards

- Configure: `d4064ef951da505f87a00b0a44da3da7c3419befd0eae51ebb9378116c9ff7ca`.
- Build: `d32628b7f3f8bc5acfdb8a13de2f014e14b2f8aed08229b0f8e81ac6d85f568a`.
- CTest: `3218cbcf26cfc503f30d184cdef19acc6b6d591cf96a05fd69af7cc0373198d1`.
- JUnit: `b85a02f295a294ac874938a18b3e04a757cb88f1f3c8a7b1dc22625523a743ae`.
- Verbose: `603f04145821dbd7c5a98283ebbf639a965ac4b9a2308a7d8745688e80242686`.
- Configure runner: `deb706670e7d63eb9c7601b3f9e2586a911c0d1be730e2ff0eabf3bc7cf06bff`.
- Actual mixed failure phase `0211cd8a4b80ce6c50b48db8e81c8ce2ebc15b09390999d0c17bc7301169637b`.
- Build low workspace 2,312,892,416, tmp 381,603,840; test low workspace 2,312,646,656, tmp 382,316,544 bytes. Both guards passed.
- Source exact clean, all prior scheduler10/stereo13 live hashes exact, old205/required62 verified. No fallback or rerun.
