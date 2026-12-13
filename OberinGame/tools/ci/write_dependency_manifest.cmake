# Purpose: Emit a runtime dependency manifest with stable cache-class identity.
# What: Combines checked-in dependency/tool versions with git tree IDs for
# local dependencies and computes separate hashes for third-party and local
# cache partitioning so local tree churn does not invalidate expensive
# third-party dependency caches unnecessarily.
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED OUTPUT_PATH OR "${OUTPUT_PATH}" STREQUAL "")
  message(FATAL_ERROR "Missing required -DOUTPUT_PATH=<path> for write_dependency_manifest.cmake")
endif()

if(NOT DEFINED OBERIN_GAME_DIR OR "${OBERIN_GAME_DIR}" STREQUAL "")
  get_filename_component(OBERIN_GAME_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

set(_template_path "${OBERIN_GAME_DIR}/tools/ci/dependency-manifest.json")
if(NOT EXISTS "${_template_path}")
  message(FATAL_ERROR "Dependency manifest template not found: ${_template_path}")
endif()

function(json_escape input output)
  set(_value "${input}")
  string(REPLACE "\\" "\\\\" _value "${_value}")
  string(REPLACE "\"" "\\\"" _value "${_value}")
  string(REPLACE "\n" "\\n" _value "${_value}")
  string(REPLACE "\r" "" _value "${_value}")
  set(${output} "${_value}" PARENT_SCOPE)
endfunction()

function(read_git_tree_id out_var relative_path)
  execute_process(
    COMMAND git -C "${OBERIN_GAME_DIR}" rev-parse --show-toplevel
    RESULT_VARIABLE _root_result
    OUTPUT_VARIABLE _repo_root
    ERROR_VARIABLE _root_stderr
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_STRIP_TRAILING_WHITESPACE
  )
  execute_process(
    COMMAND git -C "${OBERIN_GAME_DIR}" rev-parse --show-prefix
    RESULT_VARIABLE _prefix_result
    OUTPUT_VARIABLE _repo_prefix
    ERROR_VARIABLE _prefix_stderr
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_STRIP_TRAILING_WHITESPACE
  )
  if(NOT _root_result EQUAL 0 OR NOT _prefix_result EQUAL 0 OR "${_repo_root}" STREQUAL "")
    set(${out_var} "unavailable" PARENT_SCOPE)
    return()
  endif()

  set(_pathspec "${relative_path}")
  if(NOT "${_repo_prefix}" STREQUAL "")
    set(_pathspec "${_repo_prefix}${relative_path}")
  endif()

  execute_process(
    COMMAND git -C "${OBERIN_GAME_DIR}" rev-parse "HEAD:${_pathspec}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_STRIP_TRAILING_WHITESPACE
  )
  if(NOT _result EQUAL 0 OR "${_stdout}" STREQUAL "")
    set(${out_var} "unavailable" PARENT_SCOPE)
    return()
  endif()
  set(${out_var} "${_stdout}" PARENT_SCOPE)
endfunction()

file(READ "${_template_path}" _manifest_json)
string(JSON _third_party GET "${_manifest_json}" third_party)
string(JSON _tools GET "${_manifest_json}" tools)
read_git_tree_id(_pomme_tree "lib/pomme")
read_git_tree_id(_openplay_tree "lib/openplay")
string(SHA256 _thirdparty_manifest_hash "${_tools}\n${_third_party}")
string(SHA256 _local_manifest_hash "${_thirdparty_manifest_hash}\n${_pomme_tree}\n${_openplay_tree}")
string(SHA256 _manifest_hash "${_manifest_json}\n${_local_manifest_hash}")
string(TIMESTAMP _timestamp_utc "%Y-%m-%dT%H:%M:%SZ" UTC)
string(JSON _manifest_json SET "${_manifest_json}" generated_at_utc "\"${_timestamp_utc}\"")
string(JSON _manifest_json SET "${_manifest_json}" manifest_hash "\"${_manifest_hash}\"")
string(JSON _manifest_json SET "${_manifest_json}" thirdparty_manifest_hash "\"${_thirdparty_manifest_hash}\"")
string(JSON _manifest_json SET "${_manifest_json}" local_manifest_hash "\"${_local_manifest_hash}\"")
string(JSON _manifest_json SET "${_manifest_json}" local "{}")
string(JSON _manifest_json SET "${_manifest_json}" local pomme_tree "\"${_pomme_tree}\"")
string(JSON _manifest_json SET "${_manifest_json}" local openplay_tree "\"${_openplay_tree}\"")
get_filename_component(_output_dir "${OUTPUT_PATH}" DIRECTORY)
file(MAKE_DIRECTORY "${_output_dir}")
file(WRITE "${OUTPUT_PATH}" "${_manifest_json}\n")
