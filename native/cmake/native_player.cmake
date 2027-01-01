# Ship the same game/session code and scene renderer, without authoring or
# editor UI. This is a separate executable, not a new runtime/renderer.
add_executable(fate_native_player ${fate_native_game_sources})
target_compile_definitions(fate_native_player PRIVATE FATE_NATIVE_PLAYER)
target_include_directories(fate_native_player SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}" "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_player PRIVATE
    Threads::Threads SDL3::SDL3 bgfx bimg bx flecs::flecs_static Jolt miniaudio
    fate_native_navigation ozz_animation ozz_animation_offline fate_native_project
    fate_native_scene_renderer picosha2 fate_native_character_motion fate_native_jolt_garment)
if(APPLE)
    target_link_libraries(fate_native_player PRIVATE "-framework Cocoa" "-framework Metal" "-framework QuartzCore")
endif()
if(MSVC)
    target_compile_options(fate_native_player PRIVATE /W4 /permissive-)
else()
    target_compile_options(fate_native_player PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_dependencies(fate_native_player fate_world_kernel_build)
add_custom_command(TARGET fate_native_player POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${FATE_RUST_KERNEL}"
        "$<TARGET_FILE_DIR:fate_native_player>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
    VERBATIM)

# The editor must supply a player companion to export; no editor fallback.
if(TARGET fate_native_editor_workspace)
    add_dependencies(fate_native_room fate_native_player)
    if(TARGET fate_native_editor_export_test)
        add_dependencies(fate_native_editor_export_test fate_native_player)
    endif()
    if(APPLE)
        install(TARGETS fate_native_player RUNTIME DESTINATION "${preview_root}/MacOS" COMPONENT native_preview)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/stage_native_project.py"
            DESTINATION "${preview_resources}" COMPONENT native_preview)
    endif()
endif()

# Explicit diagnostic host only, on the actual native Player target.
# Does not change the V1, portable bundle, editor or packaging entry points.
option(FATE_NATIVE_BUILD_REVIEWED_PLAYER "Enable reviewed 1x diagnostic Player window entry" OFF)
if(FATE_NATIVE_BUILD_REVIEWED_PLAYER)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT FATE_NATIVE_SHADER_PROFILE STREQUAL "spirv")
        message(FATAL_ERROR "Reviewed Player diagnostic requires Linux Vulkan shader configuration")
    endif()
    if(NOT FATE_NATIVE_BUILD_VERIFIED_PHYSICAL_CPU_SESSION OR NOT TARGET fate_native_reviewed_inspection_binding)
        message(FATAL_ERROR "Reviewed Player requires actual reviewed V2 physical session and inspection binding")
    endif()
    target_sources(fate_native_player PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/native_reviewed_player.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/native_reviewed_package.cpp")
    target_compile_definitions(fate_native_player PRIVATE FATE_NATIVE_REVIEWED_PLAYER)
    target_link_libraries(fate_native_player PRIVATE fate_native_verified_physical_cpu_session fate_native_reviewed_inspection_binding)
    if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
        add_test(NAME fate_native_vulkan_reviewed_player_bounded_window
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-player-window)
        set_tests_properties(fate_native_vulkan_reviewed_player_bounded_window PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_player_bounded_headless_tagged_2x
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-player-headless-tagged-2x)
        set_tests_properties(fate_native_vulkan_reviewed_player_bounded_headless_tagged_2x PROPERTIES TIMEOUT 1200 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_player_bounded_headless
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-player-headless)
        set_tests_properties(fate_native_vulkan_reviewed_player_bounded_headless PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_package_exact_classic_causal
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --reviewed-package-causal)
        set_tests_properties(fate_native_vulkan_reviewed_package_exact_classic_causal PROPERTIES TIMEOUT 1200 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_reviewed_package_cpu
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --reviewed-package)
        set_tests_properties(fate_native_reviewed_package_cpu PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_player_window
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --player-window)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_window
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-window)
        add_test(NAME fate_native_vulkan_reviewed_player_headless
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --player-headless)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_headless
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-headless)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_headless_2x
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-headless-2x)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_headless_2x_static
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-headless-2x-static)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_headless_2x_cast
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-headless-2x-cast)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_exact_classic
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-exact-classic)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_exact_classic_causal
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-exact-classic-causal)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_exact_classic_causal
            PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_reviewed_interactive_player_exact_classic_mask_diagnostic
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_player>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --interactive-player-exact-classic-mask-diagnostic)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_exact_classic_mask_diagnostic
            PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_exact_classic
            PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_headless_2x_cast
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_headless_2x_static
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_interactive_player_headless_2x
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_player_headless fate_native_vulkan_reviewed_interactive_player_headless
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        set_tests_properties(fate_native_vulkan_reviewed_player_window fate_native_vulkan_reviewed_interactive_player_window
            PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()

# Existing conservative target closure guard, including generator expressions.
fate_link_target_closure(fate_native_player player_dependencies)
foreach(forbidden fate_native_authoring fate_native_editor_workspace fate_native_motion_audition fate_native_transition_preview fate_native_editor_input
        fate_native_editor_renderer fate_native_imgui_core)
    if(forbidden IN_LIST player_dependencies)
        message(FATAL_ERROR "Fate architecture: player must not depend on ${forbidden}")
    endif()
endforeach()
if(NOT fate_native_project IN_LIST player_dependencies OR NOT fate_native_scene_renderer IN_LIST player_dependencies)
    message(FATAL_ERROR "Fate architecture: player must reuse the native project loader and scene renderer")
endif()
get_target_property(player_sources fate_native_player SOURCES)
foreach(src IN LISTS player_sources)
    get_filename_component(file "${src}" NAME)
    if(file MATCHES "^(native_editor|editor_.*|native_edit_session|native_recipe_save|look_capture)\\.cpp$")
        message(FATAL_ERROR "Fate architecture: player includes authoring source '${src}'")
    endif()
endforeach()
message(STATUS "Fate architecture: player-only target closure verified")
add_test(NAME fate_native_player_project COMMAND fate_native_player --check-project
    "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
add_test(NAME fate_native_player_world COMMAND fate_native_player --check-world
    "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_player_boundary COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_player_boundary_test.py"
        "$<TARGET_FILE:fate_native_player>" "$<TARGET_FILE_DIR:fate_native_player>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
        "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_player_boundary PROPERTIES TIMEOUT 90)
endif()
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
    add_test(NAME fate_native_player_headless COMMAND fate_native_player --smoke-project-headless
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    set_tests_properties(fate_native_player_headless PROPERTIES TIMEOUT 90 LABELS graphics)
endif()
