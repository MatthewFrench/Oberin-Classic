# Contract: creature runtime harness must reject invocation when required path
# flags are absent. This checks both exit code and diagnostic text.

if(NOT DEFINED OBERIN_CREATURE_RUNTIME_HARNESS_PATH OR OBERIN_CREATURE_RUNTIME_HARNESS_PATH STREQUAL "")
  message(FATAL_ERROR "OBERIN_CREATURE_RUNTIME_HARNESS_PATH is required")
endif()

execute_process(
  COMMAND "${OBERIN_CREATURE_RUNTIME_HARNESS_PATH}"
  RESULT_VARIABLE creature_harness_exit
  OUTPUT_VARIABLE creature_harness_stdout
  ERROR_VARIABLE creature_harness_stderr
)

set(creature_harness_output "${creature_harness_stdout}\n${creature_harness_stderr}")

if(creature_harness_exit EQUAL 0)
  message(FATAL_ERROR
    "Expected missing-args invocation to fail, but harness exited 0.\n"
    "Output:\n${creature_harness_output}")
endif()

if(NOT creature_harness_exit EQUAL 2)
  message(FATAL_ERROR
    "Expected missing-args invocation to exit 2, got ${creature_harness_exit}.\n"
    "Output:\n${creature_harness_output}")
endif()

string(FIND "${creature_harness_output}" "Missing required harness paths." creature_harness_msg_index)
if(creature_harness_msg_index EQUAL -1)
  message(FATAL_ERROR
    "Expected missing required-path diagnostic was not emitted.\n"
    "Output:\n${creature_harness_output}")
endif()
