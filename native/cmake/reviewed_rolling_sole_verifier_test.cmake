# Independent CPU verifier sensitivity, synthetic data only. The actual
# reviewed gait/physics/render acceptance must be separately signed and run.
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_reviewed_rolling_sole_verifier
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_rolling_sole_verifier_test.py")
    # Separate optional model-space root family; no new fields required by
    # legacy reviewed rolling sole v1 logs.
    add_test(NAME fate_native_reviewed_visual_root_verifier
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_visual_root_verifier_test.py")
    add_test(NAME fate_native_reviewed_visual_root_relative
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_visual_root_relative_test.py")
    add_test(NAME fate_native_reviewed_fullrun_orbit_verifier
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_fullrun_orbit_verifier_test.py")
endif()
