cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED SOURCE_DIR OR SOURCE_DIR STREQUAL "")
  message(FATAL_ERROR "SOURCE_DIR must be provided")
endif()

if(NOT DEFINED PATCH_FILE OR PATCH_FILE STREQUAL "")
  message(FATAL_ERROR "PATCH_FILE must be provided")
endif()

if(NOT EXISTS "${PATCH_FILE}")
  message(FATAL_ERROR "Patch file not found: ${PATCH_FILE}")
endif()

execute_process(
  COMMAND git -C "${SOURCE_DIR}" apply --check "${PATCH_FILE}"
  RESULT_VARIABLE can_apply_result
  OUTPUT_QUIET
  ERROR_QUIET
)

if(can_apply_result EQUAL 0)
  execute_process(
    COMMAND git -C "${SOURCE_DIR}" apply "${PATCH_FILE}"
    RESULT_VARIABLE apply_result
    OUTPUT_VARIABLE apply_stdout
    ERROR_VARIABLE apply_stderr
  )
  if(NOT apply_result EQUAL 0)
    message(FATAL_ERROR "Failed to apply patch ${PATCH_FILE}:\n${apply_stdout}\n${apply_stderr}")
  endif()
  message(STATUS "Applied patch: ${PATCH_FILE}")
  return()
endif()

execute_process(
  COMMAND git -C "${SOURCE_DIR}" apply --reverse --check "${PATCH_FILE}"
  RESULT_VARIABLE already_applied_result
  OUTPUT_QUIET
  ERROR_QUIET
)

if(already_applied_result EQUAL 0)
  message(STATUS "Patch already applied: ${PATCH_FILE}")
  return()
endif()

message(FATAL_ERROR "Patch is not applicable and does not appear to be already applied: ${PATCH_FILE}")
