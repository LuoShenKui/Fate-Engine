# Immutable 293 archive: verified segmented representation, segment 01 actual

This is controlled immutable storage maintenance, not a new engine build, test, source repin, or art approval. The original 293 archive manifest remains byte-identical and authoritative for all 205 members (all 62 pinned output hashes, 15 ABI libraries, and 128 tracked ABI/config source paths). All historical raw evidence, live compiled outputs, retained runtime executables, libraries and headers remain unchanged.

## Verification and representation

An independent full205 compressed proof (265,164,503 bytes, plus exact original metadata records and embedded representation manifest) was streamed and each original member path, mode, size and SHA-256 verified. No full archive copy or bulk retirement was performed. The workspace safety floor required independently verified smaller segments.

The new generic `tools/cloud-bootstrap/verify_segmented_archive.py` checks the authoritative original SHA manifest, exact direct/segment member membership, original digest binding, segment size/hash, each regular member mode/size/hash, and safely rejects duplicate, missing, extra, malformed or escaping paths. Explicit restore verifies before writing, creates only a fresh non-symlink destination outside the original archive, and will not overwrite existing files. Actual 12 synthetic tests passed, including direct/hybrid validation, restore bytes/modes, missing/extra/digest/mode/path refusal, duplicate JSON and symlink refusal. The generic helper independently verified the full205 compressed proof, the mixed205 segment candidate and its required prior62 artifact subset; an altered required digest was refused. The selected CTest helper now optionally accepts an explicit archive representation for previous artifact verification while its legacy direct-directory behavior is unchanged. The segmented verification source and tests do not implicitly retire or overwrite any files.

The first exact segment contains **only** three old293 test executables, each a historical single-link physical copy with separately verified durable compressed bytes. The independent workspace copy of the segment and representation verified all205 before retirement. A fresh actual restore into separate temporary scratch reproduced all three exact SHA-256, mode and length, and existing destination overwrite was refused. No native executable was run. Runtime, QA and NPR consumers confirmed no direct dependency on the three named old test paths; future rerun requires explicit fresh restore. Retained local old room/player/kernel/shaderc, all ABI libraries, headers/config sources and all existing shared-link files are unchanged.

## Actual authorized retirement and post-verification

Only the three verified redundant physical originals were retired, each rechecked immediately before removal for exact path, SHA-256, mode, size, single-link inode and no open descriptor. The verified compressed representation now supplies those three authoritative members; **202 direct paths remain**. The original SHA manifest is unchanged, and full mixed205 + required62 verification passed after retirement. A second actual fresh restore from the durable compressed segment, with the three original paths absent, independently reproduced their exact bytes/modes. All other original members, older compressed 357/362/369 archive hashes and live prior-compiled26 hashes still match.

| Retired original test output (compressed preserved) | Bytes | SHA-256 |
|---|---:|---|
| `fate_native_editor_workspace_test` | 43,675,624 | `339cd1fa1cc19ef77c8bf8061daff5010a1dda13bff8a02d529a88feebc00ceb` |
| `fate_native_motion_audition_ui_test` | 43,590,832 | `8e017262a58a9e39d756fbdea8803c3b442760b1fc65359551165ec4f3f3feea` |
| `fate_native_primary_character_revision_ui_test` | 43,564,792 | `2798b3454cfc2467d2edc1135845cd21c0b284c4fdbfa9c97dbe01d648eae869` |

All three mode 0755. Compressed segment logical size 47,484,757 bytes (47,484,928 allocated); actual physical retirement reclaimed 130,846,720 allocated bytes. Net segment space saving approximately 83,361,792 bytes. Actual post-retirement workspace free 2,420,097,024 bytes, safety floor 2,147,483,648, margin 272,613,376. No other direct paths were retired. Temporary independent backups and restore proof receipts are retained. After additional explicit authorization, only the disposable post-retirement fresh restore copy was itself reverified and removed; the independent durable segment remains exact, reclaiming another 130,834,432 bytes of temporary filesystem space.

## Recovery contract

Verify with `python3 verify_segmented_archive.py verify <original archive dir> --representation <exact representation JSON>`; ordinary SHA manifest checks alone on a hybrid archive no longer resolve the three retired physical paths. For a desired archived executable use `python3 verify_segmented_archive.py restore <original archive dir> --representation <exact representation JSON> <new fresh explicit destination> <member names>`. Do not restore over the original archive or any existing directory. The restore is a byte-exact file recovery, not a new runtime acceptance test. Use the prior source, fixture and toolchain receipts for any future runtime rerun.

| Evidence | SHA-256 |
|---|---|
| Original 205-member manifest | `0f9a33835ce412963240580e8f62daa92c7442d113ec38cba7608c36c10121ce` |
| Prior independent full205 compressed proof archive | `a6f9d2f0648cc5a68f9471325868779730c412d16d84f1ea4c4c886f152c939d` |
| Full205 actual compression proof receipt | `46c72ed841a76100b8eea60e577b60f8e74ba45786cc4a93f1082a407091e4c2` |
| Actual generic helper source | `39a2a3ae3201b6059515ff020d911c9f9e6c58e158581e149aafa5ea48718b8e` |
| Actual 12-test log | `f53b95461e9b0480d0d421209d09923ec2125f38dc9504f823745bce712cdaf8` |
| Segment 01 compressed bytes | `39aba5fc22f2fe374b237174c7397fc6c482cd454e11d06015040dd437c554cf` |
| Hybrid full205 representation | `c066124388eb817a65753518488ad6c870db82db74a467ad87f82898fdd387da` |
| Independent segment proof | `a83283328aaecde9ab17c4afa4841c9bba3d233101c6a84ba1f2862ad26d1d08` |
| Durable workspace segment copy and actual restore receipt | `750ae8cb7b957bdeff5bf07f8d4861b0de1cd3143e47d2b542dbc2db63c799d1` |
| Actual authorized three-copy retirement/post-restore receipt | `1702daed4a31bea2ab16418fa58b046fb6868ebdb7621f0ae7b91e254718b0d3` |
| Redundant temporary copies cleanup receipt (357/362/369 exact independent workspace archives retained) | `76ed20ea85812a1d29711c7ead04287d268a2f2a78a5de29d1b6fe4e90964768` |
| Verified disposable post-retirement restore cleanup receipt | `9745650cf2651e4e70c0aa3bae897c4da2cf69a3fb9ea5fdfc415c7e449c1df0` |

No raw private inputs, repository-internal private filesystem paths, or archive bytes are included. No further physical archived paths were retired.
