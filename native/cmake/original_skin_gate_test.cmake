# Optional actual signed native original skin geometry gate. Blender is used
# only as a BVH over dumped native Ozz positions, never as a substitute rig.
set(FATE_NATIVE_TEST_ORIGINAL_SKIN_BASELINE "" CACHE FILEPATH "Signed original baseline Project")
set(FATE_NATIVE_TEST_ORIGINAL_SKIN_V1 "" CACHE FILEPATH "Signed same-body reviewed Move V1 Project")
set(FATE_NATIVE_TEST_ORIGINAL_SKIN_V2 "" CACHE FILEPATH "Signed same-body reviewed Move V2 Project")
set(FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER "" CACHE FILEPATH "Blender executable for offline BVH")
option(FATE_NATIVE_TEST_ORIGINAL_SKIN_GATE "Run strict original native skin acceptance (known rejected candidates must fail)" OFF)
option(FATE_NATIVE_TEST_ORIGINAL_SKIN_KNOWN_REJECTIONS "Instead verify exact known B25 baseline PASS and V1/V2 REJECT regressions" OFF)
if(FATE_NATIVE_TEST_ORIGINAL_SKIN_GATE AND Python3_Interpreter_FOUND AND
   FATE_NATIVE_TEST_ORIGINAL_SKIN_BASELINE AND FATE_NATIVE_TEST_ORIGINAL_SKIN_V1 AND
   FATE_NATIVE_TEST_ORIGINAL_SKIN_V2 AND FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER)
    add_executable(fate_native_original_skin_pose_dump tests/native_original_skin_pose_dump.cpp)
    target_include_directories(fate_native_original_skin_pose_dump SYSTEM PRIVATE
        "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_original_skin_pose_dump PRIVATE fate_native_project fate_native_character_motion picosha2)
    set(skin_gate_test fate_native_original_skin_geometry_acceptance)
    set(skin_gate_mode)
    if(FATE_NATIVE_TEST_ORIGINAL_SKIN_KNOWN_REJECTIONS)
        set(skin_gate_test fate_native_original_skin_geometry_known_rejections)
        set(skin_gate_mode --known-rejected-v1-v2)
    endif()
    add_test(NAME ${skin_gate_test}
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_skin_gate_test.py"
            "$<TARGET_FILE:fate_native_original_skin_pose_dump>" "${FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER}"
            "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/audit_native_skin_pose.py"
            "${FATE_NATIVE_TEST_ORIGINAL_SKIN_BASELINE}" "${FATE_NATIVE_TEST_ORIGINAL_SKIN_V1}"
            "${FATE_NATIVE_TEST_ORIGINAL_SKIN_V2}" ${skin_gate_mode})
    set_tests_properties(${skin_gate_test} PROPERTIES TIMEOUT 480 LABELS original_creator RUN_SERIAL TRUE)
endif()

# Independent opt-in actual final runtime presentation gate. Do not reuse
# pure-Move B25 known-rejected receipts as final blended/held/IK evidence.
set(FATE_NATIVE_TEST_PRESENTED_BODY_PROJECT "" CACHE FILEPATH "Separately signed reviewed original body Project for final presented 168-tick geometry gate")
option(FATE_NATIVE_TEST_PRESENTED_BODY_GATE "Strict editor-only actual final presented native body geometry" OFF)
if(FATE_NATIVE_TEST_PRESENTED_BODY_GATE AND FATE_NATIVE_SHADER_PROFILE AND Python3_Interpreter_FOUND AND
   FATE_NATIVE_TEST_PRESENTED_BODY_PROJECT AND FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER)
    add_test(NAME fate_native_original_presented_body_geometry
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_presented_body_skin_gate_test.py"
            "$<TARGET_FILE:fate_native_room>" "${FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER}"
            "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/audit_native_skin_pose.py"
            "${FATE_NATIVE_TEST_PRESENTED_BODY_PROJECT}" --player "$<TARGET_FILE:fate_native_player>")
    set_tests_properties(fate_native_original_presented_body_geometry PROPERTIES TIMEOUT 1200 LABELS "graphics;original_creator" RUN_SERIAL TRUE)
endif()
