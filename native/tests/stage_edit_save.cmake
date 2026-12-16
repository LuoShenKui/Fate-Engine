# Only the fixed, build-local fixture copy is writable in this test.
file(REMOVE_RECURSE "${STAGING}")
file(COPY "${SOURCE}/native/fixtures" DESTINATION "${STAGING}/native")
file(COPY "${SOURCE}/systems/brick/packages/door" DESTINATION "${STAGING}/systems/brick/packages")
file(COPY "${SOURCE}/style/profiles/anime/programmable-cel-v1.json" DESTINATION "${STAGING}/style/profiles/anime")
set(project "${STAGING}/native/fixtures/navigation.project.json")
execute_process(COMMAND "${TEST}" "${project}" ${TEST_ARGUMENT} COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNTIME}" --check-world "${project}" COMMAND_ERROR_IS_FATAL ANY)
