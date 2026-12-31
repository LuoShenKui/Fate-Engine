# Historical immutable archive space recovery (actual)

This is a storage operation, not a new engine build, test pass, or art approval. The exact live native source/build remains 293 (`79bc3e47279ad64ae5d3f86f521524516006ff4f`, tree `1f4b8eb760cd9299218a04947627e6ecbef5f3a7`). Before and after, all 62 recorded live artifact SHA-256 values matched. The existing actual 85/85 CTest result is unchanged.

## Actual operation and verification

* The historical archive manifests listed 4,623 checked regular files. Read-only preflight found 458 groups of byte-exact SHA-256 and size duplicates occupying distinct inodes; mode, owner, group, and filesystem identity agreed. Every inode link was accounted for within the historical archive manifest set. All 3,343 replaced pathnames were on single-link duplicate inodes. Canonical copies and all original pathnames were retained; existing hardlinks were not counted again.
* No writable archive descriptor was observed before or after. Each replacement used a temporary hardlink to the canonical inode in the destination's own directory, verified the content and inode, and atomically replaced only the redundant identical pathname. No unique content was removed. No live build, source checkout, private source input, or raw visual/test evidence was modified.
* The operation exited zero. All 4,623 historical manifest entries and all 62 pinned live artifact hashes were verified both before and after. There were no mismatches.
* Historical archives are immutable: treat **every archived filename as read-only**, because identical historical files may now share one inode. Any subsequent inspection/build that needs writes must first copy the relevant source or artifact into a separate mutable location, not modify an archive via a hardlink.

| Storage measurement | Bytes |
|---|---:|
| Estimated duplicate allocated space | 83,578,880 |
| Free immediately before operation | 2,092,040,192 |
| Free immediately after operation | 2,175,586,304 |
| Observed increase | 83,546,112 |
| Free after saving the detailed local receipt | 2,174,574,592 |
| Safety floor | 2,147,483,648 |
| Post-receipt margin | 27,090,944 |

The verified remaining margin is sufficient only for bounded small operations, not another integrated build or a duplicate archive. Large live dependency caches and unique historical artifacts were not reclaimed. A substantial future build requires additional capacity or a separately planned, reproducible environment recovery.

## Evidence bindings (SHA-256)

The detailed local receipts include paths and are intentionally not published; their digests bind this sanitized report to the actual operation. They are not a substitute for backing up unique private assets.

| Evidence | SHA-256 |
|---|---|
| Read-only deterministic hardlink dry-run plan | `155eb91a25a1974a7989c33fe71ab536e7d6cf5104dbe447ed03e0982aecfdd3` |
| Actual complete local change-list receipt | `3b7a7ed20e0e83bf3232d37ff98978a3589d79bc8a1b33c7081f9467e0eb5f23` |
| Current exact 293 raw integrated receipt | `2634d35b63984f73750c10b002622e92e40b7d8ad7c5b91833b2e64ff350060b` |
| Current exact 293 sanitized technical receipt | `70fd09540a7c16410a9af21c22cb8d0fbbd3774d3637151f2f4e2f6393e549f8` |
| Current native editor executable | `1f21bc27bd7efb658188cfe396e0e904be8047dae47e9dddb232b20c6c076366` |
| Current shipping player executable | `565c005a256f02fb6c66e96909083f76ec625dad8bab1497a907c5887f11cf46` |

Reproducibility continues to use the existing committed cloud bootstrap package locks, dependency source pins, and integrated runner. The storage change introduces no new source, runtime semantics, acceptance criteria, or master publication.
