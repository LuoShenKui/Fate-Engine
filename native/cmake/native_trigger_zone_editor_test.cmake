add_executable(fate_native_trigger_zone_editor_test tests/native_trigger_zone_editor_test.cpp)
target_link_libraries(fate_native_trigger_zone_editor_test PRIVATE fate_native_authoring)
target_include_directories(fate_native_trigger_zone_editor_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_trigger_zone_editor COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
        "$<TARGET_FILE:fate_native_trigger_zone_editor_test>" "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_trigger_zone_editor PROPERTIES TIMEOUT 90)
    add_test(NAME fate_native_door_audio_editor COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
        "$<TARGET_FILE:fate_native_trigger_zone_editor_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --audio)
    set_tests_properties(fate_native_door_audio_editor PROPERTIES TIMEOUT 120)
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND UNIX)
        add_dependencies(fate_native_trigger_zone_editor_test fate_native_player)
        add_test(NAME fate_native_vulkan_trigger_door_actions COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
            "$<TARGET_FILE:fate_native_trigger_zone_editor_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --actions)
        set_tests_properties(fate_native_vulkan_trigger_door_actions PROPERTIES TIMEOUT 180 LABELS graphics)
    endif()
    if(TARGET fate_native_editor_workspace AND FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND UNIX)
        add_executable(fate_native_trigger_zone_editor_ui_test tests/native_trigger_zone_editor_ui_test.cpp)
        target_link_libraries(fate_native_trigger_zone_editor_ui_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
        add_dependencies(fate_native_trigger_zone_editor_ui_test fate_native_player fate_native_export_tool)
        add_test(NAME fate_native_vulkan_trigger_zone_editor COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
            "$<TARGET_FILE:fate_native_trigger_zone_editor_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --ui)
        set_tests_properties(fate_native_vulkan_trigger_zone_editor PROPERTIES TIMEOUT 180 LABELS graphics)
        add_test(NAME fate_native_vulkan_trigger_door_action_ui COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
            "$<TARGET_FILE:fate_native_trigger_zone_editor_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --actions-ui)
        set_tests_properties(fate_native_vulkan_trigger_door_action_ui PROPERTIES TIMEOUT 180 LABELS graphics)
        add_test(NAME fate_native_vulkan_door_audio_editor COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_editor_fixture.py"
            "$<TARGET_FILE:fate_native_trigger_zone_editor_ui_test>" "${CMAKE_CURRENT_SOURCE_DIR}/.." --audio-ui)
        set_tests_properties(fate_native_vulkan_door_audio_editor PROPERTIES TIMEOUT 180 LABELS graphics)
    endif()
endif()
