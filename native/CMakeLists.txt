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
target_link_libraries(fate_native_navigation PRIVATE RecastNavigation::Recast RecastNavigation::Detour picosha2)

# Both entry points use the same game/session sources. The editor adds
# look inspection and its authoring/UI translation units separately.
set(fate_native_game_sources
    src/main.cpp
    src/app_paths.cpp
    src/native_bundle.cpp
    src/native_session.cpp
    src/native_window.cpp
    src/animation_smoke.cpp
    src/audio_engine.cpp
    src/physics_world.cpp
    src/player_camera.cpp
    src/world_kernel.cpp
)
add_executable(fate_native_room ${fate_native_game_sources} src/look_capture.cpp)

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
    add_test(NAME fate_native_runtime_authoring_boundary
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_runtime_authoring_boundary_test.py"
            "${CMAKE_COMMAND}" "${CMAKE_GENERATOR}")
    set_tests_properties(fate_native_runtime_authoring_boundary PROPERTIES TIMEOUT 150)
    add_test(NAME fate_native_package_closure
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_native_project_test.py")
    add_test(NAME fate_native_original_dcc_preflight
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_dcc_preflight_test.py")
    if(UNIX)
        add_test(NAME fate_native_scene_reimport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_revision_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        add_test(NAME fate_native_static_placement_bundle
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_placement_bundle_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_static_placement_bundle PROPERTIES TIMEOUT 120)
        add_test(NAME fate_native_doorless_bundle
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_doorless_bundle_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_doorless_bundle PROPERTIES TIMEOUT 120)
    endif()
endif()
add_test(NAME fate_native_glb_import
    COMMAND fate_native_room --inspect-glb "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation_ring.glb")

add_executable(fate_native_window_policy_test tests/native_window_policy_test.cpp)
target_include_directories(fate_native_window_policy_test PRIVATE src)
target_link_libraries(fate_native_window_policy_test PRIVATE bgfx)
add_test(NAME fate_native_window_policy COMMAND fate_native_window_policy_test)

add_executable(fate_native_actor_key_space_test tests/actor_key_space_test.cpp)
target_include_directories(fate_native_actor_key_space_test PRIVATE src)
target_link_libraries(fate_native_actor_key_space_test PRIVATE bx)
add_test(NAME fate_native_actor_key_space COMMAND fate_native_actor_key_space_test)

add_executable(fate_native_npr_stage_compare_test tests/native_npr_stage_compare_test.cpp)
target_include_directories(fate_native_npr_stage_compare_test PRIVATE src)
add_test(NAME fate_native_npr_stage_compare COMMAND fate_native_npr_stage_compare_test)
add_executable(fate_native_npr_pass_schedule_test tests/native_npr_pass_schedule_test.cpp)
target_include_directories(fate_native_npr_pass_schedule_test PRIVATE src)
add_test(NAME fate_native_npr_pass_schedule COMMAND fate_native_npr_pass_schedule_test)
add_executable(fate_native_npr_overlay_order_test tests/native_npr_overlay_order_test.cpp)
target_include_directories(fate_native_npr_overlay_order_test PRIVATE src)
add_test(NAME fate_native_npr_overlay_order COMMAND fate_native_npr_overlay_order_test)
add_executable(fate_native_eye_overlay_profile_test tests/native_eye_overlay_profile_test.cpp)
target_include_directories(fate_native_eye_overlay_profile_test PRIVATE src)
target_include_directories(fate_native_eye_overlay_profile_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_eye_overlay_profile COMMAND fate_native_eye_overlay_profile_test)
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_npr_stage_png_decode
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_npr_stage_png_decode_test.py")
endif()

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
add_library(fate_native_character_motion STATIC src/native_character_motion.cpp src/animation_pose.cpp src/native_support_foot.cpp src/native_support_skin.cpp src/native_visual_swing_arc.cpp src/native_art_pose_scale.cpp)
target_include_directories(fate_native_character_motion PUBLIC src)
target_link_libraries(fate_native_character_motion PUBLIC ozz_animation ozz_animation_offline)
target_link_libraries(fate_native_room PRIVATE fate_native_character_motion)
add_executable(fate_native_sprint_pose_test tests/native_sprint_pose_test.cpp)
target_link_libraries(fate_native_sprint_pose_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_sprint_pose COMMAND fate_native_sprint_pose_test)


add_library(fate_native_garment_contacts STATIC src/native_garment_contacts.cpp src/native_garment_layers.cpp)
add_executable(fate_native_garment_layers_test tests/native_garment_layers_test.cpp)
target_link_libraries(fate_native_garment_layers_test PRIVATE fate_native_garment_contacts)
add_test(NAME fate_native_under_garment_layer COMMAND fate_native_garment_layers_test)
target_include_directories(fate_native_garment_contacts PUBLIC src)
add_executable(fate_native_door_audio_test tests/native_door_audio_test.cpp src/audio_engine.cpp)
target_include_directories(fate_native_door_audio_test PRIVATE src)
target_link_libraries(fate_native_door_audio_test PRIVATE miniaudio)
add_test(NAME fate_native_door_audio COMMAND fate_native_door_audio_test)
add_executable(fate_native_garment_contacts_test tests/native_garment_contacts_test.cpp)
target_link_libraries(fate_native_garment_contacts_test PRIVATE fate_native_garment_contacts)
add_test(NAME fate_native_garment_contacts COMMAND fate_native_garment_contacts_test)
add_executable(fate_native_peer_garment_audit_test tests/native_peer_garment_audit_test.cpp)
target_link_libraries(fate_native_peer_garment_audit_test PRIVATE fate_native_garment_contacts bx)
add_test(NAME fate_native_peer_garment_audit COMMAND fate_native_peer_garment_audit_test)
# The flag is explicitly rejected by the real native smoke entry before a world is created.
add_test(NAME fate_native_peer_garment_audit_invalid_mode
    COMMAND "${CMAKE_COMMAND}" -E env FATE_NATIVE_PEER_GARMENT_AUDIT=invalid
        $<TARGET_FILE:fate_native_room> --smoke-project-headless "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
set_tests_properties(fate_native_peer_garment_audit_invalid_mode PROPERTIES WILL_FAIL TRUE)

add_library(fate_native_scene_renderer STATIC src/scene_renderer.cpp src/character_gpu.cpp)
target_link_libraries(fate_native_scene_renderer PUBLIC fate_native_viewport fate_native_project fate_native_garment_contacts bx PRIVATE bimg_decode)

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
    target_link_libraries(fate_native_scene_viewport_test PRIVATE fate_native_authoring fate_native_scene_renderer fate_native_project)
    add_test(NAME fate_native_vulkan_scene_viewport
        COMMAND fate_native_scene_viewport_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_test(NAME fate_native_vulkan_viewport_coverage
        COMMAND fate_native_scene_viewport_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json" --coverage)
    add_test(NAME fate_native_vulkan_empty_editor_viewport
        COMMAND fate_native_scene_viewport_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json" --empty)
    set_tests_properties(fate_native_vulkan_viewport_coverage fate_native_vulkan_empty_editor_viewport
        PROPERTIES TIMEOUT 60 LABELS graphics)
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
    set(FATE_NATIVE_TEST_AUTHORED_FACADE_GLB "" CACHE FILEPATH "Optional pinned CC0 Quaternius facade normalized to GLB")
    if(FATE_NATIVE_TEST_AUTHORED_FACADE_GLB)
        file(SHA256 "${FATE_NATIVE_TEST_AUTHORED_FACADE_GLB}" fate_facade_hash)
        if(NOT fate_facade_hash STREQUAL "80fd1f11deb55d62878be5e434cbba9bdd4f1b4183145c446d2560317ca2cfd5")
            message(FATAL_ERROR "The supplied authored facade does not match the pinned CC0 GLB fixture.")
        endif()
        add_test(NAME fate_native_vulkan_authored_facade_glass
            COMMAND "$<TARGET_FILE:fate_native_scene_viewport_test>" "${FATE_NATIVE_TEST_AUTHORED_FACADE_GLB}"
                --authored-facade-glass)
        set_tests_properties(fate_native_vulkan_authored_facade_glass PROPERTIES TIMEOUT 30 LABELS graphics)
    endif()
    add_test(NAME fate_native_vulkan_static_scene_blend
        COMMAND "$<TARGET_FILE:fate_native_scene_viewport_test>" --static-blend)
    set_tests_properties(fate_native_vulkan_static_scene_blend PROPERTIES TIMEOUT 30 LABELS graphics)
    if(Python3_Interpreter_FOUND AND UNIX)
        add_test(NAME fate_native_vulkan_static_scene_texture_blend
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/static_scene_texture_test.py"
                "$<TARGET_FILE:fate_native_scene_viewport_test>" --graphics-blend)
        set_tests_properties(fate_native_vulkan_static_scene_texture_blend PROPERTIES TIMEOUT 30 LABELS graphics)
        add_test(NAME fate_native_vulkan_static_scene_texture
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/static_scene_texture_test.py"
                "$<TARGET_FILE:fate_native_scene_viewport_test>" --graphics)
        set_tests_properties(fate_native_vulkan_static_scene_texture PROPERTIES TIMEOUT 30 LABELS graphics)
        add_test(NAME fate_native_vulkan_static_texture_mips
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/static_scene_texture_test.py"
                "$<TARGET_FILE:fate_native_scene_viewport_test>" --graphics-mips)
        set_tests_properties(fate_native_vulkan_static_texture_mips PROPERTIES TIMEOUT 60 LABELS graphics)
        add_test(NAME fate_native_vulkan_cooked_scene_bundle
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_revision_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --graphics)
        set_tests_properties(fate_native_vulkan_cooked_scene_bundle PROPERTIES TIMEOUT 60 LABELS graphics)
        add_test(NAME fate_native_vulkan_doorless_bundle
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_doorless_bundle_test.py"
                "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --graphics)
        set_tests_properties(fate_native_vulkan_doorless_bundle PROPERTIES TIMEOUT 120 LABELS graphics)
    endif()
    set_tests_properties(fate_native_vulkan_offscreen fate_native_vulkan_viewport_target fate_native_vulkan_scene_viewport fate_native_vulkan_two_doors
        PROPERTIES TIMEOUT 60 LABELS graphics)
endif()

# Use the canonical preset files as exact bytes. The editor can initialize
# a new project even when launched outside a source checkout.
set(FATE_BUILTIN_FIDELITY_BYTES "")
foreach(preset IN ITEMS classic-cel bishoujo volumetric-anime)
    string(REPLACE "-" "_" var "${preset}")
    foreach(kind IN ITEMS preset ramp)
        if(kind STREQUAL "preset")
            set(suffix ".json")
        else()
            set(suffix ".ramp.json")
        endif()
        set(input "${CMAKE_CURRENT_SOURCE_DIR}/../style/profiles/anime/native-fidelity/${preset}${suffix}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
        file(READ "${input}" bytes HEX)
        string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
        string(APPEND FATE_BUILTIN_FIDELITY_BYTES "inline constexpr unsigned char ${var}_${kind}[]{${bytes}};\n")
    endforeach()
endforeach()
configure_file(cmake/native_builtin_fidelity.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/native_builtin_fidelity.h" @ONLY)
unset(FATE_BUILTIN_FIDELITY_BYTES)
set(trigger_manifest "${CMAKE_CURRENT_SOURCE_DIR}/../systems/brick/packages/trigger_zone/manifest.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${trigger_manifest}")
file(READ "${trigger_manifest}" FATE_TRIGGER_MANIFEST_BYTES HEX)
string(REGEX REPLACE "(..)" "0x\\1," FATE_TRIGGER_MANIFEST_BYTES "${FATE_TRIGGER_MANIFEST_BYTES}")
file(SHA256 "${trigger_manifest}" FATE_TRIGGER_MANIFEST_SHA256)
configure_file(cmake/native_builtin_trigger_zone.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/native_builtin_trigger_zone.h" @ONLY)
unset(FATE_TRIGGER_MANIFEST_BYTES)
unset(FATE_TRIGGER_MANIFEST_SHA256)


add_library(fate_native_project STATIC
    src/anime_ramp.cpp
    src/native_owned_fidelity_grade.cpp
    src/native_project.cpp
    src/native_scene_feature_motion.cpp
    src/native_glb_motion.cpp
    src/native_skinned_character.cpp
    src/native_character_identity.cpp
    src/native_original_character_cook.cpp
    src/native_art_pose_topology.cpp
    src/native_vrm_spring.cpp
    src/native_character_spring_pose.cpp
    src/spring_tip_step.cpp
    src/native_motion_smear.cpp
    src/native_smear_attachment.cpp
    src/native_sprint_burst.cpp
    src/scene_geometry.cpp
)
target_include_directories(fate_native_project PUBLIC src)
target_include_directories(fate_native_project SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}" "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_project PRIVATE picosha2 fate_native_character_motion fate_native_navigation fate_native_garment_contacts)
# Explicit reviewed original DCC Cook command; no separate runtimes or automatic source signing.
add_executable(fate_native_dcc_reviewed_cook authoring/character/native_dcc_reviewed_cook.cpp)
target_include_directories(fate_native_dcc_reviewed_cook SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_dcc_reviewed_cook PRIVATE fate_native_project picosha2)
include(cmake/studio_project_bundle_test.cmake)

# Runtime consumers (including scene rendering and garment simulation) load
# validated project data without the editor's mutation/serialization code.
# Authoring intentionally reuses the same loader for transactional validation;
# the dependency direction must stay authoring -> project, never the reverse.
add_library(fate_native_authoring STATIC
    src/native_edit_session.cpp
    src/native_recipe_save.cpp
    src/native_reviewed_move_motion.cpp
    src/native_reviewed_base_color.cpp
    src/native_primary_character_revision.cpp
    src/native_eye_gaze_preview.cpp
    src/native_asset_inspection.cpp
    src/native_asset_readiness.cpp
)
target_include_directories(fate_native_authoring PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_include_directories(fate_native_authoring SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_authoring PUBLIC fate_native_project
    PRIVATE picosha2 fate_native_character_motion fate_native_navigation)
if(Python3_Interpreter_FOUND AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(fate_native_scene_motion_bind_test tests/native_scene_motion_bind_test.cpp)
    target_link_libraries(fate_native_scene_motion_bind_test PRIVATE fate_native_authoring picosha2)
    target_include_directories(fate_native_scene_motion_bind_test SYSTEM PRIVATE
        "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    add_test(NAME fate_native_scene_motion_bind
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_motion_bind_fixture.py"
            "$<TARGET_FILE:fate_native_scene_motion_bind_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_scene_motion_bind PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
endif()

# Actual private original asset revision exercise (no fixture redistribution).
option(FATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST "Build reviewed primary revision transaction test" OFF)
if(FATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST)
    add_executable(fate_native_primary_character_revision_test tests/native_primary_character_revision_test.cpp)
    target_include_directories(fate_native_primary_character_revision_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_primary_character_revision_test PRIVATE fate_native_authoring)
endif()

# Optional actual private source fixture; inspector never imports or signs.
set(FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT "" CACHE FILEPATH "Private original saved bound asset Project")
set(FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE "" CACHE FILEPATH "Private independently cooked unbound candidate Project")
add_executable(fate_native_asset_readiness_test tests/native_asset_readiness_test.cpp)
target_link_libraries(fate_native_asset_readiness_test PRIVATE fate_native_authoring)
add_test(NAME fate_native_asset_readiness COMMAND fate_native_asset_readiness_test)
if(FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT)
    add_test(NAME fate_native_asset_readiness_original COMMAND fate_native_asset_readiness_test "${FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT}")
endif()
if(FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT AND FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE)
    if(NOT Python3_EXECUTABLE)
        message(FATAL_ERROR "Actual asset inspection test needs Python interpreter")
    endif()
    add_executable(fate_native_asset_inspection_test tests/native_asset_inspection_test.cpp)
    target_include_directories(fate_native_asset_inspection_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_asset_inspection_test PRIVATE fate_native_authoring picosha2)
    add_test(NAME fate_native_asset_inspection
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_asset_inspection_test.py"
            "$<TARGET_FILE:fate_native_asset_inspection_test>"
            "${FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT}" "${FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE}")
    set_tests_properties(fate_native_asset_inspection PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS original_creator)
elseif(FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT OR FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE)
    message(FATAL_ERROR "Asset inspection fixture requires both original and distinct candidate Projects")
endif()

include(cmake/real_scene_actor_reload_test.cmake)

# Reviewed private artist Face resource revision uses existing signed authoring.
add_executable(fate_native_reviewed_face_field authoring/character/native_reviewed_face_field.cpp)
target_include_directories(fate_native_reviewed_face_field SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_reviewed_face_field PRIVATE fate_native_authoring picosha2)
add_executable(fate_native_reviewed_original_move authoring/character/native_reviewed_original_move.cpp)
target_include_directories(fate_native_reviewed_original_move SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_reviewed_original_move PRIVATE fate_native_authoring picosha2)
# Separate opt-in original Body-v02 Creator endpoint audit. New topology is
# still a diagnostic; no path imports or signs the old Project.
set(FATE_NATIVE_TEST_ORIGINAL_BODY_V02_BASELINE_PROJECT "" CACHE FILEPATH "Reviewed original editable full-head baseline Project")
set(FATE_NATIVE_TEST_ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT "" CACHE FILEPATH "Reviewed separate editable Body-v02 diagnostic Project")
if(FATE_NATIVE_TEST_ORIGINAL_BODY_V02_BASELINE_PROJECT AND FATE_NATIVE_TEST_ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT)
    add_executable(fate_native_original_body_v02_endpoint_test tests/native_original_body_v02_endpoint_test.cpp)
    target_link_libraries(fate_native_original_body_v02_endpoint_test PRIVATE fate_native_project)
    add_test(NAME fate_native_original_body_v02_endpoints COMMAND fate_native_original_body_v02_endpoint_test
        "${FATE_NATIVE_TEST_ORIGINAL_BODY_V02_BASELINE_PROJECT}" "${FATE_NATIVE_TEST_ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT}")
    set_tests_properties(fate_native_original_body_v02_endpoints PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
elseif(FATE_NATIVE_TEST_ORIGINAL_BODY_V02_BASELINE_PROJECT OR FATE_NATIVE_TEST_ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT)
    message(FATAL_ERROR "Body-v02 endpoint check requires original and reviewed diagnostic Project")
endif()

# V03 lower-body topology is explicitly a new physical diagnostic; compare
# the native selected indices against actual cooked mesh, never old cage IDs.
set(FATE_NATIVE_TEST_ORIGINAL_BODY_V03_BASELINE_PROJECT "" CACHE FILEPATH "Prior V02 independently cooked physical Project")
set(FATE_NATIVE_TEST_ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT "" CACHE FILEPATH "V03 separately cooked physical Project")
if(FATE_NATIVE_TEST_ORIGINAL_BODY_V03_BASELINE_PROJECT AND FATE_NATIVE_TEST_ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT)
    add_executable(fate_native_original_body_v03_contact_test tests/native_original_body_v03_contact_test.cpp)
    target_link_libraries(fate_native_original_body_v03_contact_test PRIVATE fate_native_project)
    add_test(NAME fate_native_original_body_v03_contact COMMAND fate_native_original_body_v03_contact_test
        "${FATE_NATIVE_TEST_ORIGINAL_BODY_V03_BASELINE_PROJECT}" "${FATE_NATIVE_TEST_ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT}")
    set_tests_properties(fate_native_original_body_v03_contact PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
elseif(FATE_NATIVE_TEST_ORIGINAL_BODY_V03_BASELINE_PROJECT OR FATE_NATIVE_TEST_ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT)
    message(FATAL_ERROR "Body-v03 contact check requires prior and new separately cooked physical Project")
endif()

# Exact optional private source fixture; runtime Ozz dump and independent BVH,
# not a shipped production hair asset or visual approval.
option(FATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT "Build actual native L04 technical hair pose dump" OFF)
if(FATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT)
    add_executable(fate_native_original_hair_l04_pose_dump tests/native_original_hair_l04_pose_dump.cpp)
    target_include_directories(fate_native_original_hair_l04_pose_dump SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_original_hair_l04_pose_dump PRIVATE fate_native_project picosha2)
endif()


# Explicit unsigned Ozz review path; no Project staging, signatures, shipping
# or render dependency. Optional source fixture is private and external.
option(FATE_NATIVE_BUILD_FULLRUN_OZZ_PROBE "Build actual unsigned native fullrun Ozz diagnostic" OFF)
if(FATE_NATIVE_BUILD_FULLRUN_OZZ_PROBE)
    add_executable(fate_native_reviewed_fullrun_ozz_probe tests/native_reviewed_fullrun_ozz_probe.cpp)
    target_include_directories(fate_native_reviewed_fullrun_ozz_probe SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_reviewed_fullrun_ozz_probe PRIVATE fate_native_project picosha2)
endif()

add_executable(fate_native_reviewed_base_face_revision authoring/character/native_reviewed_base_face_revision.cpp)
target_include_directories(fate_native_reviewed_base_face_revision SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_reviewed_base_face_revision PRIVATE fate_native_authoring picosha2)


# This executable deliberately has no dependency on authoring or rendering.
# Linking the full project loader and decoding a real checked-in fixture
# provides an independent runtime-side boundary regression.
add_executable(fate_native_project_readonly_test tests/native_project_readonly_test.cpp)
target_link_libraries(fate_native_project_readonly_test PRIVATE fate_native_project)
add_test(NAME fate_native_project_readonly COMMAND fate_native_project_readonly_test
    "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_executable(fate_native_character_identity_test tests/native_character_identity_test.cpp)
target_link_libraries(fate_native_character_identity_test PRIVATE fate_native_project)
add_test(NAME fate_native_character_identity COMMAND fate_native_character_identity_test)
# Editor-only unrigged surface decode proof, no renderer/Project admission.
add_executable(fate_native_static_character_inspection_test tests/native_static_character_inspection_test.cpp)
target_include_directories(fate_native_static_character_inspection_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_static_character_inspection_test PRIVATE fate_native_project picosha2)
add_test(NAME fate_native_static_character_inspection COMMAND fate_native_static_character_inspection_test)
add_executable(fate_native_character_bodyfit_test tests/native_character_bodyfit_test.cpp)
target_link_libraries(fate_native_character_bodyfit_test PRIVATE fate_native_project)
add_test(NAME fate_native_character_bodyfit COMMAND fate_native_character_bodyfit_test)

# Unsigned explicit artist gaze math, separate from runtime animation.
add_executable(fate_native_edit_eye_overlay_order_test tests/edit_eye_overlay_order_test.cpp)
target_include_directories(fate_native_edit_eye_overlay_order_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_edit_eye_overlay_order_test PRIVATE fate_native_authoring)
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_edit_eye_overlay_order
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_edit_eye_overlay_order_fixture.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_edit_eye_overlay_order_test>")
    set_tests_properties(fate_native_edit_eye_overlay_order PROPERTIES TIMEOUT 90)
endif()
add_executable(fate_native_eye_gaze_preview_test tests/native_eye_gaze_preview_test.cpp)
target_include_directories(fate_native_eye_gaze_preview_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_eye_gaze_preview_test PRIVATE fate_native_authoring)
add_test(NAME fate_native_eye_gaze_preview COMMAND fate_native_eye_gaze_preview_test)
# Versioned review-only sewn companion policy. Does not enable runtime loader.
add_executable(fate_native_sewn_identity_review_test
    tests/native_sewn_identity_review_test.cpp src/native_sewn_identity_review.cpp)
target_link_libraries(fate_native_sewn_identity_review_test PRIVATE fate_native_project)
add_test(NAME fate_native_sewn_identity_review COMMAND fate_native_sewn_identity_review_test)
add_executable(fate_native_character_appearance_identity_test tests/native_character_appearance_identity_test.cpp)
target_link_libraries(fate_native_character_appearance_identity_test PRIVATE fate_native_project)
add_test(NAME fate_native_character_appearance_identity COMMAND fate_native_character_appearance_identity_test)
add_executable(fate_native_character_appearance_editor_test tests/native_character_appearance_editor_test.cpp)
target_link_libraries(fate_native_character_appearance_editor_test PRIVATE fate_native_authoring)
add_executable(fate_native_character_identity_editor_test tests/native_character_identity_editor_test.cpp)
target_link_libraries(fate_native_character_identity_editor_test PRIVATE fate_native_authoring)
add_executable(fate_native_character_identity_preview_test tests/native_character_identity_preview_test.cpp)
target_link_libraries(fate_native_character_identity_preview_test PRIVATE fate_native_authoring)
add_executable(fate_native_character_face_width_editor_test tests/native_character_face_width_editor_test.cpp)
target_link_libraries(fate_native_character_face_width_editor_test PRIVATE fate_native_authoring)
add_executable(fate_native_character_eye_shape_editor_test tests/native_character_eye_shape_editor_test.cpp)
target_link_libraries(fate_native_character_eye_shape_editor_test PRIVATE fate_native_authoring)

# Recovery: original authored Creator acceptance suites use independent signed fixture copies.
set(FATE_NATIVE_TEST_ORIGINAL_CREATOR_PROJECT "" CACHE FILEPATH "Signed original Creator fixture")
set(FATE_NATIVE_TEST_ORIGINAL_BODY_PROJECT "" CACHE FILEPATH "Signed original body family fixture")
set(FATE_NATIVE_TEST_ORIGINAL_BODY_NEGATIVE_PROJECT "" CACHE FILEPATH "Signed invalid body variant")
set(FATE_NATIVE_TEST_ORIGINAL_HEIGHT_PROJECT "" CACHE FILEPATH "Signed original height fixture")
set(FATE_NATIVE_TEST_ORIGINAL_HEIGHT_NEGATIVE_PROJECT "" CACHE FILEPATH "Signed invalid height template")
set(FATE_NATIVE_TEST_ORIGINAL_MOTION_PROJECT "" CACHE FILEPATH "Signed original action family")
set(FATE_NATIVE_TEST_ORIGINAL_MOTION_NEGATIVE_PROJECTS "" CACHE STRING "Four signed invalid original action fixtures")
function(fate_original_creator_test target name source fixture mode timeout)
    add_executable(${target} "authoring/character/${source}")
    target_include_directories(${target} SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(${target} PRIVATE fate_native_authoring)
    add_test(NAME ${name} COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_creator_fixture_test.py" "$<TARGET_FILE:${target}>" "${fixture}" "${mode}")
    set_tests_properties(${name} PROPERTIES TIMEOUT ${timeout} LABELS original_creator RUN_SERIAL TRUE)
endfunction()
if(FATE_NATIVE_TEST_ORIGINAL_CREATOR_PROJECT AND Python3_Interpreter_FOUND)
    fate_original_creator_test(fate_native_original_creator_base_test fate_native_original_creator_base_test native-original-base-family-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_CREATOR_PROJECT}" base 75)
    fate_original_creator_test(fate_native_original_creator_hair_test fate_native_original_creator_hair_test native-original-hair-palette-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_CREATOR_PROJECT}" hair 75)
    fate_original_creator_test(fate_native_original_creator_skin_test fate_native_original_creator_skin_test native-original-skin-palette-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_CREATOR_PROJECT}" skin 75)
endif()
if(FATE_NATIVE_TEST_ORIGINAL_BODY_PROJECT AND Python3_Interpreter_FOUND)
    fate_original_creator_test(fate_native_original_creator_body_test fate_native_original_creator_body_test native-original-body-family-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_BODY_PROJECT}" body 120)
    fate_original_creator_test(fate_native_original_creator_eyelids_test fate_native_original_creator_eyelids_test native-original-eyelid-cook-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_BODY_PROJECT}" eyelids 420)
    if(FATE_NATIVE_TEST_ORIGINAL_BODY_NEGATIVE_PROJECT)
        add_test(NAME fate_native_original_creator_body_reject_test COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_creator_fixture_test.py" "$<TARGET_FILE:fate_native_original_creator_body_test>" "${FATE_NATIVE_TEST_ORIGINAL_BODY_NEGATIVE_PROJECT}" body-reject)
        set_tests_properties(fate_native_original_creator_body_reject_test PROPERTIES TIMEOUT 75 LABELS original_creator RUN_SERIAL TRUE)
    endif()
endif()
if(FATE_NATIVE_TEST_ORIGINAL_HEIGHT_PROJECT AND Python3_Interpreter_FOUND)
    fate_original_creator_test(fate_native_original_creator_height_test fate_native_original_creator_height_test native-original-height-selection-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_HEIGHT_PROJECT}" height 180)
    if(FATE_NATIVE_TEST_ORIGINAL_HEIGHT_NEGATIVE_PROJECT)
        fate_original_creator_test(fate_native_original_creator_height_reject_test fate_native_original_creator_height_reject_test native-original-height-negative-proof.cpp "${FATE_NATIVE_TEST_ORIGINAL_HEIGHT_NEGATIVE_PROJECT}" height-reject 90)
    endif()
endif()
if(FATE_NATIVE_TEST_ORIGINAL_MOTION_PROJECT AND Python3_Interpreter_FOUND)
    add_executable(fate_native_original_motion_guard_proof authoring/character/native_original_motion_guard_proof.cpp)
    target_include_directories(fate_native_original_motion_guard_proof PRIVATE src)
    target_include_directories(fate_native_original_motion_guard_proof SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    add_executable(fate_native_original_creator_motion_test authoring/character/native-original-motion-selection-proof.cpp)
    target_include_directories(fate_native_original_creator_motion_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_original_creator_motion_test PRIVATE fate_native_authoring)
    add_test(NAME fate_native_original_creator_motion_test COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_motion_fixture_test.py" "$<TARGET_FILE:fate_native_original_creator_motion_test>" positive "${FATE_NATIVE_TEST_ORIGINAL_MOTION_PROJECT}")
    set_tests_properties(fate_native_original_creator_motion_test PROPERTIES TIMEOUT 180 LABELS original_creator RUN_SERIAL TRUE)
    if(FATE_NATIVE_TEST_ORIGINAL_MOTION_NEGATIVE_PROJECTS)
        add_executable(fate_native_original_creator_motion_reject_test authoring/character/native-original-motion-negative-proof.cpp)
        target_link_libraries(fate_native_original_creator_motion_reject_test PRIVATE fate_native_authoring)
        add_test(NAME fate_native_original_creator_motion_reject_test COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_motion_fixture_test.py" "$<TARGET_FILE:fate_native_original_creator_motion_reject_test>" negative ${FATE_NATIVE_TEST_ORIGINAL_MOTION_NEGATIVE_PROJECTS})
        set_tests_properties(fate_native_original_creator_motion_reject_test PROPERTIES TIMEOUT 120 LABELS original_creator RUN_SERIAL TRUE)
    endif()
endif()
add_executable(fate_native_artist_region_test tests/native_artist_region_test.cpp)
target_include_directories(fate_native_artist_region_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_artist_region_test PRIVATE fate_native_project)
add_test(NAME fate_native_artist_region COMMAND fate_native_artist_region_test)


if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_profile_cadence
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_profile_cadence_test.py")
    add_test(NAME fate_native_swing_retime_authoring_tool
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/../tools/native_motion/test_retime_swing_phase.py")
    set_tests_properties(fate_native_swing_retime_authoring_tool PROPERTIES TIMEOUT 15)
    add_test(NAME fate_native_flight_arc_authoring_tool
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/../tools/native_motion/test_author_flight_arc.py")
    set_tests_properties(fate_native_flight_arc_authoring_tool PROPERTIES TIMEOUT 15)
    add_test(NAME fate_native_scene_shadow_profile
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_shadow_profile_test.py"
            "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_scene_shadow_profile PROPERTIES TIMEOUT 35)
    add_executable(fate_native_glb_motion_test tests/native_glb_motion_test.cpp)
    target_link_libraries(fate_native_glb_motion_test PRIVATE fate_native_project)
    target_include_directories(fate_native_glb_motion_test SYSTEM PRIVATE
        "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    add_test(NAME fate_native_same_rig_glb_motion
        COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}"
        "-DMAKE_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/tests/make_same_rig_motion_fixture.py"
        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/same-rig-motion-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_glb_motion_test>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_same_rig_motion.cmake")
endif()

# Generic nonhumanoid rig CPU/reload acceptance, separate from legacy Creator.
include(cmake/nonhuman_rig_probe.cmake)
# Ordinary display-feature source audit shares the existing generic semantic validator.
target_link_libraries(fate_native_project PRIVATE fate_native_generic_rig_semantics)
if(Python3_Interpreter_FOUND AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(fate_native_scene_feature_audit_test tests/native_scene_feature_audit_test.cpp)
    target_include_directories(fate_native_scene_feature_audit_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_scene_feature_audit_test PRIVATE fate_native_project picosha2)
    add_test(NAME fate_native_scene_feature_audit COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_feature_audit_fixture.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_scene_feature_audit_test>)
    set_tests_properties(fate_native_scene_feature_audit PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
endif()


add_executable(fate_native_character_pose_exposure_test tests/character_pose_exposure_test.cpp)
target_include_directories(fate_native_character_pose_exposure_test PRIVATE src)
add_test(NAME fate_native_character_pose_exposure COMMAND fate_native_character_pose_exposure_test)
add_executable(fate_native_actor_hitstop_test tests/actor_hitstop_test.cpp)
target_include_directories(fate_native_actor_hitstop_test PRIVATE src)
add_test(NAME fate_native_actor_hitstop COMMAND fate_native_actor_hitstop_test)
add_executable(fate_native_ribbon_history_test tests/native_ribbon_history_test.cpp)
target_include_directories(fate_native_ribbon_history_test PRIVATE src)
add_test(NAME fate_native_ribbon_history COMMAND fate_native_ribbon_history_test)
add_executable(fate_native_ribbon_exposure_test tests/native_ribbon_exposure_test.cpp)
target_link_libraries(fate_native_ribbon_exposure_test PRIVATE fate_native_project)
add_test(NAME fate_native_ribbon_exposure COMMAND fate_native_ribbon_exposure_test)
add_executable(fate_native_sprint_ribbon_test tests/native_sprint_ribbon_test.cpp)
target_include_directories(fate_native_sprint_ribbon_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_sprint_ribbon_test PRIVATE fate_native_project)
add_test(NAME fate_native_sprint_ribbon COMMAND fate_native_sprint_ribbon_test)
add_executable(fate_native_impact_frame_test tests/native_impact_frame_test.cpp)
target_include_directories(fate_native_impact_frame_test PRIVATE src)
add_test(NAME fate_native_impact_frame COMMAND fate_native_impact_frame_test)
add_executable(fate_native_practice_contact_test tests/native_practice_contact_test.cpp)
target_include_directories(fate_native_practice_contact_test PRIVATE src)
add_test(NAME fate_native_practice_contact COMMAND fate_native_practice_contact_test)

add_executable(fate_native_static_texture_mip_cpu_test tests/static_texture_mips_test.cpp)
target_include_directories(fate_native_static_texture_mip_cpu_test PRIVATE src)
add_test(NAME fate_native_static_texture_mip_cpu COMMAND fate_native_static_texture_mip_cpu_test)
add_executable(fate_native_character_normal_palette_test tests/character_normal_palette_test.cpp)
target_include_directories(fate_native_character_normal_palette_test PRIVATE src)
target_link_libraries(fate_native_character_normal_palette_test PRIVATE bx)
add_test(NAME fate_native_character_normal_palette COMMAND fate_native_character_normal_palette_test)
add_executable(fate_native_character_ramp_guide_test tests/character_ramp_guide_test.cpp)
target_include_directories(fate_native_character_ramp_guide_test PRIVATE src)
add_test(NAME fate_native_character_ramp_guide COMMAND fate_native_character_ramp_guide_test)
add_executable(fate_native_character_bind_position_cache_test tests/character_bind_position_cache_test.cpp)
target_link_libraries(fate_native_character_bind_position_cache_test PRIVATE fate_native_project)
add_test(NAME fate_native_character_bind_position_cache COMMAND fate_native_character_bind_position_cache_test)

add_executable(fate_native_sprint_physics_test tests/native_sprint_physics_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_sprint_physics_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_sprint_physics COMMAND fate_native_sprint_physics_test)
add_executable(fate_native_player_turn_drive_physics_test tests/native_player_turn_drive_physics_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_player_turn_drive_physics_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_player_turn_drive_physics COMMAND fate_native_player_turn_drive_physics_test)
add_executable(fate_native_character_pair_physics_test tests/native_character_pair_physics_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_character_pair_physics_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_character_pair_physics COMMAND fate_native_character_pair_physics_test)
add_executable(fate_native_navigator_owner_test tests/native_navigator_owner_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_navigator_owner_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_navigator_owner COMMAND fate_native_navigator_owner_test)
add_executable(fate_native_multi_navigator_test tests/native_multi_navigator_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_multi_navigator_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_multi_navigator COMMAND fate_native_multi_navigator_test)
add_executable(fate_native_actor_frame_inputs_test tests/native_actor_frame_inputs_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_actor_frame_inputs_test PRIVATE fate_native_project fate_native_character_motion fate_native_navigation Jolt)
add_test(NAME fate_native_actor_frame_inputs COMMAND fate_native_actor_frame_inputs_test)

add_executable(fate_native_peer_camera_clearance_test tests/native_peer_camera_clearance_test.cpp)
target_include_directories(fate_native_peer_camera_clearance_test PRIVATE src)
add_test(NAME fate_native_peer_camera_clearance COMMAND fate_native_peer_camera_clearance_test)

if(Python3_Interpreter_FOUND)
    add_executable(fate_native_static_scene_texture_test tests/static_scene_texture_test.cpp)
    target_link_libraries(fate_native_static_scene_texture_test PRIVATE fate_native_project)
    add_test(NAME fate_native_static_scene_texture
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/static_scene_texture_test.py"
            "$<TARGET_FILE:fate_native_static_scene_texture_test>")
    set_tests_properties(fate_native_static_scene_texture PROPERTIES TIMEOUT 20)
    add_executable(fate_native_prop_collision_test tests/native_prop_collision_test.cpp src/physics_world.cpp)
    target_link_libraries(fate_native_prop_collision_test PRIVATE fate_native_authoring fate_native_project fate_native_navigation Jolt)
    add_test(NAME fate_native_prop_collision
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_prop_collision_test.py"
            "$<TARGET_FILE:fate_native_prop_collision_test>")
    set_tests_properties(fate_native_prop_collision PROPERTIES TIMEOUT 25)
endif()
# Opt-in real-street fixture (authored CC0 character and locally staged assets).
add_executable(fate_native_station_crossing_test tests/native_station_crossing_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_station_crossing_test PRIVATE fate_native_project fate_native_navigation Jolt)
set(FATE_NATIVE_STATION_CONTROL "" CACHE FILEPATH "Baseline native project descriptor with visual-only station")
set(FATE_NATIVE_STATION_TRAVERSABLE "" CACHE FILEPATH "Candidate native project descriptor with station support")
if(FATE_NATIVE_STATION_CONTROL AND FATE_NATIVE_STATION_TRAVERSABLE)
    add_test(NAME fate_native_station_crossing COMMAND fate_native_station_crossing_test
        "${FATE_NATIVE_STATION_CONTROL}" "${FATE_NATIVE_STATION_TRAVERSABLE}")
    set_tests_properties(fate_native_station_crossing PROPERTIES TIMEOUT 25)
endif()
set(FATE_NATIVE_GARDEN_CONTROL "" CACHE FILEPATH "Station project with visual-only garden crossings")
set(FATE_NATIVE_GARDEN_TRAVERSABLE "" CACHE FILEPATH "Candidate native project descriptor with garden support")
if(FATE_NATIVE_GARDEN_CONTROL AND FATE_NATIVE_GARDEN_TRAVERSABLE)
    add_test(NAME fate_native_garden_crossing COMMAND fate_native_station_crossing_test
        "${FATE_NATIVE_GARDEN_CONTROL}" "${FATE_NATIVE_GARDEN_TRAVERSABLE}" garden)
    set_tests_properties(fate_native_garden_crossing PROPERTIES TIMEOUT 25)
endif()
set(FATE_NATIVE_VISUAL_CONTROL "" CACHE FILEPATH "Verified playable street before a presentation-only asset edit")
set(FATE_NATIVE_VISUAL_CANDIDATE "" CACHE FILEPATH "Candidate native street with presentation-only asset edits")
if(FATE_NATIVE_VISUAL_CONTROL AND FATE_NATIVE_VISUAL_CANDIDATE)
    add_test(NAME fate_native_visual_collision_equivalence COMMAND fate_native_station_crossing_test
        "${FATE_NATIVE_VISUAL_CONTROL}" "${FATE_NATIVE_VISUAL_CANDIDATE}" visual-equivalent)
    set_tests_properties(fate_native_visual_collision_equivalence PROPERTIES TIMEOUT 25)
endif()
add_executable(fate_native_practice_physics_test tests/native_practice_physics_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_practice_physics_test PRIVATE fate_native_project fate_native_navigation Jolt)
add_test(NAME fate_native_practice_physics COMMAND fate_native_practice_physics_test)
add_executable(fate_native_player_camera_test tests/native_player_camera_test.cpp src/player_camera.cpp src/physics_world.cpp)
target_link_libraries(fate_native_player_camera_test PRIVATE fate_native_project fate_native_navigation Jolt SDL3::SDL3)
add_test(NAME fate_native_player_camera COMMAND fate_native_player_camera_test)
add_executable(fate_native_sprint_burst_test tests/native_sprint_burst_test.cpp)
target_link_libraries(fate_native_sprint_burst_test PRIVATE fate_native_project)
add_test(NAME fate_native_sprint_burst COMMAND fate_native_sprint_burst_test)
add_executable(fate_native_motion_smear_test tests/native_motion_smear_test.cpp)
target_link_libraries(fate_native_motion_smear_test PRIVATE fate_native_project)
add_test(NAME fate_native_motion_smear COMMAND fate_native_motion_smear_test)

add_executable(fate_native_character_secondary_clock_test tests/character_secondary_clock_test.cpp)
target_include_directories(fate_native_character_secondary_clock_test PRIVATE src)
add_test(NAME fate_native_character_secondary_clock COMMAND fate_native_character_secondary_clock_test)

add_executable(fate_native_character_spring_pose_test tests/native_character_spring_pose_test.cpp)
target_link_libraries(fate_native_character_spring_pose_test PRIVATE fate_native_project)
add_test(NAME fate_native_character_spring_pose COMMAND fate_native_character_spring_pose_test)
add_executable(fate_native_spring_yaw_wrap_test tests/native_spring_yaw_wrap_test.cpp)
target_link_libraries(fate_native_spring_yaw_wrap_test PRIVATE fate_native_project)
add_test(NAME fate_native_spring_yaw_wrap COMMAND fate_native_spring_yaw_wrap_test)

add_executable(fate_native_spring_tip_test tests/native_spring_tip_test.cpp)
target_link_libraries(fate_native_spring_tip_test PRIVATE fate_native_project)
add_test(NAME fate_native_spring_tip COMMAND fate_native_spring_tip_test)
add_executable(fate_native_support_foot_test tests/native_support_foot_test.cpp)
target_link_libraries(fate_native_support_foot_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_support_foot COMMAND fate_native_support_foot_test)
add_executable(fate_native_support_skin_test tests/native_support_skin_test.cpp)
target_link_libraries(fate_native_support_skin_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_support_skin COMMAND fate_native_support_skin_test)
add_executable(fate_native_reviewed_support_pivot_test tests/native_reviewed_support_pivot_test.cpp)
target_link_libraries(fate_native_reviewed_support_pivot_test PRIVATE fate_native_project fate_native_character_motion picosha2)
target_compile_definitions(fate_native_reviewed_support_pivot_test PRIVATE FATE_NATIVE_REVIEWED_SUPPORT_FULL_PROJECT=1)
target_include_directories(fate_native_reviewed_support_pivot_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_reviewed_support_pivot COMMAND fate_native_reviewed_support_pivot_test)
set(FATE_NATIVE_TEST_REVIEWED_PIVOT_PROJECT "" CACHE FILEPATH "Actual signed diagnostic Body-v03 geometry for reviewed sole pivot; no new gait admission")
if(FATE_NATIVE_TEST_REVIEWED_PIVOT_PROJECT)
    add_test(NAME fate_native_reviewed_support_pivot_geometry
        COMMAND fate_native_reviewed_support_pivot_test "${FATE_NATIVE_TEST_REVIEWED_PIVOT_PROJECT}")
endif()

add_executable(fate_native_stop_swing_clearance_test tests/native_stop_swing_clearance_test.cpp)
target_link_libraries(fate_native_stop_swing_clearance_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_stop_swing_clearance COMMAND fate_native_stop_swing_clearance_test)
add_executable(fate_native_visual_swing_arc_test tests/native_visual_swing_arc_test.cpp)
target_link_libraries(fate_native_visual_swing_arc_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_visual_swing_arc COMMAND fate_native_visual_swing_arc_test)

add_executable(fate_native_vrm_spring_test tests/native_vrm_spring_test.cpp)
target_link_libraries(fate_native_vrm_spring_test PRIVATE fate_native_project)
add_test(NAME fate_native_vrm_spring_import
    COMMAND fate_native_vrm_spring_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")

add_executable(fate_native_art_pose_scale_test tests/native_art_pose_scale_test.cpp)
target_link_libraries(fate_native_art_pose_scale_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_art_pose_scale COMMAND fate_native_art_pose_scale_test)
add_executable(fate_native_art_scale_guard_test tests/native_art_scale_guard_test.cpp)
target_link_libraries(fate_native_art_scale_guard_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_art_scale_guard COMMAND fate_native_art_scale_guard_test)

add_executable(fate_native_vertex_shadow_bias_test tests/native_vertex_shadow_bias_test.cpp)
target_link_libraries(fate_native_vertex_shadow_bias_test PRIVATE fate_native_project)
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_vertex_shadow_bias_import
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_vertex_shadow_bias_test.py"
            "$<TARGET_FILE:fate_native_vertex_shadow_bias_test>" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")
endif()

add_executable(fate_native_heading_turn_test tests/native_heading_turn_test.cpp)
target_include_directories(fate_native_heading_turn_test PRIVATE src)
add_test(NAME fate_native_heading_turn COMMAND fate_native_heading_turn_test)

add_executable(fate_native_player_turn_drive_test tests/native_player_turn_drive_test.cpp)
target_include_directories(fate_native_player_turn_drive_test PRIVATE src)
add_test(NAME fate_native_player_turn_drive COMMAND fate_native_player_turn_drive_test)
add_executable(fate_native_turn_step_test tests/native_turn_step_test.cpp)
target_include_directories(fate_native_turn_step_test PRIVATE src)
add_test(NAME fate_native_turn_step COMMAND fate_native_turn_step_test)
add_executable(fate_native_turn_layer_test tests/native_turn_layer_test.cpp)
target_link_libraries(fate_native_turn_layer_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_turn_layer COMMAND fate_native_turn_layer_test)

add_executable(fate_native_skinned_character_test tests/skinned_character_test.cpp)
target_link_libraries(fate_native_skinned_character_test PRIVATE fate_native_project)
add_test(NAME fate_native_skinned_character_weights COMMAND fate_native_skinned_character_test)
add_test(NAME fate_native_skinned_character_import
    COMMAND fate_native_skinned_character_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_skinned_character_morph_import
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_character_morph_import_test.py"
            "$<TARGET_FILE:fate_native_skinned_character_test>" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")
    add_test(NAME fate_native_vrm_expression_import
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_character_expression_import_test.py"
            "$<TARGET_FILE:fate_native_skinned_character_test>" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/skinned_triangle.glb")
    add_executable(fate_native_original_authored_expression_test tests/native_original_authored_expression_test.cpp)
    target_link_libraries(fate_native_original_authored_expression_test PRIVATE fate_native_project picosha2)
    add_test(NAME fate_native_original_authored_expression
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_authored_expression_test.py"
            "$<TARGET_FILE:fate_native_original_authored_expression_test>")
    set(FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND "" CACHE FILEPATH "Optional generated original B04 head/body/outfit Blender fixture")
    set(FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_GLB "" CACHE FILEPATH "Matching original B04 GLB for rig-preservation proof")
    if(FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND AND FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_GLB)
        find_program(FATE_NATIVE_DCC_BLENDER blender REQUIRED)
        add_executable(fate_native_original_dcc_head_bridge_test tests/native_original_dcc_head_bridge_test.cpp)
        target_link_libraries(fate_native_original_dcc_head_bridge_test PRIVATE fate_native_project picosha2)
        add_test(NAME fate_native_original_dcc_head_bridge
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_dcc_head_bridge_test.py"
                "${FATE_NATIVE_DCC_BLENDER}" "${FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND}"
                "${FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_GLB}" "$<TARGET_FILE:fate_native_original_dcc_head_bridge_test>")
        set_tests_properties(fate_native_original_dcc_head_bridge PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        add_executable(fate_native_original_dcc_base_color_test tests/native_original_dcc_base_color_test.cpp)
        target_link_libraries(fate_native_original_dcc_base_color_test PRIVATE fate_native_project picosha2)
        add_test(NAME fate_native_original_dcc_base_color
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_dcc_base_color_test.py"
                "${FATE_NATIVE_DCC_BLENDER}" "${FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND}"
                "$<TARGET_FILE:fate_native_original_dcc_base_color_test>")
        set_tests_properties(fate_native_original_dcc_base_color PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    elseif(FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND OR FATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_GLB)
        message(FATAL_ERROR "DCC head bridge test needs matching Blender and GLB fixtures")
    endif()
    set(FATE_NATIVE_TEST_DCC_B25_ARCHIVE "" CACHE FILEPATH "Owner's pinned historical B25 original physical catalogue archive")
    set(FATE_NATIVE_TEST_DCC_N130_ARCHIVE "" CACHE FILEPATH "Owner's pinned historical N130 scene closure archive")
    if(FATE_NATIVE_TEST_DCC_B25_ARCHIVE AND FATE_NATIVE_TEST_DCC_N130_ARCHIVE)
        find_program(FATE_NATIVE_DCC_BLENDER blender REQUIRED)
        add_executable(fate_native_original_dcc_physical_cook_test tests/native_original_dcc_physical_cook_test.cpp)
        add_executable(fate_native_original_full_head_expression_test tests/native_original_full_head_expression_test.cpp)
        target_link_libraries(fate_native_original_full_head_expression_test PRIVATE fate_native_project)
        add_dependencies(fate_native_original_dcc_physical_cook_test fate_native_dcc_reviewed_cook
            fate_native_reviewed_face_field fate_native_reviewed_base_face_revision fate_native_reviewed_original_move fate_native_original_full_head_expression_test)
        target_include_directories(fate_native_original_dcc_physical_cook_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
        target_link_libraries(fate_native_original_dcc_physical_cook_test PRIVATE fate_native_project picosha2)
        add_test(NAME fate_native_original_dcc_physical_cook
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_dcc_physical_cook_test.py"
                "${FATE_NATIVE_DCC_BLENDER}" "${FATE_NATIVE_TEST_DCC_B25_ARCHIVE}"
                "${FATE_NATIVE_TEST_DCC_N130_ARCHIVE}" "$<TARGET_FILE:fate_native_original_dcc_physical_cook_test>"
                "$<TARGET_FILE:fate_native_dcc_reviewed_cook>"
                "$<TARGET_FILE:fate_native_reviewed_face_field>" "$<TARGET_FILE:fate_native_reviewed_base_face_revision>"
                "$<TARGET_FILE:fate_native_reviewed_original_move>" "$<TARGET_FILE:fate_native_original_full_head_expression_test>")
        set_tests_properties(fate_native_original_dcc_physical_cook PROPERTIES TIMEOUT 1200 RUN_SERIAL TRUE)
        add_executable(fate_native_saved_hair_catalog_review_test tests/native_saved_hair_catalog_review_test.cpp)
        target_link_libraries(fate_native_saved_hair_catalog_review_test PRIVATE fate_native_authoring)
        add_test(NAME fate_native_saved_hair_catalog_review
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_saved_hair_catalog_review_test.py"
                "$<TARGET_FILE:fate_native_saved_hair_catalog_review_test>" "${FATE_NATIVE_TEST_DCC_B25_ARCHIVE}" "${FATE_NATIVE_TEST_DCC_N130_ARCHIVE}")
        set_tests_properties(fate_native_saved_hair_catalog_review PROPERTIES TIMEOUT 1200 RUN_SERIAL TRUE)
    elseif(FATE_NATIVE_TEST_DCC_B25_ARCHIVE OR FATE_NATIVE_TEST_DCC_N130_ARCHIVE)
        message(FATAL_ERROR "DCC physical Cook test needs both exact historical archives")
    endif()
    add_executable(fate_native_peer_expression_integration_test tests/native_peer_expression_integration_test.cpp)
    target_link_libraries(fate_native_peer_expression_integration_test PRIVATE fate_native_authoring)
    add_test(NAME fate_native_peer_expression_integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_peer_expression_integration_test.py"
            "$<TARGET_FILE:fate_native_peer_expression_integration_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_executable(fate_native_reserved_expression_camera_test tests/native_reserved_expression_camera_test.cpp)
    target_link_libraries(fate_native_reserved_expression_camera_test PRIVATE fate_native_project)
    add_test(NAME fate_native_reserved_expression_camera
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reserved_expression_camera_test.py"
            "$<TARGET_FILE:fate_native_reserved_expression_camera_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME fate_native_signed_camera_morph_binding
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_character_camera_morph_test.py"
            "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    add_test(NAME fate_native_signed_surface_ink
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_surface_ink_project_test.py"
            "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    add_test(NAME fate_native_connected_skin_split_preflight
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/test_connected_skin_split.py")
    set_tests_properties(fate_native_connected_skin_split_preflight PROPERTIES TIMEOUT 30)
    add_test(NAME fate_native_first_hair_band_preflight
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/pigment/test_review_first_hair_band.py")
    set_tests_properties(fate_native_first_hair_band_preflight PROPERTIES TIMEOUT 30)
    add_test(NAME fate_native_artist_pigment_resource_assembly
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/pigment/test_assemble_pigment_bundle.py")
    add_test(NAME fate_native_artist_pigment_synthetic_signed_loader
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/pigment/test_native_resource_fixture.py"
            "$<TARGET_FILE:fate_native_room>")
    set_tests_properties(fate_native_artist_pigment_resource_assembly PROPERTIES TIMEOUT 30)
    set_tests_properties(fate_native_artist_pigment_synthetic_signed_loader PROPERTIES TIMEOUT 120)
endif()
set(FATE_NATIVE_TEST_SHINO_VRM "" CACHE FILEPATH "Optional pinned CC0 Shino native character acceptance fixture")
include(cmake/project_v2_audit.cmake)
if(Python3_Interpreter_FOUND AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles" AND NOT CMAKE_CONFIGURATION_TYPES)
    add_test(NAME fate_native_project_v2_build_scope
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_build_scope_test.py"
            "${CMAKE_COMMAND}" "${CMAKE_CTEST_COMMAND}" "${CMAKE_GENERATOR}")
    set_tests_properties(fate_native_project_v2_build_scope PROPERTIES TIMEOUT 120)
endif()

if(FATE_NATIVE_TEST_SHINO_VRM)
    file(SHA256 "${FATE_NATIVE_TEST_SHINO_VRM}" fate_shino_actual)
    if(NOT fate_shino_actual STREQUAL "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5")
        message(FATAL_ERROR "The provided Shino fixture does not match the pinned source.")
    endif()
    add_test(NAME fate_native_skinned_character_shino
        COMMAND fate_native_skinned_character_test "${FATE_NATIVE_TEST_SHINO_VRM}" --pinned-shino)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND Python3_Interpreter_FOUND)
        add_executable(fate_native_shino_clip_conversion_test tests/native_shino_clip_conversion_test.cpp)
        target_link_libraries(fate_native_shino_clip_conversion_test PRIVATE fate_native_project picosha2)
        target_include_directories(fate_native_shino_clip_conversion_test SYSTEM PRIVATE
            "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
        add_test(NAME fate_native_shino_existing_clip_conversion
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_shino_clip_conversion_fixture.py"
                "$<TARGET_FILE:fate_native_shino_clip_conversion_test>" "${FATE_NATIVE_TEST_SHINO_VRM}"
                "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/shino_arm_motion_receipt.json")
        set_tests_properties(fate_native_shino_existing_clip_conversion PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
    endif()
endif()

add_executable(fate_native_static_geometry_placement_test tests/static_geometry_placement_test.cpp)
target_link_libraries(fate_native_static_geometry_placement_test PRIVATE fate_native_project)
add_test(NAME fate_native_static_geometry_placement_test COMMAND fate_native_static_geometry_placement_test)

if(Python3_Interpreter_FOUND)
    add_executable(fate_native_static_revision_test tests/native_static_revision_test.cpp)
    target_link_libraries(fate_native_static_revision_test PRIVATE fate_native_authoring)
    add_test(NAME fate_native_reviewed_static_revision COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_revision_test.py" "$<TARGET_FILE:fate_native_static_revision_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_reviewed_static_revision PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
    if(UNIX) # Exact owner/mode confinement for generated disposable CPU fixture.
        add_executable(fate_native_environment_revision_test tests/native_environment_revision_test.cpp)
        target_include_directories(fate_native_environment_revision_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
        target_link_libraries(fate_native_environment_revision_test PRIVATE fate_native_authoring picosha2)
        add_test(NAME fate_native_reviewed_environment_revision COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_environment_revision_test.py" "$<TARGET_FILE:fate_native_environment_revision_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_reviewed_environment_revision PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
        add_executable(fate_native_static_prop_group_test tests/native_static_prop_group_test.cpp)
        target_include_directories(fate_native_static_prop_group_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
        target_link_libraries(fate_native_static_prop_group_test PRIVATE fate_native_authoring picosha2)
        add_test(NAME fate_native_static_prop_group COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_prop_group_test.py" "$<TARGET_FILE:fate_native_static_prop_group_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_static_prop_group PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_executable(fate_native_paired_mood_fidelity_test tests/native_paired_mood_fidelity_test.cpp)
            target_include_directories(fate_native_paired_mood_fidelity_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_paired_mood_fidelity_test PRIVATE fate_native_authoring picosha2)
            add_test(NAME fate_native_reviewed_paired_mood_fidelity COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_paired_mood_fidelity_test.py" "$<TARGET_FILE:fate_native_paired_mood_fidelity_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_reviewed_paired_mood_fidelity PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
            add_executable(fate_native_cel_ramp_authoring_test tests/native_cel_ramp_authoring_test.cpp)
            target_include_directories(fate_native_cel_ramp_authoring_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_cel_ramp_authoring_test PRIVATE fate_native_authoring picosha2)
            add_test(NAME fate_native_cel_ramp_authoring COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_cel_ramp_authoring_fixture.py" "$<TARGET_FILE:fate_native_cel_ramp_authoring_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_cel_ramp_authoring PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
            add_executable(fate_native_static_prop_layout_test tests/native_static_prop_layout_test.cpp)
            target_include_directories(fate_native_static_prop_layout_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_static_prop_layout_test PRIVATE fate_native_authoring picosha2)
            add_test(NAME fate_native_static_prop_layout COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_prop_layout_test.py" "$<TARGET_FILE:fate_native_static_prop_layout_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_static_prop_layout PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
        endif()
    endif()
    add_executable(fate_native_saved_project_fork_test tests/native_saved_project_fork_test.cpp)
    target_link_libraries(fate_native_saved_project_fork_test PRIVATE fate_native_authoring)
    add_test(NAME fate_native_saved_project_fork COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_saved_project_fork_test.py" "$<TARGET_FILE:fate_native_saved_project_fork_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_saved_project_fork PROPERTIES TIMEOUT 160 RUN_SERIAL TRUE)
endif()

add_executable(fate_native_empty_project_test tests/empty_project_test.cpp)
target_link_libraries(fate_native_empty_project_test PRIVATE fate_native_authoring)
add_test(NAME fate_native_editor_empty_project
    COMMAND fate_native_empty_project_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(fate_native_editor_test tests/edit_session_test.cpp)
target_link_libraries(fate_native_editor_test PRIVATE fate_native_authoring)
add_test(NAME fate_native_editor_commands
    COMMAND fate_native_editor_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")

add_executable(fate_native_editor_append_test tests/native_edit_append_test.cpp)
target_link_libraries(fate_native_editor_append_test PRIVATE fate_native_authoring)
target_include_directories(fate_native_editor_append_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_editor_append
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-append-fixture"
    "-DTEST=$<TARGET_FILE:fate_native_editor_append_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
    "-DANNOTATE_APPEND=ON" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")

add_executable(fate_native_editor_save_test tests/edit_save_test.cpp)
target_link_libraries(fate_native_editor_save_test PRIVATE fate_native_authoring)
target_include_directories(fate_native_editor_save_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_test(NAME fate_native_editor_save
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.." "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-save-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_editor_save_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")

find_package(Threads REQUIRED)
add_executable(fate_native_actor_prepare_policy_test tests/native_actor_prepare_policy_test.cpp)
target_include_directories(fate_native_actor_prepare_policy_test PRIVATE src)
add_test(NAME fate_native_actor_prepare_policy COMMAND $<TARGET_FILE:fate_native_actor_prepare_policy_test>)
add_executable(fate_native_actor_motion_registry_test tests/native_actor_motion_registry_test.cpp)
target_link_libraries(fate_native_actor_motion_registry_test PRIVATE fate_native_character_motion)
add_test(NAME fate_native_actor_motion_registry COMMAND fate_native_actor_motion_registry_test)
add_executable(fate_native_render_actor_slots_test tests/native_render_actor_slots_test.cpp)
target_include_directories(fate_native_render_actor_slots_test PRIVATE src)
add_test(NAME fate_native_render_actor_slots COMMAND fate_native_render_actor_slots_test)


add_executable(fate_native_frame_cost_test tests/native_frame_cost_test.cpp)
target_include_directories(fate_native_frame_cost_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
add_test(NAME fate_native_frame_cost COMMAND $<TARGET_FILE:fate_native_frame_cost_test>)
add_executable(fate_native_stereo_inspection_camera_test tests/stereo_inspection_camera_test.cpp)
target_include_directories(fate_native_stereo_inspection_camera_test PRIVATE src)
add_test(NAME fate_native_stereo_inspection_camera COMMAND fate_native_stereo_inspection_camera_test)

add_executable(fate_native_editor_light_test tests/edit_actor_light_test.cpp)
target_link_libraries(fate_native_editor_light_test PRIVATE fate_native_authoring)
add_test(NAME fate_native_editor_actor_light_save
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-light-save-fixture"
    "-DTEST=$<TARGET_FILE:fate_native_editor_light_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
    "-DVERIFY_ACTOR_LIGHT=ON" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")

target_include_directories(fate_native_room SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}" "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")

target_link_libraries(fate_native_room
    PRIVATE
        Threads::Threads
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
    foreach(shader IN ITEMS vs_geometry fs_geometry vs_static_texture fs_static_texture vs_scene_shadow_depth fs_scene_shadow_depth vs_scene_shadow_flat fs_scene_shadow_flat vs_scene_shadow_texture fs_scene_shadow_texture vs_outline fs_outline vs_motion_smear fs_motion_smear vs_sprint_ribbon fs_sprint_ribbon vs_scene_resolve fs_scene_resolve fs_scene_present)
        fate_native_shader_header(output "${shader}" "${FATE_NATIVE_SHADER_SOURCE_DIR}/${shader}.sc"
            "${FATE_NATIVE_SHADER_VARYING}" INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}" "${FATE_NATIVE_SHADER_SOURCE_DIR}"
            DEPENDS "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl" "${FATE_SHARED_RAMP_DIR}/FateOutline.hlsl"
                "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateStaticLight.sh" "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateSceneShadow.sh")
        list(APPEND FATE_NATIVE_GEOMETRY_HEADERS "${output}")
    endforeach()
    foreach(shader IN ITEMS vs_trio_scene_shadow_flat fs_trio_scene_shadow_flat vs_trio_scene_shadow_texture fs_trio_scene_shadow_texture)
        fate_native_shader_header(output "${shader}" "${FATE_NATIVE_SHADER_SOURCE_DIR}/${shader}.sc"
            "${FATE_NATIVE_SHADER_SOURCE_DIR}/varying_trio_shadow.def.sc"
            INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}" "${FATE_NATIVE_SHADER_SOURCE_DIR}"
            DEPENDS "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl" "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateStaticLight.sh"
                "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateSceneShadow.sh" "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateTrioSceneShadow.sh")
        list(APPEND FATE_NATIVE_GEOMETRY_HEADERS "${output}")
    endforeach()
    foreach(shader IN ITEMS vs_quad_scene_shadow_flat fs_quad_scene_shadow_flat vs_quad_scene_shadow_texture fs_quad_scene_shadow_texture)
        fate_native_shader_header(output "${shader}" "${FATE_NATIVE_SHADER_SOURCE_DIR}/${shader}.sc"
            "${FATE_NATIVE_SHADER_SOURCE_DIR}/varying_quad_shadow.def.sc"
            INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}" "${FATE_NATIVE_SHADER_SOURCE_DIR}"
            DEPENDS "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl" "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateStaticLight.sh"
                "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateSceneShadow.sh" "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateTrioSceneShadow.sh"
                "${FATE_NATIVE_SHADER_SOURCE_DIR}/FateQuadSceneShadow.sh")
        list(APPEND FATE_NATIVE_GEOMETRY_HEADERS "${output}")
    endforeach()
    add_custom_target(fate_native_geometry_shaders DEPENDS ${FATE_NATIVE_GEOMETRY_HEADERS})
    set(FATE_NATIVE_CHARACTER_HEADERS)
    foreach(shader IN ITEMS vs_character fs_character vs_actor_outline fs_actor_outline vs_actor_cast_shadow fs_actor_cast_shadow)
        set(character_shaders "${FATE_NATIVE_SHADER_SOURCE_DIR}/character")
        fate_native_shader_header(output "${shader}" "${character_shaders}/${shader}.sc"
            "${character_shaders}/varying.def.sc" INCLUDE_DIRS "${FATE_SHARED_RAMP_DIR}"
            DEPENDS "${character_shaders}/FateCameraCorrective.sh" "${FATE_SHARED_RAMP_DIR}/FateRamp.hlsl"
                "${FATE_SHARED_RAMP_DIR}/FateCharacterDetail.hlsl" "${FATE_SHARED_RAMP_DIR}/FateFaceSdf.hlsl"
                "${FATE_SHARED_RAMP_DIR}/FateOutline.hlsl" "${FATE_SHARED_RAMP_DIR}/FateSurfaceInk.hlsl")
        list(APPEND FATE_NATIVE_CHARACTER_HEADERS "${output}")
    endforeach()
    # Private test-only query fragment. Do not register in production
    # embedded shader lists or change the ordinary character program.
    if(TARGET fate_native_generic_multisurface_textured_raster_test AND
       FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT AND
       FATE_NATIVE_SHADER_BACKEND STREQUAL "vulkan")
        set(query_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/shaders/fs_native_mip128_lod_query.sc")
        set(query_varying "${FATE_NATIVE_SHADER_SOURCE_DIR}/character/varying.def.sc")
        set(query_output "${FATE_NATIVE_SHADER_OUTPUT_DIR}/fs_native_mip128_lod_query.h")
        add_custom_command(OUTPUT "${query_output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${FATE_NATIVE_SHADER_OUTPUT_DIR}"
            COMMAND $<TARGET_FILE:shaderc> -f "${query_input}" -o "${query_output}"
                --type fragment --platform "${FATE_NATIVE_SHADER_PLATFORM}" --profile "${FATE_NATIVE_SHADER_PROFILE}"
                --bin2c fs_native_mip128_lod_query --varyingdef "${query_varying}" -i "${FATE_BGFX_SOURCE_DIR}/src"
            DEPENDS shaderc "${query_input}" "${query_varying}" "${FATE_BGFX_SOURCE_DIR}/src/bgfx_shader.sh"
            VERBATIM)
        target_sources(fate_native_generic_multisurface_textured_raster_test PRIVATE "${query_output}" "${FATE_NATIVE_SHADER_OUTPUT_DIR}/vs_character.h")
        target_include_directories(fate_native_generic_multisurface_textured_raster_test PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
        target_compile_definitions(fate_native_generic_multisurface_textured_raster_test PRIVATE FATE_NATIVE_MIP128_LOD_QUERY_TEST)
    endif()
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

    add_executable(fate_native_presentation_overlay_test tests/native_presentation_overlay_test.cpp)
    target_include_directories(fate_native_presentation_overlay_test PRIVATE src)
    add_test(NAME fate_native_presentation_overlay COMMAND fate_native_presentation_overlay_test)
    target_sources(fate_native_room PRIVATE src/native_editor.cpp src/editor_play.cpp)
    target_link_libraries(fate_native_room PRIVATE fate_native_authoring fate_native_editor_workspace fate_native_editor_input)
    target_compile_definitions(fate_native_room PRIVATE FATE_NATIVE_EDITOR)
    target_sources(fate_native_room PRIVATE src/native_presented_body_skin_audit.cpp src/native_reviewed_sole_trace.cpp)
    add_custom_target(fate_native_export_tool
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:fate_native_room>"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/stage_native_project.py"
            "$<TARGET_FILE_DIR:fate_native_room>/stage_native_project.py"
        VERBATIM)
    add_dependencies(fate_native_room fate_native_export_tool)
    if(Python3_Interpreter_FOUND AND UNIX)
        add_executable(fate_native_editor_export_test tests/editor_export_test.cpp)
        target_link_libraries(fate_native_editor_export_test PRIVATE fate_native_editor_workspace)
        add_dependencies(fate_native_editor_export_test fate_native_room)
        add_test(NAME fate_native_editor_export
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_export_test.py"
                "$<TARGET_FILE:fate_native_editor_export_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_editor_export PROPERTIES TIMEOUT 120)
        add_executable(fate_native_composed_editor_game_test tests/native_composed_editor_game_test.cpp)
        target_link_libraries(fate_native_composed_editor_game_test PRIVATE fate_native_editor_workspace)
        add_dependencies(fate_native_composed_editor_game_test fate_native_room fate_native_player)
        set(composed_game_test "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_game_test.py"
            "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
            "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        add_test(NAME fate_native_composed_editor_author COMMAND ${composed_game_test} --author-only)
        set_tests_properties(fate_native_composed_editor_author PROPERTIES TIMEOUT 360 RUN_SERIAL TRUE)
        if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
            add_test(NAME fate_native_vulkan_composed_editor_game COMMAND ${composed_game_test})
            set_tests_properties(fate_native_vulkan_composed_editor_game PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
            option(FATE_NATIVE_BUILD_COMPOSED_EDITOR_OPERATOR_TEST "Build optional same-project SDL operator fixture" OFF)
            if(FATE_NATIVE_BUILD_COMPOSED_EDITOR_OPERATOR_TEST)
                if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
                    message(FATAL_ERROR "Composed Editor operator fixture requires Linux offscreen Vulkan")
                endif()
                target_sources(fate_native_room PRIVATE tests/native_composed_editor_operator_test.cpp)
                target_compile_definitions(fate_native_room PRIVATE FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST=1)
                add_test(NAME fate_native_vulkan_composed_editor_operator
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
                set_tests_properties(fate_native_vulkan_composed_editor_operator PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_scene_feature_product
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_feature_product_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
                set_tests_properties(fate_native_vulkan_scene_feature_product PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_composed_editor_active_stop
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --active-stop)
                set_tests_properties(fate_native_vulkan_composed_editor_active_stop PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_composed_editor_environment_revision
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --environment-revision)
                set_tests_properties(fate_native_vulkan_composed_editor_environment_revision PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_composed_editor_static_prop_group
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --static-prop-group)
                set_tests_properties(fate_native_vulkan_composed_editor_static_prop_group PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_composed_editor_static_prop_layout
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --static-prop-layout)
                set_tests_properties(fate_native_vulkan_composed_editor_static_prop_layout PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                add_test(NAME fate_native_vulkan_composed_editor_paired_mood_fidelity
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_composed_editor_operator_fixture.py"
                        "$<TARGET_FILE:fate_native_composed_editor_game_test>" "$<TARGET_FILE:fate_native_room>"
                        "$<TARGET_FILE:fate_native_player>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --paired-mood-fidelity)
                set_tests_properties(fate_native_vulkan_composed_editor_paired_mood_fidelity PROPERTIES TIMEOUT 1100 LABELS graphics RUN_SERIAL TRUE)
                if(FATE_NATIVE_TEST_SHINO_VRM)
                    add_test(NAME fate_native_vulkan_scene_motion_operator
                        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_motion_operator_fixture.py"
                            "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_player>"
                            "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}")
                    set_tests_properties(fate_native_vulkan_scene_motion_operator PROPERTIES TIMEOUT 850 LABELS graphics RUN_SERIAL TRUE)
                    add_test(NAME fate_native_vulkan_scene_motion_import_operator
                        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_motion_operator_fixture.py"
                            "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_player>"
                            "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" --from-import)
                    set_tests_properties(fate_native_vulkan_scene_motion_import_operator PROPERTIES TIMEOUT 850 LABELS graphics RUN_SERIAL TRUE)
                endif()
            endif()
            set(FATE_NATIVE_COMPOSED_ORIGINAL_PRIMARY "" CACHE FILEPATH "Optional owner-only original cooked Project for composed game")
            set(FATE_NATIVE_COMPOSED_ORIGINAL_PEER "" CACHE FILEPATH "Optional distinct owner-only original cooked Project for composed game")
            if(FATE_NATIVE_COMPOSED_ORIGINAL_PRIMARY AND FATE_NATIVE_COMPOSED_ORIGINAL_PEER)
                add_test(NAME fate_native_vulkan_composed_original_owner_game COMMAND ${composed_game_test}
                    --original-projects "${FATE_NATIVE_COMPOSED_ORIGINAL_PRIMARY}" "${FATE_NATIVE_COMPOSED_ORIGINAL_PEER}")
                set_tests_properties(fate_native_vulkan_composed_original_owner_game PROPERTIES TIMEOUT 1100 LABELS "graphics;original_creator" RUN_SERIAL TRUE)
            elseif(FATE_NATIVE_COMPOSED_ORIGINAL_PRIMARY OR FATE_NATIVE_COMPOSED_ORIGINAL_PEER)
                message(FATAL_ERROR "Composed original owner game requires both exact cooked Project paths")
            endif()
        endif()
    endif()
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
        if(Python3_Interpreter_FOUND AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_test(NAME fate_native_vulkan_static_character_inspection
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_character_inspection_capture.py" "$<TARGET_FILE:fate_native_room>")
            set_tests_properties(fate_native_vulkan_static_character_inspection PROPERTIES TIMEOUT 240 LABELS graphics RUN_SERIAL TRUE)
        endif()
        set(FATE_NATIVE_NPR_STAGE_PROJECT "" CACHE FILEPATH "Signed original single-actor 1x NPR stage review fixture")
        set(FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT "" CACHE FILEPATH "Optional signed multi-actor or non-1x stage rejection fixture")
        set(FATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED "" CACHE STRING "Optional semicolon-separated stage IDs required observed by fixture")
        if(FATE_NATIVE_NPR_STAGE_PROJECT AND Python3_Interpreter_FOUND)
            set(npr_stage_args)
            if(FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT)
                list(APPEND npr_stage_args --negative-project "${FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT}")
            endif()
            if(FATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED)
                list(APPEND npr_stage_args --require-observed ${FATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED})
            endif()
            add_test(NAME fate_native_vulkan_npr_stage_review
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_npr_stage_review_test.py"
                    "$<TARGET_FILE:fate_native_room>" "${FATE_NATIVE_NPR_STAGE_PROJECT}" ${npr_stage_args})
            set_tests_properties(fate_native_vulkan_npr_stage_review PROPERTIES TIMEOUT 420 LABELS graphics)
        endif()
        set(FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT "" CACHE FILEPATH "Existing verified tagged compatibility face layer fixture, diagnostic only")
        if(FATE_NATIVE_NPR_STAGE_PROJECT OR FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT)
            add_executable(fate_native_window_view_ownership_test tests/native_window_view_ownership_test.cpp)
            target_link_libraries(fate_native_window_view_ownership_test PRIVATE fate_native_scene_renderer fate_native_project)
            if(FATE_NATIVE_NPR_STAGE_PROJECT)
                set(window_view_projects "${FATE_NATIVE_NPR_STAGE_PROJECT}")
                if(FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT)
                    list(APPEND window_view_projects "${FATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT}")
                endif()
                add_test(NAME fate_native_vulkan_window_view_ownership
                    COMMAND fate_native_window_view_ownership_test ${window_view_projects})
                set_tests_properties(fate_native_vulkan_window_view_ownership PROPERTIES TIMEOUT 120 LABELS graphics)
            endif()
            if(FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT)
                add_test(NAME fate_native_vulkan_window_tagged_view_ownership
                    COMMAND fate_native_window_view_ownership_test --tagged "${FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT}")
                set_tests_properties(fate_native_vulkan_window_tagged_view_ownership PROPERTIES TIMEOUT 120 LABELS graphics)
            endif()
        endif()
        set(FATE_NATIVE_NPR_HAIR_DIAGNOSTIC_GUIDE "" CACHE FILEPATH "Explicit unsigned F02 technical HairBase scalar guide (not production asset)")
        if(FATE_NATIVE_NPR_STAGE_PROJECT AND FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT AND FATE_NATIVE_NPR_HAIR_DIAGNOSTIC_GUIDE)
            add_executable(fate_native_artist_detail_technical_test tests/native_artist_detail_technical_test.cpp)
            target_link_libraries(fate_native_artist_detail_technical_test PRIVATE fate_native_scene_renderer fate_native_project picosha2 bimg_decode bimg bx)
            add_test(NAME fate_native_vulkan_artist_detail_technical
                COMMAND fate_native_artist_detail_technical_test "${FATE_NATIVE_NPR_STAGE_PROJECT}"
                    "${FATE_NATIVE_NPR_HAIR_DIAGNOSTIC_GUIDE}" "${FATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT}")
            set_tests_properties(fate_native_vulkan_artist_detail_technical PROPERTIES TIMEOUT 120 LABELS graphics)
        endif()
        if(Python3_Interpreter_FOUND)
            add_executable(fate_native_eye_overlay_order_render_test tests/native_eye_overlay_order_render_test.cpp)
            target_link_libraries(fate_native_eye_overlay_order_render_test PRIVATE fate_native_scene_renderer fate_native_project bx)
            add_test(NAME fate_native_vulkan_eye_overlay_order
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_eye_overlay_order_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_eye_overlay_order_render_test>")
            set_tests_properties(fate_native_vulkan_eye_overlay_order PROPERTIES TIMEOUT 120 LABELS graphics)
            add_executable(fate_native_trio_mono_render_test tests/native_trio_mono_render_test.cpp)
            target_link_libraries(fate_native_trio_mono_render_test PRIVATE fate_native_scene_renderer fate_native_project bx)
            add_test(NAME fate_native_vulkan_trio_mono_diagnostic
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_trio_mono_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_trio_mono_render_test>")
            set_tests_properties(fate_native_vulkan_trio_mono_diagnostic PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
            add_executable(fate_native_owned_trio_viewport_test tests/native_owned_trio_viewport_test.cpp)
            target_link_libraries(fate_native_owned_trio_viewport_test PRIVATE fate_native_scene_renderer fate_native_project bx)
            add_test(NAME fate_native_vulkan_owned_trio_viewport
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_trio_mono_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_owned_trio_viewport_test>")
            set_tests_properties(fate_native_vulkan_owned_trio_viewport PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
            add_executable(fate_native_owned_trio_supersample_tagged_test tests/native_owned_trio_supersample_tagged_test.cpp)
            target_link_libraries(fate_native_owned_trio_supersample_tagged_test PRIVATE fate_native_scene_renderer fate_native_project bx)
            add_test(NAME fate_native_vulkan_owned_trio_supersample_tagged
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_trio_mono_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_owned_trio_supersample_tagged_test>")
            set_tests_properties(fate_native_vulkan_owned_trio_supersample_tagged PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE LABELS graphics)
            add_executable(fate_native_owned_bounded_tagged_test tests/native_owned_bounded_tagged_test.cpp)
            target_link_libraries(fate_native_owned_bounded_tagged_test PRIVATE fate_native_scene_renderer fate_native_project bx)
            add_test(NAME fate_native_vulkan_owned_bounded_tagged
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_trio_mono_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>" "$<TARGET_FILE:fate_native_owned_bounded_tagged_test>" --bounded-tagged)
            set_tests_properties(fate_native_vulkan_owned_bounded_tagged PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE LABELS graphics)
        endif()
        fate_native_shader_header(depth_probe "fs_npr_depth_probe"
            "${FATE_NATIVE_SHADER_SOURCE_DIR}/fs_npr_depth_probe.sc" "${FATE_NATIVE_SHADER_VARYING}")
        add_executable(fate_native_npr_occluder_depth_test tests/native_npr_occluder_depth_test.cpp ${depth_probe})
        add_dependencies(fate_native_npr_occluder_depth_test fate_native_geometry_shaders)
        target_include_directories(fate_native_npr_occluder_depth_test PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
        target_link_libraries(fate_native_npr_occluder_depth_test PRIVATE fate_native_scene_renderer)
        add_test(NAME fate_native_vulkan_npr_occluder_depth COMMAND fate_native_npr_occluder_depth_test)
        set_tests_properties(fate_native_vulkan_npr_occluder_depth PROPERTIES TIMEOUT 30 LABELS graphics)
        add_executable(fate_native_scene_shadow_test tests/native_scene_shadow_test.cpp)
        target_link_libraries(fate_native_scene_shadow_test PRIVATE fate_native_scene_renderer)
        add_test(NAME fate_native_vulkan_scene_shadow COMMAND fate_native_scene_shadow_test)
        add_test(NAME fate_native_vulkan_receiver_plane COMMAND fate_native_scene_shadow_test --receiver-plane)
        set_tests_properties(fate_native_vulkan_receiver_plane PROPERTIES TIMEOUT 60 LABELS graphics)
        add_test(NAME fate_native_vulkan_actor_cast_shadow COMMAND fate_native_scene_shadow_test --actor-fixture)
        add_test(NAME fate_native_vulkan_far_actor_cast_shadow COMMAND fate_native_scene_shadow_test --far-actor-fixture)
        set_tests_properties(fate_native_vulkan_far_actor_cast_shadow PROPERTIES TIMEOUT 60 LABELS graphics)
        set(FATE_NATIVE_MOOD_PROJECT "" CACHE FILEPATH "Licensed dressed street with signed actor and scene moods")
        if(FATE_NATIVE_MOOD_PROJECT)
            add_test(NAME fate_native_vulkan_street_mood_pixels COMMAND fate_native_scene_shadow_test
                --scene-moods "${FATE_NATIVE_MOOD_PROJECT}" "${CMAKE_CURRENT_BINARY_DIR}/street-mood-pixels")
            set_tests_properties(fate_native_vulkan_street_mood_pixels PROPERTIES TIMEOUT 120 LABELS graphics)
            add_test(NAME fate_native_vulkan_street_mood_orbit COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_street_moods_test.py" "$<TARGET_FILE:fate_native_room>"
                "${FATE_NATIVE_MOOD_PROJECT}")
            set_tests_properties(fate_native_vulkan_street_mood_orbit PROPERTIES TIMEOUT 360 LABELS graphics)
        endif()

        set(FATE_NATIVE_IDLE_AIR_CONTROL "" CACHE FILEPATH "Street project with original duplicate Idle/Air placeholder")
        set(FATE_NATIVE_IDLE_AIR_CANDIDATE "" CACHE FILEPATH "Same project with CC0 authored Idle/Air")
        if(FATE_NATIVE_IDLE_AIR_CONTROL AND FATE_NATIVE_IDLE_AIR_CANDIDATE)
            add_test(NAME fate_native_vulkan_street_idle_air COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/verify_street_idle_air.py" "$<TARGET_FILE:fate_native_room>"
                "${FATE_NATIVE_IDLE_AIR_CONTROL}" "${FATE_NATIVE_IDLE_AIR_CANDIDATE}" "-")
            set_tests_properties(fate_native_vulkan_street_idle_air PROPERTIES TIMEOUT 480 LABELS graphics)
        endif()
        set_tests_properties(fate_native_vulkan_actor_cast_shadow PROPERTIES TIMEOUT 60 LABELS graphics)
        set_tests_properties(fate_native_vulkan_scene_shadow PROPERTIES TIMEOUT 60 LABELS graphics)
        add_executable(fate_native_npr_stencil_test tests/native_npr_stencil_test.cpp)
        add_dependencies(fate_native_npr_stencil_test fate_native_geometry_shaders)
        target_include_directories(fate_native_npr_stencil_test PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
        target_link_libraries(fate_native_npr_stencil_test PRIVATE fate_native_scene_renderer)
        add_test(NAME fate_native_vulkan_npr_stencil_isolation COMMAND fate_native_npr_stencil_test)
        set_tests_properties(fate_native_vulkan_npr_stencil_isolation PROPERTIES TIMEOUT 30 LABELS graphics)
        add_test(NAME fate_native_vulkan_editor_play
            COMMAND fate_native_room --smoke-editor-play "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
        set_tests_properties(fate_native_vulkan_editor_play PROPERTIES TIMEOUT 60 LABELS graphics)
        if(Python3_Interpreter_FOUND)
            add_executable(fate_native_editor_bind_character_test tests/editor_bind_character_test.cpp)
            target_link_libraries(fate_native_editor_bind_character_test PRIVATE fate_native_authoring)
            add_test(NAME fate_native_vulkan_editor_bind_character
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_bind_character_test.py"
                    "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_vulkan_editor_bind_character PROPERTIES TIMEOUT 90 LABELS graphics)
            add_test(NAME fate_native_vulkan_editor_import_character
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_raw_character_test.py"
                    "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_vulkan_editor_import_character PROPERTIES TIMEOUT 90 LABELS graphics)
            set(FATE_NATIVE_TEST_FUMIRIYA_VRM "" CACHE FILEPATH "Pinned CC0 second VRM rig")
            set(FATE_NATIVE_TEST_RETARGET_WALK "" CACHE FILEPATH "Pinned CC0 Mesh2Motion source Walk GLB")
            set(FATE_NATIVE_TEST_MESHOPT_DECODER "" CACHE FILEPATH "Local meshoptimizer decoder shared library")
            if(FATE_NATIVE_TEST_FUMIRIYA_VRM AND FATE_NATIVE_TEST_RETARGET_WALK AND FATE_NATIVE_TEST_MESHOPT_DECODER)
                if(NOT FATE_NATIVE_TEST_SHINO_VRM OR NOT FATE_NATIVE_TEST_SHINO_WALK)
                    message(FATAL_ERROR "Motion reuse acceptance requires the pinned Shino rig and reference Walk")
                endif()
                add_test(NAME fate_native_vulkan_editor_motion_reuse
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_motion_reuse_test.py"
                        "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_FUMIRIYA_VRM}"
                        "${FATE_NATIVE_TEST_RETARGET_WALK}" "${FATE_NATIVE_TEST_MESHOPT_DECODER}" "${FATE_NATIVE_TEST_SHINO_WALK}")
                set_tests_properties(fate_native_vulkan_editor_motion_reuse PROPERTIES TIMEOUT 240 LABELS graphics)
                add_test(NAME fate_native_vulkan_player_sole_trace
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_motion_reuse_test.py"
                        "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_FUMIRIYA_VRM}"
                        "${FATE_NATIVE_TEST_RETARGET_WALK}" "${FATE_NATIVE_TEST_MESHOPT_DECODER}" "${FATE_NATIVE_TEST_SHINO_WALK}" --sole-trace)
                set_tests_properties(fate_native_vulkan_player_sole_trace PROPERTIES TIMEOUT 240 LABELS graphics)
                add_test(NAME fate_native_vulkan_support_skin_ab
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_motion_reuse_test.py"
                        "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_FUMIRIYA_VRM}"
                        "${FATE_NATIVE_TEST_RETARGET_WALK}" "${FATE_NATIVE_TEST_MESHOPT_DECODER}" "${FATE_NATIVE_TEST_SHINO_WALK}" --support-trace)
                set_tests_properties(fate_native_vulkan_support_skin_ab PROPERTIES TIMEOUT 360 LABELS graphics)
                add_test(NAME fate_native_vulkan_held_support_skin_ab
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_motion_reuse_test.py"
                        "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_FUMIRIYA_VRM}"
                        "${FATE_NATIVE_TEST_RETARGET_WALK}" "${FATE_NATIVE_TEST_MESHOPT_DECODER}" "${FATE_NATIVE_TEST_SHINO_WALK}" --held-support-trace)
                set_tests_properties(fate_native_vulkan_held_support_skin_ab PROPERTIES TIMEOUT 360 LABELS graphics)
                add_test(NAME fate_native_vulkan_visual_walk_stride_ab
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_motion_reuse_test.py"
                        "$<TARGET_FILE:fate_native_editor_bind_character_test>" "$<TARGET_FILE:fate_native_room>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_FUMIRIYA_VRM}"
                        "${FATE_NATIVE_TEST_RETARGET_WALK}" "${FATE_NATIVE_TEST_MESHOPT_DECODER}" "${FATE_NATIVE_TEST_SHINO_WALK}" --stride-trace)
                set_tests_properties(fate_native_vulkan_visual_walk_stride_ab PROPERTIES TIMEOUT 360 LABELS graphics)
            endif()
            add_test(NAME fate_native_vulkan_editor_doorless_play
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_doorless_play_test.py"
                    "$<TARGET_FILE:fate_native_room>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
            set_tests_properties(fate_native_vulkan_editor_doorless_play PROPERTIES TIMEOUT 60 LABELS graphics)
        endif()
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
            target_link_libraries(fate_native_character_render_test PRIVATE fate_native_authoring fate_native_scene_renderer fate_native_character_motion)
            add_executable(fate_native_edit_clip_smear_test tests/edit_clip_smear_test.cpp)
            target_link_libraries(fate_native_edit_clip_smear_test PRIVATE fate_native_authoring)
            add_test(NAME fate_native_clip_smear_authoring
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-clip-smear-authoring"
                    "-DCLIP_SMEAR_AUTHOR=$<TARGET_FILE:fate_native_edit_clip_smear_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_clip_smear_authoring PROPERTIES TIMEOUT 60)
            add_test(NAME fate_native_vulkan_clip_smear
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-clip-smear"
                    "-DCLIP_SMEAR_RUNTIME=$<TARGET_FILE:fate_native_room>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_clip_smear PROPERTIES TIMEOUT 75 LABELS graphics)
            add_test(NAME fate_native_vulkan_authored_clip_hitstop
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-authored-clip-hitstop"
                    "-DCLIP_HITSTOP_RUNTIME=$<TARGET_FILE:fate_native_room>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_authored_clip_hitstop PROPERTIES TIMEOUT 90 LABELS graphics)
            add_test(NAME fate_native_vulkan_motion_smear
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-motion-smear"
                    "-DMOTION_SMEAR_IMAGE=$<TARGET_FILE:fate_native_character_render_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_motion_smear PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_sprint_ribbon
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-sprint-ribbon"
                    "-DSPRINT_RIBBON_IMAGE=$<TARGET_FILE:fate_native_character_render_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_sprint_ribbon PROPERTIES TIMEOUT 60 LABELS graphics)
            add_test(NAME fate_native_vulkan_ramp_normal_guide
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-ramp-normal-guide"
                    "-DRAMP_GUIDE_IMAGE=$<TARGET_FILE:fate_native_character_render_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_ramp_normal_guide PROPERTIES TIMEOUT 120 LABELS graphics)
            add_executable(fate_native_edit_ramp_normal_guide_test tests/edit_ramp_normal_guide_test.cpp)
            target_link_libraries(fate_native_edit_ramp_normal_guide_test PRIVATE fate_native_authoring)
            target_include_directories(fate_native_edit_ramp_normal_guide_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            add_test(NAME fate_native_ramp_normal_guide_authoring
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-ramp-normal-guide-authoring"
                    "-DRAMP_GUIDE_AUTHORING=$<TARGET_FILE:fate_native_edit_ramp_normal_guide_test>"
                    "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_ramp_normal_guide_authoring PROPERTIES TIMEOUT 120)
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
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_vulkan_painted_face_shadow
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-painted-face-shadow"
                        "-DFACE_PAINTED=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DPYTHON=${Python3_EXECUTABLE}" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_painted_face_shadow PROPERTIES TIMEOUT 90 LABELS graphics)
            endif()

            add_test(NAME fate_native_character_face_layer_contract
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-face-layer-contract"
                    "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_character_face_layer_contract PROPERTIES TIMEOUT 60)
            add_executable(fate_native_edit_face_layers_test tests/edit_face_layers_test.cpp)
            target_link_libraries(fate_native_edit_face_layers_test PRIVATE fate_native_authoring)
            target_include_directories(fate_native_edit_face_layers_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            add_test(NAME fate_native_character_face_role_authoring
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-face-role-authoring"
                    "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DFACE_ROLE_AUTHORING=$<TARGET_FILE:fate_native_edit_face_layers_test>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_character_face_role_authoring PROPERTIES TIMEOUT 60)
            add_executable(fate_native_edit_hair_style_test tests/edit_hair_style_test.cpp)
            target_include_directories(fate_native_edit_hair_style_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_edit_hair_style_test PRIVATE fate_native_authoring)
            add_test(NAME fate_native_character_hair_style_authoring
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-hair-style-authoring"
                    "-DHAIR_STYLE_AUTHORING=$<TARGET_FILE:fate_native_edit_hair_style_test>" "-DHAIR_STYLE_RUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_character_hair_style_authoring PROPERTIES TIMEOUT 60)
            add_test(NAME fate_native_vulkan_character_occluder_depth
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-character-occluder-depth"
                    "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                    "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_character_occluder_depth PROPERTIES TIMEOUT 90 LABELS graphics)
            add_test(NAME fate_native_vulkan_actor_pair_occlusion
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-pair-occlusion"
                    "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                    "-DFACE_OCCLUDER_ACTOR_PAIR=ON" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_actor_pair_occlusion PROPERTIES TIMEOUT 90 LABELS graphics)
            if(FATE_NATIVE_TEST_SHINO_WALK)
                add_test(NAME fate_native_vulkan_owned_pair_stereo
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-owned-pair-stereo"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_ACTOR_STEREO=ON" "-DFIDELITY=1" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_owned_pair_stereo PROPERTIES TIMEOUT 150 LABELS graphics)
            endif()
            if(Python3_Interpreter_FOUND)
                add_test(NAME fate_native_signed_actor_pair_schema
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-pair-schema"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_ACTOR_SCHEMA=ON" "-DFACE_SCHEMA_PYTHON=${Python3_EXECUTABLE}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_signed_actor_pair_schema PROPERTIES TIMEOUT 90)
                add_executable(fate_native_additional_actor_route_test tests/native_additional_actor_route_test.cpp)
                target_include_directories(fate_native_additional_actor_route_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                target_link_libraries(fate_native_additional_actor_route_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_additional_actor_route_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-route-authoring"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_ACTOR_ROUTE=ON" "-DFACE_SCHEMA_PYTHON=${Python3_EXECUTABLE}"
                        "-DFACE_ROUTE_AUTHOR=$<TARGET_FILE:fate_native_additional_actor_route_test>"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_additional_actor_route_authoring PROPERTIES TIMEOUT 150)
                add_executable(fate_native_routed_actor_placement_test tests/native_routed_actor_placement_test.cpp)
                target_include_directories(fate_native_routed_actor_placement_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                target_link_libraries(fate_native_routed_actor_placement_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_routed_actor_placement_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-routed-actor-placement"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_ACTOR_ROUTE=ON" "-DFACE_SCHEMA_PYTHON=${Python3_EXECUTABLE}"
                        "-DFACE_ROUTE_AUTHOR=$<TARGET_FILE:fate_native_routed_actor_placement_test>"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_routed_actor_placement_authoring PROPERTIES TIMEOUT 150)
                add_executable(fate_native_additional_actor_placement_test tests/native_additional_actor_placement_test.cpp)
                target_link_libraries(fate_native_additional_actor_placement_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_additional_actor_placement_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-pair-placement"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_ACTOR_SCHEMA=ON" "-DFACE_SCHEMA_PYTHON=${Python3_EXECUTABLE}"
                        "-DFACE_SCHEMA_AUTHOR=$<TARGET_FILE:fate_native_additional_actor_placement_test>"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_additional_actor_placement_authoring PROPERTIES TIMEOUT 120)
            endif()
            add_test(NAME fate_native_vulkan_face_atlas
                COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-face-atlas"
                    "-DFACE_ATLAS=$<TARGET_FILE:fate_native_character_render_test>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
            set_tests_properties(fate_native_vulkan_face_atlas PROPERTIES TIMEOUT 60 LABELS graphics)
            if(FATE_NATIVE_TEST_SHINO_WALK)
                add_test(NAME fate_native_vulkan_outline_orbit
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-outline-orbit"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DOUTLINE_ORBIT=$<TARGET_FILE:fate_native_character_render_test>"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_outline_orbit PROPERTIES TIMEOUT 120 LABELS graphics)
                add_test(NAME fate_native_vulkan_outline_preview_eye_depth
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-outline-preview-eye-depth"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_DOUBLE_RASTER=ON" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_outline_preview_eye_depth PROPERTIES TIMEOUT 120 LABELS graphics)
                add_test(NAME fate_native_vulkan_camera_morph_face_composition
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-morph-face-composition"
                        "-DFACE_LAYERS=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DFACE_OCCLUDER=$<TARGET_FILE:fate_native_npr_occluder_depth_test>"
                        "-DFACE_OCCLUDER_MORPH_ORBIT=ON" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_camera_morph_face_composition PROPERTIES TIMEOUT 180 LABELS graphics)
            endif()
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
                add_test(NAME fate_native_vulkan_stereo_same_frame
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-stereo-same-frame"
                        "-DCAMERA_CORRECTIVE=$<TARGET_FILE:fate_native_character_render_test>" "-DSTEREO_PAIR=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_stereo_same_frame PROPERTIES TIMEOUT 150 LABELS graphics)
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
                add_executable(fate_native_camera_guard_authoring_test tests/edit_camera_guard_test.cpp)
                target_link_libraries(fate_native_camera_guard_authoring_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_camera_guard_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-guard-authoring"
                        "-DCAMERA_GUARD_AUTHOR=$<TARGET_FILE:fate_native_camera_guard_authoring_test>"
                        "-DCAMERA_GUARD_RUNTIME=$<TARGET_FILE:fate_native_room>"
                        "-DPYTHON=${Python3_EXECUTABLE}" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_camera_guard_authoring PROPERTIES TIMEOUT 90)
                add_test(NAME fate_native_vulkan_camera_morph_render
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-morph-render"
                        "-DCAMERA_MORPH_RENDER=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DPYTHON=${Python3_EXECUTABLE}" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_camera_morph_render PROPERTIES TIMEOUT 90 LABELS graphics)
                add_test(NAME fate_native_vulkan_camera_corrective_pitch
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-camera-corrective-pitch"
                        "-DCAMERA_CORRECTIVE=$<TARGET_FILE:fate_native_character_render_test>" "-DCORRECTIVE_PITCH=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_camera_corrective_pitch PROPERTIES TIMEOUT 90 LABELS graphics)
                add_test(NAME fate_native_vulkan_actor_key_light
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-key-light"
                        "-DACTOR_LIGHT=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_actor_key_light PROPERTIES TIMEOUT 75 LABELS graphics)
                add_test(NAME fate_native_vulkan_editor_spring_preview
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-spring-preview"
                        "-DEDITOR_SPRING_PREVIEW=$<TARGET_FILE:fate_native_editor_workspace_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_editor_spring_preview PROPERTIES TIMEOUT 90 LABELS graphics)
                if(TARGET fate_native_motion_audition_ui_test)
                    add_test(NAME fate_native_vulkan_motion_audition_held_ui
                        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-editor-motion-audition-held"
                            "-DEDITOR_MOTION_AUDITION_HELD=$<TARGET_FILE:fate_native_motion_audition_ui_test>"
                            "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                            "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                    set_tests_properties(fate_native_vulkan_motion_audition_held_ui PROPERTIES TIMEOUT 90 LABELS graphics)
                endif()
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
                    add_executable(fate_native_editor_project_workflow_test tests/editor_project_workflow_test.cpp)
                    target_link_libraries(fate_native_editor_project_workflow_test PRIVATE fate_native_editor_workspace)
                    add_dependencies(fate_native_editor_project_workflow_test fate_native_room)
                    add_test(NAME fate_native_vulkan_editor_project_workflow
                        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_editor_project_workflow_test.py"
                            "$<TARGET_FILE:fate_native_editor_project_workflow_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.."
                            "${FATE_NATIVE_TEST_SHINO_VRM}" "${FATE_NATIVE_TEST_SHINO_WALK}")
                    set_tests_properties(fate_native_vulkan_editor_project_workflow PROPERTIES TIMEOUT 150 LABELS graphics)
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
                add_executable(fate_native_edit_player_sprint_test tests/edit_player_sprint_test.cpp)
                target_include_directories(fate_native_edit_player_sprint_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                target_link_libraries(fate_native_edit_player_sprint_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_player_sprint_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-sprint-authoring"
                        "-DPLAYER_SPRINT_AUTHOR=$<TARGET_FILE:fate_native_edit_player_sprint_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_player_sprint_authoring PROPERTIES TIMEOUT 60)
                add_executable(fate_native_edit_player_turn_test tests/edit_player_turn_test.cpp)
                target_include_directories(fate_native_edit_player_turn_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                target_link_libraries(fate_native_edit_player_turn_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_player_turn_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-turn-authoring"
                        "-DPLAYER_TURN_AUTHOR=$<TARGET_FILE:fate_native_edit_player_turn_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_player_turn_authoring PROPERTIES TIMEOUT 60)

                add_test(NAME fate_native_vulkan_player_sprint_smear
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-sprint-smear"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DPLAYER_SPRINT=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_player_sprint_smear PROPERTIES TIMEOUT 150 LABELS graphics)
                add_test(NAME fate_native_vulkan_player_ribbon
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-ribbon"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DPLAYER_RIBBON=1" "-DFIDELITY=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_player_ribbon PROPERTIES TIMEOUT 150 LABELS graphics)
                add_test(NAME fate_native_vulkan_player_sprint_pose
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-sprint-pose"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DPLAYER_SPRINT=1" "-DPLAYER_SPRINT_POSE=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_player_sprint_pose PROPERTIES TIMEOUT 150 LABELS graphics)
                add_executable(fate_native_edit_practice_target_test tests/edit_practice_target_test.cpp)
                target_link_libraries(fate_native_edit_practice_target_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_practice_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-practice-authoring"
                        "-DPRACTICE_AUTHOR=$<TARGET_FILE:fate_native_edit_practice_target_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_practice_authoring PROPERTIES TIMEOUT 60)
                add_test(NAME fate_native_vulkan_practice_contact
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-practice-contact"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DPRACTICE_CONTACT=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_practice_contact PROPERTIES TIMEOUT 150 LABELS graphics)
                add_test(NAME fate_native_vulkan_practice_impact
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-practice-impact"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DPRACTICE_CONTACT=1" "-DPRACTICE_IMPACT=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_practice_impact PROPERTIES TIMEOUT 150 LABELS graphics)
                add_test(NAME fate_native_vulkan_actor_hitstop
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-hitstop"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DACTOR_HITSTOP=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_actor_hitstop PROPERTIES TIMEOUT 120 LABELS graphics)
                add_test(NAME fate_native_vulkan_actor_hitstop_springs
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-actor-hitstop-springs"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DACTOR_HITSTOP=1" "-DHITSTOP_SPRINGS=1"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_actor_hitstop_springs PROPERTIES TIMEOUT 120 LABELS graphics)
                add_test(NAME fate_native_vulkan_character_pose_exposure_in_scene
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-pose-exposure"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DPOSE_EXPOSURE=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_character_pose_exposure_in_scene PROPERTIES TIMEOUT 120 LABELS graphics)
                add_test(NAME fate_native_vulkan_character_secondary_springs_in_scene
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-player-spring-exposure"
                        "-DRUNTIME=$<TARGET_FILE:fate_native_room>" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}"
                        "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}" "-DSPRING_EXPOSURE=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_character_secondary_springs_in_scene PROPERTIES TIMEOUT 150 LABELS graphics)
                add_executable(fate_native_spring_roots_authoring_test tests/edit_spring_roots_test.cpp)
                target_link_libraries(fate_native_spring_roots_authoring_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_character_spring_roots_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-spring-roots-authoring"
                        "-DSPRING_ROOTS_AUTHOR=$<TARGET_FILE:fate_native_spring_roots_authoring_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_character_spring_roots_authoring PROPERTIES TIMEOUT 90)
                add_executable(fate_native_pose_exposure_authoring_test tests/edit_pose_exposure_test.cpp)
                target_include_directories(fate_native_pose_exposure_authoring_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                target_link_libraries(fate_native_pose_exposure_authoring_test PRIVATE fate_native_authoring)
                add_test(NAME fate_native_pose_exposure_authoring
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-pose-exposure-authoring"
                        "-DPOSE_EXPOSURE_AUTHOR=$<TARGET_FILE:fate_native_pose_exposure_authoring_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_pose_exposure_authoring PROPERTIES TIMEOUT 90)
                add_test(NAME fate_native_vulkan_character_secondary_springs_image
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-secondary-springs-image"
                        "-DSPRING_EXPOSURE_IMAGE=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_character_secondary_springs_image PROPERTIES TIMEOUT 90 LABELS graphics)
                add_test(NAME fate_native_vulkan_character_pose_exposure_image
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-pose-exposure-image"
                        "-DPOSE_EXPOSURE_IMAGE=$<TARGET_FILE:fate_native_character_render_test>"
                        "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DWALK=${FATE_NATIVE_TEST_SHINO_WALK}"
                        "-DFIDELITY=1" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_character_pose_exposure_image PROPERTIES TIMEOUT 90 LABELS graphics)
            endif()
            add_executable(fate_native_fidelity_switch_test tests/native_fidelity_switch_test.cpp)
            target_link_libraries(fate_native_fidelity_switch_test PRIVATE fate_native_authoring fate_native_scene_renderer)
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
                add_test(NAME fate_native_vulkan_character_outline_vertex_alpha
                    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
                        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/native-character-outline-vertex-alpha"
                        "-DVERTEX_LINES=$<TARGET_FILE:fate_native_fidelity_switch_test>"
                        "-DPYTHON=${Python3_EXECUTABLE}" "-DSHINO=${FATE_NATIVE_TEST_SHINO_VRM}" "-DFIDELITY=1"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_character_render.cmake")
                set_tests_properties(fate_native_vulkan_character_outline_vertex_alpha PROPERTIES TIMEOUT 60 LABELS graphics)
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

# Native garment solver integration preflight (uses the existing Jolt target).
add_library(fate_native_jolt_garment STATIC src/native_jolt_garment.cpp src/native_character_cloth.cpp)
target_link_libraries(fate_native_jolt_garment PUBLIC fate_native_project Jolt PRIVATE bimg_decode bimg bx)
include(cmake/original_physical_cloth_project_test.cmake)
add_library(fate_native_actor_cpu_coordinator STATIC src/native_actor_cpu_frame_coordinator.cpp)
# Public registry headers use bx/math.h; propagate the dependency to CPU consumers.
target_link_libraries(fate_native_actor_cpu_coordinator PUBLIC fate_native_jolt_garment fate_native_character_motion
    fate_native_navigation Jolt bx)
target_include_directories(fate_native_actor_cpu_coordinator PUBLIC src)
# Explicit CPU bridge only; no default native room/player dependency.
add_library(fate_native_actor_cpu_scheduler STATIC src/native_actor_cpu_scheduler.cpp)
target_link_libraries(fate_native_actor_cpu_scheduler PUBLIC fate_native_actor_cpu_coordinator)
target_include_directories(fate_native_actor_cpu_scheduler PUBLIC src)
target_include_directories(fate_native_actor_cpu_scheduler SYSTEM PUBLIC "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_executable(fate_native_actor_cpu_scheduler_test tests/native_actor_cpu_scheduler_test.cpp
    src/physics_world.cpp src/world_kernel.cpp src/app_paths.cpp)
target_link_libraries(fate_native_actor_cpu_scheduler_test PRIVATE fate_native_actor_cpu_scheduler
    fate_native_project fate_native_navigation fate_native_character_motion fate_native_garment_contacts Jolt bimg_decode bimg bx SDL3::SDL3 picosha2)
add_dependencies(fate_native_actor_cpu_scheduler_test fate_world_kernel_build)
option(FATE_NATIVE_BUILD_VERIFIED_PHYSICAL_CPU_SESSION "Build reviewed physical CPU session (doorless/basic Door initial state; no renderer admission)" OFF)
option(FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST "Build explicit editor-only local draft offscreen preview host" OFF)
option(FATE_NATIVE_BUILD_LOCAL_DRAFT_WINDOW_PARENT "Build explicit Linux local draft live companion parent" OFF)
if(FATE_NATIVE_BUILD_LOCAL_DRAFT_WINDOW_PARENT AND
    (NOT FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    message(FATAL_ERROR "Live local draft parent requires the optional Linux local preview host")
endif()
# Separate test-only same-binary operator fixture; never a normal editor/Player capability.
option(FATE_NATIVE_BUILD_LOCAL_DRAFT_PARENT_UI_TEST "Build disposable same-editor offscreen local draft operator test mode" OFF)
if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PARENT_UI_TEST AND
    (NOT FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT FATE_NATIVE_TEST_VULKAN_OFFSCREEN))
    message(FATAL_ERROR "Same-editor operator test requires Linux optional local preview host and Vulkan offscreen tests")
endif()
if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST AND
    (NOT FATE_NATIVE_BUILD_VERIFIED_PHYSICAL_CPU_SESSION OR NOT FATE_NATIVE_SHADER_PROFILE OR NOT FATE_NATIVE_SHADER_BACKEND STREQUAL "vulkan"))
    message(FATAL_ERROR "Local draft preview host requires optional verified CPU and Vulkan editor capabilities")
endif()
if(FATE_NATIVE_BUILD_VERIFIED_PHYSICAL_CPU_SESSION)
    if(NOT FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
        message(FATAL_ERROR "Verified physical CPU session requires the existing Project v2 audit decoder")
    endif()
    add_library(fate_native_verified_physical_cpu_session STATIC src/native_verified_physical_cpu_session.cpp src/native_local_draft_cpu_preview.cpp
        src/physics_world.cpp src/world_kernel.cpp src/app_paths.cpp src/player_camera.cpp)
    target_link_libraries(fate_native_verified_physical_cpu_session PUBLIC fate_native_actor_cpu_scheduler
        PRIVATE fate_native_project fate_native_navigation fate_native_character_motion fate_native_garment_contacts Jolt bimg_decode bimg bx SDL3::SDL3 picosha2)
    # Optional pure source/epoch/diagnostic grade binding, no renderer, Jolt
    # or WorldKernel dependency. Future verified viewport may use this target.
    add_library(fate_native_reviewed_inspection_binding STATIC src/native_reviewed_inspection_binding.cpp)
    target_link_libraries(fate_native_reviewed_inspection_binding PUBLIC fate_native_project)
    target_sources(fate_native_reviewed_inspection_binding PRIVATE src/native_reviewed_classic_causal_result.cpp)
    add_executable(fate_native_reviewed_classic_causal_result_test tests/native_reviewed_classic_causal_result_test.cpp)
    target_link_libraries(fate_native_reviewed_classic_causal_result_test PRIVATE fate_native_reviewed_inspection_binding)
    add_test(NAME fate_native_reviewed_classic_causal_result COMMAND fate_native_reviewed_classic_causal_result_test)
    # Default renderer remains independent of optional reviewed source
    # decoding and the physical CPU session/Jolt/WorldKernel.
    target_sources(fate_native_scene_renderer PRIVATE src/scene_renderer_reviewed_inspection.cpp src/scene_renderer_reviewed_window.cpp src/scene_renderer_local_draft.cpp)
    target_link_libraries(fate_native_scene_renderer PRIVATE fate_native_reviewed_inspection_binding)
    if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST)
        target_sources(fate_native_room PRIVATE src/native_local_draft_preview_host.cpp)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_sources(fate_native_editor_workspace PRIVATE src/editor_local_draft_preview.cpp src/editor_local_draft_preview_receipt.cpp)
            add_executable(fate_native_editor_local_draft_receipt_test tests/editor_local_draft_preview_receipt_test.cpp src/editor_local_draft_preview_receipt.cpp)
            target_include_directories(fate_native_editor_local_draft_receipt_test PRIVATE src)
            target_include_directories(fate_native_editor_local_draft_receipt_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            add_test(NAME fate_native_editor_local_draft_receipt COMMAND fate_native_editor_local_draft_receipt_test)
            target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_LOCAL_DRAFT_CHECK=1)
            if(FATE_NATIVE_BUILD_LOCAL_DRAFT_WINDOW_PARENT)
                target_sources(fate_native_editor_workspace PRIVATE src/editor_local_draft_window.cpp src/editor_local_draft_window_protocol.cpp)
                add_executable(fate_native_editor_local_draft_window_protocol_test
                    tests/editor_local_draft_window_protocol_test.cpp src/editor_local_draft_window_protocol.cpp)
                target_include_directories(fate_native_editor_local_draft_window_protocol_test PRIVATE src)
                target_include_directories(fate_native_editor_local_draft_window_protocol_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
                add_test(NAME fate_native_editor_local_draft_window_protocol COMMAND fate_native_editor_local_draft_window_protocol_test)
                target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_LOCAL_DRAFT_WINDOW=1)
            endif()
        endif()
        target_compile_definitions(fate_native_room PRIVATE FATE_NATIVE_LOCAL_DRAFT_PREVIEW_HOST)
        if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PARENT_UI_TEST)
            target_sources(fate_native_room PRIVATE tests/native_bounded_actor_draft_ui_test.cpp)
            target_compile_definitions(fate_native_room PRIVATE FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST=1)
        endif()
        target_link_libraries(fate_native_room PRIVATE fate_native_verified_physical_cpu_session)
        add_dependencies(fate_native_room fate_world_kernel_build)
    endif()
    add_executable(fate_native_local_draft_cpu_preview_test tests/native_local_draft_cpu_preview_test.cpp)
    target_link_libraries(fate_native_local_draft_cpu_preview_test PRIVATE fate_native_verified_physical_cpu_session fate_native_authoring)
    add_dependencies(fate_native_local_draft_cpu_preview_test fate_world_kernel_build)
    add_executable(fate_native_local_draft_gpu_viewport_test tests/native_local_draft_gpu_viewport_test.cpp)
    target_link_libraries(fate_native_local_draft_gpu_viewport_test PRIVATE fate_native_scene_renderer fate_native_verified_physical_cpu_session fate_native_authoring)
    add_dependencies(fate_native_local_draft_gpu_viewport_test fate_world_kernel_build)
    add_executable(fate_native_verified_bounded_physical_cpu_test tests/native_verified_bounded_physical_cpu_test.cpp)
    target_link_libraries(fate_native_verified_bounded_physical_cpu_test PRIVATE fate_native_verified_physical_cpu_session fate_native_reviewed_inspection_binding)
    add_dependencies(fate_native_verified_bounded_physical_cpu_test fate_world_kernel_build)
    add_executable(fate_native_verified_physical_cpu_session_test tests/native_verified_physical_cpu_session_test.cpp)
    target_link_libraries(fate_native_verified_physical_cpu_session_test PRIVATE fate_native_verified_physical_cpu_session fate_native_reviewed_inspection_binding)
    add_dependencies(fate_native_verified_physical_cpu_session_test fate_world_kernel_build)
    add_executable(fate_native_verified_interactive_door_test tests/native_verified_interactive_door_test.cpp)
    target_link_libraries(fate_native_verified_interactive_door_test PRIVATE fate_native_verified_physical_cpu_session fate_native_reviewed_inspection_binding)
    add_dependencies(fate_native_verified_interactive_door_test fate_world_kernel_build)
    add_executable(fate_native_reviewed_bounded_viewport_test tests/native_reviewed_bounded_viewport_test.cpp)
    target_link_libraries(fate_native_reviewed_bounded_viewport_test PRIVATE fate_native_scene_renderer fate_native_verified_physical_cpu_session)
    add_dependencies(fate_native_reviewed_bounded_viewport_test fate_world_kernel_build)
    add_executable(fate_native_reviewed_inspection_viewport_test tests/native_reviewed_inspection_viewport_test.cpp)
    target_link_libraries(fate_native_reviewed_inspection_viewport_test PRIVATE fate_native_scene_renderer fate_native_verified_physical_cpu_session)
    add_dependencies(fate_native_reviewed_inspection_viewport_test fate_world_kernel_build)
    add_executable(fate_native_reviewed_dynamic_world_shadow_test tests/native_reviewed_dynamic_world_shadow_test.cpp)
    target_link_libraries(fate_native_reviewed_dynamic_world_shadow_test PRIVATE fate_native_scene_renderer fate_native_verified_physical_cpu_session)
    add_dependencies(fate_native_reviewed_dynamic_world_shadow_test fate_world_kernel_build)

    if(FATE_NATIVE_SHADER_PROFILE)
        add_executable(fate_native_reviewed_window_present_test tests/native_reviewed_window_present_test.cpp src/native_window.cpp)
        target_link_libraries(fate_native_reviewed_window_present_test PRIVATE fate_native_scene_renderer fate_native_verified_physical_cpu_session SDL3::SDL3)
        add_dependencies(fate_native_reviewed_window_present_test fate_world_kernel_build)
    endif()
    if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
        add_test(NAME fate_native_vulkan_reviewed_dynamic_world_shadow
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_dynamic_world_shadow_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-door-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_dynamic_world_shadow PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE
            ENVIRONMENT "FATE_DYNAMIC_WORLD_SHADOW_RECEIVER_TEST=strict")
        foreach(mode IN ITEMS diagnostic positive)
            add_test(NAME fate_native_vulkan_reviewed_dynamic_world_receiver_${mode}
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_dynamic_world_shadow_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-door-viewport)
            set_tests_properties(fate_native_vulkan_reviewed_dynamic_world_receiver_${mode} PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE
                ENVIRONMENT "FATE_DYNAMIC_WORLD_SHADOW_RECEIVER_TEST=${mode}")
        endforeach()
        if(TARGET fate_native_reviewed_window_present_test)
            add_test(NAME fate_native_vulkan_reviewed_window_present
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_window_present_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-door-viewport)
            set_tests_properties(fate_native_vulkan_reviewed_window_present PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        endif()
        add_test(NAME fate_native_local_draft_cpu_preview
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --preview "$<TARGET_FILE:fate_native_local_draft_cpu_preview_test>")
        set_tests_properties(fate_native_local_draft_cpu_preview PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_local_draft_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --gpu-preview "$<TARGET_FILE:fate_native_local_draft_gpu_viewport_test>")
        set_tests_properties(fate_native_vulkan_local_draft_viewport PROPERTIES TIMEOUT 1800 LABELS graphics RUN_SERIAL TRUE)
        if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PREVIEW_HOST AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_test(NAME fate_native_vulkan_local_draft_preview_editor_host
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --host-preview "$<TARGET_FILE:fate_native_room>")
            set_tests_properties(fate_native_vulkan_local_draft_preview_editor_host PROPERTIES TIMEOUT 1800 LABELS graphics RUN_SERIAL TRUE)
            if(FATE_NATIVE_BUILD_LOCAL_DRAFT_PARENT_UI_TEST)
                add_test(NAME fate_native_vulkan_local_draft_parent_operator
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_local_draft_parent_operator_fixture.py"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>"
                        "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
                set_tests_properties(fate_native_vulkan_local_draft_parent_operator PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
            else()
                add_test(NAME fate_native_local_draft_parent_operator_default_off
                    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_local_draft_parent_operator_fixture.py"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_room>"
                        "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --disabled)
                set_tests_properties(fate_native_local_draft_parent_operator_default_off PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
            endif()
        endif()
        add_test(NAME fate_native_project_v2_bounded_physical_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_bounded_physical_cpu_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-physical-session)
        set_tests_properties(fate_native_project_v2_bounded_physical_cpu_session PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_bounded_tagged_physical_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_bounded_physical_cpu_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-tagged-physical-session)
        set_tests_properties(fate_native_project_v2_bounded_tagged_physical_cpu_session PROPERTIES TIMEOUT 1200 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_physical_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_physical_cpu_session_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --session-only)
        set_tests_properties(fate_native_project_v2_physical_cpu_session PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_basic_door_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_physical_cpu_session_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --basic-door-session)
        set_tests_properties(fate_native_project_v2_basic_door_cpu_session PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_nearest_door_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_interactive_door_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --nearest-door-session)
        set_tests_properties(fate_native_project_v2_nearest_door_cpu_session PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_interactive_door_cpu_session
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_verified_interactive_door_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-door-session)
        set_tests_properties(fate_native_project_v2_interactive_door_cpu_session PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_bounded_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_bounded_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-physical-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_bounded_viewport PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_bounded_shadow_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_bounded_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-physical-shadow-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_bounded_shadow_viewport PROPERTIES TIMEOUT 1200 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_bounded_tagged_physical_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_bounded_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-tagged-physical-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_bounded_tagged_physical_viewport PROPERTIES TIMEOUT 1200 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_bounded_tagged_physical_shadow_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_bounded_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-tagged-physical-shadow-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_bounded_tagged_physical_shadow_viewport PROPERTIES TIMEOUT 2100 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_bounded_tagged_physical_shadow_2x_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_bounded_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-tagged-physical-shadow-2x-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_bounded_tagged_physical_shadow_2x_viewport PROPERTIES TIMEOUT 3000 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_inspection_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_inspection_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --session-only)
        add_test(NAME fate_native_vulkan_reviewed_basic_door_inspection_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_inspection_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --basic-door-session)
        add_test(NAME fate_native_vulkan_reviewed_interactive_door_inspection_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_inspection_viewport_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-door-viewport)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_door_inspection_viewport
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_inspection_viewport fate_native_vulkan_reviewed_basic_door_inspection_viewport
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()
# Explicit physical owned viewport integration only. The default runtime
# keeps its existing legacy one/two actor paths and dependencies.
add_executable(fate_native_owned_fidelity_grade_test tests/native_owned_fidelity_grade_test.cpp)
target_link_libraries(fate_native_owned_fidelity_grade_test PRIVATE fate_native_project)
if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
    add_test(NAME fate_native_owned_fidelity_grade COMMAND fate_native_owned_fidelity_grade_test
        "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
endif()
if(TARGET fate_native_scene_renderer)
    add_executable(fate_native_owned_trio_physical_viewport_test tests/native_owned_trio_physical_viewport_test.cpp
        src/physics_world.cpp src/world_kernel.cpp src/app_paths.cpp)
    target_link_libraries(fate_native_owned_trio_physical_viewport_test PRIVATE fate_native_actor_cpu_scheduler
        fate_native_scene_renderer fate_native_project fate_native_navigation fate_native_character_motion
        fate_native_garment_contacts Jolt bimg_decode bimg bx SDL3::SDL3 picosha2)
    add_dependencies(fate_native_owned_trio_physical_viewport_test fate_world_kernel_build)
    add_executable(fate_native_owned_trio_physical_scene_viewport_test tests/native_owned_trio_physical_scene_viewport_test.cpp
        src/physics_world.cpp src/world_kernel.cpp src/app_paths.cpp)
    target_link_libraries(fate_native_owned_trio_physical_scene_viewport_test PRIVATE fate_native_actor_cpu_scheduler
        fate_native_scene_renderer fate_native_project fate_native_navigation fate_native_character_motion
        fate_native_garment_contacts Jolt bimg_decode bimg bx SDL3::SDL3 picosha2)
    add_dependencies(fate_native_owned_trio_physical_scene_viewport_test fate_world_kernel_build)
    if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
        add_test(NAME fate_native_vulkan_owned_trio_physical_scene_viewport
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
        set_tests_properties(fate_native_vulkan_owned_trio_physical_scene_viewport PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_grade
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --grade)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_grade PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_static_shadow
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --static-shadow)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_static_shadow PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_controlled_door_shadow_receiver
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --controlled-door-receiver)
        set_tests_properties(fate_native_vulkan_controlled_door_shadow_receiver PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_actor_cast
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --actor-cast)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_actor_cast PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_actor_cast_visibility
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --actor-cast-visibility)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_actor_cast_visibility PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_actor_cast_full_moods
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --actor-cast-full-moods)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_actor_cast_full_moods PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_owned_trio_technical_actor_cast_full_moods_causal_partial
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --actor-cast-full-moods-causal-partial)
        set_tests_properties(fate_native_vulkan_owned_trio_technical_actor_cast_full_moods_causal_partial PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        foreach(mood IN ITEMS sunset dramatic)
            add_test(NAME fate_native_vulkan_owned_trio_technical_actor_cast_direct_${mood}
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
                "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --actor-cast-direct-${mood})
            set_tests_properties(fate_native_vulkan_owned_trio_technical_actor_cast_direct_${mood} PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        endforeach()
        foreach(group IN ITEMS base sunset dramatic)
            add_test(NAME fate_native_vulkan_owned_trio_technical_supersample_${group}
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
                "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>" "$<TARGET_FILE:fate_native_owned_trio_physical_scene_viewport_test>"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --supersample-${group})
            set_tests_properties(fate_native_vulkan_owned_trio_technical_supersample_${group} PROPERTIES TIMEOUT 660 LABELS graphics RUN_SERIAL TRUE)
        endforeach()
    endif()

    if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
        add_test(NAME fate_native_vulkan_owned_trio_physical_viewport
            COMMAND fate_native_owned_trio_physical_viewport_test "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
        set_tests_properties(fate_native_vulkan_owned_trio_physical_viewport PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()
if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
    add_test(NAME fate_native_actor_cpu_scheduler COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
        "$<TARGET_FILE:fate_native_actor_cpu_scheduler_test>" "$<TARGET_FILE:fate_native_actor_cpu_scheduler_test>"
        "${CMAKE_CURRENT_SOURCE_DIR}/.." --scheduler "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
    set_tests_properties(fate_native_actor_cpu_scheduler PROPERTIES TIMEOUT 360 LABELS original_creator RUN_SERIAL TRUE)
endif()
add_executable(fate_native_multi_actor_cpu_registry_test tests/native_multi_actor_cpu_registry_test.cpp src/physics_world.cpp)
target_link_libraries(fate_native_multi_actor_cpu_registry_test PRIVATE fate_native_actor_cpu_coordinator fate_native_jolt_garment
    fate_native_project fate_native_navigation fate_native_character_motion fate_native_garment_contacts Jolt bimg_decode bimg bx)
add_test(NAME fate_native_multi_actor_cpu_registry COMMAND fate_native_multi_actor_cpu_registry_test)
if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
    add_test(NAME fate_native_multi_actor_cpu_physical_ownership COMMAND fate_native_multi_actor_cpu_registry_test
        "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
    set_tests_properties(fate_native_multi_actor_cpu_physical_ownership PROPERTIES TIMEOUT 240 LABELS original_creator RUN_SERIAL TRUE)
    add_test(NAME fate_native_multi_actor_cpu_composed COMMAND fate_native_multi_actor_cpu_registry_test
        "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --composed)
    set_tests_properties(fate_native_multi_actor_cpu_composed PROPERTIES TIMEOUT 360 LABELS original_creator RUN_SERIAL TRUE)
endif()
target_link_libraries(fate_native_room PRIVATE fate_native_jolt_garment)
if(TARGET fate_native_editor_workspace)
    target_link_libraries(fate_native_editor_workspace PUBLIC fate_native_jolt_garment)
endif()
add_executable(fate_native_garment_authoring_test tests/native_garment_authoring_test.cpp)
target_link_libraries(fate_native_garment_authoring_test PRIVATE fate_native_authoring fate_native_jolt_garment)
add_test(NAME fate_native_garment_authoring_reject_unknown COMMAND fate_native_garment_authoring_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json" --unsupported)
add_executable(fate_native_jolt_garment_test tests/native_jolt_garment_test.cpp)
target_link_libraries(fate_native_jolt_garment_test PRIVATE fate_native_jolt_garment fate_native_character_motion bimg_decode bimg bx fate_native_garment_contacts)
add_test(NAME fate_native_jolt_garment_cpu COMMAND fate_native_jolt_garment_test --self-test)

include(cmake/static_actor_ground_test.cmake)
include(cmake/original_skin_gate_test.cmake)
include(cmake/reviewed_rolling_sole_verifier_test.cmake)

# All platform-specific targets and link edges have now been declared.
include(cmake/runtime_authoring_boundary.cmake)
include(cmake/native_player.cmake)
include(cmake/native_trigger_zone_test.cmake)
include(cmake/native_trigger_zone_editor_test.cmake)
fate_assert_runtime_authoring_boundary()
