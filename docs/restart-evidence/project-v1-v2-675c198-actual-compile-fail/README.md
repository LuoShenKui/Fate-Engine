# Exact 675c198 V1/V2 actual compile failure; independent controls pass

Exact integrated source `675c19803a1891d608c41dd6d86f68d9bb8dd615`, tree `98860f29f8e4725c270ba1358b51ef08459297cf`. Actual configure EXIT0 208 registered, four intended selected CPU tests/two targets, no missing. Pinned Shino canonical SHA-256 `1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5`; existing World Kernel package input SHA-256 `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320`. Neither source mutated; kernel not executed. Real compile-command graph confirmed opt-in V2 compile flag only on native_project.cpp. Dry plan seven steps: four TUs, a static archive and two verifier links; no Room/Player/Jolt/renderer or dependency rebuild.

Actual build EXIT1. First loader TU compile fails at native_project.cpp lines 3077:98 and 3078:82, comparing std::string to nlohmann JSON value for material and identity SHA-256. Pinned nlohmann ABI v3.11.3 exposes no matching operator== for these operand types. Both native V1/V2 verifiers remained unlinked/unexecuted; no runtime, audit, admission or exported-symbol acceptance. No source workaround, no repeated compile. Prior actual ten artifact hashes unchanged.

## Actual independent controls after failure

Only two tests that do not depend on failed native binary were independently run, same exact source/configure, serial actual EXIT0 2/2 (0.97s).

- `fate_native_package_closure` PASS 0.21s; ten actual Python tests.
- `fate_native_project_v2_build_scope` PASS 0.75s; actual CMake default OFF -> ON -> OFF in isolated tiny scope graph; private macro only loader, audit TU/test only ON, ordinary runtime client unchanged.

Blocked/not executed: `fate_native_nonhuman_project_v1`, `fate_native_project_v2_audit`. Do not misreport four selected tests as passed, or use stale native binary. All other 204 registered tests unselected.

Actual evidence SHA-256:
- Configure receipt `c7075bf719bba0560d02b15e4fea7f2c172cac61b003a52f6da84cfd2618580b`
- Final read-only dry-run `8ea40db9816eef96c754fe6dc60674350667935993a3b3c48edabc97cbbd6768`
- Failed compiler log `2063bd07f65cd0754ae44407016585725fd4745d5e09279596b1a4cbdd2f143d`
- Failed actual phase `0088d0e1b2fe1a2bcd006e5e04b22c7663799ee3871e25fcbf95e135106e1755`
- Independent actual CTest receipt `e8dbf9b9bf704eeed8a57b6a7bfd5a866156dd6a342a67bdc12d01c3aa106cf6`
- Actual independent log / JUnit / verbose `550a45011ce71f3851d45e61b0370b0db6d2948a0641e6be5a0e195789f5cd53` / `b6eefe03994e6f3464295e96a55efb695437926338d718c643ce4fc582d58abf` / `77e8e534ee88bc6b80e993ccd92e6259f1eb2c7d072ddd73eb8ab281e165c7fa`

## Durable exact failure evidence

Eight actual receipts/logs, 12,315 compressed bytes, all member size/mode/SHA verified through whole stream and fresh individual restore. Originals and prior authored precision28 intact. Archive SHA-256 `922d241959e0e92859cf4af969507c235cecab400c4520c1f7723c3a218ca01a`, manifest `a0f8816b120762a7b9315fa28b9695576beeef2c2f14feb29a0dab567fc61ecc`, source receipt `8917275e6d0730b7196944b53957bdddb48224d42528889910af6766991cc4f6`, actual durable receipt `63f80526092095496ff8b29c54bd3eaa30d0075ce5eb859ed0e8c66bdc7bfb43`. Actual minimum workspace 2241064960, tmp 274829312 bytes; no hard guard stop. Remaining workspace after archive copy 2241028096. No new native output admission, no product, art or hardware performance claim.
