# Exact 357 selected native integration (actual)

Pinned source `7a447ff1e1bea70bb8dd244b549a9a5d5f18c096`, tree `6bd7ded733b1cdcb07fb3cd7dea07dcc1c4d2b5a`, existing disconnected dependency cache and exact fixture locks. The prior 293 source, archived artifacts, and raw test evidence were preserved before switching source.

**Actual Linux native build EXIT 0**: 62 named targets, 65 hashed output files; shipping player editor/authoring/capture symbol boundary passed. **Actual selected CTest EXIT 0: 89/89 passed, zero failed or skipped, exact selected membership, 566.80 s, including 30 graphics and 12 original-creator labelled tests.** The selected tests retain every prior 85 test and add four: asset readiness synthetic/original, eye gaze preview, and NPR overlay order. Registration was 256; 167 registered tests were unselected. This is not a claim that all registered tests passed, that hardware Metal/Windows or real audio passed, or that a character or product received visual approval.

All 57 explicit fixture fingerprints (including complete signed project closures) matched the prior pin, the independent post-configure fingerprint, and the final actual build/test fingerprint. All 62 prior archived outputs and all 65 new output hashes were reverified after execution. The exact tracked source remained unchanged.

## Reproduction

Use the frozen source commit/tree, existing toolchain and pinned dependency cache. For configure-only, run the existing `tools/cloud-bootstrap/run-integrated.py` with the new readiness/gaze/overlay selection groups plus every prior selected group, the same explicit authorized fixture set and Blender binary, `--jobs 2 --test-jobs 1 --configure-only`; verify exactly 89 names and 62 targets registered with no missing entries. Do not use a mutable or unidentified fixture. The selected-test-only phase uses exactly the configure receipt's target list with `cmake --build ... --target <62 names> --parallel 2`, then the actual selected membership file with `ctest --tests-from-file ... --output-on-failure --output-junit ... --parallel 1`. The companion selected phase runner records the same scope, guards the disk floor, and does not execute optional direct stages. The historical actual run was executed in two guarded phases and its receipt is provided separately. The companion is a reproducibility helper, not an additional actual pass.

The separate optional direct validations were deliberately deferred in this phase: L04 baseline/V1/V2 and F02 baseline/V1/V2 pose/contact diagnostics; primary-character-revision CPU direct; unsigned fullrun Ozz direct; duplicate garment-draft direct and negative wrapper checks; Classic NPR direct; reviewed rolling old-Move direct; separate Rust tests and 30-second soak. Their earlier actual evidence remains archived on its own exact pin, not attributed to this new pin. All 89 selected CTests, including actual garment and graphics gates, were executed.

## Storage preservation

The prior 293 archive contains 205 manifested files: all 62 pinned outputs, 15 native ABI libraries, and 128 tracked ABI/config sources. The actual archive creation copied 52 pinned outputs, linked 10 exact duplicates only from immutable historical archives, and verified all source/destination hashes; no live build hardlinks or raw evidence duplication. The archive receipt SHA-256 is `07cb8cf7df599674e6bf4b39d39002c573fc33e9acb8a15208a7512d22716079`, manifest `0f9a33835ce412963240580e8f62daa92c7442d113ec38cba7608c36c10121ce`, source lock `73411cb2d2308465c5fed8db61b0f83b81d94151402a6dbdc8d33ada03a41b86`. Treat archive paths as immutable; copy into a fresh location for edits.

Actual workspace free before build 2,773,864,448 bytes; build low-water 2,612,977,664; CTest low-water 2,514,485,248; final 2,756,509,696. All above 2,147,483,648-byte floor; no disk guard stop. The new live 357 outputs remain in place. Read-only estimate identified 15 exact historical duplicates (125,665,280 allocated bytes), 50 unique outputs (639,307,776 allocated bytes). An uncompressed archive would fall below the floor; no new archive copy or repin was performed as part of this phase.

## Evidence bindings (SHA-256)

| Actual evidence | Digest |
|---|---|
| Configure-only receipt | `27f418bd07736f349ed3347d3cda5b463f2e5dd37fae2f4326024f0aa4fed1b1` |
| Configure log | `1c42bb0f950dc641e860394ffb1b08d648ce5708981dd07c3ab71ae08b3daf86` |
| Configure CTest registration JSON | `23c940aa382ac1f94140c2664eb3d258c2b11bba4b445531dae90663a3634e23` |
| Expanded selection runner | `8e54b9266a4491e9fabb96b066441dcdcb74b9ee2bd035b37ac3604cb0ff4a1e` |
| Build log | `d1d18ad3760f336adb672c0159081f5e456c75efbcc1fcc57534d55c3378adec` |
| CTest log | `b5ed7cf6461c6541a022ba56c07a26837a9f1b700ec09ebf414611101d7572e7` |
| CTest JUnit | `52bd4e442fe533e675947753ccb1c0462eb53f93812650dffed737c168b11ceb` |
| Actual CTest verbose | `01af2639f4bd8ca09471816e4b63004a82cdfa50fa39c41aa501d5626834a767` |
| Final private phase receipt | `a773bb527ad923cf272bbdc038f4ca8591fc96b08485b9fcd30457cc2fe2eb06` |
| Sanitized selected technical receipt | `f7995b2885defb4a906c9bc2f564054f68c42c1c05003c98647d0d524e95ac4a` |
| Native editor executable | `03472b037ac3b2266cc7d1f40ff4691ed12b8312f96816e81c3a2b4e92fdb886` |
| Shipping player executable | `c437026ab0325b910f3e2e8ac1ae42f75bc8bc8dd195921b544260c36e4c4b86` |

`selected-technical-receipt.json` contains the exact selected test membership/result and 65 output SHA-256 values. The private raw logs, paths, and authorized fixtures are deliberately not included.

Independent QA separately matched all 89 unique selected JUnit cases with no missing, extra, failed, errored, disabled or skipped testcase; the intentional invalid physical configuration refusal was an expected passing WILL_FAIL case, not an accepted malformed configuration. After execution QA streamed and rehashed all 961 unique files across the 57 fixture entries (771,570,419 logical bytes) and all 62 archived prior pinned outputs (762,264,400 logical bytes), zero mismatches. No additional runtime or visual pass is inferred.
