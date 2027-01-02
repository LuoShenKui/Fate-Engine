# bgfx pins this copy of Dear ImGui (1.93.1 WIP, MIT). The modified vendor
# imconfig.h unconditionally enables bgfx example-only hooks. Copy only the
# core sources and use Fate's config in the build tree without patching bgfx.
set(fate_imgui_vendor "${FATE_BGFX_SOURCE_DIR}/3rdparty/dear-imgui")
set(fate_imgui_build "${CMAKE_CURRENT_BINARY_DIR}/editor-imgui")
set(fate_imgui_sources)
foreach(file IN ITEMS imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
    imgui.h imgui_internal.h imstb_rectpack.h imstb_textedit.h imstb_truetype.h LICENSE.txt)
    configure_file("${fate_imgui_vendor}/${file}" "${fate_imgui_build}/${file}" COPYONLY)
    if(file MATCHES "\\.cpp$")
        list(APPEND fate_imgui_sources "${fate_imgui_build}/${file}")
    endif()
endforeach()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/editor_imgui_config.h"
    "${fate_imgui_build}/imconfig.h" COPYONLY)
add_library(fate_native_imgui_core STATIC ${fate_imgui_sources})
target_include_directories(fate_native_imgui_core SYSTEM PUBLIC "${fate_imgui_build}"
    PRIVATE "${FATE_BGFX_SOURCE_DIR}/3rdparty")

add_library(fate_native_editor_input STATIC src/editor_sdl_input.cpp)
target_include_directories(fate_native_editor_input PUBLIC src)
target_link_libraries(fate_native_editor_input PUBLIC fate_native_imgui_core SDL3::SDL3)
add_executable(fate_native_editor_input_test tests/editor_sdl_input_test.cpp)
target_link_libraries(fate_native_editor_input_test PRIVATE fate_native_editor_input)
add_test(NAME fate_native_editor_input COMMAND fate_native_editor_input_test)

set(editor_shaders "${FATE_NATIVE_SHADER_SOURCE_DIR}/editor")
set(editor_shader_headers)
foreach(shader IN ITEMS vs_editor_image fs_editor_image)
    fate_native_shader_header(output "${shader}" "${editor_shaders}/${shader}.sc"
        "${editor_shaders}/varying.def.sc")
    list(APPEND editor_shader_headers "${output}")
endforeach()
add_library(fate_native_editor_renderer STATIC src/editor_imgui_renderer.cpp ${editor_shader_headers})
target_include_directories(fate_native_editor_renderer PUBLIC src PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
target_link_libraries(fate_native_editor_renderer PUBLIC fate_native_imgui_core bgfx bx)
# Explicit unsigned read-only editor audition; no shipping/player dependency.
add_library(fate_native_motion_audition STATIC src/native_motion_audition.cpp)
target_include_directories(fate_native_motion_audition PUBLIC src)
target_include_directories(fate_native_motion_audition SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_motion_audition PUBLIC fate_native_character_motion PRIVATE picosha2)
add_executable(fate_native_motion_audition_test tests/native_motion_audition_test.cpp)
target_include_directories(fate_native_motion_audition_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_motion_audition_test PRIVATE fate_native_motion_audition picosha2)
add_test(NAME fate_native_motion_audition
    COMMAND fate_native_motion_audition_test "${CMAKE_CURRENT_BINARY_DIR}/motion-audition-test")
# Read-only transition composition preview, not a runtime graph or Project transaction.
add_library(fate_native_transition_preview STATIC src/native_transition_preview.cpp)
target_include_directories(fate_native_transition_preview PUBLIC src)
target_link_libraries(fate_native_transition_preview PUBLIC fate_native_character_motion)
add_executable(fate_native_transition_preview_test tests/native_transition_preview_test.cpp)
target_link_libraries(fate_native_transition_preview_test PRIVATE fate_native_transition_preview fate_native_project)
add_test(NAME fate_native_transition_preview COMMAND fate_native_transition_preview_test)
if(FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT)
    add_test(NAME fate_native_transition_preview_original COMMAND fate_native_transition_preview_test "${FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT}")
endif()
add_library(fate_native_editor_workspace STATIC src/editor_workspace.cpp src/editor_export.cpp src/editor_layout_preferences.cpp)
target_include_directories(fate_native_editor_workspace SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_editor_workspace PUBLIC fate_native_editor_renderer
    fate_native_authoring fate_native_project fate_native_scene_renderer fate_native_navigation fate_native_character_motion fate_native_motion_audition SDL3::SDL3
    PRIVATE picosha2)
# Same explicit default-OFF V2 audit capability as the actual draft API.
# No separate switch can expose a draft action without its implementation.
if(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
    target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_BOUNDED_ACTOR_DRAFT=1)
endif()
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND Python3_Interpreter_FOUND)
    add_executable(fate_native_bounded_actor_draft_ui_test tests/native_bounded_actor_draft_ui_test.cpp)
    target_link_libraries(fate_native_bounded_actor_draft_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input picosha2)
    if(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
        if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
            add_test(NAME fate_native_vulkan_bounded_actor_draft_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --ui "$<TARGET_FILE:fate_native_bounded_actor_draft_ui_test>")
            set_tests_properties(fate_native_vulkan_bounded_actor_draft_ui PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
            add_test(NAME fate_native_vulkan_bounded_actor_draft_edit_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --edit-ui "$<TARGET_FILE:fate_native_bounded_actor_draft_ui_test>")
            set_tests_properties(fate_native_vulkan_bounded_actor_draft_edit_ui PROPERTIES TIMEOUT 900 LABELS graphics RUN_SERIAL TRUE)
        endif()
    else()
        add_test(NAME fate_native_vulkan_bounded_actor_draft_default_off
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_actor_roster_ui_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_ui_test>")
        set_tests_properties(fate_native_vulkan_bounded_actor_draft_default_off PROPERTIES TIMEOUT 120 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()
option(FATE_NATIVE_BUILD_EDITOR_REVIEWED_ACTOR_ROSTER "Build optional read-only reviewed physical actor roster" OFF)
if(FATE_NATIVE_BUILD_EDITOR_REVIEWED_ACTOR_ROSTER)
    if(NOT FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
        message(FATAL_ERROR "Reviewed actor roster needs explicit Project v2 audit capability")
    endif()
    target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_REVIEWED_ACTOR_ROSTER=1)
endif()
# Real offscreen controls, also negative menu absence when this capability
# is disabled in an explicitly selected V2 audit + editor test build.
if(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT AND FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND Python3_Interpreter_FOUND)
    add_executable(fate_native_reviewed_actor_roster_ui_test tests/native_reviewed_actor_roster_ui_test.cpp)
    target_link_libraries(fate_native_reviewed_actor_roster_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
    if(FATE_NATIVE_BUILD_EDITOR_REVIEWED_ACTOR_ROSTER)
        if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
            add_test(NAME fate_native_vulkan_reviewed_actor_roster_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_actor_roster_ui_test>"
                    "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-editor-roster-ui)
            set_tests_properties(fate_native_vulkan_reviewed_actor_roster_ui PROPERTIES TIMEOUT 600 LABELS graphics RUN_SERIAL TRUE)
        endif()
    else()
        add_test(NAME fate_native_vulkan_reviewed_actor_roster_default_off
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_actor_roster_ui_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_reviewed_actor_roster_ui_test>")
        set_tests_properties(fate_native_vulkan_reviewed_actor_roster_default_off PROPERTIES TIMEOUT 120 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()
# Static character inspection is editor-only and never an ordinary Project/
# actor route. The optional native workspace panel uses the exclusive
# source/lifecycle/viewport controller; normal Open/Play remain unchanged.
option(FATE_NATIVE_BUILD_EDITOR_STATIC_CHARACTER_INSPECTION "Build optional unsigned static character inspection panel" OFF)
if(FATE_NATIVE_BUILD_EDITOR_STATIC_CHARACTER_INSPECTION)
    # Standalone strict private artist revision metadata/closure decoder.
    # Reused by the explicit two-stage local artist revision handoff form.
    add_library(fate_native_static_character_revision_manifest STATIC src/native_static_character_revision_manifest.cpp src/native_static_face_companion_metadata.cpp src/native_static_face_witness_binding.cpp src/native_static_face_companion_graph.cpp src/native_static_face_companion_raw_glb.cpp src/native_static_face_companion_verify.cpp src/native_static_sculpt_comparison.cpp)
    target_include_directories(fate_native_static_character_revision_manifest PUBLIC src)
    target_include_directories(fate_native_static_character_revision_manifest SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_static_character_revision_manifest PUBLIC fate_native_project PRIVATE picosha2)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND Python3_Interpreter_FOUND)
        add_executable(fate_native_static_sculpt_comparison_test tests/native_static_sculpt_comparison_test.cpp)
        target_link_libraries(fate_native_static_sculpt_comparison_test PRIVATE fate_native_static_character_revision_manifest)
        add_test(NAME fate_native_static_sculpt_comparison COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_sculpt_comparison_fixture.py" "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_static_sculpt_comparison_test>)
        set_tests_properties(fate_native_static_sculpt_comparison PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    add_executable(fate_native_static_character_revision_manifest_test tests/native_static_character_revision_manifest_test.cpp)
    target_link_libraries(fate_native_static_character_revision_manifest_test PRIVATE fate_native_static_character_revision_manifest)
    add_executable(fate_native_static_face_witness_binding_test tests/native_static_face_witness_binding_test.cpp)
    target_include_directories(fate_native_static_face_witness_binding_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_static_face_witness_binding_test PRIVATE fate_native_static_character_revision_manifest picosha2)
    add_test(NAME fate_native_static_face_witness_binding COMMAND fate_native_static_face_witness_binding_test)
    set_tests_properties(fate_native_static_face_witness_binding PROPERTIES TIMEOUT 30)
    add_executable(fate_native_static_face_companion_verify_test tests/native_static_face_companion_verify_test.cpp)
    target_link_libraries(fate_native_static_face_companion_verify_test PRIVATE fate_native_static_character_revision_manifest)
    if(Python3_Interpreter_FOUND)
        add_test(NAME fate_native_static_face_companion_verify COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_face_companion_verify_fixture.py" "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_static_face_companion_verify_test>)
        set_tests_properties(fate_native_static_face_companion_verify PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    if(Python3_Interpreter_FOUND)
        add_test(NAME fate_native_static_character_revision_manifest
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_character_revision_manifest_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_static_character_revision_manifest_test>)
        set_tests_properties(fate_native_static_character_revision_manifest PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    target_sources(fate_native_editor_workspace PRIVATE src/editor_static_character_inspection.cpp)
    target_link_libraries(fate_native_editor_workspace PRIVATE fate_native_static_character_revision_manifest)
    target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION=1)
    add_executable(fate_native_editor_static_character_inspection_test tests/editor_static_character_inspection_test.cpp)
    target_link_libraries(fate_native_editor_static_character_inspection_test PRIVATE fate_native_editor_workspace)
    if(Python3_Interpreter_FOUND)
        add_test(NAME fate_native_editor_static_character_inspection
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_test>)
        set_tests_properties(fate_native_editor_static_character_inspection PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE)
    endif()
endif()
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND Python3_Interpreter_FOUND)
    add_executable(fate_native_editor_static_character_inspection_ui_test tests/editor_static_character_inspection_ui_test.cpp)
    target_link_libraries(fate_native_editor_static_character_inspection_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
    if(FATE_NATIVE_BUILD_EDITOR_STATIC_CHARACTER_INSPECTION)
        add_test(NAME fate_native_vulkan_editor_static_character_inspection_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test> on)
        set_tests_properties(fate_native_vulkan_editor_static_character_inspection_ui PROPERTIES TIMEOUT 180 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_editor_static_artist_revision_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test> manifest)
        set_tests_properties(fate_native_vulkan_editor_static_artist_revision_ui PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        add_test(NAME fate_native_vulkan_editor_static_artist_comparison_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test> compare)
        set_tests_properties(fate_native_vulkan_editor_static_artist_comparison_ui PROPERTIES TIMEOUT 240 LABELS graphics RUN_SERIAL TRUE)
        set(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER "" CACHE FILEPATH "Optional actual private saved/cold abstract artist revision marker")
        set(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256 "" CACHE STRING "Independent actual private artist revision marker content SHA256")
        if(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER AND FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256)
            add_test(NAME fate_native_vulkan_editor_static_real_artist_revision_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test>
                    manifest-real "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER}" "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256}")
            set_tests_properties(fate_native_vulkan_editor_static_real_artist_revision_ui PROPERTIES TIMEOUT 180 LABELS graphics RUN_SERIAL TRUE)
        elseif(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER OR FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256)
            message(FATAL_ERROR "Actual static artist revision UI fixture requires both exact marker and independent SHA256")
        endif()
        set(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_MARKER "" CACHE FILEPATH "Optional second exact saved/cold Blender abstract marker")
        set(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_SHA256 "" CACHE STRING "Independent second actual abstract marker content SHA256")
        if(FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_MARKER OR FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_SHA256)
            if(NOT FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER OR NOT FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256 OR
               NOT FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_MARKER OR NOT FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_SHA256)
                message(FATAL_ERROR "Actual static paired artist revision UI requires both exact marker paths and both independent SHA256 values")
            endif()
            add_test(NAME fate_native_vulkan_editor_static_real_artist_comparison_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test>
                    compare-real "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_MARKER}" "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_SHA256}"
                    "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_MARKER}" "${FATE_NATIVE_TEST_STATIC_ARTIST_REVISION_B_SHA256}")
            set_tests_properties(fate_native_vulkan_editor_static_real_artist_comparison_ui PROPERTIES TIMEOUT 180 LABELS graphics RUN_SERIAL TRUE)
        endif()
        # Explicit independently pinned genuine abstract fixture; no baked-in private paths.
        set(FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_MARKER "" CACHE FILEPATH "Optional actual unmarked companion base revision marker")
        set(FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_SHA256 "" CACHE STRING "Exact independently pinned companion base marker SHA256")
        set(FATE_NATIVE_TEST_STATIC_FACE_COMPANION_MARKER "" CACHE FILEPATH "Optional exact actual no-light face companion marker")
        set(FATE_NATIVE_TEST_STATIC_FACE_COMPANION_SHA256 "" CACHE STRING "Exact independently pinned companion marker SHA256")
        if(FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_MARKER OR FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_SHA256 OR FATE_NATIVE_TEST_STATIC_FACE_COMPANION_MARKER OR FATE_NATIVE_TEST_STATIC_FACE_COMPANION_SHA256)
            if(NOT FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_MARKER OR NOT FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_SHA256 OR NOT FATE_NATIVE_TEST_STATIC_FACE_COMPANION_MARKER OR NOT FATE_NATIVE_TEST_STATIC_FACE_COMPANION_SHA256)
                message(FATAL_ERROR "Actual face companion UI requires exact base and companion marker paths and independent SHA256 pins")
            endif()
            add_test(NAME fate_native_vulkan_editor_static_face_companion_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test>
                    companion-real "${FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_MARKER}" "${FATE_NATIVE_TEST_STATIC_FACE_COMPANION_BASE_SHA256}" "${FATE_NATIVE_TEST_STATIC_FACE_COMPANION_MARKER}" "${FATE_NATIVE_TEST_STATIC_FACE_COMPANION_SHA256}")
            set_tests_properties(fate_native_vulkan_editor_static_face_companion_ui PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        endif()
        set(FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_MARKER "" CACHE FILEPATH "Optional actual front-facing unmarked technical base marker")
        set(FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_SHA256 "" CACHE STRING "Exact independently pinned front-facing base marker SHA256")
        set(FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_MARKER "" CACHE FILEPATH "Optional actual front-facing companion with explicit artist FaceLight")
        set(FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_SHA256 "" CACHE STRING "Exact independently pinned front-facing companion marker SHA256")
        if(FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_MARKER OR FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_SHA256 OR FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_MARKER OR FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_SHA256)
            if(NOT FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_MARKER OR NOT FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_SHA256 OR NOT FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_MARKER OR NOT FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_SHA256)
                message(FATAL_ERROR "Actual artist FaceLight UI requires exact front-facing base and companion paths and independent SHA256 pins")
            endif()
            add_test(NAME fate_native_vulkan_editor_static_face_light_companion_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test>
                    companion-real-light "${FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_MARKER}" "${FATE_NATIVE_TEST_STATIC_FACE_LIGHT_BASE_SHA256}" "${FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_MARKER}" "${FATE_NATIVE_TEST_STATIC_FACE_LIGHT_COMPANION_SHA256}")
            set_tests_properties(fate_native_vulkan_editor_static_face_light_companion_ui PROPERTIES TIMEOUT 360 LABELS graphics RUN_SERIAL TRUE)
        endif()
        # Real saved/cold sculpt comparison pair fixtures, explicitly pinned.
        # Existing small authority/display and visibly changed proof are
        # distinct CTests; neither substitutes for the other.
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            foreach(kind IN ITEMS SCULPT SCULPT_VISIBLE)
                set(FATE_NATIVE_TEST_STATIC_${kind}_MARKER "" CACHE FILEPATH "Exact local sculpt comparison marker")
                set(FATE_NATIVE_TEST_STATIC_${kind}_SHA256 "" CACHE STRING "Independently pinned sculpt comparison SHA256")
                if(FATE_NATIVE_TEST_STATIC_${kind}_MARKER OR FATE_NATIVE_TEST_STATIC_${kind}_SHA256)
                    if(NOT FATE_NATIVE_TEST_STATIC_${kind}_MARKER OR NOT FATE_NATIVE_TEST_STATIC_${kind}_SHA256)
                        message(FATAL_ERROR "Explicit sculpt pair requires marker path and independent SHA256")
                    endif()
                    if(kind STREQUAL "SCULPT_VISIBLE")
                        set(sculpt_mode sculpt-real-visible)
                        set(sculpt_test fate_native_vulkan_editor_static_sculpt_visible_ui)
                    else()
                        set(sculpt_mode sculpt-real)
                        set(sculpt_test fate_native_vulkan_editor_static_sculpt_comparison_ui)
                    endif()
                    add_test(NAME ${sculpt_test} COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_sculpt_comparison_ui_fixture.py"
                        "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test>
                        "${sculpt_mode}" "${FATE_NATIVE_TEST_STATIC_${kind}_MARKER}" "${FATE_NATIVE_TEST_STATIC_${kind}_SHA256}")
                    set_tests_properties(${sculpt_test} PROPERTIES TIMEOUT 450 LABELS graphics RUN_SERIAL TRUE)
                endif()
            endforeach()
        endif()
    else()
        add_test(NAME fate_native_vulkan_editor_static_character_inspection_default_off
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/editor_static_character_inspection_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_editor_static_character_inspection_ui_test> off)
        set_tests_properties(fate_native_vulkan_editor_static_character_inspection_default_off PROPERTIES TIMEOUT 90 LABELS graphics RUN_SERIAL TRUE)
    endif()
endif()
option(FATE_NATIVE_BUILD_GENERIC_CREATOR_INSPECTION "Build optional read-only reviewed generic rig Creator inspection" OFF)
option(FATE_NATIVE_BUILD_EDITOR_GENERIC_SCALE_LAYER "Build optional CPU-only unsigned generic Creator scale authoring" OFF)
option(FATE_NATIVE_BUILD_EDITOR_GENERIC_FEATURE_PREVIEW "Build optional read-only independently sampled generic feature preview" OFF)
if(FATE_NATIVE_BUILD_EDITOR_GENERIC_FEATURE_PREVIEW AND
    (NOT FATE_NATIVE_BUILD_GENERIC_CREATOR_INSPECTION OR NOT FATE_NATIVE_BUILD_PROJECT_V2_AUDIT OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    message(FATAL_ERROR "Generic feature preview needs Linux reviewed generic inspection and V2 audit")
endif()
if(FATE_NATIVE_BUILD_EDITOR_GENERIC_SCALE_LAYER AND
    (NOT FATE_NATIVE_BUILD_GENERIC_CREATOR_INSPECTION OR NOT FATE_NATIVE_BUILD_PROJECT_V2_AUDIT OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    message(FATAL_ERROR "Generic scale authoring needs Linux reviewed generic inspection and V2 audit")
endif()
if(FATE_NATIVE_BUILD_GENERIC_CREATOR_INSPECTION)
    if(NOT FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
        message(FATAL_ERROR "Generic Creator inspection needs explicit Project v2 audit capability")
    endif()
    target_sources(fate_native_editor_workspace PRIVATE src/editor_generic_creator_inspection.cpp)
    target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_GENERIC_CREATOR_INSPECTION=1)
    if(FATE_NATIVE_BUILD_EDITOR_GENERIC_FEATURE_PREVIEW)
        target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW=1)
        target_link_libraries(fate_native_editor_workspace PRIVATE fate_native_generic_feature_composition)
    endif()
    if(FATE_NATIVE_BUILD_EDITOR_GENERIC_SCALE_LAYER)
        add_library(fate_native_editor_generic_scale_layer STATIC src/editor_generic_scale_layer.cpp)
        target_include_directories(fate_native_editor_generic_scale_layer PUBLIC src)
        target_link_libraries(fate_native_editor_generic_scale_layer PRIVATE fate_native_generic_display_scale_draft)
        target_sources(fate_native_editor_workspace PRIVATE src/editor_generic_scale_layer_panel.cpp)
        target_compile_definitions(fate_native_editor_workspace PRIVATE FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER=1)
        target_link_libraries(fate_native_editor_workspace PRIVATE fate_native_editor_generic_scale_layer)
        add_executable(fate_native_editor_generic_scale_layer_test tests/editor_generic_scale_layer_test.cpp)
        target_link_libraries(fate_native_editor_generic_scale_layer_test PRIVATE fate_native_editor_generic_scale_layer fate_native_project)
        if(Python3_Interpreter_FOUND)
            add_test(NAME fate_native_editor_generic_scale_layer
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                    --scale-editor-controller $<TARGET_FILE:fate_native_editor_generic_scale_layer_test>)
            set_tests_properties(fate_native_editor_generic_scale_layer PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        endif()
    endif()
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND Python3_Interpreter_FOUND)
        add_executable(fate_native_generic_creator_inspection_ui_test tests/native_generic_creator_inspection_ui_test.cpp)
        target_link_libraries(fate_native_generic_creator_inspection_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_generic_creator_inspection_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                --ui $<TARGET_FILE:fate_native_generic_creator_inspection_ui_test>)
        set_tests_properties(fate_native_vulkan_generic_creator_inspection_ui PROPERTIES TIMEOUT 240 LABELS graphics RUN_SERIAL TRUE)
        if(FATE_NATIVE_BUILD_EDITOR_GENERIC_FEATURE_PREVIEW)
            target_compile_definitions(fate_native_generic_creator_inspection_ui_test PRIVATE FATE_TEST_GENERIC_FEATURE_PREVIEW=1)
            target_include_directories(fate_native_generic_creator_inspection_ui_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_generic_creator_inspection_ui_test PRIVATE fate_native_generic_feature_composition)
            add_test(NAME fate_native_vulkan_generic_feature_preview_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_feature_preview_ui_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_generic_creator_inspection_ui_test>)
            set_tests_properties(fate_native_vulkan_generic_feature_preview_ui PROPERTIES TIMEOUT 300 LABELS graphics RUN_SERIAL TRUE)
        endif()
        if(FATE_NATIVE_BUILD_EDITOR_GENERIC_SCALE_LAYER)
            target_compile_definitions(fate_native_generic_creator_inspection_ui_test PRIVATE FATE_TEST_GENERIC_SCALE_PANEL=1)
            target_link_libraries(fate_native_generic_creator_inspection_ui_test PRIVATE picosha2)
            add_test(NAME fate_native_vulkan_generic_scale_editor_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                    --scale-ui $<TARGET_FILE:fate_native_generic_creator_inspection_ui_test>)
            set_tests_properties(fate_native_vulkan_generic_scale_editor_ui PROPERTIES TIMEOUT 300 LABELS graphics RUN_SERIAL TRUE)
            add_test(NAME fate_native_vulkan_generic_scale_review_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                    --scale-review-ui $<TARGET_FILE:fate_native_generic_creator_inspection_ui_test>)
            set_tests_properties(fate_native_vulkan_generic_scale_review_ui PROPERTIES TIMEOUT 300 LABELS graphics RUN_SERIAL TRUE)
        endif()
    endif()
endif()
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
    set(FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT "" CACHE FILEPATH "Existing private signed Project for actual editor Motion Audition SDL test")
    set(FATE_NATIVE_TEST_MOTION_AUDITION_FILE "" CACHE FILEPATH "Existing explicit local Motion JSON for actual editor Motion Audition SDL test")
    set(FATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET "" CACHE STRING "Existing Project-relative static asset for audition rebuild proof")
    if(FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT AND FATE_NATIVE_TEST_MOTION_AUDITION_FILE AND FATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET)
        add_executable(fate_native_motion_audition_ui_test tests/native_motion_audition_ui_test.cpp)
        target_link_libraries(fate_native_motion_audition_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input picosha2)
        add_test(NAME fate_native_vulkan_motion_audition_ui
            COMMAND fate_native_motion_audition_ui_test "${FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT}" "${FATE_NATIVE_TEST_MOTION_AUDITION_FILE}" --static "${FATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET}")
        set_tests_properties(fate_native_vulkan_motion_audition_ui PROPERTIES TIMEOUT 90 LABELS graphics)
    elseif(FATE_NATIVE_TEST_MOTION_AUDITION_PROJECT OR FATE_NATIVE_TEST_MOTION_AUDITION_FILE OR FATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET)
        message(FATAL_ERROR "Motion Audition UI requires Project, Motion and existing static asset fixture paths")
    endif()
    add_executable(fate_native_editor_image_test tests/editor_image_test.cpp)
    target_include_directories(fate_native_editor_image_test PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
    target_link_libraries(fate_native_editor_image_test PRIVATE fate_native_editor_renderer
        fate_native_authoring fate_native_project fate_native_scene_renderer fate_native_navigation fate_native_character_motion)
    add_test(NAME fate_native_vulkan_editor_image
        COMMAND fate_native_editor_image_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_executable(fate_native_editor_layout_preferences_test tests/editor_layout_preferences_test.cpp)
    target_link_libraries(fate_native_editor_layout_preferences_test PRIVATE fate_native_editor_workspace)
    add_test(NAME fate_native_editor_layout_preferences
        COMMAND fate_native_editor_layout_preferences_test "${CMAKE_CURRENT_BINARY_DIR}/editor-layout-preference-test")
    add_executable(fate_native_editor_workspace_test tests/editor_workspace_test.cpp)
    target_link_libraries(fate_native_editor_workspace_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
    add_test(NAME fate_native_vulkan_editor_workspace
        COMMAND fate_native_editor_workspace_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    if(Python3_Interpreter_FOUND)
        add_test(NAME fate_native_vulkan_editor_scene_character_authoring
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_peer_editor_ui_test.py"
                "$<TARGET_FILE:fate_native_editor_workspace_test>" "$<TARGET_FILE:fate_native_editor_bind_character_test>"
                "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_vulkan_editor_scene_character_authoring PROPERTIES TIMEOUT 200 LABELS graphics)
    endif()
    if(Python3_Interpreter_FOUND)
        add_executable(fate_native_eye_overlay_order_ui_test tests/native_eye_overlay_order_ui_test.cpp)
        target_include_directories(fate_native_eye_overlay_order_ui_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
        target_link_libraries(fate_native_eye_overlay_order_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_eye_overlay_order_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_eye_overlay_order_ui_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_eye_overlay_order_ui_test>")
        set_tests_properties(fate_native_vulkan_eye_overlay_order_ui PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
    endif()
    # Explicit private original Project pair only. Never redistribute source art.
    set(FATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE "" CACHE FILEPATH "Saved original primary model Project for actual revision UI")
    set(FATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE "" CACHE FILEPATH "Independently cooked compatible model Project for actual revision UI")
    if(FATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE AND FATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE)
        if(NOT Python3_Interpreter_FOUND)
            message(FATAL_ERROR "Primary model revision SDL UI requires Python")
        endif()
        add_executable(fate_native_primary_character_revision_ui_test tests/native_primary_character_revision_ui_test.cpp)
        target_link_libraries(fate_native_primary_character_revision_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_primary_character_revision_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_primary_character_revision_ui_test.py"
                "$<TARGET_FILE:fate_native_primary_character_revision_ui_test>" "${FATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE}" "${FATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE}")
        set_tests_properties(fate_native_vulkan_primary_character_revision_ui PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE LABELS graphics)
    elseif(FATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE OR FATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE)
        message(FATAL_ERROR "Primary model revision UI requires both private Project inputs")
    endif()
    if(Python3_Interpreter_FOUND)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_executable(fate_native_scene_motion_bind_ui_test tests/native_scene_motion_bind_test.cpp
                tests/native_scene_motion_bind_ui_driver.cpp)
            target_compile_definitions(fate_native_scene_motion_bind_ui_test PRIVATE FATE_NATIVE_SCENE_MOTION_BIND_UI_TEST=1)
            target_include_directories(fate_native_scene_motion_bind_ui_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_scene_motion_bind_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input picosha2)
            add_test(NAME fate_native_vulkan_scene_motion_bind_ui COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_motion_bind_fixture.py" "$<TARGET_FILE:fate_native_scene_motion_bind_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
            set_tests_properties(fate_native_vulkan_scene_motion_bind_ui PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
            add_executable(fate_native_scene_motion_audition_ui_test tests/native_scene_motion_bind_test.cpp
                tests/native_scene_motion_bind_ui_driver.cpp)
            target_compile_definitions(fate_native_scene_motion_audition_ui_test PRIVATE FATE_NATIVE_SCENE_MOTION_AUDITION_UI_TEST=1)
            target_include_directories(fate_native_scene_motion_audition_ui_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_scene_motion_audition_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input picosha2)
            add_test(NAME fate_native_vulkan_scene_motion_audition_ui COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_scene_motion_bind_fixture.py" "$<TARGET_FILE:fate_native_scene_motion_audition_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --audition)
            set_tests_properties(fate_native_vulkan_scene_motion_audition_ui PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
        endif()
        add_executable(fate_native_static_revision_ui_test tests/native_static_revision_ui_test.cpp)
        target_link_libraries(fate_native_static_revision_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_static_revision_ui COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_revision_ui_test.py" "$<TARGET_FILE:fate_native_static_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_vulkan_static_revision_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
        if(UNIX)
            add_executable(fate_native_environment_revision_ui_test tests/native_environment_revision_ui_test.cpp)
            target_include_directories(fate_native_environment_revision_ui_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
            target_link_libraries(fate_native_environment_revision_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input picosha2)
            add_test(NAME fate_native_vulkan_environment_revision_ui COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_environment_revision_test.py" "$<TARGET_FILE:fate_native_environment_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
            set_tests_properties(fate_native_vulkan_environment_revision_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
            add_test(NAME fate_native_vulkan_static_prop_group_ui COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_prop_group_test.py" "$<TARGET_FILE:fate_native_environment_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
            set_tests_properties(fate_native_vulkan_static_prop_group_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
            if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
                add_test(NAME fate_native_vulkan_paired_mood_fidelity_ui COMMAND "${Python3_EXECUTABLE}" -B
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_paired_mood_fidelity_test.py" "$<TARGET_FILE:fate_native_environment_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
                set_tests_properties(fate_native_vulkan_paired_mood_fidelity_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
                add_test(NAME fate_native_vulkan_cel_ramp_authoring_ui COMMAND "${Python3_EXECUTABLE}" -B
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_cel_ramp_authoring_fixture.py" "$<TARGET_FILE:fate_native_environment_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
                set_tests_properties(fate_native_vulkan_cel_ramp_authoring_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)

                add_test(NAME fate_native_vulkan_static_prop_layout_ui COMMAND "${Python3_EXECUTABLE}" -B
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_prop_layout_test.py" "$<TARGET_FILE:fate_native_environment_revision_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
                set_tests_properties(fate_native_vulkan_static_prop_layout_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
            endif()
        endif()
        add_executable(fate_native_saved_project_fork_ui_test tests/native_saved_project_fork_ui_test.cpp)
        target_link_libraries(fate_native_saved_project_fork_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_saved_project_fork_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_saved_project_fork_ui_test.py"
                "$<TARGET_FILE:fate_native_saved_project_fork_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
        set_tests_properties(fate_native_vulkan_saved_project_fork_ui PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE LABELS graphics)
        if(FATE_NATIVE_TEST_DCC_B25_ARCHIVE AND FATE_NATIVE_TEST_DCC_N130_ARCHIVE)
            add_test(NAME fate_native_vulkan_reviewed_hair_catalog_fork_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_saved_project_fork_ui_test.py"
                    "$<TARGET_FILE:fate_native_saved_project_fork_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.."
                    "${FATE_NATIVE_TEST_DCC_B25_ARCHIVE}" "${FATE_NATIVE_TEST_DCC_N130_ARCHIVE}")
            set_tests_properties(fate_native_vulkan_reviewed_hair_catalog_fork_ui PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE LABELS graphics)
        endif()
    endif()
    if(FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT AND FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE)
        add_executable(fate_native_asset_inspection_ui_test tests/native_asset_inspection_ui_test.cpp)
        target_link_libraries(fate_native_asset_inspection_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_test(NAME fate_native_vulkan_asset_inspection_ui
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_asset_inspection_ui_test.py"
                "$<TARGET_FILE:fate_native_asset_inspection_ui_test>" "${FATE_NATIVE_TEST_ASSET_INSPECTION_PROJECT}" "${FATE_NATIVE_TEST_ASSET_INSPECTION_CANDIDATE}")
        set_tests_properties(fate_native_vulkan_asset_inspection_ui PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE LABELS graphics)
    endif()
    if(FATE_NATIVE_VISUAL_CANDIDATE)
        add_test(NAME fate_native_vulkan_editor_dock_workspace
            COMMAND fate_native_editor_workspace_test "${FATE_NATIVE_VISUAL_CANDIDATE}" --dock-workspace)
        set_tests_properties(fate_native_vulkan_editor_dock_workspace PROPERTIES TIMEOUT 90 LABELS graphics)
        add_test(NAME fate_native_vulkan_editor_open_project
            COMMAND fate_native_editor_workspace_test "${FATE_NATIVE_VISUAL_CANDIDATE}" --open-project
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
        set_tests_properties(fate_native_vulkan_editor_open_project PROPERTIES TIMEOUT 90 LABELS graphics)
    endif()
    add_test(NAME fate_native_vulkan_editor_workspace_save
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}/.."
        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-gui-save-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_editor_workspace_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        "-DTEST_ARGUMENT=--save-staged-recipe" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")
    add_test(NAME fate_native_vulkan_editor_create_doors
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}/.."
            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-create-fixture"
            "-DTEST=$<TARGET_FILE:fate_native_editor_workspace_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
            "-DCREATE_PACKAGE_PYTHON=${Python3_EXECUTABLE}"
            "-DCREATE_PACKAGE_KERNEL=$<TARGET_FILE_DIR:fate_native_room>/fate_world_kernel${CMAKE_EXECUTABLE_SUFFIX}"
            "-DTEST_ARGUMENT=--create-staged-doors" -DANNOTATE_APPEND=ON
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")
    set_tests_properties(fate_native_vulkan_editor_create_doors PROPERTIES TIMEOUT 75 LABELS graphics)
    add_test(NAME fate_native_vulkan_editor_remove_door
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
            "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-remove-fixture"
            "-DTEST=$<TARGET_FILE:fate_native_editor_workspace_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
            "-DTEST_ARGUMENT=--remove-staged-door" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")
    set_tests_properties(fate_native_vulkan_editor_remove_door PROPERTIES TIMEOUT 60 LABELS graphics)
    set_tests_properties(fate_native_vulkan_editor_image fate_native_vulkan_editor_workspace fate_native_vulkan_editor_workspace_save
        PROPERTIES TIMEOUT 60 LABELS graphics)
endif()
