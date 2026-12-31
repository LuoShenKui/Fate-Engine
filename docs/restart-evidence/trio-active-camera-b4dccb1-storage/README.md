# Exact b4dccb1 active-camera artifact preservation

Pinned source `b4dccb153661411d2f350a11c181e6a0fcc0ea2e` tree `0d8b73e20fd27f4c7d6c1dcac58cd3193dcb628b`. Actual 11/11 selected diagnostics; existing evidence preserved. 13 actual output hashes include the freshly linked transitive Player, not executed. No original artifact was retired.

Actual exact comparison found six same-name, same-SHA/size/mode references (five in immutable 376 and one in 362). Seven unique outputs (136,402,640 raw bytes) compressed to 51,006,938 bytes. All three complete archive streams decoded, all thirteen members individually freshly restored and checked against original metadata in both temporary and durable representations. Live 13 exact before and after. Only the exact duplicate temporary tar was removed after full verification.

- Plan SHA-256: `e9bee330616f0a43cccba572bc0d6a9e3d86fafcfe39f62fb5a3f9b90da14e58`.
- Actual phase SHA-256: `0c8c14a16b00ea42625ca956a9273622cb2c1f2435c16447709a992cc933c11c`.
- Delta SHA-256: `fcf70787580c22b44889acf2627fe1f6ceb8492e373ecde54a8ad7705c479b25`.
- Manifest SHA-256: `0044b88f61f24cca755d157d73aa8d26fa97e590362ca787423a2a8e03140ce2`.
- Representation SHA-256: `efe0223e39806fbe407b00eec7c21aa7f4d4cbfd5d56670c42a5192212607644`.
- Temporary proof SHA-256: `30a79d94d1aac2bfda93720b3170a2a0bef7800aa94141adba352de44e0c0898`.
- Durable proof SHA-256: `6f563773b432325c1e7ca8b0833ccb7fc9a1ea8b9a003a5feec4c79a1cf28ecc`.
- Workspace before/after 2,385,960,960/2,334,937,088 bytes free; temporary low-water 344,948,736 bytes, exact redundant tar allocation reclaimed 51,007,488 bytes. Both hard guards passed.

Preserve parent archives and manifests, delta, original phase receipt and externally fixed representation SHA. Use the referenced-output verifier for all three streams; restore only into fresh explicit paths, never overwrite. Scope technical storage recovery only, not final art or runtime-product admission.

| Logical artifact | Archive | Bytes | Mode | SHA-256 |
|---|---|---:|---:|---|
| `_deps/bgfx_cmake-build/cmake/bgfx/shaderc` | 376 | 21350672 | 0755 | `bba91cee93e6ca3bc3bb33648d859d604f46bd66688416c90a1593419b0938cb` |
| `fate_native_character_render_test` | b4dcc-delta | 9132992 | 0755 | `acebe3eb122c18b07dff39a0e35f3e563c1c727d70482a7e737bd8aac6a87e1f` |
| `fate_native_eye_overlay_order_render_test` | b4dcc-delta | 6943544 | 0755 | `0aa2ef26ebaed66cddeb54d55c8a64d1bfce8cc42f4cfcd4e14a4d55a1ee7c58` |
| `fate_native_eye_overlay_profile_test` | 376 | 295552 | 0755 | `cbe0227fb01afa09ec2515bc95913eb35033ab24e7cba7fc97f71ab1d1df90d3` |
| `fate_native_npr_occluder_depth_test` | b4dcc-delta | 7066840 | 0755 | `7353d753b38fd3ac5522a6c2037504d5da2797035eea3a2c5e3f6b8828ee3b6e` |
| `fate_native_npr_overlay_order_test` | 376 | 95608 | 0755 | `45ed82207cb70ee7eb97ffe60db05ee3f9b8addc483b51de0e05aadeadc2d70e` |
| `fate_native_npr_pass_schedule_test` | 362 | 16168 | 0755 | `bfb373adae69a1dd5fca0a9d7d5c6bf4dbbc76dc23e25e07497971ce5ffd4111` |
| `fate_native_player` | b4dcc-delta | 47605080 | 0755 | `529aef26b4fb6f7579133b5c9b03d0eccbf46ee8f7d2b23347fdb854e7d821bd` |
| `fate_native_room` | b4dcc-delta | 51709072 | 0755 | `665dfd152a7ac0cf8a60bc1cc894acf500a8cf87bb4906644c6016f7a7da2e28` |
| `fate_native_trio_mono_render_test` | b4dcc-delta | 7001576 | 0755 | `81e058842e2f1a8f1b45dad6c48981239067d30b4cc31320a4196898e452a63f` |
| `fate_native_window_view_ownership_test` | b4dcc-delta | 6943536 | 0755 | `2ad1c5c46ab62f3c9248603f96f29a290efdd4933e34306ce9f7e9288db18415` |
| `fate_world_kernel` | 376 | 835200 | 0755 | `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320` |
| `stage_native_project.py` | 376 | 21377 | 0644 | `5830282612bafea623d09e5956d42390251fc00dc5e73cba039236cd024c5dd0` |

## Parent archive metadata

- 362: archive SHA-256 `84471f9fc44e91fd6eec9860738a891ae18f1390f88a7e36749179153791049f`, manifest SHA-256 `84c7283ca0ac5998cc4b47bf5e72b3a4c74d35f7a4e0a07234e145d75507374f`, size 153,193,211 bytes.
- 376: archive SHA-256 `966904a12060272c301f60377883eb112c18cd848cf27bb832fe7ddceaa3ab0a`, manifest SHA-256 `38fdf718c056c11f05a8a9c59f15c3fe814dc54bd1ea512215fa11f7b237544e`, size 154,989,937 bytes.
