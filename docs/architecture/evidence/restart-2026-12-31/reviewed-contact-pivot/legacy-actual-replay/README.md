# Actual legacy Ozz matrix differential replay

The old exact b70 signed loader and actual original V03 Move produced
200 real 60Hz pose samples and exact named rig/legacy fixed support
parameters (idle, moving, airborne and stop). The old support source
and new reviewed-cap support source were separately compiled/linked; the
capture used the old loader only, and the replay drivers use support
code only with identical inputs. Each executed 40 12Hz publications
and 54 actual fixed support corrections. All 1,178,000 output bytes
are identical (independent root cmp repeated), before any GPU work.
This is a fixed legacy support regression against actual source Ozz
matrices, not a complete physical/native rendering trace or new gait.

Exact replay.cpp SHA-256 `47b55da22112094d74135d10e0c02423fa79561e3b7a3aa132a2b968ad9aec4c`.
Actual raw build recipe SHA-256 `45b67ccce48f10b0ff84e18c4de93e2f5e53e32c34b24ae4221046239d052d02`,
build log `1e360d003c0602ab9dfa6064448ccfd4ae967c882d55fea8cd106d153a27e2bd`.
The included Python build recipe parameterizes its workspace paths
for re-use; the capture/replay C++ and three passing logs are exact.
The parameterized recipe itself is not claimed to have been executed.
Actual private input matrix SHA-256
`a087ca1c5928c2fc7bb50bda7015b91e430ff59f249a73aa0d0ca27af9bae5bf`.
Both actual output matrix SHA-256
`29da35ec6371d6993050ede547488bc06fd61e200870aa005b0c067ee70f9254`.
No private matrix bytes or asset is included.

Reproduce with authorized original signed Project, exact old archive,
pinned dependency build and final reviewed support objects:

    python3 build.py OLD_ARCHIVE DEPENDENCY_BUILD NEW_SOURCE NEW_SUPPORT_OBJECTS NEW_OUTPUT
    NEW_OUTPUT/capture EXACT_SIGNED_PROJECT NEW_OUTPUT/actual-ozz.bin
    NEW_OUTPUT/old NEW_OUTPUT/actual-ozz.bin NEW_OUTPUT/old-matrices.bin
    NEW_OUTPUT/new NEW_OUTPUT/actual-ozz.bin NEW_OUTPUT/new-matrices.bin
    cmp NEW_OUTPUT/old-matrices.bin NEW_OUTPUT/new-matrices.bin

The independent reviewed-sole trace TU also passed actual syntax checking
with the current editor CMake flags; raw log SHA-256
`6173e7973ab7386cff274a195713bf0f592c5b8889c21d5f4c9cbab48f95664e`.
Full main/session link and actual reviewed trace verification remain pending.
