include_guard(GLOBAL)
include(CMakeParseArguments)

function(oberin_assert_source_paths_exist label)
  if(NOT label)
    message(FATAL_ERROR "oberin_assert_source_paths_exist requires a non-empty label")
  endif()

  foreach(path IN LISTS ARGN)
    if(NOT EXISTS "${path}")
      message(FATAL_ERROR "[${label}] Missing required source path: ${path}")
    endif()
  endforeach()
endfunction()

function(oberin_add_runtime_layout_check target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "oberin_add_runtime_layout_check: unknown target '${target}'")
  endif()

  set(options "")
  set(one_value_args ROOT LABEL)
  set(multi_value_args REQUIRED_FILES REQUIRED_DIRS)
  cmake_parse_arguments(OV "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})

  if(NOT OV_ROOT)
    message(FATAL_ERROR "oberin_add_runtime_layout_check(${target}): ROOT is required")
  endif()

  if(NOT OV_LABEL)
    set(OV_LABEL "${target}")
  endif()

  string(JOIN "|" required_files_pipe ${OV_REQUIRED_FILES})
  string(JOIN "|" required_dirs_pipe ${OV_REQUIRED_DIRS})

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND}
      "-DROOT=${OV_ROOT}"
      "-DLABEL=${OV_LABEL}"
      "-DREQUIRED_FILES_PIPE=${required_files_pipe}"
      "-DREQUIRED_DIRS_PIPE=${required_dirs_pipe}"
      -P "${CMAKE_SOURCE_DIR}/cmake/verify_runtime_layout.cmake"
    COMMENT "Verifying runtime layout for ${target} (${OV_LABEL})"
    VERBATIM
  )
endfunction()
