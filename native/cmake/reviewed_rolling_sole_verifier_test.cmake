# Independent CPU verifier sensitivity, synthetic data only. The actual
# reviewed gait/physics/render acceptance must be separately signed and run.
if(Python3_Interpreter_FOUND)
    add_test(NAME fate_native_reviewed_rolling_sole_verifier
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reviewed_rolling_sole_verifier_test.py")
endif()
