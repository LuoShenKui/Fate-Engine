# Isolated precision diagnostic evidence and lossless build Git maintenance

Scope: exact isolated 8e0fa7d precision-only actual phase. No source edits, no master/root-checkout changes, no new build. Diagnostic pass preserves the legacy production numerical failure; no product or art claim.

## Durable precision evidence

Four actual native outputs, six generated fixture files, four actual execution logs and one source-bound phase receipt, 15 members total. Actual independently verified full stream and fresh individual restore with exact size, mode and SHA-256. Originals and temporary proof retained.

- Archive bytes: 434327; SHA-256 `d07522169a0876c78c24eb5a6c17e6997509035c86aab9325b99029ada2bbf75`
- Manifest SHA-256 `042b6e2a6bcd0dec9ac46f24773ca573dc8acff6bb719e9f21a298a424528d2a`
- Source receipt SHA-256 `273424211cb2d3dc04800b9e5e52023bb7627679402827990b7e8dee7d1a06c3`
- Actual temp proof SHA-256 `0f283841454df11846c85a4953dd5c0f5f02570cb017360b1fd51f980892f412`
- Actual durable receipt SHA-256 `9ac1e47c0a5dffd9d3594e929ad5132c18736ec98b872a74aa3628ca946573e8`
- Workspace before/after durable copy: 2237845504 / 2237394944 bytes.

Restore only into a fresh explicit location from the verified archive; retain the immutable original manifest.

## Actual isolated checkout Git preservation

Read-only audit found four recent fetch packs repeating 2,309 old object IDs each, while the complete object union extended the prior 5,204 by only 48 objects (763,354 uncompressed bytes). Five old packs had 86,581,248 allocated bytes (pack/index/reverse-index members). The full union includes unreachable objects and both previously dangling commits. Fresh strict bare mirror and build checkout both passed full fsck; no ancestry was fabricated.

- Full 5,252 object sorted OID/type/size stream SHA-256 `daee70bca2900eebe1df0af9475fb91f19c12208f5c99e2b0d98ad8bd163f0b1`
- Complete reachable/reflog parent ancestry SHA-256 `ce0b13706e015b64fe188b17942edcc8a1cd0a02d51389f6192ae53516fb044d`
- Before/after refs, reflogs, index, shallow metadata and tracked worktree snapshot SHA-256 (equal) `5815d880d7c4ad65bc16a69295ebd60d911a123f8814fb2ef15704c7cebb7334`
- Full pack bytes 24875293; SHA-256 `ffaf0f426c0710631f7f64d09fca22d24169462c9d6c16a6aec5c3a4d8b81199`
- Index SHA-256 `3d00eba2de9e048c8ac56965b98efe15ec2010cbe8e9020cba7e756e0068c3e3`; reverse index SHA-256 `ecdf07e1de6e64c35c5f5547580b98dadaddc0bf173d9a1d89eadf7b6cb84577`
- Isolated full proof SHA-256 `872a7f759e2a8a39f263b2d8915c81bcfe2cd5888769f14d7670e1059c3893a8`
- Actual pre-expire allocation proof SHA-256 `2cdb199c58e14f15c1644ba32168fed67b93ab0013d2b46775220b53906cb625`
- Post-expire fsck SHA-256 `9f87215d7b5f95035d636f18d9f999f1418ee6b65a25058cf20ee14a4a46dc69`
- Actual authorized maintenance receipt SHA-256 `34ba1b5dec0b3b12369e0b73d6819760cecdd4281b3c7a0286e4a09f7ec96df2`

After independent approval and exclusion of active writers, standard Git index-pack imported the exact full verified pack. Standard MIDX write with preferred full pack and no bitmap was verified; every one of all 5,252 OIDs was proved allocated to the new pack before standard MIDX expire. Only five redundant old packs expired by Git; full MIDX verify, strict object union, source metadata, fsck, ancestry and native artifact hashes reverified afterward. Isolated full recovery pack retained. No manual removal, prune, gc, source or user asset deletion. All tracked files and prior/current actual native output hashes unchanged.

Observed workspace before 2237325312, minimum 2212265984, after 2298847232; reclaimed 61521920 bytes. Observed temporary-space minimum 295485440 bytes. Both workspace 2 GiB and temporary 128 MiB hard floors remained intact. No broad subsequent build authorized by storage recovery alone.
