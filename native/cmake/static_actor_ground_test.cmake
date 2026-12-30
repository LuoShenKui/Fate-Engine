# Explicit static-peer ground placement regression. Link Jolt into test only,
# never the authoring navigation helper itself.
if(TARGET fate_native_authoring)
    add_executable(fate_native_static_actor_ground_test
        tests/native_static_actor_ground_test.cpp src/physics_world.cpp)
    target_link_libraries(fate_native_static_actor_ground_test PRIVATE
        fate_native_authoring fate_native_project fate_native_navigation Jolt)
    add_test(NAME fate_native_static_actor_ground_cpu COMMAND fate_native_static_actor_ground_test)
    set(FATE_NATIVE_TEST_REAL_STATIC_GROUND_PROJECT "" CACHE FILEPATH
        "Signed original Project with an explicitly elevated static additional actor")
    if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_REAL_STATIC_GROUND_PROJECT)
        add_test(NAME fate_native_static_actor_ground_real
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_actor_ground_project_test.py"
                "$<TARGET_FILE:fate_native_static_actor_ground_test>" "${FATE_NATIVE_TEST_REAL_STATIC_GROUND_PROJECT}")
        set_tests_properties(fate_native_static_actor_ground_real PROPERTIES TIMEOUT 180 LABELS original_creator RUN_SERIAL TRUE)
        if(TARGET fate_native_editor_workspace_test)
            add_test(NAME fate_native_static_actor_ground_editor_ui
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_static_actor_ground_project_test.py"
                    "$<TARGET_FILE:fate_native_editor_workspace_test>" "${FATE_NATIVE_TEST_REAL_STATIC_GROUND_PROJECT}" --ui)
            set_tests_properties(fate_native_static_actor_ground_editor_ui PROPERTIES TIMEOUT 180 LABELS "graphics;original_creator" RUN_SERIAL TRUE)
        endif()
    endif()
endif()
