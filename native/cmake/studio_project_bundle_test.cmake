# Opt-in synthetic Studio→signed Project→relocated native closure probe.
# Include after project library and Python discovery.
set(FATE_NATIVE_TEST_STUDIO_BUNDLE_TEMPLATE_GLB "" CACHE FILEPATH
    "Repository-derived original rig template GLB for Studio composition test")
set(FATE_NATIVE_TEST_STUDIO_BUNDLE_BOUND_GLB "" CACHE FILEPATH
    "Synthetic Studio mock GLB from the original rigid-head bridge")
set(FATE_NATIVE_TEST_STUDIO_BUNDLE_KERNEL "" CACHE FILEPATH
    "Compiled Fate World Kernel binary used solely as a hashed package file")
if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_STUDIO_BUNDLE_TEMPLATE_GLB AND
    FATE_NATIVE_TEST_STUDIO_BUNDLE_BOUND_GLB AND FATE_NATIVE_TEST_STUDIO_BUNDLE_KERNEL)
    add_executable(fate_native_studio_project_bundle_test tests/native_studio_project_bundle_test.cpp
        src/native_bundle.cpp)
    target_include_directories(fate_native_studio_project_bundle_test SYSTEM PRIVATE
        "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_studio_project_bundle_test PRIVATE
        fate_native_project picosha2)
    add_test(NAME fate_native_studio_project_bundle
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_studio_project_bundle_test.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_studio_project_bundle_test>"
            "${FATE_NATIVE_TEST_STUDIO_BUNDLE_KERNEL}" "${FATE_NATIVE_TEST_STUDIO_BUNDLE_TEMPLATE_GLB}"
            "${FATE_NATIVE_TEST_STUDIO_BUNDLE_BOUND_GLB}")
    set_tests_properties(fate_native_studio_project_bundle PROPERTIES TIMEOUT 180 LABELS original_creator RUN_SERIAL TRUE)
endif()
