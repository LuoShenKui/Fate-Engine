# Failed369 exact output preservation (actual)

This immutable archive preserves all 26 actual hashed output files from `8d22b98c38d47968c4e0aae6d289a06f7ba4d9a8`, tree `be9f1387e933aef30ba3436e05290c1ed877614e`. The build succeeded, but the selected CTest gate actually failed (43/44). Storage preservation does not convert that failure into a pass or claim a restored runtime test.

The single-thread streaming tar+Zstandard compression and subsequent independent workspace copy were both fully stream-decoded. All 26 member paths, permission modes, exact byte lengths and SHA-256 values matched, including the embedded manifest. All 26 live outputs and the earlier 293, 357, and 362 artifact archive hashes remained unchanged; the original actual failure log and receipt were retained separately. No live hardlinks, extraction, prior archive deletion, source change or repin. The independently verified temporary compressed backup was retained pending confirmation.

| Measurement | Bytes |
|---|---:|
| Original 26 logical output bytes | 345,989,577 |
| Compressed archive logical bytes | 120,964,154 |
| Compressed archive allocated bytes | 120,967,168 |
| Free before workspace copy | 2,474,926,080 |
| Free after archive and receipt | 2,353,934,336 |
| Safety floor | 2,147,483,648 |
| Remaining safety margin | 206,450,688 |

Restore only into a new empty location with enough disk above the safety floor. Verify compressed SHA and external member manifest, then extract into that fresh location and reverify every member path, mode, length and SHA-256 against the manifest; never overwrite any existing build or archive. No full restore extraction or runtime execution was undertaken in this maintenance phase.

| Evidence | SHA-256 |
|---|---|
| Full compressed failed369 archive | `6976d82b6f6ac8c67dd2df9d08088a2e3a5dab7c59d198d1647fe2a26c1b776a` |
| Embedded/external exact 26-member manifest | `690a2bdfef24d26f30179173dbd4d5b333ae0908a11ed3e7fdfdcd571cf1e0ae` |
| Off-workspace actual compression proof | `d53a0a34698dc856877a5fa91f5915f7e7cb3f0676f84f4250aa07879e9536ba` |
| Workspace copy and stream verification receipt | `8e68619fc81430a194622f6df93841ecef8ae7b1ebcf312591fd5d4e35cdd21a` |
| Recovery instructions | `74bd9fb2698172c59aa672dfc85caca8338592d09d93ad6a34cc1cdea715e6c8` |
| Original actual failed369 phase receipt | `51dee2ed2a96500c7cdf895303b472ce8b527f4f7993beffa52eb0b43dbe9ee0` |

No private files or raw assets accompany this sanitized report. The failed pin remains historically immutable and independent of any future corrected fixture run.
