# Opt-in headless signed Project gate; private original assets remain external.
# Include after fate_native_jolt_garment is defined. No GPU/display required.
set(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT "" CACHE FILEPATH
    "Signed cooked original single-player Project with a physical garment")
set(FATE_NATIVE_TEST_GARMENT_DRAFT_PROJECT "" CACHE FILEPATH
    "Private original automatic-Jolt waist-guide Project for actual nonpublishing cage review")
option(FATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW "Build explicit no-publication original garment draft reviewer" OFF)
if(FATE_NATIVE_TEST_GARMENT_DRAFT_PROJECT)
    set(FATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW ON)
endif()
if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT OR FATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW)
    add_library(fate_native_original_physical_cloth_gate STATIC
        src/native_original_physical_cloth_gate.cpp src/physics_world.cpp)
    target_link_libraries(fate_native_original_physical_cloth_gate PUBLIC
        fate_native_jolt_garment fate_native_project fate_native_navigation
        fate_native_character_motion fate_native_garment_contacts Jolt bimg_decode bimg bx)
    target_include_directories(fate_native_original_physical_cloth_gate PUBLIC src)
endif()
if(FATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW)
    add_executable(fate_native_reviewed_garment_draft authoring/character/native_reviewed_garment_draft.cpp)
    target_link_libraries(fate_native_reviewed_garment_draft PRIVATE fate_native_original_physical_cloth_gate fate_native_authoring picosha2)
    add_executable(fate_native_original_garment_draft_fixture tests/native_original_garment_draft_fixture.cpp)
    target_include_directories(fate_native_original_garment_draft_fixture SYSTEM PRIVATE "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern")
    target_link_libraries(fate_native_original_garment_draft_fixture PRIVATE fate_native_project fate_native_garment_contacts)
    if(FATE_NATIVE_TEST_GARMENT_DRAFT_PROJECT)
        if(NOT Python3_EXECUTABLE)
            message(FATAL_ERROR "Garment draft actual fixture test requires Python 3 interpreter")
        endif()
        add_test(NAME fate_native_original_garment_draft_review
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_original_garment_draft_review_test.py"
                "$<TARGET_FILE:fate_native_original_garment_draft_fixture>"
                "$<TARGET_FILE:fate_native_reviewed_garment_draft>"
                "${FATE_NATIVE_TEST_GARMENT_DRAFT_PROJECT}")
        set_tests_properties(fate_native_original_garment_draft_review
            PROPERTIES TIMEOUT 300 LABELS original_creator RUN_SERIAL TRUE)
    endif()
endif()
if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
    add_executable(fate_native_original_physical_cloth_project_test tests/native_original_physical_cloth_project_test.cpp)
    target_link_libraries(fate_native_original_physical_cloth_project_test PRIVATE fate_native_original_physical_cloth_gate)
    add_test(NAME fate_native_original_physical_cloth_project
        COMMAND fate_native_original_physical_cloth_project_test
            "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}")
    add_test(NAME fate_native_original_physical_cloth_keyed_ownership
        COMMAND fate_native_original_physical_cloth_project_test
            "${FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT}" --keyed-ownership)
    set_tests_properties(fate_native_original_physical_cloth_keyed_ownership
        PROPERTIES TIMEOUT 360 LABELS original_creator RUN_SERIAL TRUE)
    add_test(NAME fate_native_original_physical_cloth_reject_nonphysical
        COMMAND fate_native_original_physical_cloth_project_test
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    set_tests_properties(fate_native_original_physical_cloth_project
        PROPERTIES TIMEOUT 180 LABELS original_creator RUN_SERIAL TRUE)
    set_tests_properties(fate_native_original_physical_cloth_reject_nonphysical
        PROPERTIES TIMEOUT 30 LABELS original_creator WILL_FAIL TRUE)
endif()
