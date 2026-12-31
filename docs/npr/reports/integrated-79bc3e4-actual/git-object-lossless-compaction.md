# Lossless Git object storage compaction (actual)

This maintenance changed only the integration repository's object storage, not the source checkout, published branch, engine build, asset bytes, or acceptance state. No GC, object pruning, or manual deletion of old packs was used.

## Actual verification and result

Repeated shallow fetches had accumulated 120 packs: 156,269 index entries represented only 4,758 unique packed object IDs. Each original pack contained a unique object, so directly deleting any whole pack would have been unsafe. The complete union of both loose and packed objects, including unreachable objects, was 6,438 unique `(object ID, type, size)` rows.

The full before-snapshot covered three refs, eleven Git metadata files (including refs/reflogs/index/shallow configuration where present), 3,002 tracked worktree paths and current checkout status. The exact complete object inventory and metadata/worktree snapshot were unchanged at every gate. The Git object storage operation used a separately verified backup pack, retained until final confirmation.

1. Produced an independent full-object pack using `git pack-objects --stdout --threads=1 --window-memory=64m` from the exact inventory, then `git index-pack` on the separate pack. `git verify-pack -v` passed; index IDs equaled the inventory; an isolated bare repository with the same shallow boundaries yielded all 6,438 exact object/type/size rows and full `git fsck` exited zero. The pack size was 25,344,121 bytes.
2. Imported that exact pack with `git index-pack --stdin`, verified bytes and complete inventory, and wrote the multi-pack index using the new pack as the preferred pack. Independent parsing of the multi-pack index OID and offset tables proved all 6,438 object IDs were allocated exclusively to the verified full pack. `git multi-pack-index verify` exited zero.
3. Standard `git multi-pack-index expire` exited zero and retained exactly one full pack. The old loose objects were not pruned. The actual repository's full `git fsck` exited zero. Refs, reflogs, index, shallow boundary, tracked worktree bytes and status, every object ID/type/size, and all 62 pinned 293 build-artifact SHA-256 values were reverified before and after; none differed.

The first separate-destination attempt failed with an expected filesystem cross-device rename error (exit 128), leaving exactly two generated temporary index files (181,336 and 25,804 bytes). Their content digests were recorded, and they were removed only after the successful verified operation established neither was referenced. This did not remove any Git object or unique data. The stdout-only retry avoided cross-device rename.

| Measurement | Bytes |
|---|---:|
| Actual free before import | 1,980,534,784 |
| Actual free after verified compaction | 3,497,906,176 |
| **Observed space recovered** | **1,517,371,392** |
| New full pack | 25,344,121 |

The existing 293 source pin remains `79bc3e47279ad64ae5d3f86f521524516006ff4f` / tree `1f4b8eb760cd9299218a04947627e6ecbef5f3a7`; its actual prior 85/85 CTest result is unchanged. This maintenance is not a new engine test, feature, or art approval. Future build work must still preserve those exact outputs and private evidence, use the pinned dependency cache, and enforce the disk safety floor.

## Evidence bindings (SHA-256)

| Evidence | Digest |
|---|---|
| Full actual compaction receipt | `6a0de6737ad10067cb39f6c2721a28f8cf305f89c660e4cdd4ead4376b5ecef6` |
| Exact all-object inventory | `e40cc13fd248c4488ce2d324bb4e1552d58b7c15d2982493c653c86d32bdd21e` |
| Before/after repository metadata and tracked worktree snapshot | `714a7caebca85a2746d5c1327d703ce67e30c6ff2cf8b2aee353ad3f691615ef` |
| Full object pack (Git pack ID `67f26ddb931e74610e07b7fa07919eac22cb9082`) | `d05baa690fc4e33ee794f6d120f54c5667717d1df739fd77506a4afa71d274ef` |
| Standalone verify-pack log | `19eb38e6892f80c4aa26444f718bed81190c43fef65e9c50ed7bb3c09c678fd9` |
| Isolated full fsck log | `6d8e79fd0f154161b58bccec266bbca3ec02d965f1e1590b3a47f7ea37c6bfba` |
| Verified pre-expire all-object multi-pack allocation index | `74fee56a5fc435698edc9a8032ec78b5038acfa5f825547f89561dd6d18720cc` |
| Actual repository full fsck log | `30b4e5fee5e2100f7be0827487985090fc54704f8a271aa13967ffdc2699cd92` |
| Failed-generated temporary index (181,336 bytes) | `f48034bac55045f2a58b3f6b4c1275fa48363f05947763a01f55df7175d2ed03` |
| Failed-generated temporary reverse index (25,804 bytes) | `607d17ccf1868148fcb4565858206598f9f5d7d3db09cf9447487690abaeeb34` |
| Prior exact 293 raw integrated receipt | `2634d35b63984f73750c10b002622e92e40b7d8ad7c5b91833b2e64ff350060b` |
| Prior exact 293 sanitized technical receipt | `70fd09540a7c16410a9af21c22cb8d0fbbd3774d3637151f2f4e2f6393e549f8` |

No raw Git object content, private filenames, source assets or complete private change inventories are included in this report. Maintain a durable tracked remote branch ref for subsequent incremental fetches rather than repeatedly fetching into an untracked `FETCH_HEAD`.

## Preventing recurrence (actual follow-up)

The prior local remote configuration tracked only `master`; the development branch had repeatedly been fetched into a temporary `FETCH_HEAD` with depth 1. Initialized a durable local remote-tracking branch from the exact previous verified fetched commit, then used non-forced `git fetch --no-tags origin refs/heads/chappie/restart-20261231:refs/remotes/origin/chappie/restart-20261231`. Actual current remote head `8584055ee2a463af5bcbf6ccdf0d24cb0c131c00` and tree `e8bcfb9a916fcdfc3cee6f4ec523cb5780dcd724` matched the local source. This first fetch added one loose object, no new pack. Subsequent development publication independently verifies exact remote branch, parent/root tree, returned blob and new tree SHA, non-forced expected-head update, then fetches again and verifies actual published head/tree. The next two actual checkpoints `bf3b73a3405ade3aed2b2d619696e3a54856bb4f` and `c49499de9ab5d6876d870bda0100f240c8979096` used this method, with no new pack after the first. This preserves the verification standard while avoiding repeated full duplicate packs; the master branch is unchanged.
