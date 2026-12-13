# Purpose: Canonical native-host packaging entrypoint shared by CI actions and local just wrappers.
# Runs: Linux/Windows/macOS native package builds and `just package` locally.
# What: Builds native apps, stages artifacts, finalizes the tree, and checks layout.
# Runtime/test verification is a separate explicit gate; layout is not gameplay.
# Why: Keeps packaging behavior in one place so CI and local packaging stay in sync.
cmake_minimum_required(VERSION 3.20)
include(CMakeParseArguments)

if(NOT DEFINED VARIANT OR "${VARIANT}" STREQUAL "")
  set(VARIANT debug)
endif()

if(NOT VARIANT STREQUAL "debug" AND NOT VARIANT STREQUAL "release")
  message(FATAL_ERROR "Unsupported VARIANT='${VARIANT}' (expected debug|release)")
endif()

if(NOT DEFINED GAME_DIR OR "${GAME_DIR}" STREQUAL "")
  get_filename_component(GAME_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

if(NOT DEFINED OUT_ROOT OR "${OUT_ROOT}" STREQUAL "")
  set(OUT_ROOT "${GAME_DIR}/../dist/${VARIANT}")
endif()

# Refuse to recreate a directory that contains (or sits inside) live state.
get_filename_component(GAME_DIR "${GAME_DIR}" ABSOLUTE)
get_filename_component(OUT_ROOT "${OUT_ROOT}" ABSOLUTE)
# Resolve existing ancestors as well as nonexistent leaf directories. This
# checks aliases without producing first-build REAL_PATH warnings.
function(resolve_output_path input output)
  set(_path "${input}")
  set(_suffix "")
  while(NOT EXISTS "${_path}")
    get_filename_component(_name "${_path}" NAME)
    get_filename_component(_parent "${_path}" DIRECTORY)
    if(_parent STREQUAL _path)
      message(FATAL_ERROR "Cannot resolve path: ${input}")
    endif()
    set(_suffix "/${_name}${_suffix}")
    set(_path "${_parent}")
  endwhile()
  file(REAL_PATH "${_path}" _real)
  set(${output} "${_real}${_suffix}" PARENT_SCOPE)
endfunction()
resolve_output_path("${OUT_ROOT}" _output_real)
resolve_output_path("${GAME_DIR}" _game_real)
cmake_path(IS_PREFIX _output_real "${_game_real}" NORMALIZE _output_contains_game)
if(_output_contains_game)
  message(FATAL_ERROR "OUT_ROOT contains the game source directory: ${GAME_DIR}")
endif()
foreach(_root_variable OBERIN_RUNTIME_SERVER_ROOT OBERIN_RUNTIME_CLIENT_ROOT OBERIN_RUNTIME_SERVER_SEED_ROOT)
  if(DEFINED ENV{${_root_variable}} AND NOT "$ENV{${_root_variable}}" STREQUAL "")
    get_filename_component(_runtime_absolute "$ENV{${_root_variable}}" ABSOLUTE)
    resolve_output_path("${_runtime_absolute}" _runtime_real)
    cmake_path(IS_PREFIX _output_real "${_runtime_real}" NORMALIZE _output_contains_runtime)
    cmake_path(IS_PREFIX _runtime_real "${_output_real}" NORMALIZE _runtime_contains_output)
    if(_output_contains_runtime OR _runtime_contains_output)
      message(FATAL_ERROR "OUT_ROOT overlaps ${_root_variable}; keep live state outside package output.")
    endif()
  endif()
endforeach()

if(NOT DEFINED HOST_PLATFORM OR "${HOST_PLATFORM}" STREQUAL "")
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(HOST_PLATFORM "linux")
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(HOST_PLATFORM "windows")
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(HOST_PLATFORM "macos")
  else()
    message(FATAL_ERROR "Unsupported host system for packaging: ${CMAKE_HOST_SYSTEM_NAME}")
  endif()
endif()

if(NOT HOST_PLATFORM STREQUAL "linux" AND NOT HOST_PLATFORM STREQUAL "windows" AND NOT HOST_PLATFORM STREQUAL "macos")
  message(FATAL_ERROR "Unsupported HOST_PLATFORM='${HOST_PLATFORM}' (expected linux|windows|macos)")
endif()

if(NOT DEFINED RUN_WORKFLOW_BUILDS OR "${RUN_WORKFLOW_BUILDS}" STREQUAL "")
  set(RUN_WORKFLOW_BUILDS ON)
endif()

# CI supplies the exact shared build tree whose tests just passed. Do not
# substitute a different existing tree when assembling those archives.
if(DEFINED BUILD_DIR AND NOT "${BUILD_DIR}" STREQUAL "")
  if(RUN_WORKFLOW_BUILDS)
    message(FATAL_ERROR "BUILD_DIR requires RUN_WORKFLOW_BUILDS=OFF; build and test that tree first.")
  endif()
  get_filename_component(BUILD_DIR "${BUILD_DIR}" ABSOLUTE BASE_DIR "${GAME_DIR}")
  resolve_output_path("${BUILD_DIR}" _build_real)
  cmake_path(IS_PREFIX _output_real "${_build_real}" NORMALIZE _output_contains_build)
  if(_output_contains_build)
    message(FATAL_ERROR "OUT_ROOT contains the selected BUILD_DIR: ${BUILD_DIR}")
  endif()
  if(NOT EXISTS "${BUILD_DIR}/CMakeCache.txt"
     OR NOT IS_DIRECTORY "${BUILD_DIR}/client/${VARIANT}"
     OR NOT IS_DIRECTORY "${BUILD_DIR}/server/${VARIANT}")
    message(FATAL_ERROR "BUILD_DIR must contain a configured ${VARIANT} client and server: ${BUILD_DIR}")
  endif()
endif()

if(NOT DEFINED RUN_SMOKE_CHECK OR "${RUN_SMOKE_CHECK}" STREQUAL "")
  set(RUN_SMOKE_CHECK ON)
endif()

function(normalize_arch input output)
  string(TOLOWER "${input}" _value)
  if(_value STREQUAL "aarch64" OR _value STREQUAL "arm64")
    set(${output} "arm64" PARENT_SCOPE)
  elseif(_value STREQUAL "x86_64" OR _value STREQUAL "amd64" OR _value STREQUAL "x64")
    set(${output} "x86_64" PARENT_SCOPE)
  else()
    set(${output} "${input}" PARENT_SCOPE)
  endif()
endfunction()

function(resolve_packaging_arch output)
  set(_arch_candidates
    "${CMAKE_HOST_SYSTEM_PROCESSOR}"
    "${CMAKE_SYSTEM_PROCESSOR}"
    "$ENV{RUNNER_ARCH}"
    "$ENV{PROCESSOR_ARCHITECTURE}"
    "$ENV{HOSTTYPE}"
    "$ENV{MACHTYPE}"
  )

  foreach(_candidate IN LISTS _arch_candidates)
    if(NOT "${_candidate}" STREQUAL "")
      normalize_arch("${_candidate}" _normalized)
      if(NOT "${_normalized}" STREQUAL "")
        set(${output} "${_normalized}" PARENT_SCOPE)
        return()
      endif()
    endif()
  endforeach()

  execute_process(
    COMMAND uname -m
    OUTPUT_VARIABLE _uname_m
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(NOT "${_uname_m}" STREQUAL "")
    normalize_arch("${_uname_m}" _normalized_uname)
    if(NOT "${_normalized_uname}" STREQUAL "")
      set(${output} "${_normalized_uname}" PARENT_SCOPE)
      return()
    endif()
  endif()

  message(FATAL_ERROR "Unable to determine host architecture for packaging (all probes returned empty).")
endfunction()

function(run_checked)
  set(options)
  set(oneValueArgs WORKING_DIRECTORY)
  set(multiValueArgs COMMAND)
  cmake_parse_arguments(RUN "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  if(NOT RUN_COMMAND)
    message(FATAL_ERROR "run_checked requires COMMAND")
  endif()

  if(DEFINED RUN_WORKING_DIRECTORY AND NOT "${RUN_WORKING_DIRECTORY}" STREQUAL "")
    execute_process(
      COMMAND ${RUN_COMMAND}
      WORKING_DIRECTORY "${RUN_WORKING_DIRECTORY}"
      RESULT_VARIABLE _result
    )
  else()
    execute_process(
      COMMAND ${RUN_COMMAND}
      RESULT_VARIABLE _result
    )
  endif()

  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "Command failed (${_result}): ${RUN_COMMAND}")
  endif()
endfunction()

function(require_distributable_build build_dir)
  if(EXISTS "${build_dir}/CMakeCache.txt")
    # Read the configured value as data. A command-line -D override on this
    # packaging script must never disguise test hooks compiled into the apps.
    load_cache("${build_dir}" READ_WITH_PREFIX _package_cache_ OBERIN_MULTIPLAYER_TEST)
    if(_package_cache_OBERIN_MULTIPLAYER_TEST)
      message(FATAL_ERROR
        "Refusing to package ${build_dir}: OBERIN_MULTIPLAYER_TEST is enabled. "
        "Build ordinary applications with that option OFF before packaging.")
    endif()
  endif()
endfunction()

resolve_packaging_arch(_arch)

function(resolve_existing_build_dir out_var)
  foreach(_candidate IN LISTS ARGN)
    if(EXISTS "${_candidate}")
      set(${out_var} "${_candidate}" PARENT_SCOPE)
      return()
    endif()
  endforeach()
  list(GET ARGN 0 _fallback)
  set(${out_var} "${_fallback}" PARENT_SCOPE)
endfunction()

function(resolve_native_build_dir out_var component variant)
  if(DEFINED BUILD_DIR AND NOT "${BUILD_DIR}" STREQUAL "")
    set(${out_var} "${BUILD_DIR}" PARENT_SCOPE)
    return()
  endif()

  set(_variant_suffix "")
  if(variant STREQUAL "release")
    set(_variant_suffix "_release")
  elseif(NOT variant STREQUAL "debug")
    message(FATAL_ERROR "resolve_native_build_dir: unsupported variant '${variant}'")
  endif()

  # The build above uses the generic preset. Never prefer an unrelated stale
  # architecture-specific tree just because it happens to exist on this Mac.
  if(RUN_WORKFLOW_BUILDS)
    set(${out_var} "${GAME_DIR}/build/build_all_ninja${_variant_suffix}" PARENT_SCOPE)
    return()
  endif()

  set(_candidates "")
  if(HOST_PLATFORM STREQUAL "macos")
    list(APPEND _candidates
      "${GAME_DIR}/build/build_all_ninja${_variant_suffix}_${_arch}"
      "${GAME_DIR}/build/build_${component}_ninja${_variant_suffix}_${_arch}"
    )
  endif()

  list(APPEND _candidates
    "${GAME_DIR}/build/build_all_ninja${_variant_suffix}"
    "${GAME_DIR}/build/build_${component}_ninja${_variant_suffix}"
  )

  resolve_existing_build_dir(_resolved_build_dir ${_candidates})
  set(${out_var} "${_resolved_build_dir}" PARENT_SCOPE)
endfunction()

function(resolve_openplay_build_dir out_var build_dir variant_dir)
  if(DEFINED ENV{OBERIN_EXTERNAL_LOCAL_ROOT} AND NOT "$ENV{OBERIN_EXTERNAL_LOCAL_ROOT}" STREQUAL "")
    set(_external_root "$ENV{OBERIN_EXTERNAL_LOCAL_ROOT}")
    if("${variant_dir}" STREQUAL "Debug")
      set(_target_name "OpenPlay_Debug")
    else()
      set(_target_name "OpenPlay_Release")
    endif()
    set(_external_candidate "${_external_root}/prefix/${_target_name}/src/${_target_name}-build")
    if(IS_DIRECTORY "${_external_candidate}")
      set(${out_var} "${_external_candidate}" PARENT_SCOPE)
      return()
    endif()
  endif()

  set(${out_var} "${build_dir}/external/OpenPlay_${variant_dir}/src/OpenPlay_${variant_dir}-build" PARENT_SCOPE)
endfunction()

function(resolve_existing_runtime_dir out_var)
  foreach(_candidate IN LISTS ARGN)
    if(IS_DIRECTORY "${_candidate}")
      set(${out_var} "${_candidate}" PARENT_SCOPE)
      return()
    endif()
  endforeach()
  list(GET ARGN 0 _fallback)
  set(${out_var} "${_fallback}" PARENT_SCOPE)
endfunction()

if(RUN_WORKFLOW_BUILDS)
  if(VARIANT STREQUAL "release")
    set(_configure_preset "all-ninja-release")
  else()
    set(_configure_preset "all-ninja")
  endif()
  resolve_native_build_dir(_automatic_build_dir client "${VARIANT}")
  require_distributable_build("${_automatic_build_dir}")
  run_checked(WORKING_DIRECTORY "${GAME_DIR}" COMMAND "${CMAKE_COMMAND}" --preset "${_configure_preset}")
  require_distributable_build("${_automatic_build_dir}")
  run_checked(WORKING_DIRECTORY "${GAME_DIR}" COMMAND "${CMAKE_COMMAND}" --build --preset native-${VARIANT}-apps)
endif()

if(VARIANT STREQUAL "debug")
  set(_variant_dir "Debug")
  resolve_native_build_dir(_client_native_build_dir client debug)
  resolve_native_build_dir(_server_native_build_dir server debug)
elseif(VARIANT STREQUAL "release")
  set(_variant_dir "Release")
  resolve_native_build_dir(_client_native_build_dir client release)
  resolve_native_build_dir(_server_native_build_dir server release)
else()
  message(FATAL_ERROR "Unsupported VARIANT='${VARIANT}' (expected debug|release)")
endif()

resolve_openplay_build_dir(_client_openplay_build_dir "${_client_native_build_dir}" "${_variant_dir}")
resolve_openplay_build_dir(_server_openplay_build_dir "${_server_native_build_dir}" "${_variant_dir}")

if(HOST_PLATFORM STREQUAL "linux")
  if(VARIANT STREQUAL "release")
    set(_linux_gui_client_build_dir "${GAME_DIR}/build/build_client_ninja_linux_gui_release")
  else()
    set(_linux_gui_client_build_dir "${GAME_DIR}/build/build_client_ninja_linux_gui")
  endif()
  set(_shared_client_runtime_dir "${_client_native_build_dir}/client/${VARIANT}")
  resolve_existing_runtime_dir(
    _linux_client_runtime_dir
    "${_shared_client_runtime_dir}"
    "${_linux_gui_client_build_dir}/client/${VARIANT}"
  )

  if(_linux_client_runtime_dir STREQUAL "${_shared_client_runtime_dir}")
    set(_linux_client_openplay_build_dir "${_client_openplay_build_dir}")
  else()
    require_distributable_build("${_linux_gui_client_build_dir}")
    resolve_openplay_build_dir(_linux_client_openplay_build_dir "${_linux_gui_client_build_dir}" "${_variant_dir}")
    if(VARIANT STREQUAL "release")
      run_checked(WORKING_DIRECTORY "${GAME_DIR}" COMMAND cmake --workflow --preset client-ninja-linux-gui-release-workflow)
    else()
      run_checked(WORKING_DIRECTORY "${GAME_DIR}" COMMAND cmake --workflow --preset client-ninja-linux-gui-debug-workflow)
    endif()
    set(_client_native_build_dir "${_linux_gui_client_build_dir}")
  endif()
endif()

# Resolve every selected tree, including the Linux GUI fallback, before
# replacing an existing package. Check again after automatic build steps.
require_distributable_build("${_client_native_build_dir}")
require_distributable_build("${_server_native_build_dir}")
file(REMOVE_RECURSE "${OUT_ROOT}")
file(MAKE_DIRECTORY "${OUT_ROOT}")

if(HOST_PLATFORM STREQUAL "linux")
  run_checked(
    COMMAND bash "${GAME_DIR}/tools/package_platform_bundle.sh"
      --platform linux
      --variant "${VARIANT}"
      --game-dir "${GAME_DIR}"
      --out-root "${OUT_ROOT}"
      --arch "${_arch}"
      --client-runtime-src "${_linux_client_runtime_dir}"
      --server-runtime-src "${_server_native_build_dir}/server/${VARIANT}"
      --client-openplay-src "${_linux_client_openplay_build_dir}"
      --server-openplay-src "${_server_openplay_build_dir}"
  )
elseif(HOST_PLATFORM STREQUAL "windows")
  if(VARIANT STREQUAL "debug")
    set(_copy_windows_debug_symbols ON)
  else()
    set(_copy_windows_debug_symbols OFF)
  endif()

  run_checked(
    COMMAND "${CMAKE_COMMAND}"
      -DVARIANT=${VARIANT}
      -DGAME_DIR=${GAME_DIR}
      -DOUT_ROOT=${OUT_ROOT}
      -DARCH=${_arch}
      -DCLIENT_RUNTIME_SRC=${_client_native_build_dir}/client/${VARIANT}
      -DSERVER_RUNTIME_SRC=${_server_native_build_dir}/server/${VARIANT}
      -DCLIENT_OPENPLAY_SRC=${_client_openplay_build_dir}
      -DSERVER_OPENPLAY_SRC=${_server_openplay_build_dir}
      -DCOPY_WINDOWS_DEBUG_SYMBOLS=${_copy_windows_debug_symbols}
      -P ${GAME_DIR}/tools/ci/package_windows_bundle.cmake
  )
else()
  run_checked(
    COMMAND bash "${GAME_DIR}/tools/package_platform_bundle.sh"
      --platform macos
      --variant "${VARIANT}"
      --game-dir "${GAME_DIR}"
      --out-root "${OUT_ROOT}"
      --arch "${_arch}"
      --client-runtime-src "${_client_native_build_dir}/client/${VARIANT}"
      --server-runtime-src "${_server_native_build_dir}/server/${VARIANT}"
  )
endif()

# Keep first-run instructions and optional standard-library account tools beside
# each independently downloadable application, rather than requiring a checkout.
foreach(_component Client Server)
  string(TOUPPER "${_component}" _component_upper)
  configure_file(
    "${GAME_DIR}/cmake/package_docs/${_component_upper}_README.txt"
    "${OUT_ROOT}/${HOST_PLATFORM}-${_arch}/Oberin ${_component}/README.txt"
    COPYONLY
  )
endforeach()
file(MAKE_DIRECTORY "${OUT_ROOT}/${HOST_PLATFORM}-${_arch}/Oberin Server/tools")
if(HOST_PLATFORM STREQUAL "windows")
  set(_starter "Start Local World.cmd")
  set(_line_endings CRLF)
elseif(HOST_PLATFORM STREQUAL "macos")
  set(_starter "Start Local World.command")
  set(_line_endings LF)
else()
  set(_starter "start-local-world.sh")
  set(_line_endings LF)
endif()
configure_file("${GAME_DIR}/cmake/package_docs/${_starter}"
  "${OUT_ROOT}/${HOST_PLATFORM}-${_arch}/Oberin Server/${_starter}"
  @ONLY NEWLINE_STYLE ${_line_endings}
  FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
foreach(_helper create_account.py bootstrap_admin.py)
  configure_file("${GAME_DIR}/tools/${_helper}"
    "${OUT_ROOT}/${HOST_PLATFORM}-${_arch}/Oberin Server/tools/${_helper}" COPYONLY)
endforeach()

# Each independently shareable component carries the same explicit legal bundle.
# This preserves notices; it does not certify redistribution permission.
foreach(_component Client Server)
  if(_component STREQUAL "Client")
    set(_notice_build_dir "${_client_native_build_dir}")
  else()
    set(_notice_build_dir "${_server_native_build_dir}")
  endif()
  run_checked(
    COMMAND "${CMAKE_COMMAND}"
      "-DGAME_DIR=${GAME_DIR}"
      "-DBUILD_DIR=${_notice_build_dir}"
      "-DDEST_DIR=${OUT_ROOT}/${HOST_PLATFORM}-${_arch}/Oberin ${_component}/Legal"
      -P "${GAME_DIR}/cmake/stage_package_notices.cmake"
  )
endforeach()

run_checked(
  COMMAND "${CMAKE_COMMAND}"
    "-DOUT_DIR:PATH=${OUT_ROOT}"
    -P "${GAME_DIR}/tools/ci/finalize_package_tree.cmake"
)

if(RUN_SMOKE_CHECK AND (HOST_PLATFORM STREQUAL "linux" OR HOST_PLATFORM STREQUAL "windows" OR HOST_PLATFORM STREQUAL "macos"))
  run_checked(
    COMMAND "${CMAKE_COMMAND}"
      -DPLATFORM=${HOST_PLATFORM}
      -DOUT_ROOT=${OUT_ROOT}
      -DARCH=${_arch}
      -DVARIANT=${VARIANT}
      -P "${GAME_DIR}/tools/ci/package_smoke_check.cmake"
  )
endif()

message(STATUS "Packaged native ${HOST_PLATFORM}-${_arch} (${VARIANT}) at ${OUT_ROOT}")

# Archive only complete checked trees. Each archive extracts to one named folder.
# Keep archives outside OUT_ROOT so the strict file allowlist remains meaningful.
if(NOT DEFINED ARCHIVE_OUTPUT_DIR OR "${ARCHIVE_OUTPUT_DIR}" STREQUAL "")
  set(ARCHIVE_OUTPUT_DIR "${OUT_ROOT}/../archives/${VARIANT}")
endif()
file(MAKE_DIRECTORY "${ARCHIVE_OUTPUT_DIR}")
get_filename_component(ARCHIVE_OUTPUT_DIR "${ARCHIVE_OUTPUT_DIR}" ABSOLUTE)
include("${GAME_DIR}/cmake/OberinVersion.cmake")
set(_archive_checksums "")
foreach(_component Client Server)
  set(_archive_stem "Oberin-${_component}-${OBERIN_APP_VERSION}-${HOST_PLATFORM}-${_arch}-${VARIANT}")
  if(HOST_PLATFORM STREQUAL "windows")
    set(_archive_name "${_archive_stem}.zip")
    set(_archive_flags cf)
    set(_archive_format zip)
  else()
    set(_archive_name "${_archive_stem}.tar.gz")
    set(_archive_flags czf)
    set(_archive_format gnutar)
  endif()
  run_checked(WORKING_DIRECTORY "${OUT_ROOT}/${HOST_PLATFORM}-${_arch}"
    COMMAND "${CMAKE_COMMAND}" -E tar "${_archive_flags}"
      "${ARCHIVE_OUTPUT_DIR}/${_archive_name}" "--format=${_archive_format}"
      "Oberin ${_component}")
  file(SHA256 "${ARCHIVE_OUTPUT_DIR}/${_archive_name}" _archive_sha256)
  string(APPEND _archive_checksums "${_archive_sha256}  ${_archive_name}\n")
  message(STATUS "Created ${ARCHIVE_OUTPUT_DIR}/${_archive_name}")
endforeach()
file(WRITE "${ARCHIVE_OUTPUT_DIR}/SHA256SUMS-${HOST_PLATFORM}-${_arch}.txt" "${_archive_checksums}")
