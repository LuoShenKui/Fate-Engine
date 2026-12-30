# Fresh Debian cloud recovery

Use only a new empty workspace on Debian 13 Linux x86-64. The bootstrap clones the exact commit and prepares a workspace-local CMake/Ninja/Rust toolchain and verified Debian snapshot dependencies; it does not alter system packages, publish Git refs, or reset an existing build.

```sh
bash tools/cloud-bootstrap/bootstrap-debian-cloud.sh /path/to/new-empty-workspace EXACT_40_HEX_COMMIT [--with-compat-shino]
```

The optional Shino fixture is compatibility evidence only, not production art. The script was assembled from the actual 2026-12-31 cloud setup. Bash syntax and all 29 downloaded Debian package digests were verified against the actual setup; the combined script has not independently rerun end-to-end, so inspect its first fresh configure result instead of assuming success. It performs configuration, not compilation or acceptance. See [the build receipt](../../docs/npr/reports/native-restart-2026-12-31-build-receipt.md). If an existing workspace survives, do not reset it; use its original build and exact source receipt instead.

The first integrated build initially stopped at SDL DBus headers even though both public and architecture headers existed. The extracted `.pc` file had `/usr` prefixes and required the missing pinned `libsystemd-dev`; an earlier CMake pkg-config cache misleadingly recorded DBUS_FOUND with empty include paths. The pinned package manifest now includes libsystemd-dev, activation explicitly sets `PKG_CONFIG_SYSROOT_DIR` to the extracted private sysroot, and the isolated configure was rerun after clearing only the DBUS pkg-config cache. Actual SDL preprocessing/configure and incremental renderer compilation passed; this does not imply a clean independent fresh bootstrap was rerun.
