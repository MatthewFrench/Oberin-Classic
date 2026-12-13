# Print the underlying CTest failure log before returning a non-zero exit.
# This keeps CI logs actionable when the preset summary alone hides the test's
# actual Catch assertion or stderr payload.

if(NOT DEFINED GAME_DIR)
    message(FATAL_ERROR "GAME_DIR is required")
endif()

if(NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "TEST_DIR is required")
endif()

set(_ctest_command ctest)

if(DEFINED CTEST_PRESET AND NOT "${CTEST_PRESET}" STREQUAL "")
    list(APPEND _ctest_command --preset "${CTEST_PRESET}")
elseif(DEFINED TEST_DIR AND NOT "${TEST_DIR}" STREQUAL "")
    list(APPEND _ctest_command --test-dir "${TEST_DIR}")
else()
    message(FATAL_ERROR "Either CTEST_PRESET or TEST_DIR must be provided")
endif()

if(DEFINED TEST_REGEX AND NOT "${TEST_REGEX}" STREQUAL "")
    list(APPEND _ctest_command --tests-regex "${TEST_REGEX}")
endif()

if(DEFINED EXTRA_ARGS AND NOT "${EXTRA_ARGS}" STREQUAL "")
    separate_arguments(_extra_args UNIX_COMMAND "${EXTRA_ARGS}")
    list(APPEND _ctest_command ${_extra_args})
endif()

execute_process(
    COMMAND ${_ctest_command}
    WORKING_DIRECTORY "${GAME_DIR}"
    RESULT_VARIABLE _ctest_result
)

if(_ctest_result EQUAL 0)
    return()
endif()

set(_last_test_log "${TEST_DIR}/Testing/Temporary/LastTest.log")
if(EXISTS "${_last_test_log}")
    file(READ "${_last_test_log}" _last_test_log_text)
    message("----- BEGIN CTEST LASTTEST.LOG -----")
    message("${_last_test_log_text}")
    message("----- END CTEST LASTTEST.LOG -----")
else()
    message("CTest failed and ${_last_test_log} was not present.")
endif()

message("----- BEGIN CTEST RERUN-FAILED -----")
execute_process(
    COMMAND ctest --test-dir "${TEST_DIR}" --rerun-failed --output-on-failure -V
    WORKING_DIRECTORY "${GAME_DIR}"
    RESULT_VARIABLE _rerun_result
)
message("----- END CTEST RERUN-FAILED -----")

message(FATAL_ERROR "CTest command failed with exit code ${_ctest_result}")
