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
  # Independent historical compressed compatibility diagnostic. The strict
  # target and its exact gate remain registered/failing until resolved.
  add_executable(fate_native_nonhuman_project_v1_legacy_diagnostic tests/native_nonhuman_project_v1_test.cpp src/native_bundle.cpp)
  target_compile_definitions(fate_native_nonhuman_project_v1_legacy_diagnostic PRIVATE FATE_NONHUMAN_V1_LEGACY_COMPRESSED_DIAGNOSTIC=1)
  target_include_directories(fate_native_nonhuman_project_v1_legacy_diagnostic SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
  target_link_libraries(fate_native_nonhuman_project_v1_legacy_diagnostic PRIVATE fate_native_project fate_native_character_motion picosha2)
  add_test(NAME fate_native_nonhuman_project_v1_legacy_diagnostic
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_nonhuman_project_v1_fixture.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/.." "$<TARGET_FILE:fate_native_nonhuman_project_v1_legacy_diagnostic>"
      "${FATE_NATIVE_TEST_NONHUMAN_BUNDLE_KERNEL}" --legacy-compressed-diagnostic)
  set_tests_properties(fate_native_nonhuman_project_v1_legacy_diagnostic PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()

# Actual committed Blender display-scale witness; component-only, no Project admission.
if(Python3_Interpreter_FOUND)
  add_executable(fate_native_generic_display_scale_test tests/native_generic_display_scale_test.cpp)
  target_include_directories(fate_native_generic_display_scale_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
  target_link_libraries(fate_native_generic_display_scale_test PRIVATE fate_native_project fate_native_character_motion picosha2)
  add_test(NAME fate_native_generic_display_scale
    COMMAND "$<TARGET_FILE:fate_native_generic_display_scale_test>"
      "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character")
  set_tests_properties(fate_native_generic_display_scale PROPERTIES TIMEOUT 30)
endif()

# Read-only generic DCC semantic map, no Project schema or Creator admission.
add_library(fate_native_generic_rig_semantics STATIC src/native_generic_rig_semantics.cpp)
target_include_directories(fate_native_generic_rig_semantics PRIVATE src)
target_include_directories(fate_native_generic_rig_semantics SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
add_executable(fate_native_generic_rig_semantics_test tests/native_generic_rig_semantics_test.cpp)
target_include_directories(fate_native_generic_rig_semantics_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
target_link_libraries(fate_native_generic_rig_semantics_test PRIVATE fate_native_generic_rig_semantics fate_native_project fate_native_character_motion picosha2)
add_test(NAME fate_native_generic_rig_semantics
    COMMAND "$<TARGET_FILE:fate_native_generic_rig_semantics_test>"
      "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/generic-rig-handoff-import-proof/actual3")
set_tests_properties(fate_native_generic_rig_semantics PROPERTIES TIMEOUT 30)

# Separate owner-local V2 neutral review only. No link into Project,
# Creator/Player/renderer or signed admission.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_library(fate_native_generic_multisurface_review STATIC src/native_generic_multisurface_review.cpp)
  target_include_directories(fate_native_generic_multisurface_review PUBLIC src)
  target_include_directories(fate_native_generic_multisurface_review SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
  target_link_libraries(fate_native_generic_multisurface_review PRIVATE fate_native_project picosha2)
  add_executable(fate_native_generic_multisurface_review_test tests/native_generic_multisurface_review_test.cpp)
  target_link_libraries(fate_native_generic_multisurface_review_test PRIVATE fate_native_generic_multisurface_review)
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT "" CACHE PATH "Explicit genuine local V2 source/stage/cold root")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_PINS "" CACHE STRING "Eight independent SHA256 pins in source, plan, GLB, witness, source map, export map, stage receipt, cold receipt order")
  if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_PINS)
    list(LENGTH FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_PINS generic_review_pin_count)
    if(NOT Python3_Interpreter_FOUND OR NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT OR NOT generic_review_pin_count EQUAL 8)
      message(FATAL_ERROR "Explicit local generic V2 test needs root, eight independent pins and Python")
    endif()
    add_test(NAME fate_native_generic_multisurface_review COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_review_fixture.py"
      $<TARGET_FILE:fate_native_generic_multisurface_review_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_PINS})
    set_tests_properties(fate_native_generic_multisurface_review PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
  endif()
  add_executable(fate_native_generic_multisurface_pose_review_test tests/native_generic_multisurface_pose_review_test.cpp)
  target_link_libraries(fate_native_generic_multisurface_pose_review_test PRIVATE fate_native_generic_multisurface_review)
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_ROOT "" CACHE PATH "Explicit actual independent DCC pose root")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_PINS "" CACHE STRING "Three exact independent SHA256 pins in spec, measured pose, cold pose receipt order")
  if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_PINS)
    list(LENGTH FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_PINS generic_pose_pin_count)
    if(NOT Python3_Interpreter_FOUND OR NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT OR NOT generic_review_pin_count EQUAL 8 OR NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_ROOT OR NOT generic_pose_pin_count EQUAL 3)
      message(FATAL_ERROR "Independent generic V2 pose test needs exact neutral and pose roots and eight+three independent pins")
    endif()
    add_test(NAME fate_native_generic_multisurface_pose_review COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_pose_review_fixture.py"
      $<TARGET_FILE:fate_native_generic_multisurface_pose_review_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_ROOT}" "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_REVIEW_PINS} ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_POSE_PINS})
    set_tests_properties(fate_native_generic_multisurface_pose_review PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
  endif()
  add_executable(fate_native_generic_multisurface_textured_pose_review_test tests/native_generic_multisurface_textured_pose_review_test.cpp)
  target_link_libraries(fate_native_generic_multisurface_textured_pose_review_test PRIVATE fate_native_generic_multisurface_review)
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT "" CACHE PATH "Explicit same textured source independent DCC pose root")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS "" CACHE STRING "Three exact same textured independent SHA256 pins in spec, measured pose, receipt order")
  add_executable(fate_native_generic_multisurface_textured_review_test tests/native_generic_multisurface_textured_review_test.cpp)
  target_link_libraries(fate_native_generic_multisurface_textured_review_test PRIVATE fate_native_generic_multisurface_review)
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT "" CACHE PATH "Explicit separate genuine mip128 source/stage/cold root")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS "" CACHE STRING "Eleven exact pins: new nine textured closure order, actual source receipt, actual summary")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT "" CACHE PATH "Explicit genuine local textured V2 source/stage/cold root")
  set(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS "" CACHE STRING "Nine independent SHA256 pins in source,plan,GLB,witness,source-map,pigment,export-map,stage,cold order")
  if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS)
    list(LENGTH FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS generic_texture_pin_count)
    if(NOT Python3_Interpreter_FOUND OR NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT OR NOT generic_texture_pin_count EQUAL 9)
      message(FATAL_ERROR "Explicit textured generic V2 test needs root, nine independent pins and Python")
    endif()
    add_test(NAME fate_native_generic_multisurface_textured_review COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_review_fixture.py"
      $<TARGET_FILE:fate_native_generic_multisurface_textured_review_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS})
    set_tests_properties(fate_native_generic_multisurface_textured_review PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS)
      list(LENGTH FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS generic_texture_pose_pin_count)
      if(NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT OR NOT generic_texture_pose_pin_count EQUAL 3)
        message(FATAL_ERROR "Independent same textured V2 pose needs exact texture and pose roots and nine+three independent pins")
      endif()
      add_test(NAME fate_native_generic_multisurface_textured_pose_review COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_pose_review_fixture.py"
        $<TARGET_FILE:fate_native_generic_multisurface_textured_pose_review_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS} ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS})
      set_tests_properties(fate_native_generic_multisurface_textured_pose_review PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()
    # Only the explicit local genuine closure and actual Vulkan test build
    # can request the isolated native character base-level raster proof.
    if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
      add_executable(fate_native_generic_multisurface_textured_raster_test tests/native_generic_multisurface_textured_raster_test.cpp)
      target_link_libraries(fate_native_generic_multisurface_textured_raster_test PRIVATE fate_native_generic_multisurface_review fate_native_scene_renderer)
      add_test(NAME fate_native_generic_multisurface_textured_raster COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_raster_fixture.py"
        $<TARGET_FILE:fate_native_generic_multisurface_textured_raster_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS})
      set_tests_properties(fate_native_generic_multisurface_textured_raster PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
      add_test(NAME fate_native_generic_multisurface_textured_mip_storage COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_mip_storage_fixture.py"
        $<TARGET_FILE:fate_native_generic_multisurface_textured_raster_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS})
      set_tests_properties(fate_native_generic_multisurface_textured_mip_storage PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
      if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS)
        list(LENGTH FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS generic_mip128_pin_count)
        if(NOT FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT OR NOT generic_mip128_pin_count EQUAL 11)
          message(FATAL_ERROR "Explicit mip128 proof requires exact new eleven pins and prior nine-pin textured closure")
        endif()
        add_test(NAME fate_native_generic_multisurface_textured_mip128_minified COMMAND "${Python3_EXECUTABLE}" -B
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_mip128_minified_fixture.py"
          $<TARGET_FILE:fate_native_generic_multisurface_textured_raster_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT}" "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS} ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS})
        set_tests_properties(fate_native_generic_multisurface_textured_mip128_minified PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
        if(FATE_NATIVE_SHADER_BACKEND STREQUAL "vulkan")
          add_test(NAME fate_native_generic_multisurface_textured_mip128_lod_query COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_mip128_lod_query_fixture.py"
            $<TARGET_FILE:fate_native_generic_multisurface_textured_raster_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT}" "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS} ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS})
          set_tests_properties(fate_native_generic_multisurface_textured_mip128_lod_query PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
        endif()
      endif()
      if(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT AND generic_texture_pose_pin_count EQUAL 3)
        add_test(NAME fate_native_generic_multisurface_textured_pose_raster COMMAND "${Python3_EXECUTABLE}" -B
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_generic_multisurface_textured_pose_raster_fixture.py"
          $<TARGET_FILE:fate_native_generic_multisurface_textured_raster_test> "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_ROOT}" "${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT}" ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_PINS} ${FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS})
        set_tests_properties(fate_native_generic_multisurface_textured_pose_raster PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE LABELS graphics)
      endif()
    endif()
  elseif(FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_TEXTURE_POSE_PINS)
    message(FATAL_ERROR "Same textured pose test requires the complete explicit nine-pin textured source closure")
  elseif(FATE_NATIVE_TEST_VULKAN_OFFSCREEN AND (FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_ROOT OR FATE_NATIVE_TEST_GENERIC_MULTISURFACE_MIP128_PINS))
    message(FATAL_ERROR "Explicit mip128 proof needs the complete prior nine-pin textured source closure")
  endif()
endif()

# Original abstract multi-surface skinning prerequisite; no generic V2
# admission, renderer, physics session, DCC or human data.
if(Python3_Interpreter_FOUND)
  set(GENERIC_MULTISURFACE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/authoring/character/generic-multisurface-probe")
  add_executable(fate_native_generic_multisurface_probe "${GENERIC_MULTISURFACE_DIR}/native_generic_multisurface_probe.cpp")
  target_link_libraries(fate_native_generic_multisurface_probe PRIVATE fate_native_project)
  add_test(NAME fate_native_generic_multisurface
    COMMAND "${Python3_EXECUTABLE}" -B "${GENERIC_MULTISURFACE_DIR}/run_generic_multisurface_probe.py"
      "$<TARGET_FILE:fate_native_generic_multisurface_probe>" "${CMAKE_CURRENT_BINARY_DIR}")
  set_tests_properties(fate_native_generic_multisurface PROPERTIES TIMEOUT 30)
endif()

# Optional exact actual abstract Blender evaluated pose, native CPU indexed
# skin only. No ordinary fixture/admission, renderer or animation playback.
set(FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_DIR "" CACHE PATH "Exact generated abstract Blender evaluated pose evidence directory")
set(FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_RECEIPT_SHA "" CACHE STRING "Independent exact evaluated pose receipt SHA-256")
if(FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_DIR AND FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_RECEIPT_SHA)
  add_executable(fate_native_abstract_multisurface_evaluated_pose_test
    authoring/character/generic-multisurface-probe/native_abstract_multisurface_evaluated_pose_test.cpp)
  target_include_directories(fate_native_abstract_multisurface_evaluated_pose_test SYSTEM PRIVATE
    "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
  target_link_libraries(fate_native_abstract_multisurface_evaluated_pose_test PRIVATE fate_native_project picosha2)
  add_test(NAME fate_native_abstract_multisurface_evaluated_pose
    COMMAND "$<TARGET_FILE:fate_native_abstract_multisurface_evaluated_pose_test>"
      "${FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_DIR}" "${FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_RECEIPT_SHA}")
  set_tests_properties(fate_native_abstract_multisurface_evaluated_pose PROPERTIES TIMEOUT 30)
elseif(FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_DIR OR FATE_NATIVE_TEST_ABSTRACT_DCC_POSE_RECEIPT_SHA)
  message(FATAL_ERROR "Exact abstract DCC pose directory and receipt SHA must be provided together")
endif()
