option(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT "Build read-only Project v2 capability audit (no runtime or editor admission)" OFF)
if(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
    # Only native_project.cpp uses this private switch; no conditional shared
    # declarations/layout. Preserve ordinary default OFF and avoid rebuilding
    # unrelated project TUs when the optional audit is enabled or disabled.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/native_project.cpp"
        TARGET_DIRECTORY fate_native_project APPEND PROPERTY COMPILE_DEFINITIONS FATE_NATIVE_PROJECT_V2_AUDIT=1)
    target_link_libraries(fate_native_project PRIVATE fate_native_generic_rig_semantics)
    # The authoring transaction is also optional, default ordinary authoring
    # keeps its explicit refusal and no dependency on the V2 decoder.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/native_primary_character_revision.cpp"
        TARGET_DIRECTORY fate_native_authoring APPEND PROPERTY COMPILE_DEFINITIONS FATE_NATIVE_PROJECT_V2_AUDIT=1)
    add_executable(fate_native_bounded_actor_draft_test tests/native_bounded_actor_draft_test.cpp)
    target_link_libraries(fate_native_bounded_actor_draft_test PRIVATE fate_native_authoring picosha2)
    target_include_directories(fate_native_bounded_actor_draft_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT AND Python3_Interpreter_FOUND)
        add_test(NAME fate_native_bounded_actor_draft
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
        set_tests_properties(fate_native_bounded_actor_draft PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_bounded_actor_draft_edit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_bounded_actor_draft_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_bounded_actor_draft_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --edit)
        set_tests_properties(fate_native_bounded_actor_draft_edit PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
    endif()
    add_executable(fate_native_project_v2_audit_test tests/native_project_v2_audit_test.cpp)
    target_link_libraries(fate_native_project_v2_audit_test PRIVATE fate_native_project)
    target_include_directories(fate_native_project_v2_audit_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    # Optional authoring-only layer transaction. No normal project/player
    # linkage or signed profile changes; existing V2 audit opt-in required.
    add_library(fate_native_generic_display_scale_draft STATIC src/native_generic_display_scale_draft.cpp)
    target_include_directories(fate_native_generic_display_scale_draft PUBLIC src)
    target_include_directories(fate_native_generic_display_scale_draft SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_generic_display_scale_draft PRIVATE fate_native_project fate_native_character_motion picosha2)
    add_executable(fate_native_generic_display_scale_draft_test tests/native_generic_display_scale_draft_test.cpp)
    target_include_directories(fate_native_generic_display_scale_draft_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_generic_display_scale_draft_test PRIVATE fate_native_generic_display_scale_draft fate_native_project picosha2)
    # Separate explicit reviewed nonphysical continuous feature preview.
    add_library(fate_native_generic_feature_composition STATIC src/native_generic_feature_composition.cpp)
    target_include_directories(fate_native_generic_feature_composition PUBLIC src)
    target_link_libraries(fate_native_generic_feature_composition PRIVATE fate_native_project fate_native_character_motion)
    add_executable(fate_native_generic_feature_composition_test tests/native_generic_feature_composition_test.cpp)
    target_include_directories(fate_native_generic_feature_composition_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_generic_feature_composition_test PRIVATE fate_native_generic_feature_composition)
    if(Python3_Interpreter_FOUND)
        add_test(NAME fate_native_generic_feature_composition COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_feature_composition_fixture.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_generic_feature_composition_test>)
        set_tests_properties(fate_native_generic_feature_composition PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    if(Python3_Interpreter_FOUND)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_test(NAME fate_native_generic_display_scale_draft
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                    "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                    --scale-layer $<TARGET_FILE:fate_native_generic_display_scale_draft_test>)
            set_tests_properties(fate_native_generic_display_scale_draft PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        endif()
        add_test(NAME fate_native_project_v2_generic_creator_audit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>)
        set_tests_properties(fate_native_project_v2_generic_creator_audit PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_generic_creator_owner
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_generic_creator_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test> --owner)
        set_tests_properties(fate_native_project_v2_generic_creator_owner PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_precision_clip_audit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_precision_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>)
        set_tests_properties(fate_native_project_v2_precision_clip_audit PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_dcc_precision_audit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_dcc_precision_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>)
        set_tests_properties(fate_native_project_v2_dcc_precision_audit PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_control_bake_precision_audit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_control_bake_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>)
        set_tests_properties(fate_native_project_v2_control_bake_precision_audit PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT AND Python3_Interpreter_FOUND)
        add_test(NAME fate_native_reviewed_editor_actor_roster
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_project_v2_audit_test>"
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --bounded-editor-roster)
        set_tests_properties(fate_native_reviewed_editor_actor_roster PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
        add_test(NAME fate_native_project_v2_physical_closure_audit
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_physical_fixture.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/.." $<TARGET_FILE:fate_native_project_v2_audit_test>
                "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
        set_tests_properties(fate_native_project_v2_physical_closure_audit PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
    endif()
    if(FATE_NATIVE_TEST_SHINO_VRM AND Python3_Interpreter_FOUND)
        add_test(NAME fate_native_project_v2_audit COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project_v2_audit_fixture.py"
            $<TARGET_FILE:fate_native_project_v2_audit_test> "${CMAKE_CURRENT_SOURCE_DIR}/.." "${FATE_NATIVE_TEST_SHINO_VRM}")
        set_tests_properties(fate_native_project_v2_audit PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
    endif()
endif()
