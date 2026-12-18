cmake_minimum_required(VERSION 3.30)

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
set(SDL_AUDIO OFF CACHE BOOL "Use miniaudio for runtime audio" FORCE)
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
# Keep one pinned shader compiler for the platforms with a validated shader
# build path. Windows still has no native scene shader binaries.
set(FATE_NATIVE_SHADER_PROFILE "")
set(FATE_NATIVE_SHADER_BACKEND "")
if(APPLE)
    set(FATE_NATIVE_SHADER_PLATFORM osx)
    set(FATE_NATIVE_SHADER_PROFILE metal)
    set(FATE_NATIVE_SHADER_BACKEND metal)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(FATE_NATIVE_SHADER_PLATFORM linux)
    set(FATE_NATIVE_SHADER_PROFILE spirv)
    set(FATE_NATIVE_SHADER_BACKEND vulkan)
endif()

set(FATE_NATIVE_HOST_SHADERC "" CACHE FILEPATH
    "Optional previously built native shaderc (default: build the pinned shader compiler from source)")
set(FATE_NATIVE_HOST_SHADERC_SHA256 "" CACHE STRING "Required SHA-256 of the optional shaderc executable")
if(FATE_NATIVE_HOST_SHADERC)
    if(NOT FATE_NATIVE_SHADER_PROFILE OR NOT IS_ABSOLUTE "${FATE_NATIVE_HOST_SHADERC}" OR
        NOT EXISTS "${FATE_NATIVE_HOST_SHADERC}" OR IS_DIRECTORY "${FATE_NATIVE_HOST_SHADERC}")
        message(FATAL_ERROR "FATE_NATIVE_HOST_SHADERC must name an existing absolute host executable on a shader-enabled build.")
    endif()
    file(SHA256 "${FATE_NATIVE_HOST_SHADERC}" fate_host_shaderc_actual_sha)
    string(TOLOWER "${FATE_NATIVE_HOST_SHADERC_SHA256}" fate_host_shaderc_expected_sha)
    if(NOT fate_host_shaderc_actual_sha STREQUAL fate_host_shaderc_expected_sha)
        message(FATAL_ERROR "FATE_NATIVE_HOST_SHADERC SHA-256 does not match the requested executable.")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FATE_NATIVE_HOST_SHADERC}")
    message(STATUS "Using verified native host shaderc: ${fate_host_shaderc_actual_sha}")
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "Use explicit verified native host shaderc" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER OFF CACHE BOOL "Use explicit verified native host shaderc" FORCE)
elseif(FATE_NATIVE_SHADER_PROFILE)
    set(BGFX_BUILD_TOOLS ON CACHE BOOL "Enable pinned bgfx shaderc" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "Build upstream shaderc" FORCE)
else()
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "Keep bgfx tools disabled without a scene shader backend" FORCE)
    set(BGFX_BUILD_TOOLS_SHADER OFF CACHE BOOL "Defer shaderc until this platform is validated" FORCE)
endif()
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "Do not build unrelated bgfx bin2c tool" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "Do not build unrelated bgfx geometry tools" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "Do not build unrelated bgfx texture tools" FORCE)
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

set(FLECS_SHARED OFF CACHE BOOL "Use the static Flecs library" FORCE)
set(FLECS_STATIC ON CACHE BOOL "Build the static Flecs library" FORCE)
set(FLECS_TESTS OFF CACHE BOOL "Do not build upstream Flecs tests" FORCE)
FetchContent_Declare(
    flecs
    GIT_REPOSITORY https://github.com/SanderMertens/flecs.git
    GIT_TAG fb55f3c25660425cfe1bc4cf5e6bff8b3f18a9b8
)

set(JPH_BUILD_SHARED_LIBS OFF CACHE BOOL "Build the static Jolt library" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "Match the Native Room MSVC runtime" FORCE)
set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "Keep Fate compiler flags" FORCE)
set(JPH_USE_DX12 OFF CACHE BOOL "Use Jolt CPU rigid body physics" FORCE)
set(JPH_USE_VK OFF CACHE BOOL "Use Jolt CPU rigid body physics" FORCE)
set(JPH_USE_MTL OFF CACHE BOOL "Use Jolt CPU rigid body physics" FORCE)
set(JPH_USE_CPU_COMPUTE OFF CACHE BOOL "Disable the optional Jolt compute backend" FORCE)
FetchContent_Declare(
    jolt
    GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    GIT_TAG cf16769bb0ede9c45d57d06068ff0689e9702f5c
    SOURCE_SUBDIR Build
)

set(MINIAUDIO_NO_NULL ON CACHE BOOL "Require a real device for native playback" FORCE)
set(MINIAUDIO_NO_EXTRA_NODES ON CACHE BOOL "Build the built-in miniaudio mixer" FORCE)
set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "Disable the optional system Vorbis dependency" FORCE)
set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "Disable the optional system Opus dependency" FORCE)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 877ea4a7c2601c7b0f2a44e83dfac42e6470fea6
)

set(RECASTNAVIGATION_DEMO OFF CACHE BOOL "Do not build the upstream navigation demo" FORCE)
set(RECASTNAVIGATION_TESTS OFF CACHE BOOL "Do not build upstream navigation tests" FORCE)
set(RECASTNAVIGATION_EXAMPLES OFF CACHE BOOL "Do not build upstream navigation examples" FORCE)
FetchContent_Declare(
    recast
    GIT_REPOSITORY https://github.com/recastnavigation/recastnavigation.git
    GIT_TAG 6dc1667f580357e8a2154c28b7867bea7e8ad3a7
)

set(ozz_build_tools OFF CACHE BOOL "Build the animation libraries without import executables" FORCE)
set(ozz_build_samples OFF CACHE BOOL "Do not build upstream animation samples" FORCE)
set(ozz_build_howtos OFF CACHE BOOL "Do not build upstream animation tutorials" FORCE)
set(ozz_build_tests OFF CACHE BOOL "Do not build upstream animation tests" FORCE)
set(ozz_build_msvc_rt_dll ON CACHE BOOL "Match the Native Room MSVC runtime" FORCE)
FetchContent_Declare(
    ozz
    GIT_REPOSITORY https://github.com/guillaumeblanc/ozz-animation.git
    GIT_TAG 744eb9d99f606eda849acb0b1204f7a3dc20bca1
)

FetchContent_Declare(
    cgltf
    GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
    GIT_TAG 360db1a95480fe102ae9c69b27c5d101167ff5ba
)
FetchContent_Declare(
    picosha2
    GIT_REPOSITORY https://github.com/okdshin/PicoSHA2.git
    GIT_TAG 161cb3fc4170fa7a3eca9e582cebd27cc4d1fe29
)
FetchContent_MakeAvailable(SDL3 bgfx_cmake flecs jolt miniaudio)
# The pinned Recast revision declares a pre-3.5 CMake minimum. Keep the
# compatibility floor local to Recast, not Fate or unrelated dependencies.
block(SCOPE_FOR VARIABLES)
    if(NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM OR CMAKE_POLICY_VERSION_MINIMUM VERSION_LESS "3.5")
        set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    endif()
    FetchContent_MakeAvailable(recast)
endblock()
FetchContent_MakeAvailable(ozz cgltf picosha2)

add_library(fate_native_navigation STATIC src/navigation_mesh.cpp)
target_include_directories(fate_native_navigation PUBLIC src)
target_link_libraries(fate_native_navigation PRIVATE RecastNavigation::Recast RecastNavigation::Detour)

add_executable(fate_native_room
    src/main.cpp
    src/app_paths.cpp
    src/native_bundle.cpp
    src/look_capture.cpp
    src/native_session.cpp
    src/native_window.cpp
    src/animation_smoke.cpp
    src/audio_engine.cpp
    src/physics_world.cpp
    src/player_camera.cpp
    src/world_kernel.cpp
)

find_program(FATE_CARGO_EXECUTABLE cargo REQUIRED)
set(FATE_RUST_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust")
set(FATE_RUST_KERNEL "${FATE_RUST_TARGET_DIR}/release/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}")
add_custom_target(fate_world_kernel_build
    COMMAND "${FATE_CARGO_EXECUTABLE}" build --locked --release
        --manifest-path "${CMAKE_CURRENT_SOURCE_DIR}/../runtime/door_core/Cargo.toml"
        --target-dir "${FATE_RUST_TARGET_DIR}" --bin fate_world_kernel
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:fate_native_room>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FATE_RUST_KERNEL}"
        "$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
    BYPRODUCTS "${FATE_RUST_KERNEL}"
    VERBATIM
)
add_dependencies(fate_native_room fate_world_kernel_build)

enable_testing()
find_package(Python3 COMPONENTS Interpreter QUIET)

option(FATE_NATIVE_CHECK_METAL_SHADER_SOURCE
    "Enable an isolated Metal shader source probe on a verified Linux host compiler" OFF)
if(FATE_NATIVE_CHECK_METAL_SHADER_SOURCE)
    if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" OR NOT FATE_NATIVE_SHADER_PROFILE STREQUAL "spirv" OR
       NOT FATE_NATIVE_HOST_SHADERC OR NOT fate_host_shaderc_expected_sha OR NOT Python3_Interpreter_FOUND)
        message(FATAL_ERROR "Metal shader source probe requires a Linux Vulkan configuration, pinned host shaderc SHA-256, and Python 3.")
    endif()
endif()
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_package_closure
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_native_project_test.py")
    if(UNIX)
        add_test(NAME fate_native_scene_reimport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_revision_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    endif()
endif()
add_test(NAME fate_native_glb_import
    COMMAND fate_native_room --inspect-glb "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation_ring.glb")

add_executable(fate_native_window_policy_test tests/native_window_policy_test.cpp)
target_include_directories(fate_native_window_policy_test PRIVATE src)
target_link_libraries(fate_native_window_policy_test PRIVATE bgfx)
add_test(NAME fate_native_window_policy COMMAND fate_native_window_policy_test)

add_test(NAME fate_native_project_load
    COMMAND fate_native_room --check-project "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_test(NAME fate_native_world_kernel
    COMMAND fate_native_room --check-world "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_test(NAME fate_native_navigator_obstacle
    COMMAND fate_native_room --check-navigator "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_test(NAME fate_native_disk_snapshot
    COMMAND fate_native_room --check-save "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json"
        "${CMAKE_CURRENT_BINARY_DIR}/verified-world.snapshot.json")

add_library(fate_native_viewport STATIC src/scene_viewport_target.cpp)
target_include_directories(fate_native_viewport PUBLIC src)
target_link_libraries(fate_native_viewport PUBLIC bgfx)
add_library(fate_native_character_motion STATIC src/native_character_motion.cpp src/animation_pose.cpp)
target_include_directories(fate_native_character_motion PUBLIC src)
target_link_libraries(fate_native_character_motion PUBLIC ozz_animation ozz_animation_offline)
target_link_libraries(fate_native_room PRIVATE fate_native_character_motion)

add_library(fate_native_scene_renderer STATIC src/scene_renderer.cpp src/character_gpu.cpp)
target_link_libraries(fate_native_scene_renderer PUBLIC fate_native_viewport fate_native_project bx PRIVATE bimg_decode)

option(FATE_NATIVE_TEST_VULKAN_OFFSCREEN "Run the Native Room pixel smoke using the host Vulkan driver" OFF)
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
    if(NOT FATE_NATIVE_SHADER_BACKEND STREQUAL "vulkan")
        message(FATAL_ERROR "The Native offscreen pixel smoke requires a Vulkan shader build.")
    endif()
    add_test(NAME fate_native_vulkan_offscreen
        COMMAND fate_native_room --smoke-project-headless
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_executable(fate_native_viewport_target_test tests/viewport_target_test.cpp)
    target_link_libraries(fate_native_viewport_target_test PRIVATE fate_native_viewport)
    add_test(NAME fate_native_vulkan_viewport_target COMMAND fate_native_viewport_target_test)
    add_executable(fate_native_scene_viewport_test tests/scene_viewport_test.cpp)
    target_link_libraries(fate_native_scene_viewport_test PRIVATE fate_native_scene_renderer fate_native_project)
    add_test(NAME fate_native_vulkan_scene_viewport
        COMMAND fate_native_scene_viewport_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_test(NAME fate_native_vulkan_viewport_coverage
        COMMAND fate_native_scene_viewport_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json" --coverage)
    set_tests_properties(fate_native_vulkan_viewport_coverage PROPERTIES TIMEOUT 60 LABELS graphics)
    add_test(NAME fate_native_vulkan_door_feedback
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-door-feedback-fixture"
        "-DDOOR_FEEDBACK=1" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_two_doors.cmake")
    set_tests_properties(fate_native_vulkan_door_feedback PROPERTIES TIMEOUT 60 LABELS graphics)
    add_test(NAME fate_native_vulkan_two_doors
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-two-door-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_scene_viewport_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_two_doors.cmake")
    if(Python3_Interpreter_FOUND AND UNIX)
        add_test(NAME fate_native_vulkan_cooked_scene_bundle
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_revision_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --graphics)
        set_tests_properties(fate_native_vulkan_cooked_scene_bundle PROPERTIES TIMEOUT 60 LABELS graphics)
    endif()
    set_tests_properties(fate_native_vulkan_offscreen fate_native_vulkan_viewport_target fate_native_vulkan_scene_viewport fate_native_vulkan_two_doors
        PROPERTIES TIMEOUT 60 LABELS graphics)
endif()

add_library(fate_native_project STATIC
    src/anime_ramp.cpp
    src/native_project.cpp
    src/native_edit_session.cpp
    src/native_recipe_save.cpp
    src/native_skinned_character.cpp
    src/scene_geometry.cpp
)
target_include_directories(fate_native_project PUBLIC src)
target_include_directories(fate_native_project SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}" "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_project PRIVATE picosha2)

add_executable(fate_native_skinned_character_test tests/skinned_character_test.cpp)
target_link_libraries(fate_native_skinned_character_test PRIVATE fate_native_project)
add_test(NAME fate_native_skinned_character_weights COMMAND fate_native_skinned_character_test)
add_test(NAME fate_native_skinned_character_import
    COMMAND fate_native_skinned_character_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")
set(FATE_NATIVE_TEST_SHINO_VRM "" CACHE FILEPATH "Optional pinned CC0 Shino native character acceptance fixture")
if(FATE_NATIVE_TEST_SHINO_VRM)
    file(SHA256 "${FATE_NATIVE_TEST_SHINO_VRM}" fate_shino_actual)
    if(NOT fate_shino_actual STREQUAL "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5")
        message(FATAL_ERROR "The provided Shino fixture does not match the pinned source.")
    endif()
    add_test(NAME fate_native_skinned_character_shino
        COMMAND fate_native_skinned_character_test "${FATE_NATIVE_TEST_SHINO_VRM}" --pinned-shino)
endif()

add_executable(fate_native_editor_test tests/edit_session_test.cpp)
target_link_libraries(fate_native_editor_test PRIVATE fate_native_project)
add_test(NAME fate_native_editor_commands
    COMMAND fate_native_editor_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_executable(fate_native_editor_append_test tests/native_edit_append_test.cpp)
target_link_libraries(fate_native_editor_append_test PRIVATE fate_native_project)
target_include_directories(fate_native_editor_append_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_editor_append
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-append-fixture"
    "-DTEST=$<TARGET_FILE:fate_native_editor_append_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
    "-DANNOTATE_APPEND=ON" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")

add_executable(fate_native_editor_save_test tests/edit_save_test.cpp)
target_link_libraries(fate_native_editor_save_test PRIVATE fate_native_project)
target_include_directories(fate_native_editor_save_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_editor_save
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.." "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-save-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_editor_save_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")

target_include_directories(fate_native_room SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}" "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")

target_link_libraries(fate_native_room
    PRIVATE
        SDL3::SDL3
        bgfx
        bimg
        bx
        flecs::flecs_static
        Jolt
        miniaudio
        fate_native_navigation
        ozz_animation
        ozz_animation_offline
        fate_native_project
        fate_native_scene_renderer
        picosha2
)

if(APPLE)
    # bgfx's Metal backend uses Objective-C runtime APIs internally.
    target_link_libraries(fate_native_room PRIVATE "-framework Cocoa" "-framework Metal" "-framework QuartzCore")
endif()

if(FATE_NATIVE_SHADER_PROFILE)
    # bgfx.cmake defines BGFX_DIR inside its own directory scope. Read that
    # exact pinned source directory rather than assuming FetchContent's layout.
    get_directory_property(
        FATE_BGFX_SOURCE_DIR
        DIRECTORY "${bgfx_cmake_SOURCE_DIR}"
        DEFINITION BGFX_DIR
    )

    if(FATE_NATIVE_HOST_SHADERC)
        add_executable(shaderc IMPORTED)
        set_target_properties(shaderc PROPERTIES IMPORTED_LOCATION "${FATE_NATIVE_HOST_SHADERC}")
    endif()
    if(NOT TARGET shaderc)
        message(FATAL_ERROR "Native scene shaders require the pinned bgfx shaderc target.")
    endif()

    if(NOT IS_DIRECTORY "${FATE_BGFX_SOURCE_DIR}/src")
        message(FATAL_ERROR "Could not resolve the pinned bgfx shader include directory: ${FATE_BGFX_SOURCE_DIR}")
    endif()

    set(FATE_NATIVE_SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
    set(FATE_NATIVE_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders/${FATE_NATIVE_SHADER_BACKEND}")
    set(FATE_NATIVE_SHADER_VARYING "${FATE_NATIVE_SHADER_SOURCE_DIR}/varying.def.sc")

    if(APPLE)
        # Preserve the existing independent Metal compiler probe used by CI.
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

    set(FATE_SHARED_RAMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../style/rendering/anime")
    set(FATE_NATIVE_METAL_PROBE_DIR "${CMAKE_CURRENT_BINARY_DIR}/shader-probe/metal")
    include(native_shader_headers.cmake)
    set(FATE_NATIVE_GEOMETRY_HEADERS)
    foreach(shader IN ITEMS vs_geometry fs_geometry vs_outline fs_outline)
        fate_native_shader_header(output "${shader}" "${FATE_NATIVE_SHADER_SOURCE_DIR}/${shader}.sc"
            "${FATE_NATIVE_SHADER_VARYING}" INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}"
            DEPENDS "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl" "${FATE_SHARED_RAMP_DIR}/FateOutline.hlsl")
        list(APPEND FATE_NATIVE_GEOMETRY_HEADERS "${output}")
    endforeach()
    add_custom_target(fate_native_geometry_shaders DEPENDS ${FATE_NATIVE_GEOMETRY_HEADERS})
    set(FATE_NATIVE_CHARACTER_HEADERS)
    foreach(shader IN ITEMS vs_character fs_character vs_actor_outline fs_actor_outline)
        set(character_shaders "${FATE_NATIVE_SHADER_SOURCE_DIR}/character")
        fate_native_shader_header(output "${shader}" "${character_shaders}/${shader}.sc"
            "${character_shaders}/varying.def.sc" INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}"
            DEPENDS "${character_shaders}/FateCameraCorrective.sh" "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl"
                "${FATE_SHARED_RAMP_DIR}/FateCharacterDetail.hlsl" "${FATE_SHARED_RAMP_DIR}/FateFaceSdf.hlsl"
                "${FATE_SHARED_RAMP_DIR}/FateOutline.hlsl")
        list(APPEND FATE_NATIVE_CHARACTER_HEADERS "${output}")
    endforeach()
    target_sources(fate_native_scene_renderer PRIVATE ${FATE_NATIVE_CHARACTER_HEADERS})
    target_compile_definitions(fate_native_scene_renderer PRIVATE FATE_NATIVE_CHARACTER_SHADERS)
    add_dependencies(fate_native_scene_renderer fate_native_geometry_shaders)
    target_include_directories(fate_native_scene_renderer PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
    target_compile_definitions(fate_native_scene_renderer PRIVATE FATE_NATIVE_GEOMETRY_SHADERS)
    include(editor_imgui.cmake)
    get_property(embedded_headers GLOBAL PROPERTY FATE_NATIVE_EMBEDDED_SHADER_HEADERS)
    add_custom_target(fate_native_embedded_shader_headers DEPENDS ${embedded_headers})
    if(FATE_NATIVE_CHECK_METAL_SHADER_SOURCE)
        get_property(metal_headers GLOBAL PROPERTY FATE_NATIVE_METAL_PROBE_HEADERS)
        add_custom_target(fate_native_metal_shader_source_probe
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/metal_shader_probe.py" verify
                --shaderc "${FATE_NATIVE_HOST_SHADERC}" --sha256 "${fate_host_shaderc_expected_sha}"
                --minimum 10 --receipt "${FATE_NATIVE_METAL_PROBE_DIR}/receipt.json" ${metal_headers}
            BYPRODUCTS "${FATE_NATIVE_METAL_PROBE_DIR}/receipt.json"
            DEPENDS ${metal_headers}
            VERBATIM)
    endif()

    target_sources(fate_native_room PRIVATE src/native_editor.cpp src/editor_play.cpp)
    target_link_libraries(fate_native_room PRIVATE fate_native_editor_workspace fate_native_editor_input)
    target_compile_definitions(fate_native_room PRIVATE FATE_NATIVE_EDITOR)
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
        add_test(NAME fate_native_vulkan_editor_play
            COMMAND fate_native_room --smoke-editor-play "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
        set_tests_properties(fate_native_vulkan_editor_play PROPERTIES TIMEOUT 60 LABELS graphics)
        if(FATE_NATIVE_TEST_SHINO_VRM)
            add_test(NAME fate_native_vulkan_editor_actor_light
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-actor-light"
                    "-DEDITOR_ACTOR_LIGHT=$<TARGET_FILE:fate_native_editor_workspace_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_editor_actor_light PROPERTIES TIMEOUT 75 LABELS graphics)
            add_test(NAME fate_native_vulkan_editor_observation_camera
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-observation-camera"
                    "-DEDITOR_ORBIT=$<TARGET_FILE:fate_native_editor_workspace_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_editor_observation_camera PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_editor_navigation_preview
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-route-preview"
                    "-DEDITOR_NAVIGATE=$<TARGET_FILE:fate_native_editor_workspace_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_editor_navigation_preview PROPERTIES TIMEOUT 60 LABELS graphics)
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_character_import_digests
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-character-import-digests"
                        "-DVERIFY_DIGESTS=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>" "-DFIDELITY=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            endif()
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_character_revision
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-character-revision"
                        "-DCHARACTER_REVISION=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                        "-DCHARACTER_EDITOR=$<TARGET_FILE:fate_native_editor_workspace_test>"
                        "-DPACKAGE_KERNEL=$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_character_revision PROPERTIES TIMEOUT 90)
            endif()
            add_executable(fate_native_character_render_test tests/native_character_render_test.cpp)
            target_link_libraries(fate_native_character_render_test PRIVATE fate_native_scene_renderer fate_native_character_motion)
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_vulkan_look_capture
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-look-capture"
                        "-DLOOK_CAPTURE=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_look_capture PROPERTIES TIMEOUT 60 LABELS graphics)
            endif()
            add_test(NAME fate_native_vulkan_hair_cutout_mips
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-hair-cutout-mips"
                    "-DHAIR_MIPS=$<TARGET_FILE:fate_native_character_render_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_hair_cutout_mips PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_face_fill
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-face-shadow-fill"
                    "-DFACE_FILL=$<TARGET_FILE:fate_native_character_render_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_face_fill PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_shino_render
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-render-fixture"
                "-DTEST=$<TARGET_FILE:fate_native_character_render_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            add_test(NAME fate_native_vulkan_player_locomotion
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-locomotion-fixture"
                "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set(FATE_NATIVE_TEST_SHINO_WALK "" CACHE FILEPATH "Optional offline-retargeted CC0 Mesh2Motion Walk")
            if(FATE_NATIVE_TEST_SHINO_WALK)
                add_test(NAME fate_native_camera_corrective_sweep
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-corrective-sweep"
                        "-DCAMERA_CORRECTIVE=$<TARGET_FILE:fate_native_character_render_test>" "-DCORRECTIVE_SWEEP=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_camera_corrective_sweep PROPERTIES TIMEOUT 150 LABELS review)
                add_test(NAME fate_native_vulkan_camera_corrective
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-corrective"
                        "-DCAMERA_CORRECTIVE=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_camera_corrective PROPERTIES TIMEOUT 90 LABELS graphics)
                add_test(NAME fate_native_vulkan_actor_key_light
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-key-light"
                        "-DACTOR_LIGHT=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_actor_key_light PROPERTIES TIMEOUT 75 LABELS graphics)
                add_test(NAME fate_native_vulkan_editor_motion_preview
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-motion-preview"
                        "-DEDITOR_MOTION=$<TARGET_FILE:fate_native_editor_workspace_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_editor_motion_preview PROPERTIES TIMEOUT 90 LABELS graphics)
                add_test(NAME fate_native_vulkan_shino_walk_coverage
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-shino-walk-coverage"
                        "-DWALK_COVERAGE=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_shino_walk_coverage PROPERTIES TIMEOUT 60 LABELS graphics)
                if(Python3_Interpreter_FOUND AND UNIX)
                    add_test(NAME fate_native_bundle_integrity
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-bundle-integrity"
                            "-DBUNDLE_INTEGRITY=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                            "-DPACKAGE_KERNEL=$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                            "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_bundle_integrity PROPERTIES TIMEOUT 150 LABELS review)
                    add_test(NAME fate_native_relocated_orbit_review
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-relocated-orbit-review"
                            "-DORBIT_REVIEW=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                            "-DPACKAGE_KERNEL=$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                            "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_relocated_orbit_review PROPERTIES TIMEOUT 210 LABELS review)
                endif()
                if(Python3_Interpreter_FOUND)
                    add_test(NAME fate_native_look_actor_light_review
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-look-actor-light-review"
                            "-DLIGHT_REVIEW=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                            "-DACTOR_LIGHT=$<TARGET_FILE:fate_native_character_render_test>"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DFIDELITY=1"
                            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_look_actor_light_review PROPERTIES TIMEOUT 120 LABELS review)
                    add_test(NAME fate_native_look_coverage_review
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-look-coverage-review"
                            "-DCOVERAGE_REVIEW=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                            "-DWALK_COVERAGE=$<TARGET_FILE:fate_native_character_render_test>"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DFIDELITY=1"
                            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_look_coverage_review PROPERTIES TIMEOUT 120 LABELS review)
                    add_test(NAME fate_native_look_motion_review
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-look-motion-review"
                            "-DLOOK_MOTION=${Python3_EXECUTABLE}" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DFIDELITY=1"
                            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_look_motion_review PROPERTIES TIMEOUT 90 LABELS review)
                endif()
                add_test(NAME fate_native_vulkan_scene_navigator
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-scene-navigator"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DNAVIGATE=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_scene_navigator PROPERTIES TIMEOUT 60 LABELS graphics)
                add_test(NAME fate_native_vulkan_shino_walk
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-shino-walk-fixture"
                    "-DTEST=$<TARGET_FILE:fate_native_character_render_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                add_test(NAME fate_native_vulkan_player_walk
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-walk-fixture"
                    "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_shino_walk fate_native_vulkan_player_walk
                    PROPERTIES TIMEOUT 120 LABELS graphics)
            endif()
            add_executable(fate_native_fidelity_switch_test tests/native_fidelity_switch_test.cpp)
            target_link_libraries(fate_native_fidelity_switch_test PRIVATE fate_native_scene_renderer)
            add_test(NAME fate_native_vulkan_fidelity_switch
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-fidelity-switch-fixture"
                "-DTEST=$<TARGET_FILE:fate_native_fidelity_switch_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                "-DFIDELITY=ON" "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            add_test(NAME fate_native_vulkan_editor_outline_controls
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-outline-controls"
                    "-DEDITOR_OUTLINE=$<TARGET_FILE:fate_native_editor_workspace_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_editor_outline_controls PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_character_outline_slots
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-character-outline-slots"
                    "-DSLOT_OUTLINES=$<TARGET_FILE:fate_native_fidelity_switch_test>"
                    "-DWORLD_CHECK=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_character_outline_slots PROPERTIES TIMEOUT 60 LABELS graphics)
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_vulkan_relocated_package
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-relocated-package-fixture"
                    "-DTEST=$<TARGET_FILE:fate_native_fidelity_switch_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DFIDELITY=ON" "-DPACKAGE_PYTHON=${Python3_EXECUTABLE}"
                    "-DPACKAGE_RUNTIME=$<TARGET_FILE:fate_native_room>"
                    "-DPACKAGE_KERNEL=$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_relocated_package PROPERTIES TIMEOUT 120 LABELS graphics)
            endif()
            set_tests_properties(fate_native_vulkan_shino_render fate_native_vulkan_player_locomotion fate_native_vulkan_fidelity_switch
                PROPERTIES TIMEOUT 120 LABELS graphics)
        endif()
    endif()
endif()

if(APPLE)
    include(preview.cmake)
endif()

if(MSVC)
    target_compile_options(fate_native_room PRIVATE /W4 /permissive-)
    target_compile_options(fate_native_scene_renderer PRIVATE /W4 /permissive-)
else()
    target_compile_options(fate_native_room PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(fate_native_scene_renderer PRIVATE -Wall -Wextra -Wpedantic)
endif()
