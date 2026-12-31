# Explicit standalone authored-precision runtime sampler; old compressed
# historical failure/diagnostic targets are kept unchanged.
if(Python3_Interpreter_FOUND)
  add_executable(fate_native_nonhuman_authored_precision_test tests/native_nonhuman_authored_precision_test.cpp)
  target_link_libraries(fate_native_nonhuman_authored_precision_test PRIVATE fate_native_project fate_native_character_motion)
  add_test(NAME fate_native_nonhuman_authored_precision
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}"
      "-DMAKE_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/tests/make_nonhuman_rig_fixture.py"
      "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/nonhuman-authored-precision-fixture"
      "-DTEST=$<TARGET_FILE:fate_native_nonhuman_authored_precision_test>"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_nonhuman_rig.cmake")
  set_tests_properties(fate_native_nonhuman_authored_precision PROPERTIES TIMEOUT 30)
endif()

# Independent precision diagnosis: historical compressed gate stays separate.
if(Python3_Interpreter_FOUND)
  add_executable(fate_native_nonhuman_precision_diagnostic tests/native_nonhuman_precision_diagnostic.cpp)
  target_link_libraries(fate_native_nonhuman_precision_diagnostic PRIVATE fate_native_project fate_native_character_motion)
  add_test(NAME fate_native_nonhuman_precision_diagnostic
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}"
      "-DMAKE_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/tests/make_nonhuman_rig_fixture.py"
      "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/nonhuman-precision-fixture"
      "-DTEST=$<TARGET_FILE:fate_native_nonhuman_precision_diagnostic>"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_nonhuman_rig.cmake")
  set_tests_properties(fate_native_nonhuman_precision_diagnostic PROPERTIES TIMEOUT 30)
endif()

if(Python3_Interpreter_FOUND)
  add_executable(fate_native_nonhuman_rig_test tests/native_nonhuman_rig_test.cpp)
  target_link_libraries(fate_native_nonhuman_rig_test PRIVATE fate_native_project fate_native_character_motion)
  add_test(NAME fate_native_nonhuman_rig
    COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}"
      "-DMAKE_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/tests/make_nonhuman_rig_fixture.py"
      "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/nonhuman-rig-fixture"
      "-DTEST=$<TARGET_FILE:fate_native_nonhuman_rig_test>"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_nonhuman_rig.cmake")
  set_tests_properties(fate_native_nonhuman_rig PROPERTIES TIMEOUT 30)
endif()

# Optional small real standalone scene clip -> Project -> relocated closure
# verifier. The existing compiled kernel is a hashed package input only.
set(FATE_NATIVE_TEST_NONHUMAN_BUNDLE_KERNEL "" CACHE FILEPATH
  "Existing compiled World Kernel for nonhuman v1 technical bundle test")
if(Python3_Interpreter_FOUND AND FATE_NATIVE_TEST_NONHUMAN_BUNDLE_KERNEL)
  add_executable(fate_native_nonhuman_project_v1_test tests/native_nonhuman_project_v1_test.cpp src/native_bundle.cpp)
  target_include_directories(fate_native_nonhuman_project_v1_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
  target_link_libraries(fate_native_nonhuman_project_v1_test PRIVATE fate_native_project fate_native_character_motion picosha2)
  add_test(NAME fate_native_nonhuman_project_v1
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_nonhuman_project_v1_fixture.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_nonhuman_project_v1_test>"
      "${FATE_NATIVE_TEST_NONHUMAN_BUNDLE_KERNEL}")
  set_tests_properties(fate_native_nonhuman_project_v1 PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
