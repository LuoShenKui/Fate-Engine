> 当前集中建设 Native Runtime 和编辑器接入，独立 Demo 制作暂缓。
>
> 架构与接入状态见 [技术栈](../docs/architecture/native-tech-stack.md) 和 [验证记录](../docs/architecture/native-room-acceptance.md)。编辑器默认界面可填写本页构建所得的可执行文件及项目 JSON 的绝对路径，点击运行、停止或重启。源码构建和运行无需 Unity。
>
# Fate Native Room

This is the first standalone Native Runtime bootstrap. It is deliberately separate from the legacy root CMake target and does not start Unity or Unreal.

## Current milestone

- **N0 — Native Window & Build:** the SDL3 + bgfx Native Room target builds on Windows, macOS and Linux CI.
- **N1-A — Shader compiler smoke test:** macOS CI builds the pinned upstream bgfx `shaderc` tool and compiles a minimal three-band cel-shading vertex/fragment pair to Metal shader binaries.

The interactive Fate Room is still in development. macOS can open a static GLB in a native window through a neutral Metal geometry pass. Projects can select an Anime Ramp profile to render with the shared Fate ramp function.

## Build

Requirements: CMake 3.30+, a C/C++20 compiler, Rust/Cargo with Rust 2024 support, Git, and platform graphics SDK/development headers required by bgfx.

    # Configure the standalone Native Room project.
    cmake -S native -B build/native -DCMAKE_BUILD_TYPE=Release

    # Build the Native Room executable and, on macOS, compile the Metal shader smoke-test pair.
    cmake --build build/native --config Release --parallel

    # Run the executable (Windows may place it under a configuration subdirectory).
    ./build/native/fate_native_room

To verify graphics initialization and the frame loop on a desktop session, run:

    ./build/native/fate_native_room --smoke-test

The command checks the active renderer, runs 120 fixed physics steps and submits the corresponding clear frames through Flecs. It checks that a falling Jolt sphere settles on a static floor and that miniaudio produces a finite stereo PCM signal. The audio check uses an offline engine, so it runs without speakers. The same smoke test bakes a navigation mesh from triangles, finds a route around a gap, and rejects the center of that gap as an endpoint. It also samples two ozz-animation clips, blends them, and verifies the model-space transforms of a two-joint skeleton.

To inspect the original navigation fixture without opening a graphics window, or run the full smoke test using the file-backed geometry:

    ./build/native/fate_native_room --inspect-glb native/fixtures/navigation_ring.glb
    ./build/native/fate_native_room --view-glb native/fixtures/navigation_ring.glb
    ./build/native/fate_native_room --smoke-test native/fixtures/navigation_ring.glb

The fixture uses one indexed floor tile instanced under a translated parent. Eight tiles form the room outline and leave the center cell empty. The initial GLB reader handles static triangle geometry with embedded buffers in the selected scene and flattens instance transforms into world-space vertices. The macOS smoke test reads GPU pixels back and requires both floor color and visible background in the center gap. Material binding, skinning and Fate package validation are separate runtime steps.

The CMake target and this smoke test have been verified on macOS ARM64 with Metal. The same build generated both Metal shader binaries. A normal launch also opened the macOS default playback device.

## Fate Project

    ./build/native/fate_native_room --check-project native/fixtures/navigation.project.json
    ./build/native/fate_native_room --check-world native/fixtures/navigation.project.json
    ./build/native/fate_native_room --check-save native/fixtures/navigation.project.json /tmp/fate-test.snapshot.json
    ./build/native/fate_native_room --view-project native/fixtures/navigation.project.json
    ./build/native/fate_native_room --smoke-project native/fixtures/navigation.project.json

A version-1 project links a Recipe, a Brick lockfile and a JSON Fate Asset Manifest. Project paths are relative to the project file. The local-development lockfile uses `file://` directory sources relative to the lockfile; its `checksum` pins the Brick manifest bytes. The Asset Manifest resolves the GLB relative to itself and pins its bytes through `runtime.sha256`.

The loader checks Brick identity, version, license and compatibility, and resolves the door's initial locked parameter from the Recipe or manifest default. The fixture pins the canonical door Brick in `systems/brick/packages/door/`. The loader currently supports local directory sources and direct Brick dependencies, with contract 0.1 and the fixture's engine compatibility declaration. Packed distributions and transitive dependency resolution are later runtime steps.

CMake builds the Rust `fate_world_kernel` process beside the executable. It owns the door state and executes the existing `DoorBrick` rules. The Recipe's `position_meters` places the first door hinge. The viewer uses the resulting state for both the visible door panel and its Jolt collider.

In the project window, **WASD** moves and **Space** jumps. **E** interacts with the first door within reach, **L** toggles its lock for development, **F5** saves, and **F9** reloads the snapshot. The viewer stores a separate save for each project path under the OS preference directory. The headless save check opens the door, persists its state, starts a new Rust process, and verifies restoration. The Metal project smoke check also verifies the closed and open panel orientations through GPU pixels and queries the same passage in Jolt before and after opening. The Recipe can define a player spawn in meters. The smoke project uses a Jolt capsule against the GLB triangle mesh and the door collider, and checks rejection from outside the trigger, a jump, and passage after opening. The viewer tracks the character marker with a third-person camera. Hold the right mouse button and drag to orbit, use **C** to switch to an overhead view, and move relative to the camera with **WASD**. A Jolt ray adjusts the camera boom when scenery blocks it. Falling below the level returns the character to the Recipe spawn. The project smoke test uses Metal readback to check the tracked character in perspective.

## Fate Anime Ramp

The fixture's `anime_ramp_profile` field points to the shared `style/profiles/anime/programmable-cel-v1.json`. The project viewer starts in `NPR_ARTISTIC / ANIME` when a profile is present. **N** toggles between this Ramp and the neutral geometry view. **O** toggles the Anime outline on the door and character proxies. Rendered floor, door, and character placeholder use the `Stone`, `Wood`, and `Cloth` material semantics.

The Metal fragment shader compiles the MPL-2.0 `FateRamp.hlsl` from the Fate shared shader source tree and binds the project's colors, thresholds, softness, and antialias flag. The native outline pass compiles the shared MPL-2.0 `FateOutline.hlsl` and applies pixel-space hull extrusion to the closed door and character proxies. Opaque geometry writes depth first. The outline uses the depth buffer with depth writes disabled. The fixture reads a neutral frame, two Ramp bands, and outline-off/on frames at the same light setting back from Metal. Face/hair shading, skinned assets and outline validation on those assets remain separate presentation steps.

## Current platform scope

- macOS: SDL3 Cocoa window + bgfx Metal backend; CI also compiles the smoke-test shaders with the Metal profile.
- Windows: SDL3 HWND + bgfx Direct3D 12 backend; shaderc/DXIL toolchain is not enabled yet.
- Linux: SDL3 X11 window + bgfx Vulkan backend; shaderc/SPIR-V toolchain is not enabled yet.
- Linux Wayland is explicitly rejected in this first build until the bgfx Wayland build and runtime path are separately validated.

The executable logs the actual bgfx renderer. If the requested backend fails to initialize, it exits with an error; it does not silently switch renderers.

## Standalone macOS preview

With Python 3.11+ and the native build configured on macOS:

    python3 native/package_preview.py --build-dir build/native --output-dir build/native-preview

The script builds and stages a standalone app, includes the project files, Rust kernel, source and dependency notices, then produces an ad-hoc signed ZIP and SHA-256 file. The output directory must be empty. The bundle records the architecture and minimum macOS version of the built executables. Launch the app to open the bundled project, or pass `--smoke-bundle` to its executable for automated verification.

## Dependency pins

- SDL3: `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (release-3.4.22)
- bgfx.cmake: `9784f157d075413b13612c14c26d4c0893ab9f26`
- Flecs v4.1.6: `fb55f3c25660425cfe1bc4cf5e6bff8b3f18a9b8` (static ECS and frame scheduler)
- Jolt Physics v5.7.0: `cf16769bb0ede9c45d57d06068ff0689e9702f5c` (static rigid body simulation at 60 Hz)
- miniaudio 0.11.26: `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` (device and mixer, Unlicense option)
- Recast Navigation v1.6.0: `6dc1667f580357e8a2154c28b7867bea7e8ad3a7` (Recast baking and Detour queries)
- ozz-animation 0.17.0: `744eb9d99f606eda849acb0b1204f7a3dc20bca1` (skeleton pose sampling and blending)
- cgltf v1.15: `360db1a95480fe102ae9c69b27c5d101167ff5ba` (GLB parsing and accessor decoding)
- PicoSHA2 v1.0.1 provides file SHA-256 verification. The locked ozz-animation tree also supplies the vendored nlohmann JSON 3.11.3 header.
- bgfx.cmake internally pins bx, bimg and bgfx source commits in its CMake FetchContent declarations.

All Native dependencies and the shader compiler's vendored source dependencies are recorded in `dependencies.lock.json` and checked against the central dependency policy. The shader compiler is a build-time tool; its transitive dependencies are not automatically part of the shipped runtime.

### Linux Vulkan offscreen acceptance

Linux builds the same native geometry and outline shaders as Metal, targeting
Vulkan SPIR-V with the pinned bgfx shader compiler. This is not the Windows
shader path. To run the existing project smoke without a desktop window, build
the Linux native target with a working Vulkan ICD selected and run:

```sh
build/native/fate_native_room --smoke-project-headless native/fixtures/navigation.project.json
```

For CI on a known Vulkan host, configure with
`-DFATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON` to register the real pixel check.
The check requires Vulkan and compares offscreen pixels; it never substitutes
the Noop renderer. It does not check the desktop swap chain, editor input, or
art direction. A software Vulkan ICD can provide the functional evidence
without proving hardware performance.
