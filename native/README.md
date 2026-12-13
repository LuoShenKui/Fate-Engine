# Fate Native Room

This is the first standalone Native Runtime bootstrap. It is deliberately separate from the legacy root CMake target and does not start Unity or Unreal.

## Current milestone

**N0 — SDL3 window + real bgfx device/swapchain + clear/present.**

This is not yet the interactive Fate Room. It is the first buildable foundation needed before adding Flecs, Jolt, the Recipe loader, the door Brick and NPR shaders.

## Build

Requirements: CMake 3.21+, a C/C++20 compiler, Git, and platform graphics SDK/development headers required by bgfx.

    # Configure the standalone Native Room project.
    cmake -S native -B build/native -DCMAKE_BUILD_TYPE=Release

    # Build the Native Room executable.
    cmake --build build/native --config Release --parallel

    # Run the executable (Windows may place it under a configuration subdirectory).
    ./build/native/fate_native_room

## Current platform scope

- macOS: SDL3 Cocoa window + bgfx Metal backend.
- Windows: SDL3 HWND + bgfx Direct3D 12 backend.
- Linux: SDL3 X11 window + bgfx Vulkan backend.
- Linux Wayland is explicitly rejected in this first build until the bgfx Wayland build and runtime path are separately validated.

The executable logs the actual bgfx renderer. If the requested backend fails to initialize, it exits with an error; it does not silently switch renderers.

## Dependency pins

- SDL3: `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (release-3.4.22)
- bgfx.cmake: `9784f157d075413b13612c14c26d4c0893ab9f26`
- bgfx.cmake internally pins bx, bimg and bgfx source commits in its CMake FetchContent declarations.

The lock record and license manifest will be promoted into the central dependency policy after the GPU bootstrap passes CI. This first target does not yet compile Fate NPR shaders; shaderc and the native shader pipeline are the next rendering milestone.
