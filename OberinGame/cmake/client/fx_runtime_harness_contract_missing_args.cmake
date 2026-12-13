# Contract: runtime FX harness must reject invocation when required path flags
# are absent. This checks both exit code and diagnostic text.

if(NOT DEFINED OBERIN_FX_RUNTIME_HARNESS_PATH OR OBERIN_FX_RUNTIME_HARNESS_PATH STREQUAL "")
  message(FATAL_ERROR "OBERIN_FX_RUNTIME_HARNESS_PATH is required")
endif()

execute_process(
  COMMAND "${OBERIN_FX_RUNTIME_HARNESS_PATH}"
  RESULT_VARIABLE fx_harness_exit
  OUTPUT_VARIABLE fx_harness_stdout
  ERROR_VARIABLE fx_harness_stderr
)

set(fx_harness_output "${fx_harness_stdout}\n${fx_harness_stderr}")

if(fx_harness_exit EQUAL 0)
  message(FATAL_ERROR
    "Expected missing-args invocation to fail, but harness exited 0.\n"
    "Output:\n${fx_harness_output}")
endif()

if(NOT fx_harness_exit EQUAL 2)
  message(FATAL_ERROR
    "Expected missing-args invocation to exit 2, got ${fx_harness_exit}.\n"
    "Output:\n${fx_harness_output}")
endif()

string(FIND "${fx_harness_output}" "Missing required harness paths." fx_harness_msg_index)
if(fx_harness_msg_index EQUAL -1)
  message(FATAL_ERROR
    "Expected missing required-path diagnostic was not emitted.\n"
    "Output:\n${fx_harness_output}")
endif()
