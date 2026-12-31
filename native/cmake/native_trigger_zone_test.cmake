# Live Rust kernel + real Jolt/Project composition, no authoring or renderer
# required for the CPU gate; the optional player smoke uses the same fixture.
add_executable(fate_native_trigger_zone_test tests/native_trigger_zone_test.cpp
    src/world_kernel.cpp src/app_paths.cpp src/physics_world.cpp src/audio_engine.cpp)
target_include_directories(fate_native_trigger_zone_test SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_trigger_zone_test PRIVATE fate_native_project fate_native_character_motion
    fate_native_navigation Jolt SDL3::SDL3 picosha2 miniaudio)
add_dependencies(fate_native_trigger_zone_test fate_world_kernel_build)
fate_link_target_closure(fate_native_trigger_zone_test trigger_dependencies)
if(fate_native_authoring IN_LIST trigger_dependencies)
    message(FATAL_ERROR "Fate architecture: trigger gameplay test must not depend on authoring")
endif()
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_trigger_zone_compose COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
        "$<TARGET_FILE:fate_native_trigger_zone_test>" "$<TARGET_FILE:fate_native_player>"
        "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_trigger_zone_compose PROPERTIES TIMEOUT 120)
    add_test(NAME fate_native_door_audio_asset COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_door_audio_asset_test.py"
        "$<TARGET_FILE:fate_native_trigger_zone_test>" "$<TARGET_FILE:fate_native_player>"
        "${CMAKE_CURRENT_SOURCE_DIR}/..")
    set_tests_properties(fate_native_door_audio_asset PROPERTIES TIMEOUT 180)
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
        add_test(NAME fate_native_vulkan_trigger_zone_compose COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_trigger_zone_compose_test.py"
            "$<TARGET_FILE:fate_native_trigger_zone_test>" "$<TARGET_FILE:fate_native_player>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --headless)
        set_tests_properties(fate_native_vulkan_trigger_zone_compose PROPERTIES TIMEOUT 180 LABELS graphics)
        add_test(NAME fate_native_vulkan_door_audio_asset COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_door_audio_asset_test.py"
            "$<TARGET_FILE:fate_native_trigger_zone_test>" "$<TARGET_FILE:fate_native_player>"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." --headless)
        set_tests_properties(fate_native_vulkan_door_audio_asset PROPERTIES TIMEOUT 240 LABELS graphics)
    endif()
endif()
