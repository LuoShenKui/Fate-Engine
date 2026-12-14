# Fate Native Room

This is the first standalone Native Runtime bootstrap. It is deliberately separate from the legacy root CMake target and does not start Unity or Unreal.

## Current milestone

- **N0 — Native Window & Build:** the SDL3 + bgfx Native Room target builds on Windows, macOS and Linux CI.
- **N1-A — Shader compiler smoke test:** macOS CI builds the pinned upstream bgfx `shaderc` tool and compiles a minimal three-band cel-shading vertex/fragment pair to Metal shader binaries.

This is not yet the interactive Fate Room. The smoke-test shader binaries are generated under `build/native/shaders/metal/`; they are not yet loaded by the runtime. The runtime still clears the screen through the real bgfx swapchain. Shader loading, drawing a mesh, and visual NPR acceptance remain separate steps.

## Build

Requirements: CMake 3.21+, a C/C++20 compiler, Git, and platform graphics SDK/development headers required by bgfx.

    # Configure the standalone Native Room project.
    cmake -S native -B build/native -DCMAKE_BUILD_TYPE=Release

    # Build the Native Room executable and, on macOS, compile the Metal shader smoke-test pair.
    cmake --build build/native --config Release --parallel

    # Run the executable (Windows may place it under a configuration subdirectory).
    ./build/native/fate_native_room

## Current platform scope

- macOS: SDL3 Cocoa window + bgfx Metal backend; CI also compiles the smoke-test shaders with the Metal profile.
- Windows: SDL3 HWND + bgfx Direct3D 12 backend; shaderc/DXIL toolchain is not enabled yet.
- Linux: SDL3 X11 window + bgfx Vulkan backend; shaderc/SPIR-V toolchain is not enabled yet.
- Linux Wayland is explicitly rejected in this first build until the bgfx Wayland build and runtime path are separately validated.

The executable logs the actual bgfx renderer. If the requested backend fails to initialize, it exits with an error; it does not silently switch renderers.

## Dependency pins

- SDL3: `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (release-3.4.22)
- bgfx.cmake: `9784f157d075413b13612c14c26d4c0893ab9f26`
- bgfx.cmake internally pins bx, bimg and bgfx source commits in its CMake FetchContent declarations.

All Native dependencies and the shader compiler's vendored source dependencies are recorded in `dependencies.lock.json` and checked against the central dependency policy. The shader compiler is a build-time tool; its transitive dependencies are not automatically part of the shipped runtime.
