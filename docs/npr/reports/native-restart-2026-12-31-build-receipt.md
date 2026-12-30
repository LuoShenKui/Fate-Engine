# Native restart: first verified build/release receipt (2026-12-31)

## Identity and scope

- Clean source candidate: `58f8f8732540f35c676134371349a49ba7753aea`, tree `98135f2d20df1865c68652cb3c7e9ea5671786ed`.
- Original master: `ed61d1ed732c80cf94f0f3c4a102136235870c18`. Existing original native engine retained.
- Cloud Linux x86-64; GCC 14.2.0, CMake 4.5.1, Ninja 1.13.2, Rust/Cargo 1.94.1. No user Mac used. The new build used workspace-local tools and extracted Debian Trixie graphics headers; no machine-wide package changes.
- Native build: Release/Ninja, `FATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON`, no floating dependency updates. Original master CMake configure succeeded, 109 tests registered. Integrated candidate disconnected reconfigure succeeded in 2.5 s, 143 tests registered (not 143 passed). Optional pinned Shino CC0 compatibility fixture SHA-256 `1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5`, pulled from the existing documented mirror. This sample is for compatibility testing only; it is not original character art acceptance or the production base mesh.

## Verified

1. Inherited Native Actions run [52049247302](https://github.com/LuoShenKui/Fate-Engine/actions/runs/52049247302) failed on all three OSes before configure: the CI input guard found `tools/native_motion/test_author_flight_arc.py` and `tools/native_motion/test_retime_swing_phase.py` were omitted by the workflow's push filter. Adding `tools/native_motion/**` to the push and pull request filters fixes the omission. Clean candidate direct unit tests: **5/5** pass (and original master guard reproduced failure). The [Anime NPR ramp run 52049247336](https://github.com/LuoShenKui/Fate-Engine/actions/runs/52049247336) succeeded historically. No new remote workflow success is claimed.
2. `tools/check_dependency_compliance.py --native-only --native-lock native/dependencies.lock.json`: 19 native packages; zero policy violations.
3. Locked Rust world kernel tests: 27 passed; one intentionally ignored soak run separately with `DOOR_SOAK_SECONDS=30` and passed; total 28 successful checks, no failures.
4. Direct candidate Python runs: source-checkpoint suite **6/6**; original DCC GLB preflight **11/11**; workflow input suite **5/5**. These are source/contract checks, not art approval.
5. Native CMake target `fate_native_spring_yaw_wrap_test` built actual `libfate_native_project.a` and linked the test. Archive SHA-256 `4fbcfd933fe01aa9f03c94a8b56610497c4475e94c3a781ea9de63488354c559`; executable SHA-256 `57b178e7b3b14ae4466098d007d875e2b4ee8e6ce3b831d68607eaa196781b87`. `ctest --test-dir build -R 'fate_native_spring_yaw_wrap|fate_native_original_dcc_preflight' --output-on-failure`: **2/2 passed**, no failed or skipped tests.
6. Six additional repository test entrypoints independently compiled and linked against this exact CMake-built core archive and its CMake link-order dependency archives (standalone probe binaries, not six additional CTest results). All exited zero: character identity/face width/eye shape, body fit, signed appearance/iris palette, spring pose trajectories, motion smear logic, sprint ribbon logic.
7. Real Vulkan loader preflight: Mesa 25.0.7 llvmpipe CPU physical device, API 1.4.305, LLVM 19.1.7, `VK_EXT_headless_surface` present. `vulkaninfo --summary` succeeded without DISPLAY. This only proves the software Vulkan device is available, **not** that Fate rendered a frame.

## Explicitly pending / limitations

- Fresh candidate `fate_native_room`, `fate_native_character_render_test`, `fate_native_viewport_target_test` build is in progress. Compiling cached, pinned bgfx shaderc/SPIRV-Tools is a substantial part of the 1,404 scheduled actions. GPU rasterization, motion exposure graphics regression, full CTest, playable runtime and native editor interaction are **not yet passed**. Do not infer a green build from configure or CPU probes.
- The cloud's Xvfb local listener startup was rejected (cannot establish listening sockets, even with the normal socket directory), so SDL interactive window tests have no verified display in this environment. Offscreen Vulkan is the intended next graphics path. This CPU renderer cannot establish physical GPU FPS, Windows/macOS graphics or hardware guarantees.
- The original art reconstruction remains an authoring study. No production rig, signed runtime art, likeness, visual quality or end-product acceptance is claimed.

## Reproduce the validation steps

Use the exact candidate and repository-pinned dependencies. Standard Linux build prerequisites are those in `.github/workflows/native-runtime.yml`; this fresh cloud used isolated equivalent development headers. The pinned optional compatibility fixture must match the SHA above; omit it for the unextended public baseline.

```sh
python3 -B -m unittest discover -s tools/tests -p test_native_workflow_inputs.py
python3 -B -m unittest discover -s tools/tests -p test_fate_source_checkpoint.py
python3 -B native/tests/native_original_dcc_preflight_test.py
python3 -B tools/check_dependency_compliance.py --native-only --native-lock native/dependencies.lock.json
cargo test --manifest-path runtime/door_core/Cargo.toml --locked
DOOR_SOAK_SECONDS=30 cargo test --manifest-path runtime/door_core/Cargo.toml --locked door_runtime_stability_soak_entry -- --ignored --nocapture
cmake -S native -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DFATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON \
  -DFATE_NATIVE_TEST_SHINO_VRM=/absolute/path/to/pinned-cc0-shino.vrm
cmake --build build --target fate_native_spring_yaw_wrap_test --parallel 3
ctest --test-dir build -R 'fate_native_spring_yaw_wrap|fate_native_original_dcc_preflight' --output-on-failure
```

The continuation must complete the actual runtime/render build before testing the native exes. Keep source identity and test count tied to the tested candidate; a later branch commit requires a separate receipt/rebuild.
