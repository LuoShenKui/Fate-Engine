cmake_minimum_required(VERSION 3.21)

# Fate Native Room is built independently from the legacy C++ Door Demo.
# C++20 is used for the new Native Runtime; legacy code keeps its current standard.
project(FateNativeRoom LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# SDL3 is the platform/window/input layer. Disable unrelated test/example targets
# so this first native bootstrap only builds the runtime dependencies it needs.
set(SDL_SHARED OFF CACHE BOOL "Build SDL3 as a shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL3 as a static library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Do not build SDL3 tests" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "Do not build SDL3 examples" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Do not build SDL3 test support library" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "Use a separate audio backend; SDL audio is not needed by this bootstrap" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "Disable haptics in the first bootstrap" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "Disable sensors in the first bootstrap" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "Disable camera support in the first bootstrap" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "Disable native file dialogs in the first bootstrap" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "Avoid optional XScreenSaver dependency in CI" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "Avoid optional XTest dependency in CI" FORCE)

FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG 4efb4a0d95e8187a77f2574d197e6843e483c5bf
    GIT_SHALLOW TRUE
)

# bgfx.cmake pins the bx, bimg and bgfx commits it downloads internally.
# Pin the wrapper commit as well; never follow a floating master branch in builds.
#
# N1-A starts by building only upstream shaderc on macOS for the first Metal
# shader compile test. Windows/Linux keep the toolchain disabled until their
# DXIL/SPIR-V toolchain and redistribution requirements are audited separately.
if(APPLE)
    set(BGFX_BUILD_TOOLS ON CACHE BOOL "Build upstream shaderc for Metal validation" FORCE)
    set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "Do not build unrelated bgfx bin2c tool" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "Build upstream shaderc" FORCE)
    set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "Do not build unrelated bgfx geometry tools" FORCE)
    set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "Do not build unrelated bgfx texture tools" FORCE)
else()
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "Keep upstream bgfx tools disabled on this platform" FORCE)
    set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "Do not build unrelated bgfx bin2c tool" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER OFF CACHE BOOL "Defer shaderc until this platform is validated" FORCE)
    set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "Do not build unrelated bgfx geometry tools" FORCE)
    set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "Do not build unrelated bgfx texture tools" FORCE)
endif()
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "Do not build upstream bgfx examples" FORCE)
set(BGFX_BUILD_TESTS OFF CACHE BOOL "Do not build upstream bgfx tests" FORCE)
set(BGFX_CONFIG_VIDEO OFF CACHE BOOL "Disable unrelated video decoding" FORCE)
set(BGFX_CONFIG_RENDERER_WEBGPU OFF CACHE BOOL "Do not build WebGPU in the first desktop spike" FORCE)
set(BGFX_WITH_WAYLAND OFF CACHE BOOL "Start with Linux X11; add Wayland after the first backend passes" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "Do not install upstream bgfx targets from this project" FORCE)

FetchContent_Declare(
    bgfx_cmake
    GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
    GIT_TAG 9784f157d075413b13612c14c26d4c0893ab9f26
    GIT_SHALLOW FALSE
)

FetchContent_MakeAvailable(SDL3 bgfx_cmake)

add_executable(fate_native_room
    src/main.cpp
)

target_link_libraries(fate_native_room
    PRIVATE
        SDL3::SDL3
        bgfx
)

if(APPLE)
    # bgfx's Metal backend uses Objective-C runtime APIs internally.
    target_link_libraries(fate_native_room PRIVATE "-framework Cocoa" "-framework Metal" "-framework QuartzCore")

    # bgfx.cmake defines BGFX_DIR inside its own directory scope. Read that
    # exact pinned source directory rather than assuming FetchContent's layout.
    get_directory_property(
        FATE_BGFX_SOURCE_DIR
        DIRECTORY "${bgfx_cmake_SOURCE_DIR}"
        DEFINITION BGFX_DIR
    )

    if(NOT TARGET shaderc)
        message(FATAL_ERROR "N1-A requires the pinned bgfx shaderc target on macOS.")
    endif()

    if(NOT IS_DIRECTORY "${FATE_BGFX_SOURCE_DIR}/src")
        message(FATAL_ERROR "Could not resolve the pinned bgfx shader include directory: ${FATE_BGFX_SOURCE_DIR}")
    endif()

    # Compile a minimal three-band cel shader to real bgfx Metal binaries.
    # This validates the compiler and source pipeline; runtime loading/rendering
    # is a separate acceptance step and is not claimed by this smoke test.
    set(FATE_NATIVE_SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
    set(FATE_NATIVE_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders/metal")
    set(FATE_NATIVE_SHADER_VARYING "${FATE_NATIVE_SHADER_SOURCE_DIR}/varying.def.sc")
    set(FATE_NATIVE_SHADER_VERTEX "${FATE_NATIVE_SHADER_SOURCE_DIR}/vs_native_room.sc")
    set(FATE_NATIVE_SHADER_FRAGMENT "${FATE_NATIVE_SHADER_SOURCE_DIR}/fs_native_room.sc")
    set(FATE_NATIVE_SHADER_VERTEX_BIN "${FATE_NATIVE_SHADER_OUTPUT_DIR}/vs_native_room.bin")
    set(FATE_NATIVE_SHADER_FRAGMENT_BIN "${FATE_NATIVE_SHADER_OUTPUT_DIR}/fs_native_room.bin")

    add_custom_command(
        OUTPUT "${FATE_NATIVE_SHADER_VERTEX_BIN}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FATE_NATIVE_SHADER_OUTPUT_DIR}"
        COMMAND $<TARGET_FILE:shaderc>
            -f "${FATE_NATIVE_SHADER_VERTEX}"
            -o "${FATE_NATIVE_SHADER_VERTEX_BIN}"
            --type vertex
            --platform osx
            --profile metal
            --varyingdef "${FATE_NATIVE_SHADER_VARYING}"
            -i "${FATE_BGFX_SOURCE_DIR}/src"
        DEPENDS
            shaderc
            "${FATE_NATIVE_SHADER_VERTEX}"
            "${FATE_NATIVE_SHADER_VARYING}"
        COMMENT "Compiling Fate Native Room vertex shader for Metal"
        VERBATIM
    )

    add_custom_command(
        OUTPUT "${FATE_NATIVE_SHADER_FRAGMENT_BIN}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FATE_NATIVE_SHADER_OUTPUT_DIR}"
        COMMAND $<TARGET_FILE:shaderc>
            -f "${FATE_NATIVE_SHADER_FRAGMENT}"
            -o "${FATE_NATIVE_SHADER_FRAGMENT_BIN}"
            --type fragment
            --platform osx
            --profile metal
            --varyingdef "${FATE_NATIVE_SHADER_VARYING}"
            -i "${FATE_BGFX_SOURCE_DIR}/src"
        DEPENDS
            shaderc
            "${FATE_NATIVE_SHADER_FRAGMENT}"
            "${FATE_NATIVE_SHADER_VARYING}"
        COMMENT "Compiling Fate Native Room fragment shader for Metal"
        VERBATIM
    )

    add_custom_target(
        fate_native_shader_smoke ALL
        DEPENDS
            "${FATE_NATIVE_SHADER_VERTEX_BIN}"
            "${FATE_NATIVE_SHADER_FRAGMENT_BIN}"
    )
    add_dependencies(fate_native_room fate_native_shader_smoke)
endif()

if(MSVC)
    target_compile_options(fate_native_room PRIVATE /W4 /permissive-)
else()
    target_compile_options(fate_native_room PRIVATE -Wall -Wextra -Wpedantic)
endif()
