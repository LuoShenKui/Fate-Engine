# Actual build checkout history recovery and exact 362 archive

This maintenance preserves the precise focused 362 source `70fca4791f2bc3fa553a3a885ca513911c0f27a3`, tree `4501442e6cd88961ffa814cbb2320bd6d72db243`, its 36 actual output files, and older 293/357 archives. No new source checkout, test, asset revision, art acceptance, GC, object pruning, or manual old-pack deletion took place.

## 1. Lossless object compaction and honest history repair

The build checkout had 23 packs occupying 255,676,416 allocated bytes, with 24,018 index references but 4,626 unique packed IDs; the complete loose+packed inventory was 4,655 unique object ID/type/size rows. An independent stdout-only full-object pack (24,249,840 bytes) was indexed, verified and checked by isolated full fsck. Its exact object union and original repository snapshot matched (two refs, nine metadata files and 3,043 tracked worktree paths).

Actual import via `git index-pack --stdin`, independent parsing of the multi-pack index (all 4,655 object rows allocated exclusively to the full pack), `git multi-pack-index verify` and standard `git multi-pack-index expire` preserved all original objects and metadata. The old 23 packs became one, but actual full fsck returned 2: commit `0697fcdb53faa91547700e8070565cff5a337cc4` referred to a missing parent `675f7f0c8be48fc217ed5437d61fbe81a50fae18`. The missing parent was also absent from the exact **pre-compaction** inventory, so this was a pre-existing historical shallow-clone gap, not an object lost during compaction. The failed real fsck evidence was retained; operation paused, not declared green.

The already verified local integration source contained the true parent (tree `de619114b9500e38a6f59aec08e2ace79507abc2`) and its legitimate existing shallow boundary. Its complete tree closure contained 3,139 object IDs of which precisely 11 were absent from the build checkout. A separate isolated trial copied the original refs/reflog/index/shallow metadata and reproduced the actual failed fsck log byte-for-byte; local `git fetch --no-tags --no-write-fetch-head --update-shallow <verified local source> <actual parent>` succeeded, inherited precisely the source's existing parent shallow boundary and imported exactly those 11 missing IDs. Its full fsck exited zero. No manually fabricated shallow record, broader merge, branch change or checkout was used.

The identically scoped actual repair then succeeded, preserving every original 4,655 object row and adding only the actual 11 missing closure rows: exact new union 4,666. Actual complete fsck now exits zero, matching the isolated repaired log exactly. Only the legitimate inherited shallow boundary changed; refs, reflogs, index, tracked worktree, source HEAD/tree and repository status remained exact. All 36 live 362 output hashes, 62 older 293 archived hashes and the compressed 357 archive digest remained exact.

## 2. Exact focused output archive

A single-thread streaming tar+Zstandard archive of all 36 actual output files (432,221,288 original logical bytes) produced 153,193,211 compressed bytes, including the embedded exact member manifest. Both the independent temporary archive and the new workspace archive were streamed/decompressed and each member's relative path, mode, size and SHA-256 verified. The independent copy has no live build hardlinks. A distinct exact source actual receipt is bound to the archive. No file extraction into a build or checkout, or restored executable runtime test, was performed. Recovery requires a new empty directory with adequate disk, verified compressed/manifest SHA-256, extraction with member permissions, then checking every contained regular file path/mode/size/SHA and the embedded manifest. Never overwrite a mutable build or an existing archive. Keep old archives immutable.

| Actual workspace checkpoints | Free bytes |
|---|---:|
| Before compaction (after temporary artifact proof) | 2,456,739,840 |
| After standard compaction, before history repair | 2,687,868,928 |
| Immediately before actual repair | 2,687,508,480 |
| After repaired full fsck | 2,672,910,336 |
| After final compressed archive and receipt | 2,519,683,072 |
| Safety floor | 2,147,483,648 |
| Final guard margin | 372,199,424 |

Observed free-space increase at the compaction checkpoint was 231,129,088 bytes. The repaired history and new compressed archive consume additional storage; final known free space is still above the safety floor. No new build/repin was launched during recovery; temporary independently verified backups remain until explicit release.

## Evidence bindings (SHA-256)

| Evidence | Digest |
|---|---|
| Original 4,655 object union | `2e92b6118540a15c281a406c6f92e61d45ebb10022d357fbdb2141c4b6359086` |
| Immutable full-object pack (Git ID `5527c70e3e6af22222dd2f14ce165fb85ca00c9c`) | `8bbde572c08fe536098cbc073785a529daece68b98c652226972528533d3d6a8` |
| Independent full-object pack proof | `b9e1bc4b6c752335e93b4ce5d27bd1cf4b4cd9e46e5d5c553a4ea6a6e8b2b96a` |
| Original metadata/worktree snapshot | `358b9fd20fc2f4f83bfea7067707247912e8d73bcecb69d17651320dff9a41c3` |
| Actual failed fsck / isolated reproduced failure | `3356aaf0e3aeaf26f3219ab4e5b48332b8a20d40580286b50282efc87290a49c` |
| Verified missing 11-ID list | `d7387ef71ac1f7a722b8583337722a32de10d669b7848423bb09c6cf61ac1627` |
| Isolated actual repair trial receipt | `8d1e7922ac2c74129345af4815c19e39af180e9eb40a433b3d52900c57c29a15` |
| Actual build-checkout repair receipt | `d353a90ed6a18fbe8033db997af397c9df1374e6d13ddc5dfa8c4c3bb3173805` |
| Exact repaired 4,666 object union | `e5add660eb5640ae92356156dc10500f27e995ddf0952cc8b47c784525bf0baa` |
| Repaired isolated and actual full fsck (EXIT 0) | `9f87215d7b5f95035d636f18d9f999f1418ee6b65a25058cf20ee14a4a46dc69` |
| Exact compressed 362 artifact archive | `84471f9fc44e91fd6eec9860738a891ae18f1390f88a7e36749179153791049f` |
| Embedded/external 36-member manifest | `84c7283ca0ac5998cc4b47bf5e72b3a4c74d35f7a4e0a07234e145d75507374f` |
| Temporary compression proof | `2d0e7c8217e0d24e2be634fa5481f2f0214d3d6485008e67a9df9bbecb45a5f0` |
| Actual workspace archive copy verification receipt | `610ab3d15d749b114d801433411915d0d1e1001604463e7ee4cb63883cb339d7` |
| Recovery instructions | `d9da3e373614911ae764cf2108f09d93b0dd808a403244c9549b6be4140abb71` |
| Actual 362 focused integration phase receipt | `f5416c133f513e43dfb6ce414a3feb5c59a839c0d2ae863aa9905f959d95ca61` |

This report carries evidence hashes and public source history identifiers only; no raw Git object data, private paths, assets or raw test images are published.
