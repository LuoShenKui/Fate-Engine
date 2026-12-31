# Exact b4dccb1 active-camera trio diagnostics

Source `b4dccb153661411d2f350a11c181e6a0fcc0ea2e`, tree `0d8b73e20fd27f4c7d6c1dcac58cd3193dcb628b`. Actual cloud Linux Release/Ninja build (nine targets, one job) exit 0; exact previous six fixture keys, whole fingerprints, lock/dependency identities unchanged. Serial actual CTest exit 0: 11/11 selected PASS (8 Vulkan graphics, 3 CPU) out of 243 registered, total87.98 seconds. 232 unselected; separate Rust tests/soak and optional directs not executed.

| Actual selected test | Result | JUnit seconds |
|---|---|---:|
| fate_native_npr_pass_schedule | PASS | 0.00353617 |
| fate_native_npr_overlay_order | PASS | 0.00723118 |
| fate_native_eye_overlay_profile | PASS | 0.00737539 |
| fate_native_vulkan_window_view_ownership | PASS | 8.87038 |
| fate_native_vulkan_window_tagged_view_ownership | PASS | 9.17498 |
| fate_native_vulkan_eye_overlay_order | PASS | 1.36907 |
| fate_native_vulkan_trio_mono_diagnostic | PASS | 3.58553 |
| fate_native_vulkan_character_occluder_depth | PASS | 38.6043 |
| fate_native_vulkan_actor_pair_occlusion | PASS | 6.52729 |
| fate_native_vulkan_owned_pair_stereo | PASS | 15.5404 |
| fate_native_vulkan_stereo_same_frame | PASS | 4.27291 |

## Actual additional active-camera and budget witness

- New trio diagnostic (3.59s): independently authored nonzero camera-target deltas on three distinct actor owners, inactive ray classified separately, independent baked CPU geometry produced exact matching all-pass Vulkan raster. Per-owner changes 4,151 / 4,643 / 4,953 pixels, disjoint support exact union 13,747, outside changes zero; exact neutral restoration.
- Backend transient allocation physically occupied 4,091 vertex handles; measured 157,286 available vertices in the current chunk before draining it. Then the actual `getAvailTransientVertexBuffer(1, layout)==0` assertion passed for the exact matching layout, followed by refusal before drawing. This does not mean zero VRAM. Invalid active published pose and exhausted budget are refused before drawing, exact restored raster verified.
- Legacy same-frame rank interior changes 1,360 / 1,216 / 1,116 with outside/oracle/alpha differences zero. All three nearest-owner reveal positives, other actor bangs, world and Door blockers unchanged. Legacy actual pair and owned pair stereo, occluder depth, old window ownership, tagged compatibility, Eye overlay, pass order and same-frame stereo controls pass.

No signed three-character Project, active-morph trio stereo, final composed runtime presentation, artist/product approval, hardware performance or broad-suite claim. The diagnostic is exclusive caller-owned mono rendering. The transitive shipping Player was freshly linked via room dependency and not executed; forbidden editor/authoring symbol boundary passed. 13 actual output hashes include nine named build outputs, three auxiliary outputs and that Player.

## Exact actual artifact hashes

| Artifact | SHA-256 |
|---|---|
| `_deps/bgfx_cmake-build/cmake/bgfx/shaderc` | `bba91cee93e6ca3bc3bb33648d859d604f46bd66688416c90a1593419b0938cb` |
| `fate_native_character_render_test` | `acebe3eb122c18b07dff39a0e35f3e563c1c727d70482a7e737bd8aac6a87e1f` |
| `fate_native_eye_overlay_order_render_test` | `0aa2ef26ebaed66cddeb54d55c8a64d1bfce8cc42f4cfcd4e14a4d55a1ee7c58` |
| `fate_native_eye_overlay_profile_test` | `cbe0227fb01afa09ec2515bc95913eb35033ab24e7cba7fc97f71ab1d1df90d3` |
| `fate_native_npr_occluder_depth_test` | `7353d753b38fd3ac5522a6c2037504d5da2797035eea3a2c5e3f6b8828ee3b6e` |
| `fate_native_npr_overlay_order_test` | `45ed82207cb70ee7eb97ffe60db05ee3f9b8addc483b51de0e05aadeadc2d70e` |
| `fate_native_npr_pass_schedule_test` | `bfb373adae69a1dd5fca0a9d7d5c6bf4dbbc76dc23e25e07497971ce5ffd4111` |
| `fate_native_player` | `529aef26b4fb6f7579133b5c9b03d0eccbf46ee8f7d2b23347fdb854e7d821bd` |
| `fate_native_room` | `665dfd152a7ac0cf8a60bc1cc894acf500a8cf87bb4906644c6016f7a7da2e28` |
| `fate_native_trio_mono_render_test` | `81e058842e2f1a8f1b45dad6c48981239067d30b4cc31320a4196898e452a63f` |
| `fate_native_window_view_ownership_test` | `2ad1c5c46ab62f3c9248603f96f29a290efdd4933e34306ce9f7e9288db18415` |
| `fate_world_kernel` | `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320` |
| `stage_native_project.py` | `5830282612bafea623d09e5956d42390251fc00dc5e73cba039236cd024c5dd0` |

## Exact actual proof hashes

- Configure receipt: `ba010e10f2639c420c3801f0295a24bbd259fcc084e5840550ca7c3294cf94d4`.
- Configure runner: `03bc18ef25f4659eca3ce679c6c87a526385c4ec6120eac5c43b5a3d65c0c154`.
- Build log: `34b41c332f787e142650c11e4ceb6783ed8c5357df376c2bdcec17c06943b524`.
- CTest log: `d46239206a1d20ccd3295db99274af04c8a12d2125a8b310b8b3ae94c74416e1`.
- JUnit: `37a6068f025055d4561b2edd7d1a355927393666ec0f55dcc0d6ae880abbcf19`.
- Verbose: `3cb61ae93d8f9fc524788f8a584601c0bd6e425966c892a317d800200994f6d9`.
- Final actual phase: `0c8c14a16b00ea42625ca956a9273622cb2c1f2435c16447709a992cc933c11c`.
- Actual guard low-water: build workspace 2,386,472,960, tmp 326,647,808; CTest workspace 2,386,038,784, tmp 447,934,464 bytes. No guard stop.
- Final tracked/worktree status clean, exact fixture/source/output verification and old 205-member/62-required archive representation passed.
- Source-matched CMake target `fate_native_room` and transitive Player were rebuilt through existing dependency graph, not mixed with unselected old executables.

Reproduce with the exact source, existing pinned offline cache, same six fixture keys from the previous trio diagnostic, nine named targets, one build job and exact serial CTest member list. Isolate actual temporary directories in /tmp with explicit TEMP/TMP/TMPDIR, keep both hard storage guards. Preserve final receipt and all old archives.
