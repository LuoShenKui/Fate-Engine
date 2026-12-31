# Exact 6bed8cf diagnostic artifact preservation

Source: `6bed8cfc320badeb35ec772006e46c826c01f6b5`; tree `fa1878f565b43032886e6c8162b1bb28dededfc1`.

Actual 11/11 selected technical diagnostics passed. The original phase contains 12 artifact hashes; the supplemental preservation receipt adds the actually linked transitive Player (not executed). All 13 live outputs were retained and verified after copying. No original artifact was retired.

The verified plan used exact same-name, SHA-256, size and mode references for six members in independent immutable archives: five in the 376 archive and one in the 362 archive. Seven unique members (136,321,848 raw bytes) compressed to 50,969,383 bytes. Actual all three complete archive streams were decoded; every member was independently restored one at a time from temporary and durable archive representations and rehashed. Both embedded manifests and all metadata verified. The exact redundant temporary delta tar was removed only after matching the durable verified copy.

- Plan SHA-256: `e86a09f4eeacffebe161caf2c78a570d8d22cb3a35d939ddf157c06c2ec9fd52`
- Raw actual phase SHA-256: `29462c5844d2cc57657b404ff06e26ce36ff6c9c3a8233a20fccb4742ff929d6`
- Supplemental actual artifact receipt SHA-256: `51338e42648862d33a675aab6ce117b755763e68c955ab2569a1508e0104dadb`
- New archive SHA-256: `b6419f9ce9d6cb5388182cffd5f9a25062f82fcb61525ab211b3d383abca1d80`
- Manifest SHA-256: `cacdcd057b597b04801ebf46281a10f29f267c427c18c8e8f88bf0d87c9e28ae`
- Representation SHA-256: `607419318620c8a92402c48311f76ed6061e2bd3bd91cf1d40f4c5c10a5b0ffb`
- Temporary proof SHA-256: `91d74751078d04ce0bc0d36622eb4b3fe337f9a8d00dbc7c769146002b58977a`
- Durable full verification receipt SHA-256: `10000955d7e24237b9b81445d43c683568bc85ddf433b2676de2e79191231646`
- Actual workspace before/after: 2,484,068,352/2,433,081,344 bytes free; tmp low-water 346,304,512 bytes; duplicate temporary tar allocation reclaimed 50,970,624 bytes. Both guards retained.

Preserve both parent archives and manifests, this delta and the original supplemental receipt. Use the exact externally pinned representation SHA and the reference verification helper; restore to a fresh path only. Technical storage recovery is not artistic, full runtime, physical hardware or product admission.

| Logical executable/artifact | Archive | Bytes | Mode | SHA-256 |
|---|---|---:|---:|---|
| `_deps/bgfx_cmake-build/cmake/bgfx/shaderc` | 376 | 21350672 | 0755 | `bba91cee93e6ca3bc3bb33648d859d604f46bd66688416c90a1593419b0938cb` |
| `fate_native_character_render_test` | 6bed-delta | 9123256 | 0755 | `6985ea66c3ea6b66c9cd563d51cae3bae1530a2aac25ea7d23f44263325a63e1` |
| `fate_native_eye_overlay_order_render_test` | 6bed-delta | 6933808 | 0755 | `5b34fd71bd77f49b5226c92bbb72e27f50d8695a0d08c9ac3339916f70e588ed` |
| `fate_native_eye_overlay_profile_test` | 376 | 295552 | 0755 | `cbe0227fb01afa09ec2515bc95913eb35033ab24e7cba7fc97f71ab1d1df90d3` |
| `fate_native_npr_occluder_depth_test` | 6bed-delta | 7057112 | 0755 | `1da7541b12438243d5c234ce9aa187fc3acf0ca5c1416e3dccfbc84dcb85eca7` |
| `fate_native_npr_overlay_order_test` | 376 | 95608 | 0755 | `45ed82207cb70ee7eb97ffe60db05ee3f9b8addc483b51de0e05aadeadc2d70e` |
| `fate_native_npr_pass_schedule_test` | 362 | 16168 | 0755 | `bfb373adae69a1dd5fca0a9d7d5c6bf4dbbc76dc23e25e07497971ce5ffd4111` |
| `fate_native_player` | 6bed-delta | 47595352 | 0755 | `f57be3737c2934d294aeb6893693421ec64ec50505114ee294871ff6ddc49c5a` |
| `fate_native_room` | 6bed-delta | 51699344 | 0755 | `74dfeb480932dc3a0334343f68274422f3af3cc77d4d23f98b4fd5242f4cf69b` |
| `fate_native_trio_mono_render_test` | 6bed-delta | 6979168 | 0755 | `259dde3496ac1a85cfdf28f47ee12c030077df8b3c85302db51fbb6da98ade49` |
| `fate_native_window_view_ownership_test` | 6bed-delta | 6933808 | 0755 | `5db1e6ba7ee30e205ab7f1bf7db1131e65f93cc403f926cb22e592af44d48004` |
| `fate_world_kernel` | 376 | 835200 | 0755 | `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320` |
| `stage_native_project.py` | 376 | 21377 | 0644 | `5830282612bafea623d09e5956d42390251fc00dc5e73cba039236cd024c5dd0` |

## Parent archive metadata

- 362: archive SHA-256 `84471f9fc44e91fd6eec9860738a891ae18f1390f88a7e36749179153791049f`, manifest SHA-256 `84c7283ca0ac5998cc4b47bf5e72b3a4c74d35f7a4e0a07234e145d75507374f`, size 153,193,211 bytes.
- 376: archive SHA-256 `966904a12060272c301f60377883eb112c18cd848cf27bb832fe7ddceaa3ab0a`, manifest SHA-256 `38fdf718c056c11f05a8a9c59f15c3fe814dc54bd1ea512215fa11f7b237544e`, size 154,989,937 bytes.

The tracked source was exact at actual completion, with one generated untracked Python bytecode cache (15,861 bytes). The explicitly authorized sole cache removal verified SHA-256 `5ac5dc6ea36524dd9139890472799afa250a8644538850e41f0c02b64317c631`, mode 0644, nlink1, with the exact tracked source preserved (SHA-256 `557c1431780179339df4c86184ac9deeaa17f178a989abbbe77beafa9d9d69c7`). Post-removal status was clean; no other cache/source/log touched. The actual original phase receipt retains that untracked-cache caveat. Cleanup receipt SHA-256: `fcb36ea828ed3fa8651d8ec2d5a6672d4fc15d865488a5e48370a6ccc96eb2b8`.

The additional transitive Player was freshly linked solely by the room target dependency, not selected or executed. Actual supplementary verification found zero forbidden editor/authoring symbols. Its full exact hash, size and mode are in the table above.
