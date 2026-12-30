# Fresh Debian cloud recovery

Use only a new empty workspace on Debian 13 Linux x86-64. The bootstrap clones the exact commit and prepares a workspace-local CMake/Ninja/Rust toolchain and verified Debian snapshot dependencies; it does not alter system packages, publish Git refs, or reset an existing build.

```sh
bash tools/cloud-bootstrap/bootstrap-debian-cloud.sh /path/to/new-empty-workspace EXACT_40_HEX_COMMIT [--with-compat-shino]
```

The optional Shino fixture is compatibility evidence only, not production art. The script was assembled from the actual 2026-12-31 cloud setup. Bash syntax and all 29 downloaded Debian package digests were verified against the actual setup; the combined script has not independently rerun end-to-end, so inspect its first fresh configure result instead of assuming success. It performs configuration, not compilation or acceptance. See [the build receipt](../../docs/npr/reports/native-restart-2026-12-31-build-receipt.md). If an existing workspace survives, do not reset it; use its original build and exact source receipt instead.
