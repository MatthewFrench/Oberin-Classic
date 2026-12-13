# check_library_changes.cmake
# Generic script to detect source changes in local libraries
# Used by ExternalProject UPDATE_COMMAND to trigger rebuilds only when needed
#
# Required parameters:
#   -DLIBRARY_NAME=<name>   - Name of library (for logging)
#   -DSOURCE_DIR=<path>     - Path to library source
#   -DSTAMP_DIR=<path>      - Path to ExternalProject stamp directory
#
# Optional parameters:
#   -DBUILD_DIR=<path>              - Path to ExternalProject build directory
#   -DTOOLCHAIN_FINGERPRINT=<value> - Toolchain/config signature used to invalidate stale cache
#
# Usage in CMakeLists.txt:
#   UPDATE_COMMAND ${CMAKE_COMMAND}
#     -DLIBRARY_NAME=OpenPlay
#     -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/openplay
#     -DSTAMP_DIR=${CMAKE_BINARY_DIR}/external/OpenPlay_Debug/src/OpenPlay_Debug-stamp
#     -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake

if(NOT LIBRARY_NAME)
  message(FATAL_ERROR "LIBRARY_NAME not specified")
endif()

if(NOT SOURCE_DIR)
  message(FATAL_ERROR "SOURCE_DIR not specified")
endif()

if(NOT STAMP_DIR)
  message(FATAL_ERROR "STAMP_DIR not specified")
endif()

# Prefer tracked git files so cache identity ignores generated artifacts,
# broken symlinks, and other non-source noise under dependency directories.
set(FILTERED_LIBRARY_INPUTS "")
execute_process(
  COMMAND git -C "${SOURCE_DIR}" ls-files
  RESULT_VARIABLE GIT_LS_FILES_RESULT
  OUTPUT_VARIABLE GIT_LS_FILES_STDOUT
  ERROR_VARIABLE GIT_LS_FILES_STDERR
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_STRIP_TRAILING_WHITESPACE
)

if(GIT_LS_FILES_RESULT EQUAL 0 AND NOT "${GIT_LS_FILES_STDOUT}" STREQUAL "")
  string(REPLACE "\r\n" "\n" GIT_LS_FILES_STDOUT "${GIT_LS_FILES_STDOUT}")
  string(REPLACE "\r" "\n" GIT_LS_FILES_STDOUT "${GIT_LS_FILES_STDOUT}")
  string(REPLACE "\n" ";" FILTERED_LIBRARY_INPUTS "${GIT_LS_FILES_STDOUT}")
else()
  # Fallback for environments without git metadata.
  file(GLOB_RECURSE LIBRARY_INPUTS
    RELATIVE "${SOURCE_DIR}"
    "${SOURCE_DIR}/*"
  )

  foreach(LIBRARY_INPUT ${LIBRARY_INPUTS})
    set(ABSOLUTE_LIBRARY_INPUT "${SOURCE_DIR}/${LIBRARY_INPUT}")
    if(IS_DIRECTORY "${ABSOLUTE_LIBRARY_INPUT}")
      continue()
    endif()

    if(LIBRARY_INPUT MATCHES "^\\.git/")
      continue()
    endif()

    if(LIBRARY_INPUT MATCHES "^build/")
      continue()
    endif()

    if(IS_SYMLINK "${ABSOLUTE_LIBRARY_INPUT}")
      continue()
    endif()

    list(APPEND FILTERED_LIBRARY_INPUTS "${LIBRARY_INPUT}")
  endforeach()
endif()

list(SORT FILTERED_LIBRARY_INPUTS)

set(CURRENT_HASH "")
foreach(LIBRARY_INPUT ${FILTERED_LIBRARY_INPUTS})
  set(ABSOLUTE_LIBRARY_INPUT "${SOURCE_DIR}/${LIBRARY_INPUT}")
  file(MD5 "${ABSOLUTE_LIBRARY_INPUT}" FILE_HASH)
  string(APPEND CURRENT_HASH "${LIBRARY_INPUT}:${FILE_HASH}\n")
endforeach()

# Hash the combined hash for compact storage
string(MD5 COMBINED_HASH "${CURRENT_HASH}")

# Ensure stamp directory exists (defensive)
file(MAKE_DIRECTORY "${STAMP_DIR}")

# Read previous hash if exists
set(STAMP_FILE "${STAMP_DIR}/${LIBRARY_NAME}_source_hash.txt")
set(PREVIOUS_HASH "")
if(EXISTS "${STAMP_FILE}")
  file(READ "${STAMP_FILE}" PREVIOUS_HASH)
  string(STRIP "${PREVIOUS_HASH}" PREVIOUS_HASH)
endif()

get_filename_component(RESOLVED_SOURCE_DIR "${SOURCE_DIR}" REALPATH)
set(SOURCE_DIR_CHANGED OFF)
set(SOURCE_DIR_STAMP_FILE "${STAMP_DIR}/${LIBRARY_NAME}_source_dir.txt")
set(PREVIOUS_SOURCE_DIR "")
if(EXISTS "${SOURCE_DIR_STAMP_FILE}")
  file(READ "${SOURCE_DIR_STAMP_FILE}" PREVIOUS_SOURCE_DIR)
  string(STRIP "${PREVIOUS_SOURCE_DIR}" PREVIOUS_SOURCE_DIR)
endif()

if(NOT "${RESOLVED_SOURCE_DIR}" STREQUAL "${PREVIOUS_SOURCE_DIR}")
  set(SOURCE_DIR_CHANGED ON)
endif()

# Compare source hashes
set(SOURCE_CHANGED OFF)
if(NOT "${COMBINED_HASH}" STREQUAL "${PREVIOUS_HASH}")
  set(SOURCE_CHANGED ON)
endif()

# Compare toolchain/config fingerprint (optional)
set(TOOLCHAIN_CHANGED OFF)
set(TOOLCHAIN_STAMP_FILE "${STAMP_DIR}/${LIBRARY_NAME}_toolchain_fingerprint.txt")
set(PREVIOUS_TOOLCHAIN_FINGERPRINT "")
if(EXISTS "${TOOLCHAIN_STAMP_FILE}")
  file(READ "${TOOLCHAIN_STAMP_FILE}" PREVIOUS_TOOLCHAIN_FINGERPRINT)
  string(STRIP "${PREVIOUS_TOOLCHAIN_FINGERPRINT}" PREVIOUS_TOOLCHAIN_FINGERPRINT)
endif()

if(DEFINED TOOLCHAIN_FINGERPRINT)
  if(NOT "${TOOLCHAIN_FINGERPRINT}" STREQUAL "${PREVIOUS_TOOLCHAIN_FINGERPRINT}")
    set(TOOLCHAIN_CHANGED ON)
    file(WRITE "${TOOLCHAIN_STAMP_FILE}" "${TOOLCHAIN_FINGERPRINT}")
  endif()
endif()

if(SOURCE_DIR_CHANGED OR TOOLCHAIN_CHANGED)
  # ExternalProject build directories cache CMAKE_HOME_DIRECTORY, so a restored
  # dependency build from a different workspace path must force a clean reconfigure.
  if(BUILD_DIR AND EXISTS "${BUILD_DIR}")
    file(REMOVE_RECURSE "${BUILD_DIR}/CMakeCache.txt")
    file(REMOVE_RECURSE "${BUILD_DIR}/CMakeFiles")
  endif()
  file(WRITE "${SOURCE_DIR_STAMP_FILE}" "${RESOLVED_SOURCE_DIR}")
endif()

if(SOURCE_CHANGED OR SOURCE_DIR_CHANGED OR TOOLCHAIN_CHANGED)
  if(SOURCE_CHANGED)
    message(STATUS "${LIBRARY_NAME}: Source changed - triggering rebuild")
  elseif(SOURCE_DIR_CHANGED)
    message(STATUS "${LIBRARY_NAME}: Source path changed - forcing clean reconfigure")
  else()
    message(STATUS "${LIBRARY_NAME}: Toolchain/config changed - triggering rebuild")
  endif()

  # Touch the build stamp to force rebuild.
  file(TOUCH "${STAMP_DIR}/${LIBRARY_NAME}-build")

  # Save new hash for next comparison.
  file(WRITE "${STAMP_FILE}" "${COMBINED_HASH}")
else()
  message(STATUS "${LIBRARY_NAME}: Source and toolchain unchanged - skipping rebuild")
endif()
