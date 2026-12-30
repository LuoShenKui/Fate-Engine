# Opt-in private original actor data only; no public asset dependency.
# Include after fate_native_authoring and Python interpreter discovery.
set(FATE_NATIVE_TEST_REAL_ACTOR_PROJECT "" CACHE FILEPATH
    "Signed original single-player scene Project for cold artist edit and actor identity gate")
set(FATE_NATIVE_TEST_REAL_PEER_ASSET "" CACHE PATH
    "Original distinct peer CharacterAsset directory (manifest, GLB, signed material/face mask)")
if(Python3_Interpreter_FOUND AND TARGET fate_native_authoring AND
   FATE_NATIVE_TEST_REAL_ACTOR_PROJECT AND FATE_NATIVE_TEST_REAL_PEER_ASSET)
    add_executable(fate_native_real_scene_actor_reload_test tests/native_real_scene_actor_reload_test.cpp)
    target_link_libraries(fate_native_real_scene_actor_reload_test PRIVATE fate_native_authoring)
    add_test(NAME fate_native_real_scene_actor_reload
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_real_scene_actor_reload_test.py"
            "$<TARGET_FILE:fate_native_real_scene_actor_reload_test>"
            "$<TARGET_FILE:fate_native_room>" "${FATE_NATIVE_TEST_REAL_ACTOR_PROJECT}"
            "${FATE_NATIVE_TEST_REAL_PEER_ASSET}")
    set_tests_properties(fate_native_real_scene_actor_reload PROPERTIES
        TIMEOUT 180 LABELS original_creator RUN_SERIAL TRUE)
endif()
