# Exact 357 output preservation (actual compressed archive)

The actual 357 selected integration produced 65 hashed output files from source `7a447ff1e1bea70bb8dd244b549a9a5d5f18c096`, tree `6bd7ded733b1cdcb07fb3cd7dea07dcc1c4d2b5a`; 89/89 selected CTests passed. The full 65 outputs were independently compressed and verified, then copied to a new immutable workspace archive. This is storage preservation only, not another native test, runtime restore test or visual approval.

The single-thread, low-priority streaming tar+Zstandard operation preserved each relative member path, exact permission mode, byte length and SHA-256, plus an embedded manifest. All 65 members were independently streamed/decompressed and checked twice: at the temporary creation location and after the independent workspace copy. No output was extracted over any build or checkout. The old 293 archived 62 outputs and all 65 live 357 outputs were rehashed unchanged. The temporary verified compressed backup was retained pending confirmation; no source files, private input fixtures or raw visual/test evidence were included in the artifact archive or deleted.

| Measurement | Bytes |
|---|---:|
| 65 original logical output bytes | 764,818,736 |
| Compressed archive logical bytes | 263,008,796 |
| Compressed archive allocated bytes | 263,012,352 |
| Actual workspace free before archive copy | 2,756,026,368 |
| Actual free after archive and receipt | 2,492,985,344 |
| Safety floor | 2,147,483,648 |
| Actual remaining safety margin | 345,501,696 |

The entire exact output set is now preserved with approximately 501.8 MB less allocated storage than its uncompressed form. No new source pin or build was started during this archive operation.

## Recovery contract

Treat the compressed archive and its manifest as immutable. Verify the compressed file and external manifest SHA-256, then stream-decode to verify each member name, mode, length and SHA-256 (already actually completed here). For a future restore, extract only into a fresh empty location with enough disk above the safety floor; never overwrite a build, checkout or earlier archive. Verify the embedded and external manifests agree, every extracted path remains within the new directory, is a regular non-symlink file, and all 65 modes, lengths and SHA-256 values match. Runtime execution requires the separately preserved exact authorized fixture and toolchain conditions. Full extraction and execution from this archive were not performed in this storage phase.

| Evidence | SHA-256 |
|---|---|
| Exact compressed archive | `7eacbcfcfd3f5c16dcc6fc0e3bd1d8f1ef796126b97b3352d18d271b13a6c9dd` |
| External and embedded member manifest | `b839f72a7714c48d3bc1a5e72d2d5df2fb932016b410fa8bf985b208fbcc3afe` |
| Initial actual compression proof | `07efcfc44dd1dc7933adfb1e88edff866d9fa331697e23abc2f97d4124ea4381` |
| Actual workspace copy and stream verification receipt | `ff19512ee889bcc34ddbb01f7f67f0655735541abf4c92568b927268c3bbd269` |
| Recovery instructions | `52712d4c16f68b9c5a6f625e3985a9f7aa66d4ed59bb8aef87401f2c70dfc8c5` |
| Exact source actual 89-test phase receipt | `a773bb527ad923cf272bbdc038f4ca8591fc96b08485b9fcd30457cc2fe2eb06` |

The report contains hashes and aggregate storage measurements only, not archive bytes, private paths or raw assets. A future incremental build must preserve this archive and the earlier test evidence rather than treating disk recovery as a new acceptance result.
