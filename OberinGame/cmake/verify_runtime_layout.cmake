if(NOT DEFINED ROOT OR ROOT STREQUAL "")
  message(FATAL_ERROR "verify_runtime_layout.cmake requires -DROOT=<path>")
endif()

if(NOT DEFINED LABEL OR LABEL STREQUAL "")
  set(LABEL "runtime-layout")
endif()

function(_oberin_decode_pipe_list input output_var)
  if("${input}" STREQUAL "")
    set(${output_var} "" PARENT_SCOPE)
  else()
    string(REPLACE "|" ";" decoded "${input}")
    set(${output_var} "${decoded}" PARENT_SCOPE)
  endif()
endfunction()

_oberin_decode_pipe_list("${REQUIRED_FILES_PIPE}" required_files)
_oberin_decode_pipe_list("${REQUIRED_DIRS_PIPE}" required_dirs)

set(missing "")

foreach(entry IN LISTS required_files)
  if(entry STREQUAL "")
    continue()
  endif()

  if(IS_ABSOLUTE "${entry}")
    set(path "${entry}")
  else()
    set(path "${ROOT}/${entry}")
  endif()

  if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
    list(APPEND missing "FILE:${path}")
  endif()
endforeach()

foreach(entry IN LISTS required_dirs)
  if(entry STREQUAL "")
    continue()
  endif()

  if(IS_ABSOLUTE "${entry}")
    set(path "${entry}")
  else()
    set(path "${ROOT}/${entry}")
  endif()

  if(NOT IS_DIRECTORY "${path}")
    list(APPEND missing "DIR:${path}")
  endif()
endforeach()

if(missing)
  string(REPLACE ";" "\n  " missing_lines "${missing}")
  message(FATAL_ERROR
    "[${LABEL}] Runtime layout check failed.\n"
    "Root: ${ROOT}\n"
    "Missing paths:\n"
    "  ${missing_lines}"
  )
endif()

message(STATUS "[${LABEL}] Runtime layout check passed")
