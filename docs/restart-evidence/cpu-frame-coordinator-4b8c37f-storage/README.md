# Exact 4b8c37f CPU coordinator artifact preservation

Source `4b8c37f63eb524f736f6b266413651ccc6ad526e`, tree `c45922413e77ba8fee31602019219da5c3a5e436`. Actual 13 selected CPU tests pass; nine named build outputs plus coordinator static library and Rust kernel (11 actual outputs). Original source and evidence are immutable.

## Exact immutable archive

Nine unique entries (287,095,092 raw bytes) compressed losslessly to 98,948,145 bytes. Two exact same-name, mode, size and SHA references from historical immutable 376 (kernel) and b0af (motion registry). Full three streams and every individual fresh restore verified both temporary and durable. The previous activerender13 artifacts were preserved unchanged.

- Plan SHA-256: `0934b274c0712bca97ce96f3907103cca12335177f182582605a984b2785b7d4`.
- Actual phase SHA-256: `89206849502c3915302918c882fb11e6e8d9c348303e0bfb4b5f3b8d00f7c873`.
- Archive SHA-256: `3fbfdc8f8418e7ddb28c7e7aa6f479771d2446c7cac15345ff06abfaa1e7fbdd`.
- Manifest SHA-256: `aa6c22efac818672b3e9d5d204255eb72bc9b98bb8d209f4db2b37c0d9a93a66`.
- Representation SHA-256: `f0f17704dc871d1f8fa984e9048de4dc2d6f87a773f4b834f46ec3c94510214f`.
- Temporary proof: `717d4cd95ff1018b9538155fe91b75a65bc55a2ec2be42b4486e4e24f8956203`.
- Durable receipt: `8faa096df911f52bc194532ff395ab1505b8294983d6eff3d261aacfa608ddb6`.
- Workspace before/after durable copy 2,370,822,144/2,271,854,592 bytes free; tmp low 308,240,384. Exact duplicate temporary tar only removed after full durable verification, reclaim 98,951,168 bytes.

| Actual output | Archive | Bytes | Mode | SHA-256 |
|---|---|---:|---:|---|
| `fate_native_actor_frame_inputs_test` | 4b8c-delta | 33326272 | 0755 | `fef30ba57ed46baf275e8e8e34d14db6703a88219ce73cb412ab29748f54a43d` |
| `fate_native_actor_motion_registry_test` | b0af | 290672 | 0755 | `567ef352581fa5f8de8d8a38616aa15c994d24ed11055728b287b692d9fb6378` |
| `fate_native_character_pair_physics_test` | 4b8c-delta | 33091704 | 0755 | `9d7bab8a1212f970bea3514f33d5e991bd6999a875013ce6e601973a14bd807f` |
| `fate_native_multi_actor_cpu_registry_test` | 4b8c-delta | 38781016 | 0755 | `cc9014a33fc3112285b94831962c4c940afd2ae68eda6b3968e9f24474ec61d3` |
| `fate_native_multi_navigator_test` | 4b8c-delta | 33094280 | 0755 | `6cc3bd449dbb5fe9a09f026450a7b73b53252d0ece0e4603152d7e7faefd09d1` |
| `fate_native_navigator_owner_test` | 4b8c-delta | 33066864 | 0755 | `4a31520f35475388d2afc8f9db2fb9e1261c30cfde936233aea2056e585266bf` |
| `fate_native_original_physical_cloth_project_test` | 4b8c-delta | 38609520 | 0755 | `881869f107db3006817f0c41223d57fbbf5f4c7f518254df283fd9a1c45adaa5` |
| `fate_native_player_camera_test` | 4b8c-delta | 37057528 | 0755 | `d837e85f0ca14f7340667e5a11d68c58d9e4e9b9f401b95acb1811bca03a823e` |
| `fate_native_trigger_zone_test` | 4b8c-delta | 39966912 | 0755 | `04f6709ffbad52d6f330a0da407c5f3870c8aa0e660a32bc8798e2fc59d643d3` |
| `fate_world_kernel` | 376 | 835200 | 0755 | `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320` |
| `libfate_native_actor_cpu_coordinator.a` | 4b8c-delta | 100996 | 0644 | `6933d047b8fd53022d130c6a739f097574cb8c47f7247c9ab2429dedfbbdfa50` |

## Authorized duplicate generated-cache cleanup

Four generated Shino stage `actor.vrm` copies verified exact canonical pinned SHA `1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5`, nlink1, size/mode/inode/mtime. Canonical pinned asset retained; exact existing CMake COPYONLY generates these on demand. Only those four duplicates removed. All other190 stage entries full metadata/hash manifest unchanged; current11/previous13 direct artifacts and source exact. User assets/logs/source/toolchain or original fixture not removed.

- Exact stage audit SHA-256 `cd08ebdc456b196ef0f5b5a755e310023db0d1648d1daf297b99d8056968c4a6`.
- Canonical sorted path digest `f45dc7fa0ea9b15457cb258d1813d2b6f9d579881a28183863825f9c621bed89`.
- Other190 stage manifest `0650d44ce3478fdfa042576814336e3fe7c92952893698301f1b94afebd47d1a`.
- Actual stage cleanup receipt `97e5b81f48961a7ebdf2a14483a740f6b7c49254d20e2a4f1b5514886d6ed507`.
- Actual reclaimed 60,309,504 bytes.

Only after durable full proof and independent review plus explicit authorization, three duplicate generated CPU executable caches retired from live build: multi navigator, navigator owner and player camera. Pre exact inode/mtime/nlink1/mode/size/SHA matched immutable durable representation and actual prior fresh proof. All other current8 live outputs, previous active13, all other18 generated test executables, original canonical source and stage190 unchanged. Full logical11 independent stream and original old293 complete205/required62 verified pre and post; three actual fresh restorations exact individually after retirement. No unique bytes lost; preserve archive and recovery procedure.

- Exact CPU audit `3f95ce5e9381ed8a2b8fa2b949993ab594eaa63dde1402ad081e7d5bce7b7e14`.
- Canonical sorted names digest `ab097ddbbe60f931afae6f6e884e45687b38644d588fc68b7fd1b81a4e77559b`.
- Actual post-retirement receipt `267c957368b9170b4b5032aefa74eac2f8e6f0dc510585cd91903939cf6838ac`.
- Raw 103,218,672, actual reclaimed 103,227,392 bytes, workspace after 2,375,069,696, temporary low-water 410,091,520. Both safety guards respected.

The reference archive verifier takes externally fixed representation SHA and all three source archives/manifests; restore only into explicit fresh paths, no overwrite. Never mix recovered stale ABI artifacts into changed builds; recreate selected source-matched generated executables via CMake when needed. Technical recoverability only, no product/art admission.
