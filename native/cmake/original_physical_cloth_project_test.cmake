# Opt-in headless signed Project gate; private original assets remain external.
# Include after fate_native_jolt_garment is defined. No GPU/display required.
set(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT "" CACHE FILEPATH
    "Signed cooked original single-player Project with a physical garment")
if(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT)
    add_executable(fate_native_original_physical_cloth_project_test
        tests/native_original_physical_cloth_project_test.cpp src/physics_world.cpp)
    target_link_libraries(fate_native_original_physical_cloth_project_test PRIVATE
        fate_native_jolt_garment fate_native_project fate_native_navigation
        fate_native_character_motion fate_native_garment_contacts Jolt bimg_decode bimg bx)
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
