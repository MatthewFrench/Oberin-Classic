cmake_minimum_required(VERSION 3.25)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/OberinVersion.cmake")

# Honor CMAKE_MSVC_RUNTIME_LIBRARY for MSVC and clang-cl (CMP0091).
# This keeps runtime library mode consistent across top-level targets and ExternalProjects.
if(POLICY CMP0091)
  cmake_policy(SET CMP0091 NEW)
endif()

# Windows: Default to clang-cl if no compiler specified
if(WIN32 AND NOT CMAKE_C_COMPILER)
    find_program(CLANG_CL_EXECUTABLE clang-cl)
    if(CLANG_CL_EXECUTABLE)
        set(CMAKE_C_COMPILER ${CLANG_CL_EXECUTABLE} CACHE FILEPATH "C compiler")
        set(CMAKE_CXX_COMPILER ${CLANG_CL_EXECUTABLE} CACHE FILEPATH "C++ compiler")
        message(STATUS "Windows: Using clang-cl compiler automatically")
    endif()
endif()

# Native Unix builds use CMake's compiler discovery and honor CC/CXX.
# CI may pin a compiler explicitly without imposing that installation on hosts.


# Find Python3 for merge_compile_commands.py script
find_package(Python3 COMPONENTS Interpreter)

# Fix: Redirect CMake's "-I" dependency cache directory into build/
# CMake's dependency scanner creates a literal "-I" directory in project root for Xcode builds.
# We can't prevent it, but we can redirect it into build/ using a symlink.
if(CMAKE_GENERATOR STREQUAL "Xcode")
  # Create cache directory in build/
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/.depscan-cache")
  
  # Create symlink from project root's "-I" to build cache (only if it doesn't exist)
  if(NOT EXISTS "${CMAKE_SOURCE_DIR}/-I")
    execute_process(
      COMMAND ${CMAKE_COMMAND} -E create_symlink
        "${CMAKE_BINARY_DIR}/.depscan-cache"
        "${CMAKE_SOURCE_DIR}/-I"
      RESULT_VARIABLE _symlink_result
    )
    if(_symlink_result EQUAL 0)
      message(STATUS "Redirected -I dependency cache to build directory")
    endif()
  endif()
endif()

project(Oberin VERSION ${OBERIN_APP_VERSION} LANGUAGES C CXX)

# Community packages never redistribute the Mac system font. Exercise the
# shipped proportional fallback on a Mac with -DOBERIN_USE_SYSTEM_GENEVA=OFF.
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/fonts/Geneva.ttf")
  set(OBERIN_COMMUNITY_FONTS ON)
  add_compile_definitions(OBERIN_COMMUNITY_FONTS=1)
else()
  set(OBERIN_COMMUNITY_FONTS OFF)
endif()
option(OBERIN_USE_SYSTEM_GENEVA "Use macOS Geneva when installed" ON)
if(APPLE AND OBERIN_USE_SYSTEM_GENEVA AND EXISTS "/System/Library/Fonts/Geneva.ttf")
  set(OBERIN_SYSTEM_GENEVA_PATH "/System/Library/Fonts/Geneva.ttf")
  add_compile_definitions(OBERIN_SYSTEM_GENEVA_PATH="${OBERIN_SYSTEM_GENEVA_PATH}")
  message(STATUS "Using system Geneva for the Classic interface")
elseif(OBERIN_COMMUNITY_FONTS)
  message(STATUS "Using packaged Noto Sans JP Regular for the Classic interface")
endif()

set(OBERIN_CURL_AVAILABLE OFF)
# FindCURL can prefer Homebrew's per-configuration libraries even when the
# generic CURL_LIBRARY points at the SDK. Link the SDK stub directly so the
# distributed client and server load Apple's /usr/lib/libcurl.4.dylib.
if(APPLE)
  set(_oberin_sdk "${CMAKE_OSX_SYSROOT}")
  if(NOT IS_DIRECTORY "${_oberin_sdk}")
    execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
      OUTPUT_VARIABLE _oberin_sdk OUTPUT_STRIP_TRAILING_WHITESPACE)
  endif()
  if(EXISTS "${_oberin_sdk}/usr/lib/libcurl.tbd" AND EXISTS "${_oberin_sdk}/usr/include/curl/curl.h")
    add_library(CURL::libcurl SHARED IMPORTED GLOBAL)
    set_target_properties(CURL::libcurl PROPERTIES
      IMPORTED_LOCATION "${_oberin_sdk}/usr/lib/libcurl.tbd"
      INTERFACE_INCLUDE_DIRECTORIES "${_oberin_sdk}/usr/include")
    message(STATUS "Using macOS SDK libcurl from ${_oberin_sdk}")
  elseif(OBERIN_REQUIRE_CURL)
    message(FATAL_ERROR "Player downloads require the macOS SDK libcurl headers and library")
  endif()
endif()

if(NOT TARGET CURL::libcurl)
  find_package(CURL QUIET)
endif()
if(TARGET CURL::libcurl)
  add_library(Oberin::Curl INTERFACE IMPORTED GLOBAL)
  set_property(TARGET Oberin::Curl PROPERTY INTERFACE_LINK_LIBRARIES CURL::libcurl)
  set(OBERIN_CURL_AVAILABLE ON)
  message(STATUS "libcurl enabled via CMake package discovery")
else()
  # pkg-config fallback is only valid for native Unix-like builds here.
  # The Windows clang-cl cross-build runs on macOS hosts, where pkg-config
  # would otherwise "find" the host's libcurl and incorrectly enable
  # OBERIN_HAVE_LIBCURL without any usable Windows headers/libs.
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND AND NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
    pkg_check_modules(OBERIN_PKG_CURL QUIET IMPORTED_TARGET libcurl)
    if(TARGET PkgConfig::OBERIN_PKG_CURL)
      add_library(Oberin::Curl INTERFACE IMPORTED GLOBAL)
      set_property(TARGET Oberin::Curl PROPERTY INTERFACE_LINK_LIBRARIES PkgConfig::OBERIN_PKG_CURL)
      set(OBERIN_CURL_AVAILABLE ON)
      message(STATUS "libcurl enabled via pkg-config discovery")
    endif()
  endif()
endif()

option(OBERIN_REQUIRE_CURL "Require built-in character creation for player downloads" OFF)
if(OBERIN_REQUIRE_CURL AND NOT OBERIN_CURL_AVAILABLE)
  message(FATAL_ERROR "Player downloads require libcurl for character creation.")
elseif(NOT OBERIN_CURL_AVAILABLE)
  message(WARNING "libcurl was not found. Built-in client character creation, remote server directories and ntfy/Discord notifications are disabled; existing-account login, local directory files and audit logs remain available. Install libcurl development files and reconfigure to enable native account creation.")
endif()

if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

set(
  OBERIN_NETWORK_PROTOCOL_VERSION_OVERRIDE
  ""
  CACHE STRING
  "Override the client/server network protocol version. Bump only for intentional compatibility breaks."
)

set(
  OBERIN_BUILD_PROVENANCE_OVERRIDE
  ""
  CACHE STRING
  "Override the build provenance string used for diagnostics only."
)

if(OBERIN_NETWORK_PROTOCOL_VERSION_OVERRIDE)
  set(OBERIN_NETWORK_PROTOCOL_VERSION "${OBERIN_NETWORK_PROTOCOL_VERSION_OVERRIDE}")
endif()

set(OBERIN_BUILD_PROVENANCE "unknown")
if(OBERIN_BUILD_PROVENANCE_OVERRIDE)
  set(OBERIN_BUILD_PROVENANCE "${OBERIN_BUILD_PROVENANCE_OVERRIDE}")
else()
  find_package(Git QUIET)
  if(GIT_FOUND)
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_SOURCE_DIR}" rev-parse --short=12 HEAD
      RESULT_VARIABLE OBERIN_GIT_REV_PARSE_RESULT
      OUTPUT_VARIABLE OBERIN_GIT_REV_PARSE_OUTPUT
      ERROR_QUIET
      OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(OBERIN_GIT_REV_PARSE_RESULT EQUAL 0 AND NOT "${OBERIN_GIT_REV_PARSE_OUTPUT}" STREQUAL "")
      set(OBERIN_BUILD_PROVENANCE "${OBERIN_GIT_REV_PARSE_OUTPUT}")
    endif()
  endif()
endif()

message(STATUS "Oberin network protocol version: ${OBERIN_NETWORK_PROTOCOL_VERSION}")
message(STATUS "Oberin build provenance: ${OBERIN_BUILD_PROVENANCE}")

if(APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
  set(OBERIN_MINIMUM_SYSTEM_PLIST
    "<key>LSMinimumSystemVersion</key>\n\t<string>${CMAKE_OSX_DEPLOYMENT_TARGET}</string>")
endif()

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/src/OberinVersion.h.in"
  "${CMAKE_BINARY_DIR}/generated/OberinVersion.h"
  @ONLY
)
# Build provenance is diagnostics-only. Keep it out of the shared version
# header so commit changes do not invalidate most translation units.
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/src/OberinBuildProvenance.h.in"
  "${CMAKE_BINARY_DIR}/generated/OberinBuildProvenance.h"
  @ONLY
)
include_directories("${CMAKE_BINARY_DIR}/generated")

# Set C and C++ standards
set(CMAKE_C_STANDARD           11)
set(CMAKE_C_STANDARD_REQUIRED  ON)
set(CMAKE_CXX_STANDARD         20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# CI toggle: treat compile warnings as errors for Oberin-owned targets.
# Can be enabled via environment variable OBERIN_WARNINGS_AS_ERRORS=ON.
if(DEFINED ENV{OBERIN_WARNINGS_AS_ERRORS} AND NOT "$ENV{OBERIN_WARNINGS_AS_ERRORS}" STREQUAL "")
  set(OBERIN_WARNINGS_AS_ERRORS "$ENV{OBERIN_WARNINGS_AS_ERRORS}" CACHE BOOL "Treat compile warnings as errors for Oberin/POMME targets" FORCE)
else()
  option(OBERIN_WARNINGS_AS_ERRORS "Treat compile warnings as errors for Oberin/POMME targets" OFF)
endif()

# Local parity toggle: add extra portability warnings to better mirror
# failures typically surfaced by clang-cl + MSVC/UCRT in Windows CI.
if(DEFINED ENV{OBERIN_STRICT_LOCAL_PARITY} AND NOT "$ENV{OBERIN_STRICT_LOCAL_PARITY}" STREQUAL "")
  set(OBERIN_STRICT_LOCAL_PARITY "$ENV{OBERIN_STRICT_LOCAL_PARITY}" CACHE BOOL "Enable extra portability warnings for local parity checks" FORCE)
else()
  option(OBERIN_STRICT_LOCAL_PARITY "Enable extra portability warnings for local parity checks" OFF)
endif()

# Apply warning-as-error consistently to Oberin-owned C/C++ targets (apps + tests).
# External dependencies (POMME/OpenPlay) are handled via their own CMake options.
if(OBERIN_WARNINGS_AS_ERRORS)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    add_compile_options(
      $<$<COMPILE_LANGUAGE:C>:/WX>
      $<$<COMPILE_LANGUAGE:CXX>:/WX>
    )
  else()
    add_compile_options(
      $<$<COMPILE_LANGUAGE:C>:-Werror>
      $<$<COMPILE_LANGUAGE:CXX>:-Werror>
    )
  endif()
endif()

if(OBERIN_STRICT_LOCAL_PARITY)
  message(STATUS "OBERIN_STRICT_LOCAL_PARITY enabled: applying extra portability warnings")

  if(NOT (MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC"))
    add_compile_options(
      $<$<COMPILE_LANGUAGE:C>:-Wpointer-to-int-cast>
      $<$<COMPILE_LANGUAGE:CXX>:-Wpointer-to-int-cast>
      $<$<COMPILE_LANGUAGE:C>:-Wint-to-pointer-cast>
      $<$<COMPILE_LANGUAGE:CXX>:-Wint-to-pointer-cast>
      $<$<COMPILE_LANGUAGE:C>:-Wdeprecated-declarations>
      $<$<COMPILE_LANGUAGE:CXX>:-Wdeprecated-declarations>
      $<$<COMPILE_LANGUAGE:C>:-Wformat>
      $<$<COMPILE_LANGUAGE:CXX>:-Wformat>
      $<$<COMPILE_LANGUAGE:C>:-Wformat-security>
      $<$<COMPILE_LANGUAGE:CXX>:-Wformat-security>
      $<$<COMPILE_LANGUAGE:C>:-Wmultichar>
      $<$<COMPILE_LANGUAGE:CXX>:-Wmultichar>
      $<$<COMPILE_LANGUAGE:CXX>:-Wmain>
    )
  endif()
endif()

# Windows MSVC-style toolchains: force UTF-8 source decoding/encoding.
# Prevents mojibake in string literals (e.g. timing labels) when building via clang-cl or cl.
if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
  add_compile_options(
    $<$<COMPILE_LANGUAGE:C>:/utf-8>
    $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
  )
endif()

# Build flags differ for MSVC-style compilers vs GNU/Clang toolchains.
# Keep this as the single source of truth; subprojects (including generated
# lib/imgui/CMakeLists.txt) must consume OBERIN_RELEASE_OPT_LEVEL_FLAG instead
# of hardcoding /O2 or -O3.
if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
  set(OBERIN_RELEASE_OPT_LEVEL_FLAG "/O2")
  set(OBERIN_RELEASE_C_FLAGS "${OBERIN_RELEASE_OPT_LEVEL_FLAG} /DNDEBUG")
  set(OBERIN_RELEASE_CXX_FLAGS "${OBERIN_RELEASE_OPT_LEVEL_FLAG} /DNDEBUG")
  set(OBERIN_DEBUG_C_FLAGS "/Z7 /Od")
  set(OBERIN_DEBUG_CXX_FLAGS "/Z7 /Od")
  set(OBERIN_DEBUG_C_FLAGS_DEBUG "/Z7")
  set(OBERIN_DEBUG_CXX_FLAGS_DEBUG "/Z7")
else()
  # Use -Og for Debug builds (optimize for debugging experience)
  # Provides fast iteration (~0.4s startup) while maintaining debuggability
  # Much better than -O0 (8.6s startup) for daily development
  set(OBERIN_RELEASE_OPT_LEVEL_FLAG "-O3")
  set(OBERIN_RELEASE_C_FLAGS "${OBERIN_RELEASE_OPT_LEVEL_FLAG} -DNDEBUG")
  set(OBERIN_RELEASE_CXX_FLAGS "${OBERIN_RELEASE_OPT_LEVEL_FLAG} -DNDEBUG")
  set(OBERIN_DEBUG_C_FLAGS "-g -Og")
  set(OBERIN_DEBUG_CXX_FLAGS "-g -Og")
  set(OBERIN_DEBUG_C_FLAGS_DEBUG "-g")
  set(OBERIN_DEBUG_CXX_FLAGS_DEBUG "-g")
endif()

set(CMAKE_C_FLAGS_RELEASE   "${OBERIN_RELEASE_C_FLAGS}")
set(CMAKE_CXX_FLAGS_RELEASE "${OBERIN_RELEASE_CXX_FLAGS}")
set(CMAKE_C_FLAGS_DEBUG     "${OBERIN_DEBUG_C_FLAGS}")
set(CMAKE_CXX_FLAGS_DEBUG   "${OBERIN_DEBUG_CXX_FLAGS}")

# Compiler options for Xcode builds
if(CMAKE_GENERATOR STREQUAL "Xcode")
  add_compile_options(-ferror-limit=0)
  # Remove Xcode's automatic warning suppressions to match Ninja build strictness
  add_compile_options(-Wreturn-type -Wno-unused-function -Wno-unused-variable)
  
  # Corral all Xcode build artifacts into build directory
  set(CMAKE_XCODE_ATTRIBUTE_OBJROOT "${CMAKE_BINARY_DIR}/DerivedData")
  set(CMAKE_XCODE_ATTRIBUTE_SYMROOT "${CMAKE_BINARY_DIR}/BuiltProducts")
endif()

include(ExternalProject)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/oberin_external_cache_paths.cmake")

# External dependency update mode:
# - ON (default): skip remote update checks during incremental local builds.
# - OFF: allow update steps (useful for explicit full-refresh workflows).
if(DEFINED ENV{OBERIN_EXTERNAL_UPDATE_DISCONNECTED} AND NOT "$ENV{OBERIN_EXTERNAL_UPDATE_DISCONNECTED}" STREQUAL "")
  set(
    OBERIN_EXTERNAL_UPDATE_DISCONNECTED
    "$ENV{OBERIN_EXTERNAL_UPDATE_DISCONNECTED}"
    CACHE BOOL "Disconnect ExternalProject update steps for faster incremental builds"
    FORCE
  )
else()
  option(
    OBERIN_EXTERNAL_UPDATE_DISCONNECTED
    "Disconnect ExternalProject update steps for faster incremental builds"
    ON
  )
endif()

set_property(DIRECTORY PROPERTY EP_UPDATE_DISCONNECTED "${OBERIN_EXTERNAL_UPDATE_DISCONNECTED}")
if(OBERIN_EXTERNAL_UPDATE_DISCONNECTED)
  message(STATUS "ExternalProject update steps are disconnected (incremental mode)")
else()
  message(STATUS "ExternalProject update steps are enabled (refresh mode)")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # Linux builds always target desktop GUI-capable SDL artifacts.
  # This intentionally requires X11/Wayland development dependencies on runners.
  set(OBERIN_LINUX_SDL_UNIX_CONSOLE_BUILD_ARG -DSDL_UNIX_CONSOLE_BUILD=OFF)
endif()

###
### Optional ExternalProject CMake args (when toolchain variables are set)
###

# Avoid generator-expression empty strings, which trigger:
# "Ignoring empty string (\"\") provided on the command line."
unset(EXTERNAL_OPTIONAL_CMAKE_ARGS)
unset(EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS)
set(OBERIN_EXTERNAL_PROPAGATE_COMPILER_LAUNCHERS_DEFAULT OFF)
option(
  OBERIN_EXTERNAL_PROPAGATE_COMPILER_LAUNCHERS
  "Forward compiler launchers into ExternalProject child configures/builds"
  ${OBERIN_EXTERNAL_PROPAGATE_COMPILER_LAUNCHERS_DEFAULT}
)
set(OBERIN_EXTERNAL_PROPAGATE_TRY_COMPILE_PLATFORM_VARIABLES_DEFAULT OFF)
option(
  OBERIN_EXTERNAL_PROPAGATE_TRY_COMPILE_PLATFORM_VARIABLES
  "Forward try_compile platform variables into ExternalProject child projects"
  ${OBERIN_EXTERNAL_PROPAGATE_TRY_COMPILE_PLATFORM_VARIABLES_DEFAULT}
)
if(CMAKE_C_COMPILER_TARGET)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_C_COMPILER_TARGET=${CMAKE_C_COMPILER_TARGET}")
endif()
if(CMAKE_CXX_COMPILER_TARGET)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_CXX_COMPILER_TARGET=${CMAKE_CXX_COMPILER_TARGET}")
endif()
if(CMAKE_RC_COMPILER)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_RC_COMPILER:FILEPATH=${CMAKE_RC_COMPILER}")
endif()
if(CMAKE_MT)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_MT:FILEPATH=${CMAKE_MT}")
endif()
if(CMAKE_MSVC_RUNTIME_LIBRARY)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_MSVC_RUNTIME_LIBRARY=${CMAKE_MSVC_RUNTIME_LIBRARY}")
endif()
if(CMAKE_MAKE_PROGRAM)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_MAKE_PROGRAM:FILEPATH=${CMAKE_MAKE_PROGRAM}")
endif()
if(CMAKE_TOOLCHAIN_FILE)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}")
endif()
if(OBERIN_EXTERNAL_PROPAGATE_COMPILER_LAUNCHERS AND CMAKE_C_COMPILER_LAUNCHER)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_C_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}")
  # SDL3 and a few Apple-only external deps compile Objective-C sources under
  # clang; reuse the C launcher there so those files share the same cache path.
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_OBJC_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}")
endif()
if(OBERIN_EXTERNAL_PROPAGATE_COMPILER_LAUNCHERS AND CMAKE_CXX_COMPILER_LAUNCHER)
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_CXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}")
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_ARGS "-DCMAKE_OBJCXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}")
endif()
if(OBERIN_EXTERNAL_PROPAGATE_TRY_COMPILE_PLATFORM_VARIABLES AND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES)
  list(JOIN CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ";" EXTERNAL_TRY_COMPILE_PLATFORM_VARIABLES)
  string(REPLACE ";" "\\;" EXTERNAL_TRY_COMPILE_PLATFORM_VARIABLES_ESCAPED "${EXTERNAL_TRY_COMPILE_PLATFORM_VARIABLES}")
  # ExternalProject configure steps run in separate CMake processes, so they
  # must be told which launcher-related variables to propagate into their own
  # try_compile probes as well. Use CMAKE_CACHE_ARGS so the semicolon list lands
  # in the child cache intact instead of being split into extra CLI arguments.
  list(APPEND EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS "-DCMAKE_TRY_COMPILE_PLATFORM_VARIABLES:STRING=${EXTERNAL_TRY_COMPILE_PLATFORM_VARIABLES_ESCAPED}")
endif()
unset(EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK)
if(EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS)
  set(EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK
    CMAKE_CACHE_ARGS
    ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS}
  )
endif()

# On Apple builds, a translated CMake process can report x86_64 even
# when targeting arm64, so do not forward CMAKE_SYSTEM_PROCESSOR there.
unset(EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS)
if(CMAKE_SYSTEM_PROCESSOR AND NOT APPLE)
  list(APPEND EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS "-DCMAKE_SYSTEM_PROCESSOR=${CMAKE_SYSTEM_PROCESSOR}")
endif()

unset(EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS)
if(WIN32)
  # Windows cross-target builds must not inherit host
  # macOS SDK/arch settings from the parent configure environment.
  list(APPEND EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS
    "-DCMAKE_OSX_ARCHITECTURES="
    "-DCMAKE_OSX_DEPLOYMENT_TARGET="
    "-DCMAKE_OSX_SYSROOT="
  )
elseif(NOT WIN32)
  if(CMAKE_OSX_ARCHITECTURES)
    list(APPEND EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS "-DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}")
  endif()
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    list(APPEND EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  if(CMAKE_OSX_SYSROOT)
    list(APPEND EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS "-DCMAKE_OSX_SYSROOT=${CMAKE_OSX_SYSROOT}")
  endif()
endif()

###
### Install SDL3 with separate Debug/Release builds
###

if(APPLE)
  set(SDL3_NONWIN_LIB_BASENAME "libSDL3.0")
else()
  set(SDL3_NONWIN_LIB_BASENAME "libSDL3")
endif()

set(OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE SHARED)

unset(SDL3_OPTIONAL_PATCH_COMMAND)
if(APPLE)
  set(SDL3_OPTIONAL_PATCH_COMMAND
    PATCH_COMMAND
      ${CMAKE_COMMAND}
        -DSOURCE_DIR=<SOURCE_DIR>
        -DPATCH_FILE=${CMAKE_SOURCE_DIR}/tools/patches/sdl3-coreaudio-optional-recording-device-detection.patch
        -P ${CMAKE_SOURCE_DIR}/tools/ci/apply_git_patch_if_needed.cmake
  )
endif()

# Reuse one SDL3 checkout per tuple so Debug/Release/ASan builds share the
# downloaded source even when build outputs are cached independently.
oberin_external_source_dir(SDL3_SOURCE_DIR thirdparty sdl3 sdl3)
oberin_external_prefix(SDL3_SOURCE_PREFIX thirdparty SDL3_Source sdl3)

# One target owns the shared SDL3 checkout so config-specific variants cannot
# race each other while removing/cloning the same source directory.
ExternalProject_Add(SDL3_Source
  PREFIX             ${SDL3_SOURCE_PREFIX}
  SOURCE_DIR         ${SDL3_SOURCE_DIR}
  GIT_REPOSITORY     https://github.com/libsdl-org/SDL.git
  GIT_TAG            release-3.2.10
  GIT_SHALLOW        TRUE
  UPDATE_COMMAND     ""
  CONFIGURE_COMMAND  ""
  BUILD_COMMAND      ""
  INSTALL_COMMAND    ""
  TEST_COMMAND       ""
  ${SDL3_OPTIONAL_PATCH_COMMAND}

  LOG_DOWNLOAD       OFF
  LOG_UPDATE         OFF
  LOG_PATCH          OFF
)

# SDL3 Debug build (with debug symbols)
oberin_external_install_dir(SDL3_DEBUG_INSTALL_DIR thirdparty sdl3_debug sdl3)
oberin_external_prefix(SDL3_DEBUG_PREFIX thirdparty SDL3_Debug sdl3)

ExternalProject_Add(SDL3_Debug
  PREFIX             ${SDL3_DEBUG_PREFIX}
  SOURCE_DIR         ${SDL3_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_DEBUG_INSTALL_DIR}
  DEPENDS            SDL3_Source
  DOWNLOAD_COMMAND   ""
  
  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${OPENPLAY_NATIVE_DISABLE_LAUNCHER_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_INSTALL_PREFIX=${SDL3_DEBUG_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS=${OBERIN_DEBUG_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_DEBUG_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_DEBUG=${OBERIN_DEBUG_C_FLAGS_DEBUG}"
    "-DCMAKE_CXX_FLAGS_DEBUG=${OBERIN_DEBUG_CXX_FLAGS_DEBUG}"
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DSDL_TESTS=OFF
    -DSDL_EXAMPLES=OFF
    -DSDL_DISABLE_INSTALL_DOCS=ON
    ${OBERIN_LINUX_SDL_UNIX_CONSOLE_BUILD_ARG}
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_DEBUG_INSTALL_DIR}/lib/SDL3.lib,${SDL3_DEBUG_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}>
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_DEBUG_INSTALL_DIR}/bin/SDL3.dll,>
    ${SDL3_DEBUG_INSTALL_DIR}/include/SDL3/SDL.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# SDL3 Release build (no debug symbols)
oberin_external_install_dir(SDL3_RELEASE_INSTALL_DIR thirdparty sdl3_release sdl3)
oberin_external_prefix(SDL3_RELEASE_PREFIX thirdparty SDL3_Release sdl3)

ExternalProject_Add(SDL3_Release
  PREFIX             ${SDL3_RELEASE_PREFIX}
  SOURCE_DIR         ${SDL3_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_RELEASE_INSTALL_DIR}
  DEPENDS            SDL3_Source
  DOWNLOAD_COMMAND   ""
  
  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${SDL3_RELEASE_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_RELEASE_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_RELEASE=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS_RELEASE=${OBERIN_RELEASE_CXX_FLAGS}"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=3
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DSDL_TESTS=OFF
    -DSDL_EXAMPLES=OFF
    -DSDL_DISABLE_INSTALL_DOCS=ON
    ${OBERIN_LINUX_SDL_UNIX_CONSOLE_BUILD_ARG}
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_RELEASE_INSTALL_DIR}/lib/SDL3.lib,${SDL3_RELEASE_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}>
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_RELEASE_INSTALL_DIR}/bin/SDL3.dll,>
    ${SDL3_RELEASE_INSTALL_DIR}/include/SDL3/SDL.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# SDL3 ASan build (instrumented with AddressSanitizer)
oberin_external_install_dir(SDL3_ASAN_INSTALL_DIR thirdparty sdl3_asan sdl3)
oberin_external_prefix(SDL3_ASAN_PREFIX thirdparty SDL3_ASan sdl3)

ExternalProject_Add(SDL3_ASan
  PREFIX             ${SDL3_ASAN_PREFIX}
  SOURCE_DIR         ${SDL3_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_ASAN_INSTALL_DIR}
  DEPENDS            SDL3_Source
  DOWNLOAD_COMMAND   ""
  
  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${SDL3_ASAN_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_MODULE_LINKER_FLAGS=-fsanitize=address"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=0
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DSDL_TESTS=OFF
    -DSDL_EXAMPLES=OFF
    -DSDL_DISABLE_INSTALL_DOCS=ON
    ${OBERIN_LINUX_SDL_UNIX_CONSOLE_BUILD_ARG}
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_ASAN_INSTALL_DIR}/lib/SDL3.lib,${SDL3_ASAN_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}>
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_ASAN_INSTALL_DIR}/bin/SDL3.dll,>
    ${SDL3_ASAN_INSTALL_DIR}/include/SDL3/SDL.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

add_library(SDL3::SDL3_ASan ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED GLOBAL)
if(WIN32)
  set_target_properties(SDL3::SDL3_ASan PROPERTIES
    IMPORTED_LOCATION            "${SDL3_ASAN_INSTALL_DIR}/bin/SDL3.dll"
    IMPORTED_IMPLIB              "${SDL3_ASAN_INSTALL_DIR}/lib/SDL3.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_ASAN_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_ASAN_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3::SDL3_ASan PROPERTIES
    IMPORTED_LOCATION            "${SDL3_ASAN_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_ASAN_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_ASAN_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3::SDL3_ASan SDL3_ASan)

# This fixes an issue where the configuration step requires the include folder to already exist
file(MAKE_DIRECTORY "${SDL3_DEBUG_INSTALL_DIR}/include")
file(MAKE_DIRECTORY "${SDL3_RELEASE_INSTALL_DIR}/include")
file(MAKE_DIRECTORY "${SDL3_ASAN_INSTALL_DIR}/include")

add_library(SDL3::SDL3_Debug ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED)
if(WIN32)
  set_target_properties(SDL3::SDL3_Debug PROPERTIES
    IMPORTED_LOCATION            "${SDL3_DEBUG_INSTALL_DIR}/bin/SDL3.dll"
    IMPORTED_IMPLIB              "${SDL3_DEBUG_INSTALL_DIR}/lib/SDL3.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_DEBUG_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3::SDL3_Debug PROPERTIES
    IMPORTED_LOCATION            "${SDL3_DEBUG_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_DEBUG_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3::SDL3_Debug SDL3_Debug)

add_library(SDL3::SDL3_Release ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED)
if(WIN32)
  set_target_properties(SDL3::SDL3_Release PROPERTIES
    IMPORTED_LOCATION            "${SDL3_RELEASE_INSTALL_DIR}/bin/SDL3.dll"
    IMPORTED_IMPLIB              "${SDL3_RELEASE_INSTALL_DIR}/lib/SDL3.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_RELEASE_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3::SDL3_Release PROPERTIES
    IMPORTED_LOCATION            "${SDL3_RELEASE_INSTALL_DIR}/lib/${SDL3_NONWIN_LIB_BASENAME}${CMAKE_SHARED_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_RELEASE_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3::SDL3_Release SDL3_Release)

### 
### Finish installing SDL3
###

### 
### Dear ImGui (git subtree at lib/imgui/)
###

# Create CMakeLists.txt for Dear ImGui with separate Debug/Release targets.
# NOTE: lib/imgui/CMakeLists.txt is generated from this template at configure
# time; keep platform flag logic here so reviewers don't accidentally patch the
# generated file with toolchain-specific hardcoded values.
set(IMGUI_CMAKE_CONTENT "
cmake_minimum_required(VERSION 3.13)
project(imgui CXX)

# Export compile commands for language server support
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Source files for both versions
set(IMGUI_SOURCES
    imgui.cpp
    imgui_demo.cpp
    imgui_draw.cpp
    imgui_tables.cpp
    imgui_widgets.cpp
    backends/imgui_impl_sdl3.cpp
    backends/imgui_impl_sdlrenderer3.cpp
)

# This file is generated by OberinGame/CMakeLists.txt.
# Keep release optimization flag toolchain-correct:
# - MSVC-style compilers need /O2
# - GNU/Clang-style compilers need -O3
# If parent project didn't provide OBERIN_RELEASE_OPT_LEVEL_FLAG, derive it.
if(NOT DEFINED OBERIN_RELEASE_OPT_LEVEL_FLAG)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES \"MSVC\" OR CMAKE_CXX_SIMULATE_ID MATCHES \"MSVC\")
    set(OBERIN_RELEASE_OPT_LEVEL_FLAG \"/O2\")
  else()
    set(OBERIN_RELEASE_OPT_LEVEL_FLAG \"-O3\")
  endif()
endif()

# Create Dear ImGui Debug library
add_library(imgui_debug STATIC \${IMGUI_SOURCES})
target_include_directories(imgui_debug PUBLIC . backends/)
target_link_libraries(imgui_debug PUBLIC SDL3::SDL3_Debug)
target_compile_features(imgui_debug PUBLIC cxx_std_11)
target_compile_definitions(imgui_debug PUBLIC DEBUG=1)
if(MSVC)
    target_compile_options(imgui_debug PUBLIC /Z7 /Od)
else()
    target_compile_options(imgui_debug PUBLIC -g -Og)
endif()

# Create Dear ImGui Release library
add_library(imgui_release STATIC \${IMGUI_SOURCES})
target_include_directories(imgui_release PUBLIC . backends/)
target_link_libraries(imgui_release PUBLIC SDL3::SDL3_Release)
target_compile_features(imgui_release PUBLIC cxx_std_11)
target_compile_definitions(imgui_release PUBLIC NDEBUG=1)
# Do not hardcode /O2 or -O3 here; use shared toolchain-aware flag.
target_compile_options(imgui_release PUBLIC \${OBERIN_RELEASE_OPT_LEVEL_FLAG})

# Create Dear ImGui ASan library (instrumented with AddressSanitizer)
add_library(imgui_asan STATIC \${IMGUI_SOURCES})
target_include_directories(imgui_asan PUBLIC . backends/)
target_link_libraries(imgui_asan PUBLIC SDL3::SDL3_ASan)
target_compile_features(imgui_asan PUBLIC cxx_std_11)
target_compile_definitions(imgui_asan PUBLIC DEBUG=1)
target_compile_options(imgui_asan PUBLIC -g -O0 -fsanitize=address -fno-omit-frame-pointer)
target_link_options(imgui_asan PUBLIC -fsanitize=address)

# Create alias for backward compatibility (defaults to release)
add_library(imgui ALIAS imgui_release)
")

# Write CMakeLists.txt to Dear ImGui subtree
file(WRITE "${CMAKE_SOURCE_DIR}/lib/imgui/CMakeLists.txt" "${IMGUI_CMAKE_CONTENT}")

# Add Dear ImGui as subdirectory (like POMME)
add_subdirectory(lib/imgui)

###
### Install Freetype with separate Debug/Release builds
###

# Keep one shared FreeType checkout per tuple; the build and install outputs
# remain config-specific, but source downloads no longer duplicate.
oberin_external_source_dir(FREETYPE_SOURCE_DIR thirdparty freetype freetype)
oberin_external_prefix(FREETYPE_SOURCE_PREFIX thirdparty Freetype_Source freetype)

ExternalProject_Add(Freetype_Source
  GIT_REPOSITORY     https://gitlab.freedesktop.org/freetype/freetype.git
  GIT_TAG            VER-2-14-1
  PREFIX             ${FREETYPE_SOURCE_PREFIX}
  SOURCE_DIR         ${FREETYPE_SOURCE_DIR}
  CONFIGURE_COMMAND  ""
  BUILD_COMMAND      ""
  INSTALL_COMMAND    ""
  TEST_COMMAND       ""

  LOG_DOWNLOAD       OFF
  LOG_UPDATE         OFF
  LOG_PATCH          OFF
)

# Freetype Debug build (with debug symbols)
oberin_external_install_dir(FREETYPE_DEBUG_INSTALL_DIR thirdparty freetype_debug freetype)
oberin_external_prefix(FREETYPE_DEBUG_PREFIX thirdparty Freetype_Debug freetype)

ExternalProject_Add(Freetype_Debug
  PREFIX             ${FREETYPE_DEBUG_PREFIX}
  SOURCE_DIR         ${FREETYPE_SOURCE_DIR}
  INSTALL_DIR        ${FREETYPE_DEBUG_INSTALL_DIR}
  DEPENDS            Freetype_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_INSTALL_PREFIX=${FREETYPE_DEBUG_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS=${OBERIN_DEBUG_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_DEBUG_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_DEBUG=${OBERIN_DEBUG_C_FLAGS_DEBUG}"
    "-DCMAKE_CXX_FLAGS_DEBUG=${OBERIN_DEBUG_CXX_FLAGS_DEBUG}"
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DFT_DISABLE_ZLIB=ON
    -DFT_DISABLE_BZIP2=ON
    -DFT_DISABLE_PNG=ON
    -DFT_DISABLE_HARFBUZZ=ON
    -DFT_DISABLE_BROTLI=ON
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    # FreeType Debug uses 'd' postfix on ALL platforms (Windows: freetyped.lib, Unix: libfreetyped.a)
    # This is because FreeType's CMake sets DEBUG_POSTFIX=d for debug builds
    $<IF:$<PLATFORM_ID:Windows>,${FREETYPE_DEBUG_INSTALL_DIR}/lib/freetyped.lib,${FREETYPE_DEBUG_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2/freetype/freetype.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# Freetype Release build (no debug symbols)
oberin_external_install_dir(FREETYPE_RELEASE_INSTALL_DIR thirdparty freetype_release freetype)
oberin_external_prefix(FREETYPE_RELEASE_PREFIX thirdparty Freetype_Release freetype)
if(WIN32)
  set(FREETYPE_RELEASE_LIBRARY_FILE "freetype.lib")
else()
  # Unix static release naming uses no debug postfix.
  set(FREETYPE_RELEASE_LIBRARY_FILE "libfreetype${CMAKE_STATIC_LIBRARY_SUFFIX}")
endif()

ExternalProject_Add(Freetype_Release
  PREFIX             ${FREETYPE_RELEASE_PREFIX}
  SOURCE_DIR         ${FREETYPE_SOURCE_DIR}
  INSTALL_DIR        ${FREETYPE_RELEASE_INSTALL_DIR}
  DEPENDS            Freetype_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${FREETYPE_RELEASE_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_RELEASE_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_RELEASE=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS_RELEASE=${OBERIN_RELEASE_CXX_FLAGS}"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=3
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DFT_DISABLE_ZLIB=ON
    -DFT_DISABLE_BZIP2=ON
    -DFT_DISABLE_PNG=ON
    -DFT_DISABLE_HARFBUZZ=ON
    -DFT_DISABLE_BROTLI=ON
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    ${FREETYPE_RELEASE_INSTALL_DIR}/lib/${FREETYPE_RELEASE_LIBRARY_FILE}
    ${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2/freetype/freetype.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# Freetype ASan build (instrumented with AddressSanitizer)
oberin_external_install_dir(FREETYPE_ASAN_INSTALL_DIR thirdparty freetype_asan freetype)
oberin_external_prefix(FREETYPE_ASAN_PREFIX thirdparty Freetype_ASan freetype)

ExternalProject_Add(Freetype_ASan
  PREFIX             ${FREETYPE_ASAN_PREFIX}
  SOURCE_DIR         ${FREETYPE_SOURCE_DIR}
  INSTALL_DIR        ${FREETYPE_ASAN_INSTALL_DIR}
  DEPENDS            Freetype_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${FREETYPE_ASAN_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS=-g -Og -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -Og -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DFT_DISABLE_ZLIB=ON
    -DFT_DISABLE_BZIP2=ON
    -DFT_DISABLE_PNG=ON
    -DFT_DISABLE_HARFBUZZ=ON
    -DFT_DISABLE_BROTLI=ON
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    # ASan builds use Debug-like naming with 'd' postfix on all platforms
    ${FREETYPE_ASAN_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}
    ${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2/freetype/freetype.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# Create imported library targets for Freetype
# Platform-specific library naming: Windows uses .lib, Unix uses lib*.a
# All Debug/ASan builds use 'd' postfix (freetyped.lib or libfreetyped.a)
add_library(Freetype::Freetype_ASan UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(Freetype::Freetype_ASan PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_ASAN_INSTALL_DIR}/lib/freetyped.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2>"
  )
else()
  set_target_properties(Freetype::Freetype_ASan PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_ASAN_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2>"
  )
endif()
add_dependencies(Freetype::Freetype_ASan Freetype_ASan)

# This fixes an issue where the configuration step requires the include folder to already exist
file(MAKE_DIRECTORY "${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2")
file(MAKE_DIRECTORY "${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2")
file(MAKE_DIRECTORY "${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2")

add_library(Freetype::Freetype_Debug UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(Freetype::Freetype_Debug PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_DEBUG_INSTALL_DIR}/lib/freetyped.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2>"
  )
else()
  set_target_properties(Freetype::Freetype_Debug PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_DEBUG_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2>"
  )
endif()
add_dependencies(Freetype::Freetype_Debug Freetype_Debug)

add_library(Freetype::Freetype_Release UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(Freetype::Freetype_Release PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_RELEASE_INSTALL_DIR}/lib/freetype.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2>"
  )
else()
  set_target_properties(Freetype::Freetype_Release PROPERTIES
    IMPORTED_LOCATION            "${FREETYPE_RELEASE_INSTALL_DIR}/lib/${FREETYPE_RELEASE_LIBRARY_FILE}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2>;$<INSTALL_INTERFACE:${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2>"
  )
endif()
add_dependencies(Freetype::Freetype_Release Freetype_Release)

### 
### Finish installing Freetype
###


### 
### Install SDL3_TTF with separate Debug/Release builds
###

if(WIN32)
  set(SDL3_TTF_WINDOWS_LIB_FILE "SDL3_ttf-static.lib")
endif()

# Pin SDL3_ttf to a commit SHA so dependency identity is stable across CI
# reruns and dependency-cache keys do not churn with upstream main.
set(SDL3_TTF_GIT_TAG "053bbc89517471427748a082583c9eada55c07b5")
oberin_external_source_dir(SDL3_TTF_SOURCE_DIR thirdparty sdl3_ttf sdl3_ttf)
oberin_external_prefix(SDL3_TTF_SOURCE_PREFIX thirdparty SDL3_TTF_Source sdl3_ttf)

ExternalProject_Add(SDL3_TTF_Source
  GIT_REPOSITORY     https://github.com/libsdl-org/SDL_ttf.git
  GIT_TAG            ${SDL3_TTF_GIT_TAG}
  # Local/CI parity only needs the top-level SDL_ttf checkout here.
  # We inject freetype explicitly and disable HarfBuzz, so recursive
  # submodule fetches add network flake without affecting this build.
  GIT_SUBMODULES     ""
  PREFIX             ${SDL3_TTF_SOURCE_PREFIX}
  SOURCE_DIR         ${SDL3_TTF_SOURCE_DIR}
  CONFIGURE_COMMAND  ""
  BUILD_COMMAND      ""
  INSTALL_COMMAND    ""
  TEST_COMMAND       ""

  LOG_DOWNLOAD       OFF
  LOG_UPDATE         OFF
  LOG_PATCH          OFF
)

# SDL3_TTF Debug build (with debug symbols)
oberin_external_install_dir(SDL3_TTF_DEBUG_INSTALL_DIR thirdparty sdl3_ttf_debug sdl3_ttf)
oberin_external_prefix(SDL3_TTF_DEBUG_PREFIX thirdparty SDL3_TTF_Debug sdl3_ttf)

ExternalProject_Add(SDL3_TTF_Debug
  PREFIX             ${SDL3_TTF_DEBUG_PREFIX}
  SOURCE_DIR         ${SDL3_TTF_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_TTF_DEBUG_INSTALL_DIR}
  DEPENDS            SDL3_TTF_Source SDL3_Debug Freetype_Debug
  DOWNLOAD_COMMAND   ""

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_INSTALL_PREFIX=${SDL3_TTF_DEBUG_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS=${OBERIN_DEBUG_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_DEBUG_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_DEBUG=${OBERIN_DEBUG_C_FLAGS_DEBUG}"
    "-DCMAKE_CXX_FLAGS_DEBUG=${OBERIN_DEBUG_CXX_FLAGS_DEBUG}"
    # Xcode uses -Og via CMAKE_C/CXX_FLAGS (no override needed)
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DSDLTTF_VENDORED=OFF
    -DSDLTTF_SAMPLES=OFF
    -DSDLTTF_HARFBUZZ=OFF
    -DCMAKE_PREFIX_PATH=${SDL3_DEBUG_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_DEBUG_INSTALL_DIR}/lib/cmake/SDL3
    $<IF:$<PLATFORM_ID:Windows>,-DFREETYPE_LIBRARY=${FREETYPE_DEBUG_INSTALL_DIR}/lib/freetyped.lib,-DFREETYPE_LIBRARY=${FREETYPE_DEBUG_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}>
    -DFREETYPE_INCLUDE_DIRS=${FREETYPE_DEBUG_INSTALL_DIR}/include/freetype2
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_TTF_DEBUG_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE},${SDL3_TTF_DEBUG_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${SDL3_TTF_DEBUG_INSTALL_DIR}/include/SDL3_ttf/SDL_ttf.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# SDL3_TTF Release build (no debug symbols)
oberin_external_install_dir(SDL3_TTF_RELEASE_INSTALL_DIR thirdparty sdl3_ttf_release sdl3_ttf)
oberin_external_prefix(SDL3_TTF_RELEASE_PREFIX thirdparty SDL3_TTF_Release sdl3_ttf)

ExternalProject_Add(SDL3_TTF_Release
  PREFIX             ${SDL3_TTF_RELEASE_PREFIX}
  SOURCE_DIR         ${SDL3_TTF_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_TTF_RELEASE_INSTALL_DIR}
  DEPENDS            SDL3_TTF_Source SDL3_Release Freetype_Release
  DOWNLOAD_COMMAND   ""

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_INSTALL_PREFIX=${SDL3_TTF_RELEASE_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_RELEASE_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_RELEASE=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS_RELEASE=${OBERIN_RELEASE_CXX_FLAGS}"
    # Force Xcode optimization level
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=3
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DSDLTTF_VENDORED=OFF
    -DSDLTTF_SAMPLES=OFF
    -DSDLTTF_HARFBUZZ=OFF
    -DCMAKE_PREFIX_PATH=${SDL3_RELEASE_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_RELEASE_INSTALL_DIR}/lib/cmake/SDL3
    -DFREETYPE_LIBRARY=${FREETYPE_RELEASE_INSTALL_DIR}/lib/${FREETYPE_RELEASE_LIBRARY_FILE}
    -DFREETYPE_INCLUDE_DIRS=${FREETYPE_RELEASE_INSTALL_DIR}/include/freetype2
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_TTF_RELEASE_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE},${SDL3_TTF_RELEASE_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${SDL3_TTF_RELEASE_INSTALL_DIR}/include/SDL3_ttf/SDL_ttf.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

file(MAKE_DIRECTORY "${SDL3_TTF_DEBUG_INSTALL_DIR}/include")
file(MAKE_DIRECTORY "${SDL3_TTF_RELEASE_INSTALL_DIR}/include")

add_library(SDL3_TTF::SDL3_TTF_Debug UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(SDL3_TTF::SDL3_TTF_Debug PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_DEBUG_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_DEBUG_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3_TTF::SDL3_TTF_Debug PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_DEBUG_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_DEBUG_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3_TTF::SDL3_TTF_Debug SDL3_TTF_Debug)

add_library(SDL3_TTF::SDL3_TTF_Release UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(SDL3_TTF::SDL3_TTF_Release PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_RELEASE_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_RELEASE_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3_TTF::SDL3_TTF_Release PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_RELEASE_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_RELEASE_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3_TTF::SDL3_TTF_Release SDL3_TTF_Release)

# SDL3_TTF ASan build (instrumented with AddressSanitizer)
oberin_external_install_dir(SDL3_TTF_ASAN_INSTALL_DIR thirdparty sdl3_ttf_asan sdl3_ttf)
oberin_external_prefix(SDL3_TTF_ASAN_PREFIX thirdparty SDL3_TTF_ASan sdl3_ttf)

ExternalProject_Add(SDL3_TTF_ASan
  PREFIX             ${SDL3_TTF_ASAN_PREFIX}
  SOURCE_DIR         ${SDL3_TTF_SOURCE_DIR}
  INSTALL_DIR        ${SDL3_TTF_ASAN_INSTALL_DIR}
  DEPENDS            SDL3_TTF_Source SDL3_ASan Freetype_ASan
  DOWNLOAD_COMMAND   ""

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${SDL3_TTF_ASAN_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_MODULE_LINKER_FLAGS=-fsanitize=address"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=0
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -DSDLTTF_VENDORED=OFF
    -DSDLTTF_SAMPLES=OFF
    -DSDLTTF_HARFBUZZ=OFF
    -DCMAKE_PREFIX_PATH=${SDL3_ASAN_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_ASAN_INSTALL_DIR}/lib/cmake/SDL3
    $<IF:$<PLATFORM_ID:Windows>,-DFREETYPE_LIBRARY=${FREETYPE_ASAN_INSTALL_DIR}/lib/freetyped.lib,-DFREETYPE_LIBRARY=${FREETYPE_ASAN_INSTALL_DIR}/lib/libfreetyped${CMAKE_STATIC_LIBRARY_SUFFIX}>
    -DFREETYPE_INCLUDE_DIRS=${FREETYPE_ASAN_INSTALL_DIR}/include/freetype2
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${SDL3_TTF_ASAN_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE},${SDL3_TTF_ASAN_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${SDL3_TTF_ASAN_INSTALL_DIR}/include/SDL3_ttf/SDL_ttf.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

file(MAKE_DIRECTORY "${SDL3_TTF_ASAN_INSTALL_DIR}/include")

add_library(SDL3_TTF::SDL3_TTF_ASan UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(SDL3_TTF::SDL3_TTF_ASan PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_ASAN_INSTALL_DIR}/lib/${SDL3_TTF_WINDOWS_LIB_FILE}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_ASAN_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_ASAN_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(SDL3_TTF::SDL3_TTF_ASan PROPERTIES
    IMPORTED_LOCATION            "${SDL3_TTF_ASAN_INSTALL_DIR}/lib/libSDL3_ttf${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${SDL3_TTF_ASAN_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${SDL3_TTF_ASAN_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(SDL3_TTF::SDL3_TTF_ASan SDL3_TTF_ASan)

### 
### Finish installing SDL3_TTF
###

###
### Install libtiff with separate Debug/Release builds
###

# Keep one libtiff checkout per tuple; family-scoped build/install state can
# still diverge by config without redownloading the upstream source.
oberin_external_source_dir(TIFF_SOURCE_DIR thirdparty tiff tiff)
oberin_external_prefix(TIFF_SOURCE_PREFIX thirdparty TIFF_Source tiff)

ExternalProject_Add(TIFF_Source
  GIT_REPOSITORY     https://gitlab.com/libtiff/libtiff.git
  GIT_TAG            v4.6.0
  PREFIX             ${TIFF_SOURCE_PREFIX}
  SOURCE_DIR         ${TIFF_SOURCE_DIR}
  CONFIGURE_COMMAND  ""
  BUILD_COMMAND      ""
  INSTALL_COMMAND    ""
  TEST_COMMAND       ""

  LOG_DOWNLOAD       OFF
  LOG_UPDATE         OFF
  LOG_PATCH          OFF
)

# TIFF Debug build (with debug symbols)
oberin_external_install_dir(TIFF_DEBUG_INSTALL_DIR thirdparty tiff_debug tiff)
oberin_external_prefix(TIFF_DEBUG_PREFIX thirdparty TIFF_Debug tiff)

ExternalProject_Add(TIFF_Debug
  PREFIX             ${TIFF_DEBUG_PREFIX}
  SOURCE_DIR         ${TIFF_SOURCE_DIR}
  INSTALL_DIR        ${TIFF_DEBUG_INSTALL_DIR}
  DEPENDS            TIFF_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_INSTALL_PREFIX=${TIFF_DEBUG_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS=${OBERIN_DEBUG_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_DEBUG_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_DEBUG=${OBERIN_DEBUG_C_FLAGS_DEBUG}"
    "-DCMAKE_CXX_FLAGS_DEBUG=${OBERIN_DEBUG_CXX_FLAGS_DEBUG}"
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -Dcxx=OFF
    -Dtiff-tools=OFF
    -Dtiff-tests=OFF
    -Dtiff-docs=OFF
    -Dtiff-contrib=OFF
    -Dzlib=OFF
    -Djpeg=OFF
    -Dold-jpeg=OFF
    -Dlzma=OFF
    -Dzstd=OFF
    -Dwebp=OFF
    -Djbig=OFF
    -Dlerc=OFF
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${TIFF_DEBUG_INSTALL_DIR}/lib/tiffd.lib,${TIFF_DEBUG_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${TIFF_DEBUG_INSTALL_DIR}/include/tiffio.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# TIFF Release build (no debug symbols)
oberin_external_install_dir(TIFF_RELEASE_INSTALL_DIR thirdparty tiff_release tiff)
oberin_external_prefix(TIFF_RELEASE_PREFIX thirdparty TIFF_Release tiff)

ExternalProject_Add(TIFF_Release
  PREFIX             ${TIFF_RELEASE_PREFIX}
  SOURCE_DIR         ${TIFF_SOURCE_DIR}
  INSTALL_DIR        ${TIFF_RELEASE_INSTALL_DIR}
  DEPENDS            TIFF_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${TIFF_RELEASE_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS=${OBERIN_RELEASE_CXX_FLAGS}"
    "-DCMAKE_C_FLAGS_RELEASE=${OBERIN_RELEASE_C_FLAGS}"
    "-DCMAKE_CXX_FLAGS_RELEASE=${OBERIN_RELEASE_CXX_FLAGS}"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=3
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -Dcxx=OFF
    -Dtiff-tools=OFF
    -Dtiff-tests=OFF
    -Dtiff-docs=OFF
    -Dtiff-contrib=OFF
    -Dzlib=OFF
    -Djpeg=OFF
    -Dold-jpeg=OFF
    -Dlzma=OFF
    -Dzstd=OFF
    -Dwebp=OFF
    -Djbig=OFF
    -Dlerc=OFF
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,${TIFF_RELEASE_INSTALL_DIR}/lib/tiff.lib,${TIFF_RELEASE_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}>
    ${TIFF_RELEASE_INSTALL_DIR}/include/tiffio.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

# TIFF ASan build (instrumented with AddressSanitizer)
oberin_external_install_dir(TIFF_ASAN_INSTALL_DIR thirdparty tiff_asan tiff)
oberin_external_prefix(TIFF_ASAN_PREFIX thirdparty TIFF_ASan tiff)

ExternalProject_Add(TIFF_ASan
  PREFIX             ${TIFF_ASAN_PREFIX}
  SOURCE_DIR         ${TIFF_SOURCE_DIR}
  INSTALL_DIR        ${TIFF_ASAN_INSTALL_DIR}
  DEPENDS            TIFF_Source
  DOWNLOAD_COMMAND   ""

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_INSTALL_PREFIX=${TIFF_ASAN_INSTALL_DIR}
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_C_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_MODULE_LINKER_FLAGS=-fsanitize=address"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=0
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
    -DBUILD_SHARED_LIBS=OFF
    -Dcxx=OFF
    -Dtiff-tools=OFF
    -Dtiff-tests=OFF
    -Dtiff-docs=OFF
    -Dtiff-contrib=OFF
    -Dzlib=OFF
    -Djpeg=OFF
    -Dold-jpeg=OFF
    -Dlzma=OFF
    -Dzstd=OFF
    -Dwebp=OFF
    -Djbig=OFF
    -Dlerc=OFF
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  BUILD_BYPRODUCTS
    ${TIFF_ASAN_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}
    ${TIFF_ASAN_INSTALL_DIR}/include/tiffio.h

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

add_library(TIFF::TIFF_ASan UNKNOWN IMPORTED)
set_target_properties(TIFF::TIFF_ASan PROPERTIES
  IMPORTED_LOCATION            "${TIFF_ASAN_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}"
  INTERFACE_INCLUDE_DIRECTORIES
    "$<BUILD_INTERFACE:${TIFF_ASAN_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${TIFF_ASAN_INSTALL_DIR}/include>"
)
add_dependencies(TIFF::TIFF_ASan TIFF_ASan)

# This fixes an issue where the configuration step requires the include folder to already exist
file(MAKE_DIRECTORY "${TIFF_DEBUG_INSTALL_DIR}/include")
file(MAKE_DIRECTORY "${TIFF_RELEASE_INSTALL_DIR}/include")
file(MAKE_DIRECTORY "${TIFF_ASAN_INSTALL_DIR}/include")

add_library(TIFF::TIFF_Debug STATIC IMPORTED)
if(WIN32)
  set_target_properties(TIFF::TIFF_Debug PROPERTIES
    IMPORTED_LOCATION            "${TIFF_DEBUG_INSTALL_DIR}/lib/tiffd.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${TIFF_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${TIFF_DEBUG_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(TIFF::TIFF_Debug PROPERTIES
    IMPORTED_LOCATION            "${TIFF_DEBUG_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${TIFF_DEBUG_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${TIFF_DEBUG_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(TIFF::TIFF_Debug TIFF_Debug)

add_library(TIFF::TIFF_Release STATIC IMPORTED)
if(WIN32)
  set_target_properties(TIFF::TIFF_Release PROPERTIES
    IMPORTED_LOCATION            "${TIFF_RELEASE_INSTALL_DIR}/lib/tiff.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${TIFF_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${TIFF_RELEASE_INSTALL_DIR}/include>"
  )
else()
  set_target_properties(TIFF::TIFF_Release PROPERTIES
    IMPORTED_LOCATION            "${TIFF_RELEASE_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${TIFF_RELEASE_INSTALL_DIR}/include>;$<INSTALL_INTERFACE:${TIFF_RELEASE_INSTALL_DIR}/include>"
  )
endif()
add_dependencies(TIFF::TIFF_Release TIFF_Release)

### 
### Finish installing libtiff
###


###
### Install Pomme with separate Debug/Release builds
###

oberin_external_prefix(POMME_DEBUG_PREFIX local POMME_Debug)
oberin_external_stamp_dir(POMME_DEBUG_STAMP_DIR "${POMME_DEBUG_PREFIX}" POMME_Debug)
oberin_external_build_dir(POMME_DEBUG_EXTERNAL_BUILD_DIR "${POMME_DEBUG_PREFIX}" POMME_Debug)

# POMME Debug build (with debug symbols)
ExternalProject_Add(POMME_Debug
  PREFIX             ${POMME_DEBUG_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/pomme
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=POMME_Debug
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/pomme
    -DSTAMP_DIR=${POMME_DEBUG_STAMP_DIR}
    -DBUILD_DIR=${POMME_DEBUG_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake
  DEPENDS            SDL3_TTF_Debug TIFF_Debug
  
  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"
  
  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DTIFF_INCLUDE_DIR=${TIFF_DEBUG_INSTALL_DIR}/include
    -DTIFF_LIBRARY=${TIFF_DEBUG_INSTALL_DIR}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}tiffd${CMAKE_STATIC_LIBRARY_SUFFIX}
    -DCMAKE_PREFIX_PATH=${SDL3_DEBUG_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_DEBUG_INSTALL_DIR}/lib/cmake/SDL3
    -DSDL3_INSTALL_DIR=${SDL3_DEBUG_INSTALL_DIR}
    -DSDL3_TTF_INCLUDE_DIR=${SDL3_TTF_DEBUG_INSTALL_DIR}/include
    -DPOMME_DEBUG_SYMBOLS:BOOL=ON
    -DPOMME_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    # POMME_BUILD_TESTS=OFF prevents building tests inside the POMME ExternalProject
    # Tests are built separately via pomme_tests_debug/release/asan targets to avoid duplication
    -DPOMME_BUILD_TESTS=OFF
    -DCMAKE_BUILD_TYPE=Debug
    "-DCMAKE_C_FLAGS_DEBUG=${OBERIN_DEBUG_C_FLAGS_DEBUG}"
    "-DCMAKE_CXX_FLAGS_DEBUG=${OBERIN_DEBUG_CXX_FLAGS_DEBUG}"
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND  ""

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/Pomme.lib,<BINARY_DIR>/libPomme.a>
)

# POMME Release build (no debug symbols)
oberin_external_prefix(POMME_RELEASE_PREFIX local POMME_Release)
oberin_external_stamp_dir(POMME_RELEASE_STAMP_DIR "${POMME_RELEASE_PREFIX}" POMME_Release)
oberin_external_build_dir(POMME_RELEASE_EXTERNAL_BUILD_DIR "${POMME_RELEASE_PREFIX}" POMME_Release)

ExternalProject_Add(POMME_Release
  PREFIX             ${POMME_RELEASE_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/pomme
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=POMME_Release
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/pomme
    -DSTAMP_DIR=${POMME_RELEASE_STAMP_DIR}
    -DBUILD_DIR=${POMME_RELEASE_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake
  DEPENDS            SDL3_TTF_Release TIFF_Release

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DTIFF_INCLUDE_DIR=${TIFF_RELEASE_INSTALL_DIR}/include
    -DTIFF_LIBRARY=${TIFF_RELEASE_INSTALL_DIR}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}tiff${CMAKE_STATIC_LIBRARY_SUFFIX}
    -DCMAKE_PREFIX_PATH=${SDL3_RELEASE_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_RELEASE_INSTALL_DIR}/lib/cmake/SDL3
    -DSDL3_INSTALL_DIR=${SDL3_RELEASE_INSTALL_DIR}
    -DSDL3_TTF_INCLUDE_DIR=${SDL3_TTF_RELEASE_INSTALL_DIR}/include
    -DPOMME_DEBUG_SYMBOLS:BOOL=OFF
    -DPOMME_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    -DPOMME_BUILD_TESTS=OFF
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND ""
  
  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/Pomme.lib,<BINARY_DIR>/libPomme.a>
)

ExternalProject_Get_Property(POMME_Debug BINARY_DIR)
set(POMME_DEBUG_BINARY_DIR ${BINARY_DIR})

ExternalProject_Get_Property(POMME_Release BINARY_DIR)
set(POMME_RELEASE_BINARY_DIR ${BINARY_DIR})

# This fixes an issue where the configuration step requires the src folder to already exist
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/lib/pomme/src")



# POMME imported targets: Xcode uses per-configuration subdirectories.
# Windows Ninja: uses Pomme.lib directly (no subdirectory)
# macOS Xcode: uses Debug/libPomme.a or Release/libPomme.a
# macOS/Linux Ninja: uses libPomme.a directly (no subdirectory)
add_library(POMME::POMME_Debug STATIC IMPORTED)
if(WIN32)
  set_target_properties(POMME::POMME_Debug PROPERTIES
    IMPORTED_LOCATION            "${POMME_DEBUG_BINARY_DIR}/Pomme.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
  set_target_properties(POMME::POMME_Debug PROPERTIES
    IMPORTED_LOCATION            "${POMME_DEBUG_BINARY_DIR}/Debug/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
else()
  set_target_properties(POMME::POMME_Debug PROPERTIES
    IMPORTED_LOCATION            "${POMME_DEBUG_BINARY_DIR}/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
endif()
add_dependencies(POMME::POMME_Debug POMME_Debug)

add_library(POMME::POMME_Release STATIC IMPORTED)
if(WIN32)
  set_target_properties(POMME::POMME_Release PROPERTIES
    IMPORTED_LOCATION            "${POMME_RELEASE_BINARY_DIR}/Pomme.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
  set_target_properties(POMME::POMME_Release PROPERTIES
    IMPORTED_LOCATION            "${POMME_RELEASE_BINARY_DIR}/Release/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
else()
  set_target_properties(POMME::POMME_Release PROPERTIES
    IMPORTED_LOCATION            "${POMME_RELEASE_BINARY_DIR}/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
endif()
add_dependencies(POMME::POMME_Release POMME_Release)

# POMME ASan build (instrumented with AddressSanitizer)
oberin_external_prefix(POMME_ASAN_PREFIX local POMME_ASan)
oberin_external_stamp_dir(POMME_ASAN_STAMP_DIR "${POMME_ASAN_PREFIX}" POMME_ASan)
oberin_external_build_dir(POMME_ASAN_EXTERNAL_BUILD_DIR "${POMME_ASAN_PREFIX}" POMME_ASan)

ExternalProject_Add(POMME_ASan
  PREFIX             ${POMME_ASAN_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/pomme
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=POMME_ASan
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/pomme
    -DSTAMP_DIR=${POMME_ASAN_STAMP_DIR}
    -DBUILD_DIR=${POMME_ASAN_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake
  DEPENDS            SDL3_TTF_ASan TIFF_ASan

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS}
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DTIFF_INCLUDE_DIR=${TIFF_ASAN_INSTALL_DIR}/include
    -DTIFF_LIBRARY=${TIFF_ASAN_INSTALL_DIR}/lib/libtiff${CMAKE_STATIC_LIBRARY_SUFFIX}
    -DCMAKE_PREFIX_PATH=${SDL3_ASAN_INSTALL_DIR}
    -DSDL3_DIR=${SDL3_ASAN_INSTALL_DIR}/lib/cmake/SDL3
    -DSDL3_INSTALL_DIR=${SDL3_ASAN_INSTALL_DIR}
    -DSDL3_TTF_INCLUDE_DIR=${SDL3_TTF_ASAN_INSTALL_DIR}/include
    -DPOMME_DEBUG_SYMBOLS:BOOL=ON
    -DPOMME_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    -DPOMME_BUILD_TESTS=OFF
    "-DCMAKE_C_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_MODULE_LINKER_FLAGS=-fsanitize=address"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=0
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND ""
  
  BUILD_BYPRODUCTS
    <BINARY_DIR>/libPomme.a

  LOG_CONFIGURE      OFF
  LOG_BUILD          OFF
  LOG_INSTALL        OFF
)

ExternalProject_Get_Property(POMME_ASan BINARY_DIR)
set(POMME_ASAN_BINARY_DIR ${BINARY_DIR})

add_library(POMME::POMME_ASan UNKNOWN IMPORTED)
if(WIN32)
  set_target_properties(POMME::POMME_ASan PROPERTIES
    IMPORTED_LOCATION            "${POMME_ASAN_BINARY_DIR}/Pomme.lib"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
  set_target_properties(POMME::POMME_ASan PROPERTIES
    IMPORTED_LOCATION            "${POMME_ASAN_BINARY_DIR}/Debug/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
else()
  set_target_properties(POMME::POMME_ASan PROPERTIES
    IMPORTED_LOCATION            "${POMME_ASAN_BINARY_DIR}/libPomme.a"
    INTERFACE_INCLUDE_DIRECTORIES
      "$<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>;$<INSTALL_INTERFACE:${CMAKE_SOURCE_DIR}/lib/pomme/src>"
  )
endif()
add_dependencies(POMME::POMME_ASan POMME_ASan)

###
### Install OpenPlay with separate Debug/Release builds (like POMME)
###

# OpenPlay uses the same Apple arch/sysroot/deployment policy as other externals.
set(OPENPLAY_OSX_CMAKE_ARGS ${EXTERNAL_OPTIONAL_APPLE_CMAKE_ARGS})
unset(OPENPLAY_NATIVE_DISABLE_LAUNCHER_CMAKE_ARGS)
# Native CI uses sccache successfully for the parent Ninja graph, but the
# nested OpenPlay ExternalProject child build has still shown depfile/path
# races under native Linux release builds. Force the child configure to clear
# launcher cache entries explicitly so it cannot inherit sccache from the
# parent environment or cached toolchain variables.
list(APPEND OPENPLAY_NATIVE_DISABLE_LAUNCHER_CMAKE_ARGS
  "-DCMAKE_C_COMPILER_LAUNCHER="
  "-DCMAKE_CXX_COMPILER_LAUNCHER="
  "-DCMAKE_OBJC_COMPILER_LAUNCHER="
  "-DCMAKE_OBJCXX_COMPILER_LAUNCHER="
)
oberin_external_prefix(OPENPLAY_DEBUG_PREFIX local OpenPlay_Debug)
oberin_external_stamp_dir(OPENPLAY_DEBUG_STAMP_DIR "${OPENPLAY_DEBUG_PREFIX}" OpenPlay_Debug)
oberin_external_build_dir(OPENPLAY_DEBUG_EXTERNAL_BUILD_DIR "${OPENPLAY_DEBUG_PREFIX}" OpenPlay_Debug)

# OpenPlay Debug build (with debug symbols)
ExternalProject_Add(OpenPlay_Debug
  PREFIX             ${OPENPLAY_DEBUG_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/openplay
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=OpenPlay_Debug
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/openplay
    -DSTAMP_DIR=${OPENPLAY_DEBUG_STAMP_DIR}
    -DBUILD_DIR=${OPENPLAY_DEBUG_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${OPENPLAY_NATIVE_DISABLE_LAUNCHER_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW
    -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
    -DCMAKE_BUILD_TYPE=Debug
    ${OPENPLAY_OSX_CMAKE_ARGS}
    -DOPENPLAY_DEBUG_SYMBOLS:BOOL=ON
    -DOPENPLAY_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    # OPENPLAY_BUILD_EXAMPLES=OFF skips building demo apps to avoid code signing failures
    # The framework and tcpip module build successfully; examples are not needed for Oberin
    -DOPENPLAY_BUILD_EXAMPLES:BOOL=OFF
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND ""

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.dll,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/OpenPlay.framework/OpenPlay,<BINARY_DIR>/libOpenPlay.so>>
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.lib,>
    $<IF:$<PLATFORM_ID:Windows>,,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/tcpip.so.bundle/Contents/MacOS/tcpip.so,<BINARY_DIR>/libtcpip.so>>
)

# OpenPlay Release build (no debug symbols)  
oberin_external_prefix(OPENPLAY_RELEASE_PREFIX local OpenPlay_Release)
oberin_external_stamp_dir(OPENPLAY_RELEASE_STAMP_DIR "${OPENPLAY_RELEASE_PREFIX}" OpenPlay_Release)
oberin_external_build_dir(OPENPLAY_RELEASE_EXTERNAL_BUILD_DIR "${OPENPLAY_RELEASE_PREFIX}" OpenPlay_Release)

ExternalProject_Add(OpenPlay_Release
  PREFIX             ${OPENPLAY_RELEASE_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/openplay
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=OpenPlay_Release
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/openplay
    -DSTAMP_DIR=${OPENPLAY_RELEASE_STAMP_DIR}
    -DBUILD_DIR=${OPENPLAY_RELEASE_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${OPENPLAY_NATIVE_DISABLE_LAUNCHER_CMAKE_ARGS}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_BUILD_TYPE=Release
    ${OPENPLAY_OSX_CMAKE_ARGS}
    -DOPENPLAY_DEBUG_SYMBOLS:BOOL=OFF
    -DOPENPLAY_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    -DOPENPLAY_BUILD_EXAMPLES:BOOL=OFF
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND ""

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.dll,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/OpenPlay.framework/OpenPlay,<BINARY_DIR>/libOpenPlay.so>>
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.lib,>
    $<IF:$<PLATFORM_ID:Windows>,,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/tcpip.so.bundle/Contents/MacOS/tcpip.so,<BINARY_DIR>/libtcpip.so>>
)

# OpenPlay imported targets: handle platform/generator-specific output locations
# Windows Ninja: OpenPlay.dll + OpenPlay.lib in binary dir root
# macOS Xcode: Debug/OpenPlay.framework/OpenPlay or Release/OpenPlay.framework/OpenPlay
# macOS Ninja: OpenPlay.framework/OpenPlay in binary dir root
# Linux Ninja: libOpenPlay.so in binary dir root
function(oberin_apply_openplay_imported_common_props target_name)
  set_target_properties(${target_name} PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces"
  )
endfunction()

add_library(OpenPlay::OpenPlay_Debug ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED GLOBAL)
ExternalProject_Get_Property(OpenPlay_Debug BINARY_DIR)
set(OPENPLAY_DEBUG_BUILD_DIR "${BINARY_DIR}")
if(WIN32)
    set_target_properties(OpenPlay::OpenPlay_Debug PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.dll"
      IMPORTED_IMPLIB "${BINARY_DIR}/OpenPlay.lib"
    )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
    set_target_properties(OpenPlay::OpenPlay_Debug PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/Debug/OpenPlay.framework/OpenPlay"
    )
elseif(APPLE)
    set_target_properties(OpenPlay::OpenPlay_Debug PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.framework/OpenPlay"
    )
else()
    set_target_properties(OpenPlay::OpenPlay_Debug PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/libOpenPlay.so"
    )
endif()
oberin_apply_openplay_imported_common_props(OpenPlay::OpenPlay_Debug)
add_dependencies(OpenPlay::OpenPlay_Debug OpenPlay_Debug)

add_library(OpenPlay::OpenPlay_Release ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED GLOBAL)
ExternalProject_Get_Property(OpenPlay_Release BINARY_DIR)
set(OPENPLAY_RELEASE_BUILD_DIR "${BINARY_DIR}")
if(WIN32)
    set_target_properties(OpenPlay::OpenPlay_Release PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.dll"
      IMPORTED_IMPLIB "${BINARY_DIR}/OpenPlay.lib"
    )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
    set_target_properties(OpenPlay::OpenPlay_Release PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/Release/OpenPlay.framework/OpenPlay"
    )
elseif(APPLE)
    set_target_properties(OpenPlay::OpenPlay_Release PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.framework/OpenPlay"
    )
else()
    set_target_properties(OpenPlay::OpenPlay_Release PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/libOpenPlay.so"
    )
endif()
oberin_apply_openplay_imported_common_props(OpenPlay::OpenPlay_Release)
add_dependencies(OpenPlay::OpenPlay_Release OpenPlay_Release)

# OpenPlay ASan build (instrumented with AddressSanitizer)
oberin_external_prefix(OPENPLAY_ASAN_PREFIX local OpenPlay_ASan)
oberin_external_stamp_dir(OPENPLAY_ASAN_STAMP_DIR "${OPENPLAY_ASAN_PREFIX}" OpenPlay_ASan)
oberin_external_build_dir(OPENPLAY_ASAN_EXTERNAL_BUILD_DIR "${OPENPLAY_ASAN_PREFIX}" OpenPlay_ASan)

ExternalProject_Add(OpenPlay_ASan
  PREFIX             ${OPENPLAY_ASAN_PREFIX}
  SOURCE_DIR         ${CMAKE_SOURCE_DIR}/lib/openplay
  UPDATE_DISCONNECTED OFF
  UPDATE_COMMAND     ${CMAKE_COMMAND}
    -DLIBRARY_NAME=OpenPlay_ASan
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/lib/openplay
    -DSTAMP_DIR=${OPENPLAY_ASAN_STAMP_DIR}
    -DBUILD_DIR=${OPENPLAY_ASAN_EXTERNAL_BUILD_DIR}
    -DTOOLCHAIN_FINGERPRINT=${CMAKE_GENERATOR}|${CMAKE_SYSTEM_NAME}|${CMAKE_SYSTEM_PROCESSOR}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_TARGET}|${CMAKE_RC_COMPILER}|${CMAKE_MT}|${CMAKE_MSVC_RUNTIME_LIBRARY}|${CMAKE_OSX_ARCHITECTURES}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${CMAKE_OSX_SYSROOT}
    -P ${CMAKE_SOURCE_DIR}/cmake/check_library_changes.cmake

  CMAKE_GENERATOR "${CMAKE_GENERATOR}"
  CMAKE_GENERATOR_PLATFORM "${CMAKE_GENERATOR_PLATFORM}"
  CMAKE_GENERATOR_TOOLSET "${CMAKE_GENERATOR_TOOLSET}"

  CMAKE_ARGS
    -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
    ${EXTERNAL_OPTIONAL_CMAKE_ARGS}
    -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
    ${EXTERNAL_OPTIONAL_SYSTEM_PROCESSOR_CMAKE_ARGS}
    -DCMAKE_BUILD_TYPE=Release
    ${OPENPLAY_OSX_CMAKE_ARGS}
    "-DCMAKE_C_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_CXX_FLAGS=-g -O0 -fsanitize=address -fno-omit-frame-pointer"
    "-DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    "-DCMAKE_MODULE_LINKER_FLAGS=-fsanitize=address"
    -DCMAKE_XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL=0
    -DOPENPLAY_DEBUG_SYMBOLS:BOOL=ON
    -DOPENPLAY_WARNINGS_AS_ERRORS:BOOL=${OBERIN_WARNINGS_AS_ERRORS}
    -DOPENPLAY_BUILD_EXAMPLES:BOOL=OFF
    -DCMAKE_EXPORT_COMPILE_COMMANDS=1
  ${EXTERNAL_OPTIONAL_CMAKE_CACHE_ARGS_BLOCK}

  INSTALL_COMMAND ""

  BUILD_BYPRODUCTS
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.dll,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/OpenPlay.framework/OpenPlay,<BINARY_DIR>/libOpenPlay.so>>
    $<IF:$<PLATFORM_ID:Windows>,<BINARY_DIR>/OpenPlay.lib,>
    $<IF:$<PLATFORM_ID:Windows>,,$<IF:$<PLATFORM_ID:Darwin>,<BINARY_DIR>/tcpip.so.bundle/Contents/MacOS/tcpip.so,<BINARY_DIR>/libtcpip.so>>
)

add_library(OpenPlay::OpenPlay_ASan ${OBERIN_IMPORTED_RUNTIME_LIBRARY_TYPE} IMPORTED GLOBAL)
ExternalProject_Get_Property(OpenPlay_ASan BINARY_DIR)
set(OPENPLAY_ASAN_BUILD_DIR "${BINARY_DIR}")
if(WIN32)
    set_target_properties(OpenPlay::OpenPlay_ASan PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.dll"
      IMPORTED_IMPLIB "${BINARY_DIR}/OpenPlay.lib"
    )
elseif(CMAKE_GENERATOR STREQUAL "Xcode")
    set_target_properties(OpenPlay::OpenPlay_ASan PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/Debug/OpenPlay.framework/OpenPlay"
    )
elseif(APPLE)
    set_target_properties(OpenPlay::OpenPlay_ASan PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/OpenPlay.framework/OpenPlay"
    )
else()
    set_target_properties(OpenPlay::OpenPlay_ASan PROPERTIES
      IMPORTED_LOCATION "${BINARY_DIR}/libOpenPlay.so"
    )
endif()
oberin_apply_openplay_imported_common_props(OpenPlay::OpenPlay_ASan)
add_dependencies(OpenPlay::OpenPlay_ASan OpenPlay_ASan)

# Make POMME, OpenPlay, and Dear ImGui source files visible in Xcode IDE
if(CMAKE_GENERATOR STREQUAL "Xcode")
  # POMME sources
  file(GLOB_RECURSE POMME_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.cpp"
    "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.c"
    "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.h"
    "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.hpp"
  )
  
  # Create a custom library target for Xcode to show the sources
  add_library(POMME_SOURCES INTERFACE ${POMME_SOURCE_FILES})
  
  # Organize sources in groups for better Xcode navigation
  source_group(TREE "${CMAKE_SOURCE_DIR}/lib/pomme/src" FILES ${POMME_SOURCE_FILES})
  
  # OpenPlay sources
  file(GLOB_RECURSE OPENPLAY_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.cpp"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.c"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.h"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.hpp"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces/*.h"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces/*.hpp"
  )
  
  # Create a custom library target for Xcode to show OpenPlay sources
  add_library(OPENPLAY_SOURCES INTERFACE ${OPENPLAY_SOURCE_FILES})
  
  # Organize OpenPlay sources in groups for better Xcode navigation
  source_group(TREE "${CMAKE_SOURCE_DIR}/lib/openplay" FILES ${OPENPLAY_SOURCE_FILES})
  
  # Dear ImGui sources (already built as subdirectory, but add explicit visibility target)
  file(GLOB_RECURSE IMGUI_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/lib/imgui/*.cpp"
    "${CMAKE_SOURCE_DIR}/lib/imgui/*.c"
    "${CMAKE_SOURCE_DIR}/lib/imgui/*.h"
    "${CMAKE_SOURCE_DIR}/lib/imgui/*.hpp"
  )
  
  # Create visibility target for Dear ImGui sources
  add_library(IMGUI_SOURCES INTERFACE ${IMGUI_SOURCE_FILES})
  
  # Organize Dear ImGui sources in groups
  source_group(TREE "${CMAKE_SOURCE_DIR}/lib/imgui" FILES ${IMGUI_SOURCE_FILES})
endif()

### 
### Finish installing Pomme
###

option(BUILD_CLIENT "Build the client target" OFF)

# Option to create separate Debug/Release targets for easier Xcode scheme switching
option(CREATE_SEPARATE_DEBUG_RELEASE_TARGETS "Create separate targets for Debug and Release builds" ON)



# Automatically enable POMME debug symbols for Debug configuration
if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR "Debug" IN_LIST CMAKE_CONFIGURATION_TYPES)
  set(POMME_DEBUG_SYMBOLS_DEFAULT ON)
  set(OPENPLAY_DEBUG_SYMBOLS_DEFAULT ON)
else()
  set(POMME_DEBUG_SYMBOLS_DEFAULT OFF)
  set(OPENPLAY_DEBUG_SYMBOLS_DEFAULT OFF)
endif()

option(POMME_DEBUG_SYMBOLS "Enable debug symbols and disable optimization for POMME library debugging" ${POMME_DEBUG_SYMBOLS_DEFAULT})
option(OPENPLAY_DEBUG_SYMBOLS "Enable debug symbols and disable optimization for OpenPlay library debugging" ${OPENPLAY_DEBUG_SYMBOLS_DEFAULT})
option(BUILD_POMME_TESTS "Build POMME tests and benchmarks as Xcode targets" ON)
option(BUILD_OBERIN_TESTS "Build Oberin-specific tests for client/server gameplay code" ON)

if(BUILD_POMME_TESTS OR BUILD_OBERIN_TESTS)
  include(FetchContent)
  oberin_resolve_external_family_root(CATCH2_FAMILY_ROOT local catch2)
  if(NOT "${CATCH2_FAMILY_ROOT}" STREQUAL "")
    file(TO_CMAKE_PATH "${CATCH2_FAMILY_ROOT}/fetchcontent" _catch2_fetchcontent_base_dir)
    set(FETCHCONTENT_BASE_DIR "${_catch2_fetchcontent_base_dir}" CACHE PATH "Shared FetchContent root" FORCE)
    file(MAKE_DIRECTORY "${FETCHCONTENT_BASE_DIR}")
  endif()
  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.5.1
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    GIT_SUBMODULES_RECURSE FALSE
  )
  FetchContent_MakeAvailable(Catch2)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    foreach(catch_target Catch2 Catch2WithMain)
      if(TARGET ${catch_target})
        # Linux release builds hit an sccache depfile race inside Catch2's
        # top-level FetchContent build. Keep launcher caching on the Oberin
        # codebase itself, but let Catch2 compile directly so the shared native
        # lane does not need a workflow-only workaround.
        set_target_properties(${catch_target} PROPERTIES
          C_COMPILER_LAUNCHER ""
          CXX_COMPILER_LAUNCHER ""
        )
      endif()
    endforeach()
  endif()
endif()

if(BUILD_CLIENT OR BUILD_SERVER OR BUILD_OBERIN_TESTS)
  include(FetchContent)
  if(NOT TARGET nlohmann_json::nlohmann_json)
    FetchContent_Declare(
      nlohmann_json
      GIT_REPOSITORY https://github.com/nlohmann/json.git
      GIT_TAG v3.11.3
      # nlohmann/json does not use submodules; keep FetchContent from issuing
      # unnecessary git-submodule commands on self-hosted runners.
      GIT_SUBMODULES ""
      GIT_SUBMODULES_RECURSE FALSE
    )
    FetchContent_MakeAvailable(nlohmann_json)
  endif()
endif()

if(BUILD_SERVER OR BUILD_OBERIN_TESTS)
  add_library(
    oberin_argon2
    STATIC
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/argon2.c
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/core.c
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/encoding.c
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/ref.c
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/blake2/blake2b.c
  )
  target_include_directories(
    oberin_argon2
    PUBLIC
    ${CMAKE_SOURCE_DIR}/lib/argon2/include
    PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/argon2/src
    ${CMAKE_SOURCE_DIR}/lib/argon2/src/blake2
  )
  target_compile_definitions(oberin_argon2 PUBLIC ARGON2_NO_THREADS)

  add_library(
    oberin_account_password_hash
    STATIC
    ${CMAKE_SOURCE_DIR}/src/AccountPasswordHash.cpp
  )
  target_link_libraries(oberin_account_password_hash PUBLIC oberin_argon2)
  target_include_directories(
    oberin_account_password_hash
    PUBLIC
    ${CMAKE_BINARY_DIR}/generated
    ${CMAKE_SOURCE_DIR}/src
  )
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_link_libraries(oberin_account_password_hash PUBLIC bcrypt.lib)
    target_compile_definitions(oberin_account_password_hash PRIVATE
      WIN32_LEAN_AND_MEAN
      NOGDI
      NOUSER
      NOMINMAX
      _CRT_SECURE_NO_WARNINGS
      _CRT_NONSTDC_NO_WARNINGS
    )
  endif()

  add_library(
    oberin_account_persistence
    STATIC
    ${CMAKE_SOURCE_DIR}/src/AccountPersistence.cpp
    ${CMAKE_SOURCE_DIR}/src/AccountPersistenceCBridge.cpp
  )
  target_link_libraries(oberin_account_persistence PUBLIC oberin_account_password_hash)
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_account_persistence PUBLIC nlohmann_json::nlohmann_json)
  endif()
  target_include_directories(
    oberin_account_persistence
    PUBLIC
    ${CMAKE_BINARY_DIR}/generated
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
    ${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces
  )
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_definitions(oberin_account_persistence PRIVATE
      WIN32_LEAN_AND_MEAN
      NOGDI
      NOUSER
      NOMINMAX
      _CRT_SECURE_NO_WARNINGS
      _CRT_NONSTDC_NO_WARNINGS
    )
  endif()

  add_library(
    oberin_server_runtime_config
    STATIC
    ${CMAKE_SOURCE_DIR}/src/ServerRuntimeConfig.cpp
  )
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_server_runtime_config PUBLIC nlohmann_json::nlohmann_json)
  endif()
  target_include_directories(
    oberin_server_runtime_config
    PUBLIC
    ${CMAKE_BINARY_DIR}/generated
    ${CMAKE_SOURCE_DIR}/src
  )
endif()

# Resource staging and Mac signing happen after linking. Re-run them when a
# font, its README or its license changes in an incremental build.
file(GLOB_RECURSE OBERIN_FONT_RESOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false
  "${CMAKE_SOURCE_DIR}/assets/fonts/*")

option(OBERIN_MULTIPLAYER_TEST "Build local multiplayer test drivers into the apps (never distribute)" OFF)
if(BUILD_CLIENT)
  add_subdirectory(cmake/client client)
endif()
if(BUILD_SERVER)
  add_subdirectory(cmake/server server)
endif()

if(OBERIN_MULTIPLAYER_TEST)
  foreach(_app client_app server_app)
    foreach(_suffix "" "_debug" "_release" "_asan")
      if(TARGET ${_app}${_suffix})
        target_sources(${_app}${_suffix} PRIVATE "${CMAKE_SOURCE_DIR}/tests/multiplayer/SessionDriver.cpp")
        target_compile_definitions(${_app}${_suffix} PRIVATE OBERIN_MULTIPLAYER_TEST=1)
      endif()
    endforeach()
  endforeach()
endif()

###
### Build POMME test executables (after POMME targets are defined)
###

if(BUILD_POMME_TESTS)
  # Configure test data directory.
  # Allow explicit override for Windows-on-mac Wine runs so tests can use a Windows-style absolute path.
  if(NOT DEFINED POMME_TEST_DATA_DIR OR POMME_TEST_DATA_DIR STREQUAL "")
    set(POMME_TEST_DATA_DIR "${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_data")
  endif()
  set(POMME_REFERENCE_DATA_DIR "${CMAKE_BINARY_DIR}/pomme_reference_data")
  include("${CMAKE_SOURCE_DIR}/lib/pomme/tests/cmake/prepare_reference_data.cmake")
  configure_file(
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_config.h.in
    ${CMAKE_BINARY_DIR}/pomme_tests/test_config.h
  )
  
  # Copy test data to build directory for tests to access
  file(COPY ${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_data 
       DESTINATION ${CMAKE_BINARY_DIR}/pomme_tests)
  
  # Common test utility sources shared by debug/release/asan variants.
  set(POMME_TEST_COMMON_SOURCES
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_helpers.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_helpers.h
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/test_main_with_summary.cpp
  )

  function(oberin_set_test_msvc_runtime target_name variant_name)
    if(NOT (MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC"))
      return()
    endif()

    if(DEFINED CMAKE_MSVC_RUNTIME_LIBRARY AND NOT CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "")
      set(_msvc_runtime "${CMAKE_MSVC_RUNTIME_LIBRARY}")
    elseif(variant_name STREQUAL "release")
      set(_msvc_runtime "MultiThreadedDLL")
    else()
      set(_msvc_runtime "MultiThreadedDebugDLL")
    endif()

    set_property(TARGET ${target_name} PROPERTY MSVC_RUNTIME_LIBRARY "${_msvc_runtime}")
  endfunction()

  function(oberin_add_pomme_test_common_variant target_name variant_name)
    add_library(${target_name} STATIC ${POMME_TEST_COMMON_SOURCES})

    target_link_libraries(${target_name} PUBLIC Catch2::Catch2)
    target_include_directories(${target_name} PUBLIC
      ${CMAKE_SOURCE_DIR}/lib/pomme/tests
      ${CMAKE_SOURCE_DIR}/lib/pomme/src
      ${CMAKE_BINARY_DIR}/pomme_tests
    )

    if(variant_name STREQUAL "release")
      target_compile_definitions(${target_name} PRIVATE NDEBUG=1)
      target_compile_options(${target_name} PRIVATE ${OBERIN_RELEASE_OPT_LEVEL_FLAG})
    elseif(variant_name STREQUAL "asan")
      target_compile_definitions(${target_name} PRIVATE DEBUG=1)
      target_compile_options(${target_name} PRIVATE -g -O0 -fsanitize=address -fno-omit-frame-pointer)
    else()
      target_compile_definitions(${target_name} PRIVATE DEBUG=1)
      if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
        target_compile_options(${target_name} PRIVATE /Z7 /Od)
      else()
        target_compile_options(${target_name} PRIVATE -g -Og)
      endif()
    endif()

    oberin_set_test_msvc_runtime(${target_name} ${variant_name})
  endfunction()

  oberin_add_pomme_test_common_variant(pomme_test_common_debug debug)
  oberin_add_pomme_test_common_variant(pomme_test_common_release release)
  oberin_add_pomme_test_common_variant(pomme_test_common_asan asan)
  
  # ⚠️ IMPORTANT: This file list MUST be kept in sync with lib/pomme/tests/CMakeLists.txt
  # When adding new test files, update BOTH this list AND lib/pomme/tests/CMakeLists.txt
  # Otherwise the test will work in Unix Makefiles but be missing from Xcode builds
  
  # Define shared test file list (used by debug, release, and asan targets)
  set(POMME_TEST_FILES
    # Unit tests (23 files)
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_argbpixmap.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_bigendianstream.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_pict_parser.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_unpack_functions.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_endianness.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_copybits_transparent.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_copymask.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_copymask_bounds.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_per_port_colors.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_drawing_primitives.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_pict_palette_properties.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_indexed_palette_bounds.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_drawargbpixmap.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_setpixels_from_surface.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_memory_handles.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_pict_region_opcodes.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_planar_format.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_direct_optimization_targets.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_io_pattern_bottlenecks.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_optimization_edge_cases.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_clonepicture.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_getpicture_from_file.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_host_volume.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_graphics_integration.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_memory_management.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_pict_error_handling.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/unit/test_pict_strict_mode.cpp
    # Integration tests (8 files - includes graphics rendering placeholder coverage)
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_pict_to_argb.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_resource_loading.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_graphics_rendering.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_quicktime_overwrite_guard.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_quicktime_music_loading.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_drawpicture_oberin_scenarios.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_port_switching_damage.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_text_oberin_scenarios.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/integration/test_multiresource_oberin_scenarios.cpp
    # Regression tests (6 files)
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_compatibility.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_edge_cases.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_pixel_perfect_optimization.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_pixel_perfect.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_resource_pixel_perfect.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_client_images_pixel_perfect.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/regression/test_drawing_pixel_perfect.cpp
    # Performance benchmarks (14 files)
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_startup_oberin.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_argbpixmap.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_bulk_io.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_heavy_readpict_safe.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_heavy_readpict.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_internal_algorithms.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_light_readpict.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_long_run.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_optimization_targets.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_pict_loading.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_readpict_optimization_tracker.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_real_bottlenecks.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_working_heavy.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/regression_performance.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_comprehensive_loading.cpp
  )
  
  function(oberin_configure_pomme_runtime_dir target_name variant_dir)
    # Keep Xcode output layout unchanged; isolate Ninja/Makefile outputs so
    # debug/release/asan test staging cannot race on shared runtime files.
    if(CMAKE_GENERATOR STREQUAL "Xcode")
      return()
    endif()

    set(_runtime_dir "${CMAKE_BINARY_DIR}/pomme_tests/${variant_dir}")
    set_target_properties(${target_name} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${_runtime_dir}"
      RUNTIME_OUTPUT_DIRECTORY_DEBUG "${_runtime_dir}"
      RUNTIME_OUTPUT_DIRECTORY_RELEASE "${_runtime_dir}"
      RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${_runtime_dir}"
      RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${_runtime_dir}"
      PDB_OUTPUT_DIRECTORY "${_runtime_dir}"
      PDB_OUTPUT_DIRECTORY_DEBUG "${_runtime_dir}"
      PDB_OUTPUT_DIRECTORY_RELEASE "${_runtime_dir}"
      PDB_OUTPUT_DIRECTORY_RELWITHDEBINFO "${_runtime_dir}"
      PDB_OUTPUT_DIRECTORY_MINSIZEREL "${_runtime_dir}"
    )
  endfunction()

  function(oberin_stage_imported_runtime target_name imported_target)
    # Stage the native shared-library runtime beside its test executable.

    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_PROPERTY:${imported_target},IMPORTED_LOCATION>
        "$<TARGET_FILE_DIR:${target_name}>/"
      COMMENT "Copying ${imported_target} runtime for ${target_name}"
    )
  endfunction()

  # Comprehensive test suite - Debug configuration
  add_executable(pomme_tests_debug ${POMME_TEST_FILES})
  oberin_configure_pomme_runtime_dir(pomme_tests_debug "debug")
  
  target_link_libraries(pomme_tests_debug 
    pomme_test_common_debug
    POMME::POMME_Debug
    SDL3::SDL3_Debug
    TIFF::TIFF_Debug
  )
  add_dependencies(pomme_tests_debug POMME_Debug SDL3_Debug TIFF_Debug)
  target_compile_definitions(pomme_tests_debug PRIVATE DEBUG=1)
  target_compile_options(pomme_tests_debug PRIVATE -g -Og)
  oberin_set_test_msvc_runtime(pomme_tests_debug debug)
  
  # Set rpath and Xcode optimization for debug tests
  set_target_properties(pomme_tests_debug PROPERTIES
    INSTALL_RPATH "${SDL3_DEBUG_INSTALL_DIR}/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "g"  # Use -Og in Xcode
  )
  
  oberin_stage_imported_runtime(pomme_tests_debug SDL3::SDL3_Debug)
  
  # Comprehensive test suite - Release configuration
  add_executable(pomme_tests_release ${POMME_TEST_FILES})
  oberin_configure_pomme_runtime_dir(pomme_tests_release "release")
  
  target_link_libraries(pomme_tests_release 
    pomme_test_common_release
    POMME::POMME_Release
    SDL3::SDL3_Release
    TIFF::TIFF_Release
  )
  add_dependencies(pomme_tests_release POMME_Release SDL3_Release TIFF_Release)
  target_compile_definitions(pomme_tests_release PRIVATE NDEBUG=1)
  target_compile_options(pomme_tests_release PRIVATE ${OBERIN_RELEASE_OPT_LEVEL_FLAG})
  oberin_set_test_msvc_runtime(pomme_tests_release release)
  
  # Set rpath and Xcode optimization for release tests
  set_target_properties(pomme_tests_release PROPERTIES
    INSTALL_RPATH "${SDL3_RELEASE_INSTALL_DIR}/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"  # Use -O3 in Xcode
  )
  
  oberin_stage_imported_runtime(pomme_tests_release SDL3::SDL3_Release)
  
  # Comprehensive test suite - ASan configuration (memory safety validation)
  add_executable(pomme_tests_asan ${POMME_TEST_FILES})
  oberin_configure_pomme_runtime_dir(pomme_tests_asan "asan")
  
  target_link_libraries(pomme_tests_asan 
    pomme_test_common_asan
    POMME::POMME_ASan
    SDL3::SDL3_ASan
    TIFF::TIFF_ASan
  )
  add_dependencies(pomme_tests_asan POMME_ASan SDL3_ASan TIFF_ASan)
  target_compile_definitions(pomme_tests_asan PRIVATE DEBUG=1)
  target_compile_options(pomme_tests_asan PRIVATE -g -O0 -fsanitize=address -fno-omit-frame-pointer)
  target_link_options(pomme_tests_asan PRIVATE -fsanitize=address)
  oberin_set_test_msvc_runtime(pomme_tests_asan asan)
  
  set_target_properties(pomme_tests_asan PROPERTIES
    INSTALL_RPATH "${SDL3_ASAN_INSTALL_DIR}/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "0"
  )
  
  oberin_stage_imported_runtime(pomme_tests_asan SDL3::SDL3_ASan)
  
  # Shared benchmark source list across debug/release/asan variants.
  set(POMME_BENCHMARK_FILES
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_argbpixmap.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_bulk_io.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_heavy_readpict_safe.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_heavy_readpict.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_internal_algorithms.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_light_readpict.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_long_run.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_optimization_targets.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_pict_loading.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_readpict_optimization_tracker.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_real_bottlenecks.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_working_heavy.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/regression_performance.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_comprehensive_loading.cpp
    ${CMAKE_SOURCE_DIR}/lib/pomme/tests/performance/benchmark_startup_oberin.cpp
  )

  # Benchmarks executable - Debug configuration
  add_executable(pomme_benchmarks_debug ${POMME_BENCHMARK_FILES})
  oberin_configure_pomme_runtime_dir(pomme_benchmarks_debug "debug")
  
  target_link_libraries(pomme_benchmarks_debug 
    pomme_test_common_debug
    POMME::POMME_Debug
    SDL3::SDL3_Debug
    TIFF::TIFF_Debug
  )
  add_dependencies(pomme_benchmarks_debug POMME_Debug SDL3_Debug TIFF_Debug)
  target_compile_definitions(pomme_benchmarks_debug PRIVATE DEBUG=1)
  target_compile_options(pomme_benchmarks_debug PRIVATE -g -Og)
  oberin_set_test_msvc_runtime(pomme_benchmarks_debug debug)
  
  # Set rpath and Xcode optimization for debug benchmarks
  set_target_properties(pomme_benchmarks_debug PROPERTIES
    BUILD_RPATH "${SDL3_DEBUG_INSTALL_DIR}/lib"
    INSTALL_RPATH "@loader_path"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "g"  # Use -Og in Xcode
  )
  
  oberin_stage_imported_runtime(pomme_benchmarks_debug SDL3::SDL3_Debug)
  
  # Benchmarks executable - Release configuration
  add_executable(pomme_benchmarks_release ${POMME_BENCHMARK_FILES})
  oberin_configure_pomme_runtime_dir(pomme_benchmarks_release "release")
  
  target_link_libraries(pomme_benchmarks_release 
    pomme_test_common_release
    POMME::POMME_Release
    SDL3::SDL3_Release
    TIFF::TIFF_Release
  )
  add_dependencies(pomme_benchmarks_release POMME_Release SDL3_Release TIFF_Release)
  target_compile_definitions(pomme_benchmarks_release PRIVATE NDEBUG=1)
  target_compile_options(pomme_benchmarks_release PRIVATE ${OBERIN_RELEASE_OPT_LEVEL_FLAG})
  oberin_set_test_msvc_runtime(pomme_benchmarks_release release)
  
  # Set rpath and Xcode optimization for release benchmarks
  set_target_properties(pomme_benchmarks_release PROPERTIES
    BUILD_RPATH "${SDL3_RELEASE_INSTALL_DIR}/lib"
    INSTALL_RPATH "@loader_path"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"  # Use -O3 in Xcode
  )
  
  oberin_stage_imported_runtime(pomme_benchmarks_release SDL3::SDL3_Release)
  
  # Benchmarks executable - ASan configuration (memory safety validation)
  add_executable(pomme_benchmarks_asan ${POMME_BENCHMARK_FILES})
  oberin_configure_pomme_runtime_dir(pomme_benchmarks_asan "asan")
  
  target_link_libraries(pomme_benchmarks_asan 
    pomme_test_common_asan
    POMME::POMME_ASan
    SDL3::SDL3_ASan
    TIFF::TIFF_ASan
  )
  add_dependencies(pomme_benchmarks_asan POMME_ASan SDL3_ASan TIFF_ASan)
  target_compile_definitions(pomme_benchmarks_asan PRIVATE DEBUG=1)
  target_compile_options(pomme_benchmarks_asan PRIVATE -g -O0 -fsanitize=address -fno-omit-frame-pointer)
  target_link_options(pomme_benchmarks_asan PRIVATE -fsanitize=address)
  oberin_set_test_msvc_runtime(pomme_benchmarks_asan asan)
  
  set_target_properties(pomme_benchmarks_asan PROPERTIES
    BUILD_RPATH "${SDL3_ASAN_INSTALL_DIR}/lib"
    INSTALL_RPATH "@loader_path"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "0"
  )
  
  oberin_stage_imported_runtime(pomme_benchmarks_asan SDL3::SDL3_ASan)

  # OpenPlay regression tests: headless protocol loopback validation.
  # Runs on Windows/Linux/macOS with platform-specific runtime staging.
  if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux" OR APPLE)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      find_package(Threads REQUIRED)
    endif()

    set(OPENPLAY_TEST_FILES
      ${CMAKE_SOURCE_DIR}/tests/openplay/test_openplay_netsprocket_integration.cpp
      ${CMAKE_SOURCE_DIR}/tests/openplay/test_openplay_protocol_loopback.cpp
    )
    set(OPENPLAY_CROSS_RUNTIME_FILE
      ${CMAKE_SOURCE_DIR}/tests/openplay/openplay_cross_runtime_driver.cpp
    )

    function(oberin_configure_openplay_runtime target_name imported_openplay_target openplay_dependency openplay_build_dir)
      if(${target_name} MATCHES ".*_debug")
        set(openplay_tests_variant_dir "debug")
      else()
        set(openplay_tests_variant_dir "release")
      endif()

      set(openplay_tests_runtime_dir "${CMAKE_BINARY_DIR}/openplay_tests/${openplay_tests_variant_dir}")
      set_target_properties(${target_name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${openplay_tests_runtime_dir}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${openplay_tests_runtime_dir}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${openplay_tests_runtime_dir}"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${openplay_tests_runtime_dir}"
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${openplay_tests_runtime_dir}"
        PDB_OUTPUT_DIRECTORY "${openplay_tests_runtime_dir}"
        PDB_OUTPUT_DIRECTORY_DEBUG "${openplay_tests_runtime_dir}"
        PDB_OUTPUT_DIRECTORY_RELEASE "${openplay_tests_runtime_dir}"
        PDB_OUTPUT_DIRECTORY_RELWITHDEBINFO "${openplay_tests_runtime_dir}"
        PDB_OUTPUT_DIRECTORY_MINSIZEREL "${openplay_tests_runtime_dir}"
      )

      if(WIN32)
        # Windows OpenPlay release/debug tests share one runtime directory per
        # variant. Staging per target races under parallel Ninja builds when
        # multiple executables copy the same DLLs into that directory.
        set(openplay_stage_target "openplay_stage_runtime_windows_${openplay_tests_variant_dir}")
        if(NOT TARGET ${openplay_stage_target})
          add_custom_target(${openplay_stage_target}
            COMMAND ${CMAKE_COMMAND} -E make_directory "${openplay_tests_runtime_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
              $<TARGET_PROPERTY:${imported_openplay_target},IMPORTED_LOCATION>
              "${openplay_tests_runtime_dir}/"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${openplay_tests_runtime_dir}/OpenPlay Modules"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${openplay_build_dir}/TCPIP.dll"
              "${openplay_tests_runtime_dir}/OpenPlay Modules/TCPIP.dll"
            COMMENT "Staging OpenPlay runtime for ${openplay_tests_variant_dir}"
            VERBATIM
          )
          add_dependencies(${openplay_stage_target} ${openplay_dependency})
        endif()
        add_dependencies(${target_name} ${openplay_stage_target})
      elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_target_properties(${target_name} PROPERTIES
          BUILD_RPATH "$ORIGIN"
          INSTALL_RPATH "$ORIGIN"
        )
        add_custom_command(TARGET ${target_name} POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_PROPERTY:${imported_openplay_target},IMPORTED_LOCATION>
            "$<TARGET_FILE_DIR:${target_name}>/"
          COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target_name}>/OpenPlay Modules"
          COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${openplay_build_dir}/libtcpip.so"
            "$<TARGET_FILE_DIR:${target_name}>/OpenPlay Modules/libtcpip.so"
          COMMENT "Staging OpenPlay runtime for ${target_name}"
          VERBATIM
        )
      elseif(APPLE)
        # OpenPlay on macOS is staged once per variant (debug/release) because
        # multiple test executables share the same runtime output directory.
        # A per-target post-build copy races under parallel Ninja builds.
        set_target_properties(${target_name} PROPERTIES
          BUILD_RPATH "@loader_path/Frameworks"
          INSTALL_RPATH "@loader_path/Frameworks"
        )
        set(openplay_stage_target "openplay_stage_framework_${openplay_tests_variant_dir}")
        if(NOT TARGET ${openplay_stage_target})
          add_custom_target(${openplay_stage_target}
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${openplay_tests_runtime_dir}/Frameworks/OpenPlay.framework"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${openplay_tests_runtime_dir}/Frameworks"
            COMMAND /usr/bin/ditto
              "$<TARGET_FILE_DIR:${imported_openplay_target}>"
              "${openplay_tests_runtime_dir}/Frameworks/OpenPlay.framework"
            COMMAND /usr/bin/xattr -cr "${openplay_tests_runtime_dir}/Frameworks/OpenPlay.framework"
            COMMAND /usr/bin/codesign --force --sign - --timestamp=none
              "${openplay_tests_runtime_dir}/Frameworks/OpenPlay.framework"
            COMMAND /usr/bin/codesign --verify --deep --strict
              "${openplay_tests_runtime_dir}/Frameworks/OpenPlay.framework"
            COMMENT "Staging OpenPlay framework runtime for ${openplay_tests_variant_dir}"
            VERBATIM
          )
          add_dependencies(${openplay_stage_target} ${openplay_dependency})
        endif()
        add_dependencies(${target_name} ${openplay_stage_target})
      endif()
    endfunction()

    function(oberin_apply_openplay_test_platform_defaults target_name)
      # OpenPlay headers pull in Win32 headers on Windows; block min/max macro
      # pollution to keep std::min/std::max usable in test code.
      if(WIN32)
        target_compile_definitions(${target_name} PRIVATE NOMINMAX)
        # OpenPlay NetSprocket integration tests call Winsock APIs directly.
        # Link ws2_32 here so every OpenPlay test target stays link-complete
        # on Windows without per-target duplication.
        target_link_libraries(${target_name} PRIVATE ws2_32)
      endif()

      # OpenPlay tests use std::thread on Linux and require explicit pthread linkage.
      if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_libraries(${target_name} PRIVATE Threads::Threads)
      endif()
    endfunction()

    function(oberin_add_openplay_test_target target_name imported_openplay_target openplay_dependency openplay_build_dir)
      add_executable(${target_name} ${OPENPLAY_TEST_FILES})
      target_link_libraries(${target_name} PRIVATE Catch2::Catch2WithMain ${imported_openplay_target})
      oberin_apply_openplay_test_platform_defaults(${target_name})
      add_dependencies(${target_name} ${openplay_dependency})
      oberin_configure_openplay_runtime(${target_name} ${imported_openplay_target} ${openplay_dependency} "${openplay_build_dir}")
    endfunction()

    function(oberin_add_openplay_cross_runtime_target target_name imported_openplay_target openplay_dependency openplay_build_dir)
      add_executable(${target_name} ${OPENPLAY_CROSS_RUNTIME_FILE})
      target_link_libraries(${target_name} PRIVATE ${imported_openplay_target})
      oberin_apply_openplay_test_platform_defaults(${target_name})
      add_dependencies(${target_name} ${openplay_dependency})
      oberin_configure_openplay_runtime(${target_name} ${imported_openplay_target} ${openplay_dependency} "${openplay_build_dir}")
    endfunction()

    oberin_add_openplay_test_target(
      openplay_tests_debug
      OpenPlay::OpenPlay_Debug
      OpenPlay_Debug
      "${OPENPLAY_DEBUG_BUILD_DIR}"
    )
    target_compile_definitions(openplay_tests_debug PRIVATE DEBUG=1)

    oberin_add_openplay_test_target(
      openplay_tests_release
      OpenPlay::OpenPlay_Release
      OpenPlay_Release
      "${OPENPLAY_RELEASE_BUILD_DIR}"
    )
    target_compile_definitions(openplay_tests_release PRIVATE NDEBUG=1)

    oberin_add_openplay_cross_runtime_target(
      openplay_cross_runtime_debug
      OpenPlay::OpenPlay_Debug
      OpenPlay_Debug
      "${OPENPLAY_DEBUG_BUILD_DIR}"
    )
    target_compile_definitions(openplay_cross_runtime_debug PRIVATE DEBUG=1)

    oberin_add_openplay_cross_runtime_target(
      openplay_cross_runtime_release
      OpenPlay::OpenPlay_Release
      OpenPlay_Release
      "${OPENPLAY_RELEASE_BUILD_DIR}"
    )
    target_compile_definitions(openplay_cross_runtime_release PRIVATE NDEBUG=1)
  endif()


  # Register CI-facing test/benchmark entrypoints for preset-based ctest execution.
  include(CTest)
  if(BUILD_TESTING)

    function(register_pomme_ctest test_name labels command_target)
      set(extra_args ${ARGN})
      add_test(NAME "${test_name}" COMMAND "$<TARGET_FILE:${command_target}>" ${extra_args})
      set_tests_properties("${test_name}" PROPERTIES LABELS "${labels}")
    endfunction()

    register_pomme_ctest("pomme_tests_debug_unit" "debug;unit" "pomme_tests_debug" "[unit]")
    register_pomme_ctest("pomme_tests_debug_nonbench" "debug;nonbench" "pomme_tests_debug" "~[benchmark]")
    register_pomme_ctest("pomme_benchmarks_debug" "debug;benchmark" "pomme_benchmarks_debug")
    register_pomme_ctest("pomme_tests_release_unit" "release;unit" "pomme_tests_release" "[unit]")
    register_pomme_ctest("pomme_tests_release_nonbench" "release;nonbench" "pomme_tests_release" "~[benchmark]")
    register_pomme_ctest("pomme_benchmarks_release" "release;benchmark" "pomme_benchmarks_release")
    set_tests_properties(
      "pomme_tests_debug_nonbench"
      "pomme_tests_release_nonbench"
      PROPERTIES
      RESOURCE_LOCK "pomme_nonbench_tempfiles"
    )

    if(TARGET openplay_tests_debug)
      register_pomme_ctest("openplay_tests_debug_abi" "debug;integration;openplay;abi" "openplay_tests_debug" "[abi]")
      register_pomme_ctest("openplay_tests_debug_protocol" "debug;integration;openplay;network" "openplay_tests_debug" "[integration][openplay][network]")
      register_pomme_ctest(
        "openplay_tests_debug_netsprocket_roundtrip"
        "debug;integration;openplay;netsprocket"
        "openplay_tests_debug"
        "[integration][openplay][netsprocket][roundtrip]"
      )
      register_pomme_ctest(
        "openplay_tests_debug_netsprocket_multiclient"
        "debug;integration;openplay;netsprocket"
        "openplay_tests_debug"
        "[integration][openplay][netsprocket][multiclient]"
      )
      register_pomme_ctest(
        "openplay_tests_debug_netsprocket_timeout"
        "debug;integration;openplay;netsprocket"
        "openplay_tests_debug"
        "[integration][openplay][netsprocket][timeout]"
      )
      set(_openplay_debug_tests
        "openplay_tests_debug_abi"
        "openplay_tests_debug_protocol"
        "openplay_tests_debug_netsprocket_roundtrip"
        "openplay_tests_debug_netsprocket_multiclient"
        "openplay_tests_debug_netsprocket_timeout"
      )
      set(_openplay_debug_network_tests
        "openplay_tests_debug_protocol"
        "openplay_tests_debug_netsprocket_roundtrip"
        "openplay_tests_debug_netsprocket_multiclient"
        "openplay_tests_debug_netsprocket_timeout"
      )
      set_tests_properties(
        ${_openplay_debug_network_tests}
        PROPERTIES
        RESOURCE_LOCK "openplay_network_runtime"
      )
      set_tests_properties(
        ${_openplay_debug_tests}
        PROPERTIES
        TIMEOUT 240
      )
      if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_tests_properties(
          ${_openplay_debug_tests}
          PROPERTIES
          ENVIRONMENT "OPENPLAY_LIB=$<TARGET_FILE_DIR:openplay_tests_debug>/OpenPlay Modules"
        )
      elseif(APPLE)
        set_tests_properties(
          ${_openplay_debug_tests}
          PROPERTIES
          ENVIRONMENT "DYLD_FRAMEWORK_PATH=$<TARGET_FILE_DIR:openplay_tests_debug>/Frameworks"
        )
      endif()
    endif()

    if(TARGET openplay_tests_release)
      register_pomme_ctest("openplay_tests_release_abi" "release;integration;openplay;abi" "openplay_tests_release" "[abi]")
      register_pomme_ctest("openplay_tests_release_protocol" "release;integration;openplay;network" "openplay_tests_release" "[integration][openplay][network]")
      register_pomme_ctest(
        "openplay_tests_release_netsprocket_roundtrip"
        "release;integration;openplay;netsprocket"
        "openplay_tests_release"
        "[integration][openplay][netsprocket][roundtrip]"
      )
      register_pomme_ctest(
        "openplay_tests_release_netsprocket_multiclient"
        "release;integration;openplay;netsprocket"
        "openplay_tests_release"
        "[integration][openplay][netsprocket][multiclient]"
      )
      register_pomme_ctest(
        "openplay_tests_release_netsprocket_timeout"
        "release;integration;openplay;netsprocket"
        "openplay_tests_release"
        "[integration][openplay][netsprocket][timeout]"
      )
      set(_openplay_release_tests
        "openplay_tests_release_abi"
        "openplay_tests_release_protocol"
        "openplay_tests_release_netsprocket_roundtrip"
        "openplay_tests_release_netsprocket_multiclient"
        "openplay_tests_release_netsprocket_timeout"
      )
      set(_openplay_release_network_tests
        "openplay_tests_release_protocol"
        "openplay_tests_release_netsprocket_roundtrip"
        "openplay_tests_release_netsprocket_multiclient"
        "openplay_tests_release_netsprocket_timeout"
      )
      set_tests_properties(
        ${_openplay_release_network_tests}
        PROPERTIES
        RESOURCE_LOCK "openplay_network_runtime"
      )
      set_tests_properties(
        ${_openplay_release_tests}
        PROPERTIES
        TIMEOUT 240
      )
      if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_tests_properties(
          ${_openplay_release_tests}
          PROPERTIES
          ENVIRONMENT "OPENPLAY_LIB=$<TARGET_FILE_DIR:openplay_tests_release>/OpenPlay Modules"
        )
      elseif(APPLE)
        set_tests_properties(
          ${_openplay_release_tests}
          PROPERTIES
          ENVIRONMENT "DYLD_FRAMEWORK_PATH=$<TARGET_FILE_DIR:openplay_tests_release>/Frameworks"
        )
      endif()
    endif()
  endif()
endif()

if(BUILD_OBERIN_TESTS)
  function(oberin_configure_fx_test_target target_name)
    target_link_libraries(${target_name} PRIVATE Catch2::Catch2WithMain)
    target_include_directories(${target_name} PRIVATE
      ${CMAKE_SOURCE_DIR}/src
      ${CMAKE_SOURCE_DIR}/lib
    )

    target_compile_definitions(${target_name} PRIVATE
      OBERIN_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
      $<$<CONFIG:Release>:NDEBUG=1>
      $<$<NOT:$<CONFIG:Release>>:DEBUG=1>
    )

    if(WIN32)
      # Standalone Catch2 harnesses in the shared Windows Ninja tree run
      # directly under CTest, outside the client/server app staging paths.
      # Copy the matching SDL runtime DLL next to the test executable so the
      # Windows loader does not fail with 0xc0000135 before main() runs.
      target_compile_definitions(${target_name} PRIVATE NOMINMAX)
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<IF:$<CONFIG:Debug>,$<TARGET_PROPERTY:SDL3::SDL3_Debug,IMPORTED_LOCATION>,$<IF:$<CONFIG:Release>,$<TARGET_PROPERTY:SDL3::SDL3_Release,IMPORTED_LOCATION>,$<IF:$<CONFIG:RelWithDebInfo>,$<TARGET_PROPERTY:SDL3::SDL3_Release,IMPORTED_LOCATION>,$<TARGET_PROPERTY:SDL3::SDL3_Release,IMPORTED_LOCATION>>>>"
          "$<TARGET_FILE_DIR:${target_name}>/"
        COMMENT "Copying SDL runtime for ${target_name}"
        VERBATIM
      )
    elseif(APPLE)
      # These standalone native test binaries are sometimes executed directly
      # from shared/persistent build roots instead of via a bundled app target.
      # Give them an explicit build-time SDL search path so dyld can resolve the
      # imported SDL runtime even when the binary lives outside the main app
      # bundle layout.
      set_target_properties(${target_name} PROPERTIES
        BUILD_RPATH "${SDL3_DEBUG_INSTALL_DIR}/lib;${SDL3_RELEASE_INSTALL_DIR}/lib"
        INSTALL_RPATH "@loader_path"
      )
    endif()

    if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
      target_compile_options(${target_name} PRIVATE
        /Z7
        $<$<CONFIG:Release>:${OBERIN_RELEASE_OPT_LEVEL_FLAG}>
        $<$<NOT:$<CONFIG:Release>>:/Od>
      )
    else()
      target_compile_options(${target_name} PRIVATE
        -g
        $<$<CONFIG:Release>:${OBERIN_RELEASE_OPT_LEVEL_FLAG}>
        $<$<NOT:$<CONFIG:Release>>:-Og>
      )
    endif()
  endfunction()

  function(oberin_configure_native_harness_target target_name)
    target_include_directories(${target_name} PRIVATE
      ${CMAKE_SOURCE_DIR}/src
      ${CMAKE_SOURCE_DIR}/lib
    )

    target_compile_definitions(${target_name} PRIVATE
      OBERIN_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
      $<$<CONFIG:Release>:NDEBUG=1>
      $<$<NOT:$<CONFIG:Release>>:DEBUG=1>
      $<$<PLATFORM_ID:Windows>:NOMINMAX>
    )

    if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
      target_compile_options(${target_name} PRIVATE
        /Z7
        $<$<CONFIG:Release>:${OBERIN_RELEASE_OPT_LEVEL_FLAG}>
        $<$<NOT:$<CONFIG:Release>>:/Od>
      )
    else()
      target_compile_options(${target_name} PRIVATE
        -g
        $<$<CONFIG:Release>:${OBERIN_RELEASE_OPT_LEVEL_FLAG}>
        $<$<NOT:$<CONFIG:Release>>:-Og>
      )
    endif()
  endfunction()

  add_executable(
    oberin_fx_unit_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_fx_helpers.cpp
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_creature_render_planner.cpp
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_creature_timers.cpp
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_music_volume_scale.cpp
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_native_window_layout.cpp
    ${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.c
    ${CMAKE_SOURCE_DIR}/src/MusicVolume.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_fx_unit_tests)

  add_executable(
    oberin_fx_snapshot_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_lightning_snapshots.cpp
  )
  oberin_configure_fx_test_target(oberin_fx_snapshot_tests)

  add_executable(
    oberin_runtime_paths_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_runtime_paths.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  oberin_configure_fx_test_target(oberin_runtime_paths_tests)
  target_link_libraries(oberin_runtime_paths_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_selected_server_state_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_selected_server_state.cpp
    ${CMAKE_SOURCE_DIR}/src/SelectedServerState.c
  )
  oberin_configure_fx_test_target(oberin_selected_server_state_tests)
  target_link_libraries(oberin_selected_server_state_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_selected_server_connection_info_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_selected_server_connection_info.cpp
    ${CMAKE_SOURCE_DIR}/src/SelectedServerConnectionInfo.cpp
  )
  oberin_configure_fx_test_target(oberin_selected_server_connection_info_tests)
  target_include_directories(oberin_selected_server_connection_info_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
  )
  target_link_libraries(oberin_selected_server_connection_info_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/SplashServerSelector.c
    PROPERTIES LANGUAGE CXX
  )
  add_executable(
    oberin_splash_server_selector_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_splash_server_selector.cpp
    ${CMAKE_SOURCE_DIR}/src/SplashServerSelector.c
  )
  target_compile_definitions(oberin_splash_server_selector_tests PRIVATE OBERIN_SPLASH_SERVER_SELECTOR_NO_DRAW=1)
  oberin_configure_fx_test_target(oberin_splash_server_selector_tests)
  target_include_directories(oberin_splash_server_selector_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
  )
  target_link_libraries(oberin_splash_server_selector_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_input_loop_contract_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_input_loop_contracts.cpp
  )
  oberin_configure_fx_test_target(oberin_input_loop_contract_tests)

  add_executable(
    oberin_spell_training_policy_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_spell_training_policy.cpp
    ${CMAKE_SOURCE_DIR}/src/CreatureTargetSpellTrainingPolicy.c
  )
  oberin_configure_fx_test_target(oberin_spell_training_policy_tests)

  add_executable(
    oberin_server_network_throttle_policy_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_server_network_throttle_policy.cpp
    ${CMAKE_SOURCE_DIR}/src/NetworkThrottlePolicy.c
  )
  oberin_configure_fx_test_target(oberin_server_network_throttle_policy_tests)

  if(TARGET oberin_account_password_hash)
    add_executable(
      oberin_account_password_hash_tests
      ${CMAKE_SOURCE_DIR}/tests/oberin/test_account_password_hash.cpp
    )
    oberin_configure_fx_test_target(oberin_account_password_hash_tests)
    target_link_libraries(oberin_account_password_hash_tests PRIVATE oberin_account_password_hash)
    target_link_libraries(oberin_account_password_hash_tests PRIVATE
      $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
      $<$<CONFIG:Release>:SDL3::SDL3_Release>
      $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
      $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
    )
  endif()

  if(TARGET oberin_account_persistence)
    add_executable(
      oberin_account_persistence_tests
      ${CMAKE_SOURCE_DIR}/tests/oberin/test_account_persistence.cpp
    )
    oberin_configure_fx_test_target(oberin_account_persistence_tests)
    target_link_libraries(oberin_account_persistence_tests PRIVATE oberin_account_persistence)
    target_link_libraries(oberin_account_persistence_tests PRIVATE
      $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
      $<$<CONFIG:Release>:SDL3::SDL3_Release>
      $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
      $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
    )
  endif()

  if(TARGET oberin_account_persistence)
    add_executable(
      oberin_account_persistence_c_bridge_tests
      ${CMAKE_SOURCE_DIR}/tests/oberin/test_account_persistence_c_bridge.cpp
      ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    )
    set_source_files_properties(
      ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
      PROPERTIES LANGUAGE CXX
    )
    oberin_configure_fx_test_target(oberin_account_persistence_c_bridge_tests)
    target_link_libraries(oberin_account_persistence_c_bridge_tests PRIVATE oberin_account_persistence)
    target_link_libraries(oberin_account_persistence_c_bridge_tests PRIVATE
      $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
      $<$<CONFIG:Release>:SDL3::SDL3_Release>
      $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
      $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
    )
  endif()

  if(TARGET oberin_server_runtime_config)
    add_executable(
      oberin_server_runtime_config_tests
      ${CMAKE_SOURCE_DIR}/tests/oberin/test_server_runtime_config.cpp
      ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    )
    set_source_files_properties(
      ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
      PROPERTIES LANGUAGE CXX
    )
    oberin_configure_fx_test_target(oberin_server_runtime_config_tests)
    target_link_libraries(oberin_server_runtime_config_tests PRIVATE oberin_server_runtime_config)
    target_link_libraries(oberin_server_runtime_config_tests PRIVATE
      $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
      $<$<CONFIG:Release>:SDL3::SDL3_Release>
      $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
      $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
    )
  endif()

  add_executable(
    oberin_build_compatibility_contract_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_build_compatibility_contracts.cpp
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_shop_rotation.cpp
    ${CMAKE_SOURCE_DIR}/src/BuildCompatibility.cpp
    ${CMAKE_SOURCE_DIR}/src/Shops.c
  )
  set_source_files_properties(${CMAKE_SOURCE_DIR}/src/Shops.c PROPERTIES LANGUAGE CXX)
  oberin_configure_fx_test_target(oberin_build_compatibility_contract_tests)
  target_include_directories(oberin_build_compatibility_contract_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
    ${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces
  )
  target_compile_definitions(oberin_build_compatibility_contract_tests PRIVATE
    _SERVER=1 _SERVERONLY=1
    $<$<PLATFORM_ID:Windows>:NOGDI;NOUSER;NOMINMAX>
  )
  target_link_libraries(oberin_build_compatibility_contract_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<NOT:$<CONFIG:Debug>>:SDL3::SDL3_Release>
  )
  # Shops.c also contains unrelated UI/game functions. Keep the actual
  # production rotation and location routines while discarding unused code.
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_options(oberin_build_compatibility_contract_tests PRIVATE /Gy /Gw)
    target_link_options(oberin_build_compatibility_contract_tests PRIVATE /OPT:REF)
  else()
    target_compile_options(oberin_build_compatibility_contract_tests PRIVATE -ffunction-sections -fdata-sections)
    if(APPLE)
      target_link_options(oberin_build_compatibility_contract_tests PRIVATE "-Wl,-dead_strip")
    else()
      target_link_options(oberin_build_compatibility_contract_tests PRIVATE "-Wl,--gc-sections")
    endif()
  endif()

  add_executable(oberin_item_definition_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_item_definitions.cpp
    ${CMAKE_SOURCE_DIR}/src/ItemDefinitions.cpp
  )
  oberin_configure_fx_test_target(oberin_item_definition_tests)
  target_include_directories(oberin_item_definition_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
    ${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces
  )
  target_compile_definitions(oberin_item_definition_tests PRIVATE
    $<$<PLATFORM_ID:Windows>:NOGDI;NOUSER;NOMINMAX>
  )
  target_link_libraries(oberin_item_definition_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<NOT:$<CONFIG:Debug>>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_character_creation_core_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_character_creation_core.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_character_creation_core_tests)
  find_package(Threads REQUIRED)
  target_link_libraries(oberin_character_creation_core_tests PRIVATE
    Threads::Threads
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )
  if(TARGET oberin_account_persistence)
    target_link_libraries(oberin_character_creation_core_tests PRIVATE oberin_account_persistence)
  endif()

  add_executable(
    oberin_character_creation_availability_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_character_creation_availability.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_character_creation_availability_tests)
  target_link_libraries(oberin_character_creation_availability_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_character_creation_client_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_character_creation_client.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationClient.cpp
  )
  oberin_configure_fx_test_target(oberin_character_creation_client_tests)
  target_link_libraries(oberin_character_creation_client_tests PRIVATE
    Threads::Threads
    nlohmann_json::nlohmann_json
  )
  if(WIN32)
    target_link_libraries(oberin_character_creation_client_tests PRIVATE ws2_32)
  endif()
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_character_creation_client_tests PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_character_creation_client_tests PRIVATE Oberin::Curl)
  endif()
  add_executable(
    oberin_password_input_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_password_input.cpp
    ${CMAKE_SOURCE_DIR}/src/OberinPasswordInput.c
  )
  oberin_configure_fx_test_target(oberin_password_input_tests)
  add_executable(
    oberin_native_character_creator_ui_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_native_character_creator_ui.cpp
    ${CMAKE_SOURCE_DIR}/src/SelectedServerConnectionInfo.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationClient.cpp
    ${CMAKE_SOURCE_DIR}/lib/imgui/imgui.cpp
    ${CMAKE_SOURCE_DIR}/lib/imgui/imgui_draw.cpp
    ${CMAKE_SOURCE_DIR}/lib/imgui/imgui_tables.cpp
    ${CMAKE_SOURCE_DIR}/lib/imgui/imgui_widgets.cpp
  )
  oberin_configure_fx_test_target(oberin_native_character_creator_ui_tests)
  target_compile_definitions(oberin_native_character_creator_ui_tests PRIVATE IMGUI_ENABLE_TEST_ENGINE=1)
  target_include_directories(oberin_native_character_creator_ui_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/imgui
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
  )
  target_link_libraries(oberin_native_character_creator_ui_tests PRIVATE
    Threads::Threads
    nlohmann_json::nlohmann_json
  )
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_native_character_creator_ui_tests PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_native_character_creator_ui_tests PRIVATE Oberin::Curl)
  endif()
  add_executable(
    oberin_character_creation_http_service_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_character_creation_http_service.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerSocketWake.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerSocketWake.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_character_creation_http_service_tests)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE ws2_32)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE Threads::Threads)
  endif()
  target_link_libraries(oberin_character_creation_http_service_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )
  if(TARGET oberin_account_persistence)
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE oberin_account_persistence)
  endif()
  if(TARGET oberin_server_runtime_config)
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE oberin_server_runtime_config)
  endif()
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_character_creation_http_service_tests PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE Oberin::Curl)
  endif()
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_character_creation_http_service_tests PRIVATE nlohmann_json::nlohmann_json)
  endif()

  add_executable(
    oberin_server_notification_service_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_server_notification_service.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_server_notification_service_tests)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_link_libraries(oberin_server_notification_service_tests PRIVATE ws2_32)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(oberin_server_notification_service_tests PRIVATE Threads::Threads)
  endif()
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_server_notification_service_tests PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_server_notification_service_tests PRIVATE Oberin::Curl)
  endif()
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_server_notification_service_tests PRIVATE nlohmann_json::nlohmann_json)
  endif()
  if(TARGET oberin_server_runtime_config)
    target_link_libraries(oberin_server_notification_service_tests PRIVATE oberin_server_runtime_config)
  endif()
  target_link_libraries(oberin_server_notification_service_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_server_directory_bootstrap_service_tests
    ${CMAKE_SOURCE_DIR}/tests/oberin/test_server_directory_bootstrap_service.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerDirectoryBootstrapService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerRuntimeLocalSupport.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ServerDirectoryBootstrapService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerRuntimeLocalSupport.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_fx_test_target(oberin_server_directory_bootstrap_service_tests)
  target_include_directories(oberin_server_directory_bootstrap_service_tests PRIVATE
    ${CMAKE_BINARY_DIR}/generated
    ${CMAKE_SOURCE_DIR}/lib/pomme/src
  )
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_definitions(oberin_server_directory_bootstrap_service_tests PRIVATE NOGDI NOUSER)
    target_link_libraries(oberin_server_directory_bootstrap_service_tests PRIVATE ws2_32)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(oberin_server_directory_bootstrap_service_tests PRIVATE Threads::Threads)
  endif()
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_server_directory_bootstrap_service_tests PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_server_directory_bootstrap_service_tests PRIVATE Oberin::Curl)
  endif()
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_server_directory_bootstrap_service_tests PRIVATE nlohmann_json::nlohmann_json)
  endif()
  target_link_libraries(oberin_server_directory_bootstrap_service_tests PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )

  add_executable(
    oberin_character_creation_http_harness
    ${CMAKE_SOURCE_DIR}/tests/oberin/character_creation_http_harness_main.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerSocketWake.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
  )
  set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp
    ${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp
    ${CMAKE_SOURCE_DIR}/src/ServerSocketWake.cpp
    ${CMAKE_SOURCE_DIR}/src/RuntimePaths.c
    PROPERTIES LANGUAGE CXX
  )
  oberin_configure_native_harness_target(oberin_character_creation_http_harness)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_link_libraries(oberin_character_creation_http_harness PRIVATE ws2_32)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    target_link_libraries(oberin_character_creation_http_harness PRIVATE Threads::Threads)
  endif()
  target_link_libraries(oberin_character_creation_http_harness PRIVATE
    $<$<CONFIG:Debug>:SDL3::SDL3_Debug>
    $<$<CONFIG:Release>:SDL3::SDL3_Release>
    $<$<CONFIG:RelWithDebInfo>:SDL3::SDL3_Release>
    $<$<CONFIG:MinSizeRel>:SDL3::SDL3_Release>
  )
  if(TARGET oberin_account_persistence)
    target_link_libraries(oberin_character_creation_http_harness PRIVATE oberin_account_persistence)
  endif()
  if(TARGET oberin_server_runtime_config)
    target_link_libraries(oberin_character_creation_http_harness PRIVATE oberin_server_runtime_config)
  endif()
  if(TARGET Oberin::Curl)
    target_compile_definitions(oberin_character_creation_http_harness PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(oberin_character_creation_http_harness PRIVATE Oberin::Curl)
  endif()
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(oberin_character_creation_http_harness PRIVATE nlohmann_json::nlohmann_json)
  endif()

  set(oberin_fx_snapshot_suite_deps
    oberin_fx_unit_tests
    oberin_fx_snapshot_tests
    oberin_runtime_paths_tests
    oberin_selected_server_state_tests
    oberin_selected_server_connection_info_tests
    oberin_splash_server_selector_tests
    oberin_input_loop_contract_tests
    oberin_spell_training_policy_tests
    oberin_server_network_throttle_policy_tests
    oberin_build_compatibility_contract_tests
    oberin_item_definition_tests
    oberin_character_creation_core_tests
    oberin_character_creation_availability_tests
  )
  if(TARGET oberin_account_password_hash_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_account_password_hash_tests)
  endif()
  if(TARGET oberin_account_persistence_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_account_persistence_tests)
  endif()
  if(TARGET oberin_account_persistence_c_bridge_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_account_persistence_c_bridge_tests)
  endif()
  if(TARGET oberin_server_runtime_config_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_server_runtime_config_tests)
  endif()
  if(TARGET oberin_server_notification_service_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_server_notification_service_tests)
  endif()
  if(TARGET oberin_character_creation_http_service_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_character_creation_http_service_tests)
  endif()
  if(TARGET oberin_character_creation_client_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_character_creation_client_tests)
  endif()
  if(TARGET oberin_password_input_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_password_input_tests)
  endif()
  if(TARGET oberin_native_character_creator_ui_tests)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_native_character_creator_ui_tests)
  endif()
  if(TARGET oberin_character_creation_http_harness)
    list(APPEND oberin_fx_snapshot_suite_deps oberin_character_creation_http_harness)
  endif()

  add_custom_target(
    oberin_fx_snapshot_suite
    DEPENDS
      ${oberin_fx_snapshot_suite_deps}
  )

  include(CTest)
  if(BUILD_TESTING)

    add_test(NAME "oberin_fx_unit" COMMAND "$<TARGET_FILE:oberin_fx_unit_tests>" "[unit]")
    add_test(NAME "oberin_fx_snapshot" COMMAND "$<TARGET_FILE:oberin_fx_snapshot_tests>" "[snapshot][synthetic]~[gamepath]")
    add_test(NAME "oberin_fx_gamepath_adapter_synthetic" COMMAND "$<TARGET_FILE:oberin_fx_snapshot_tests>" "[gamepath][synthetic]")
    add_test(NAME "oberin_runtime_paths" COMMAND "$<TARGET_FILE:oberin_runtime_paths_tests>" "[runtime_paths]")
    foreach(_selection_test oberin_selected_server_state oberin_selected_server_connection_info oberin_splash_server_selector)
      add_test(NAME "${_selection_test}" COMMAND "$<TARGET_FILE:${_selection_test}_tests>")
      set_tests_properties("${_selection_test}" PROPERTIES LABELS "oberin;selected_server;unit")
    endforeach()
    add_test(NAME "oberin_input_loop_contracts" COMMAND "$<TARGET_FILE:oberin_input_loop_contract_tests>" "[oberin][input][contracts]")
    add_test(NAME "oberin_spell_training_policy" COMMAND "$<TARGET_FILE:oberin_spell_training_policy_tests>" "[oberin][skills][training]")
    add_test(NAME "oberin_server_network_throttle_policy" COMMAND "$<TARGET_FILE:oberin_server_network_throttle_policy_tests>" "[oberin][network][throttle][harness]~[benchmark]")
    add_test(NAME "oberin_server_network_throttle_policy_benchmark" COMMAND "$<TARGET_FILE:oberin_server_network_throttle_policy_tests>" "[oberin][network][throttle][harness][benchmark]")
    add_test(NAME "oberin_build_compatibility_contracts" COMMAND "$<TARGET_FILE:oberin_build_compatibility_contract_tests>")
    add_test(NAME "oberin_item_definitions" COMMAND "$<TARGET_FILE:oberin_item_definition_tests>")
    if(TARGET oberin_account_password_hash_tests)
      add_test(NAME "oberin_account_password_hash" COMMAND "$<TARGET_FILE:oberin_account_password_hash_tests>" "[oberin][account][password_hash]")
    endif()
    if(TARGET oberin_account_persistence_tests)
      add_test(NAME "oberin_account_persistence" COMMAND "$<TARGET_FILE:oberin_account_persistence_tests>" "[oberin][account][persistence]")
    endif()
    if(TARGET oberin_account_persistence_c_bridge_tests)
      add_test(NAME "oberin_account_persistence_c_bridge" COMMAND "$<TARGET_FILE:oberin_account_persistence_c_bridge_tests>" "[oberin][account][bridge]")
    endif()
    if(TARGET oberin_server_runtime_config_tests)
      add_test(NAME "oberin_server_runtime_config" COMMAND "$<TARGET_FILE:oberin_server_runtime_config_tests>" "[oberin][server][runtime_config]")
    endif()
    add_test(NAME "oberin_character_creation_core" COMMAND "$<TARGET_FILE:oberin_character_creation_core_tests>" "[oberin][character_creation][core]")
    add_test(NAME "oberin_character_creation_availability" COMMAND "$<TARGET_FILE:oberin_character_creation_availability_tests>" "[oberin][character_creation][availability]")
    add_test(NAME "oberin_character_creation_http_service" COMMAND "$<TARGET_FILE:oberin_character_creation_http_service_tests>" "[oberin][character_creation][http_service]")
    add_test(NAME "oberin_character_creation_client" COMMAND "$<TARGET_FILE:oberin_character_creation_client_tests>")
    add_test(NAME "oberin_password_input" COMMAND "$<TARGET_FILE:oberin_password_input_tests>")
    add_test(NAME "oberin_native_character_creator_ui" COMMAND "$<TARGET_FILE:oberin_native_character_creator_ui_tests>")
    add_test(NAME "oberin_server_notification_service" COMMAND "$<TARGET_FILE:oberin_server_notification_service_tests>" "[oberin][server][notifications]")
    add_test(NAME "oberin_server_directory_bootstrap_service" COMMAND "$<TARGET_FILE:oberin_server_directory_bootstrap_service_tests>" "[oberin][bootstrap][server-directory]")
    set_tests_properties("oberin_fx_unit" PROPERTIES LABELS "oberin;effects;fx_unit")
    set_tests_properties("oberin_fx_snapshot" PROPERTIES LABELS "oberin;effects;fx_snapshot;synthetic")
    set_tests_properties("oberin_fx_gamepath_adapter_synthetic" PROPERTIES LABELS "oberin;effects;fx_gamepath_adapter;synthetic")
    set_tests_properties("oberin_runtime_paths" PROPERTIES LABELS "oberin;filesystem;runtime_paths")
    set_tests_properties("oberin_input_loop_contracts" PROPERTIES LABELS "oberin;input;contracts")
    set_tests_properties("oberin_server_network_throttle_policy" PROPERTIES LABELS "oberin;network;throttle;harness")
    set_tests_properties("oberin_build_compatibility_contracts" PROPERTIES LABELS "oberin;network;compatibility;shop")
    set_tests_properties("oberin_item_definitions" PROPERTIES LABELS "oberin;items;unit")
    if(TARGET oberin_account_password_hash_tests)
      set_tests_properties("oberin_account_password_hash" PROPERTIES LABELS "oberin;account;password_hash")
    endif()
    if(TARGET oberin_account_persistence_tests)
      set_tests_properties("oberin_account_persistence" PROPERTIES LABELS "oberin;account;persistence")
    endif()
    if(TARGET oberin_account_persistence_c_bridge_tests)
      set_tests_properties("oberin_account_persistence_c_bridge" PROPERTIES LABELS "oberin;account;bridge")
    endif()
    if(TARGET oberin_server_runtime_config_tests)
      set_tests_properties("oberin_server_runtime_config" PROPERTIES LABELS "oberin;server;runtime_config")
    endif()
    set_tests_properties("oberin_character_creation_core" PROPERTIES LABELS "oberin;character_creation;core")
    set_tests_properties("oberin_character_creation_availability" PROPERTIES LABELS "oberin;character_creation;availability")
    if(TARGET oberin_server_notification_service_tests)
      set_tests_properties(
        "oberin_server_notification_service"
        PROPERTIES
        LABELS "oberin;server;notifications"
        TIMEOUT 180
      )
    endif()
    if(TARGET oberin_server_directory_bootstrap_service_tests)
      set_tests_properties(
        "oberin_server_directory_bootstrap_service"
        PROPERTIES
        LABELS "oberin;bootstrap;server-directory"
        TIMEOUT 180
      )
    endif()
    if(TARGET oberin_character_creation_http_service_tests)
      set_tests_properties(
        "oberin_character_creation_http_service"
        PROPERTIES
        LABELS "oberin;character_creation;http_service"
        TIMEOUT 180
      )
    endif()
    if(TARGET oberin_character_creation_client_tests)
      set_tests_properties("oberin_character_creation_client" PROPERTIES
        LABELS "oberin;character_creation;client"
        TIMEOUT 180
      )
    endif()
    if(TARGET oberin_password_input_tests)
      set_tests_properties("oberin_password_input" PROPERTIES LABELS "oberin;character_creation;password;input")
    endif()
    if(TARGET oberin_native_character_creator_ui_tests)
      set_tests_properties("oberin_native_character_creator_ui" PROPERTIES
        LABELS "oberin;character_creation;ui;behavioral"
        TIMEOUT 180
      )
    endif()
    if(APPLE)
      set_tests_properties(
        "oberin_runtime_paths"
        PROPERTIES
        ENVIRONMENT "DYLD_LIBRARY_PATH=$<IF:$<CONFIG:Debug>,${SDL3_DEBUG_INSTALL_DIR},${SDL3_RELEASE_INSTALL_DIR}>/lib"
      )
    endif()
    set_tests_properties("oberin_server_network_throttle_policy_benchmark" PROPERTIES LABELS "oberin;network;throttle;harness;benchmark")

    if(TARGET client_fx_runtime_harness_debug)
      add_test(
        NAME "oberin_fx_runtime_ui_contracts"
        COMMAND
          "$<TARGET_FILE:client_fx_runtime_harness_debug>"
          "--runtime-contracts"
      )

      add_test(
        NAME "oberin_cursor_snapshots"
        COMMAND
          "$<TARGET_FILE:client_fx_runtime_harness_debug>"
          "--cursor-snapshots"
          "--fx-profile" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/effects/runtime/fx_runtime_profile_v1.txt"
          "--fx-runtime-data-root" "${CMAKE_SOURCE_DIR}/assets"
          "--fx-artifact-root" "${CMAKE_BINARY_DIR}/oberin_effect_artifacts"
          "--fx-baseline-root" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/cursors"
      )
      set_tests_properties("oberin_fx_runtime_ui_contracts" PROPERTIES
        LABELS "oberin;effects;runtime_harness;contracts;ui"
      )
      set_tests_properties("oberin_cursor_snapshots" PROPERTIES
        LABELS "oberin;effects;runtime_harness;snapshots;cursor"
      )
    endif()

    if(TARGET client_fx_runtime_harness_debug)
      add_test(
        NAME "oberin_fx_gamepath_adapter_runtime"
        COMMAND
          "$<TARGET_FILE:client_fx_runtime_harness_debug>"
          "--fx-profile" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/effects/runtime/fx_runtime_profile_v1.txt"
          "--fx-runtime-data-root" "${CMAKE_SOURCE_DIR}/assets"
          "--fx-artifact-root" "${CMAKE_BINARY_DIR}/oberin_effect_artifacts"
          "--fx-baseline-root" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/effects/runtime"
          "--fx-require-pictures"
      )
      set_tests_properties("oberin_fx_gamepath_adapter_runtime" PROPERTIES
        LABELS "oberin;effects;fx_gamepath_adapter;runtime"
      )

      add_test(
        NAME "oberin_fx_gamepath_adapter_runtime_neutral"
        COMMAND
          "$<TARGET_FILE:client_fx_runtime_harness_debug>"
          "--fx-profile" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/effects/runtime/fx_runtime_profile_v1.txt"
          "--fx-runtime-data-root" "${CMAKE_SOURCE_DIR}/assets"
          "--fx-artifact-root" "${CMAKE_BINARY_DIR}/oberin_effect_artifacts_neutral"
          "--fx-baseline-root" "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/effects/runtime_neutral"
          "--fx-require-pictures"
          "--fx-background-preset" "neutral_tan"
          "--fx-opaque-background"
      )
      set_tests_properties("oberin_fx_gamepath_adapter_runtime_neutral" PROPERTIES
        LABELS "oberin;effects;fx_gamepath_adapter;runtime;neutral_background"
      )

      add_test(
        NAME "oberin_fx_runtime_harness_contract_missing_args"
        COMMAND
          "${CMAKE_COMMAND}"
          "-DOBERIN_FX_RUNTIME_HARNESS_PATH=$<TARGET_FILE:client_fx_runtime_harness_debug>"
          "-P" "${CMAKE_SOURCE_DIR}/cmake/client/fx_runtime_harness_contract_missing_args.cmake"
      )
      set_tests_properties("oberin_fx_runtime_harness_contract_missing_args" PROPERTIES
        LABELS "oberin;effects;fx_contract;runtime_harness"
      )
    elseif(BUILD_CLIENT)
      message(FATAL_ERROR
        "client_fx_runtime_harness_debug is required for runtime FX harness tests. "
        "Runtime FX tests must run the isolated harness, not client_app_debug.")
    endif()

    if(TARGET client_creature_runtime_harness_debug)
      set(_creature_fixtures "${CMAKE_SOURCE_DIR}/tests/oberin/snapshots/creatures/runtime")
      if(OBERIN_COMMUNITY_FONTS AND NOT OBERIN_SYSTEM_GENEVA_PATH)
        string(APPEND _creature_fixtures "/community")
      endif()
      add_test(
        NAME "oberin_creature_runtime_snapshots"
        COMMAND
          "$<TARGET_FILE:client_creature_runtime_harness_debug>"
          "--creature-profile" "${_creature_fixtures}/creature_runtime_profile_v1.txt"
          "--creature-runtime-data-root" "${CMAKE_SOURCE_DIR}/assets"
          "--creature-artifact-root" "${CMAKE_BINARY_DIR}/oberin_creature_artifacts"
          "--creature-baseline-root" "${_creature_fixtures}"
          "--creature-require-pictures"
      )

      add_test(
        NAME "oberin_creature_runtime_harness_contract_missing_args"
        COMMAND
          "${CMAKE_COMMAND}"
          "-DOBERIN_CREATURE_RUNTIME_HARNESS_PATH=$<TARGET_FILE:client_creature_runtime_harness_debug>"
          "-P" "${CMAKE_SOURCE_DIR}/cmake/client/creature_runtime_harness_contract_missing_args.cmake"
      )
      set_tests_properties("oberin_creature_runtime_harness_contract_missing_args" PROPERTIES
        LABELS "oberin;creature;runtime_harness;contracts"
      )

      set_tests_properties("oberin_creature_runtime_snapshots" PROPERTIES
        LABELS "oberin;creature;runtime_harness;snapshots"
      )
    elseif(BUILD_CLIENT)
      message(FATAL_ERROR
        "client_creature_runtime_harness_debug is required for runtime creature harness tests. "
        "Creature runtime tests must run the isolated harness, not client_app_debug.")
    endif()
  endif()
endif()

if(TARGET client_app_debug AND TARGET pomme_tests_debug AND TARGET pomme_benchmarks_debug)
  set(OBERIN_CI_CLIENT_DEBUG_DEPS
    client_app_debug
    pomme_tests_debug
    pomme_benchmarks_debug
  )
  if(TARGET openplay_tests_debug)
    list(APPEND OBERIN_CI_CLIENT_DEBUG_DEPS openplay_tests_debug)
  endif()
  if(TARGET openplay_cross_runtime_debug)
    list(APPEND OBERIN_CI_CLIENT_DEBUG_DEPS openplay_cross_runtime_debug)
  endif()
  if(TARGET oberin_fx_snapshot_suite)
    list(APPEND OBERIN_CI_CLIENT_DEBUG_DEPS oberin_fx_snapshot_suite)
  endif()
  if(TARGET client_creature_runtime_harness_debug)
    list(APPEND OBERIN_CI_CLIENT_DEBUG_DEPS client_creature_runtime_harness_debug)
  endif()
  add_custom_target(ci_client_verify_debug_build
    DEPENDS ${OBERIN_CI_CLIENT_DEBUG_DEPS}
  )
endif()

if(TARGET client_app_release AND TARGET pomme_tests_release AND TARGET pomme_benchmarks_release)
  set(OBERIN_CI_CLIENT_RELEASE_DEPS
    client_app_release
    pomme_tests_release
    pomme_benchmarks_release
  )
  if(TARGET openplay_tests_release)
    list(APPEND OBERIN_CI_CLIENT_RELEASE_DEPS openplay_tests_release)
  endif()
  if(TARGET openplay_cross_runtime_release)
    list(APPEND OBERIN_CI_CLIENT_RELEASE_DEPS openplay_cross_runtime_release)
  endif()
  if(TARGET oberin_fx_snapshot_suite)
    list(APPEND OBERIN_CI_CLIENT_RELEASE_DEPS oberin_fx_snapshot_suite)
  endif()
  if(TARGET oberin_server_directory_bootstrap_service_tests)
    list(APPEND OBERIN_CI_CLIENT_RELEASE_DEPS oberin_server_directory_bootstrap_service_tests)
  endif()
  add_custom_target(ci_client_verify_release_build
    DEPENDS ${OBERIN_CI_CLIENT_RELEASE_DEPS}
  )
endif()

if(TARGET pomme_tests_debug
   AND TARGET pomme_tests_release
   AND TARGET openplay_tests_debug
   AND TARGET openplay_tests_release)
  set(_parallel_openplay_pomme_debug_deps
    pomme_tests_debug
    openplay_tests_debug
  )
  set(_parallel_openplay_pomme_release_deps
    pomme_tests_release
    openplay_tests_release
  )
  set(_parallel_openplay_pomme_deps)
  get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)

  # On single-config Windows builds, Catch2 is configured for the active config
  # only. Building release POMME tests from a Debug configure mixes runtime
  # models and fails link-time /failifmismatch checks.
  if(_is_multi_config)
    list(APPEND _parallel_openplay_pomme_deps
      ${_parallel_openplay_pomme_debug_deps}
      ${_parallel_openplay_pomme_release_deps}
    )
  elseif(WIN32)
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _parallel_cfg)
    if(_parallel_cfg STREQUAL "RELEASE")
      list(APPEND _parallel_openplay_pomme_deps ${_parallel_openplay_pomme_release_deps})
    else()
      list(APPEND _parallel_openplay_pomme_deps ${_parallel_openplay_pomme_debug_deps})
    endif()
  else()
    list(APPEND _parallel_openplay_pomme_deps
      ${_parallel_openplay_pomme_debug_deps}
      ${_parallel_openplay_pomme_release_deps}
    )
  endif()

  # Regression guard: build OpenPlay/POMME test binaries together to catch
  # runtime staging conflicts early in CI.
  add_custom_target(ci_client_parallel_openplay_pomme_build
    DEPENDS
      ${_parallel_openplay_pomme_deps}
  )
endif()

if(TARGET openplay_tests_debug AND TARGET openplay_tests_release)
  set(_parallel_openplay_debug_deps
    openplay_tests_debug
  )
  set(_parallel_openplay_release_deps
    openplay_tests_release
  )
  set(_parallel_openplay_deps)
  get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)

  if(_is_multi_config)
    list(APPEND _parallel_openplay_deps
      ${_parallel_openplay_debug_deps}
      ${_parallel_openplay_release_deps}
    )
  elseif(WIN32)
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _parallel_openplay_cfg)
    if(_parallel_openplay_cfg STREQUAL "RELEASE")
      list(APPEND _parallel_openplay_deps ${_parallel_openplay_release_deps})
    else()
      list(APPEND _parallel_openplay_deps ${_parallel_openplay_debug_deps})
    endif()
  else()
    list(APPEND _parallel_openplay_deps
      ${_parallel_openplay_debug_deps}
      ${_parallel_openplay_release_deps}
    )
  endif()

  add_custom_target(ci_client_parallel_openplay_build
    DEPENDS
      ${_parallel_openplay_deps}
  )
endif()

if(TARGET server_app_debug)
  add_custom_target(ci_server_verify_debug_build DEPENDS server_app_debug)
endif()

if(TARGET server_app_release)
  add_custom_target(ci_server_verify_release_build DEPENDS server_app_release)
endif()

add_custom_target(resource_preflight_all
  COMMAND ${CMAKE_COMMAND}
    -DOBERIN_SOURCE_DIR:PATH=${CMAKE_SOURCE_DIR}
    -DOBERIN_RESOURCE_SCOPE=all
    -P ${CMAKE_SOURCE_DIR}/cmake/preflight_resource_layout.cmake
  COMMENT "Validating resource source layout (all)"
  VERBATIM
)

add_custom_target(resource_preflight_client
  COMMAND ${CMAKE_COMMAND}
    -DOBERIN_SOURCE_DIR:PATH=${CMAKE_SOURCE_DIR}
    -DOBERIN_RESOURCE_SCOPE=client
    -P ${CMAKE_SOURCE_DIR}/cmake/preflight_resource_layout.cmake
  COMMENT "Validating resource source layout (client)"
  VERBATIM
)

add_custom_target(resource_preflight_server
  COMMAND ${CMAKE_COMMAND}
    -DOBERIN_SOURCE_DIR:PATH=${CMAKE_SOURCE_DIR}
    -DOBERIN_RESOURCE_SCOPE=server
    -P ${CMAKE_SOURCE_DIR}/cmake/preflight_resource_layout.cmake
  COMMENT "Validating resource source layout (server)"
  VERBATIM
)

# Linux rendering matches the historical references for the same CPU.
# Keep generated artifacts under their native Linux architecture tags.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(_oberin_linux_baseline "x86_64-macos")
  elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(_oberin_linux_baseline "arm64-macos")
  endif()
endif()
if(_oberin_linux_baseline)
  foreach(_historical_fx_test oberin_cursor_snapshots oberin_fx_gamepath_adapter_runtime oberin_fx_gamepath_adapter_runtime_neutral)
    if(TEST "${_historical_fx_test}")
      set_property(TEST "${_historical_fx_test}" APPEND PROPERTY ENVIRONMENT
        "OBERIN_EFFECTS_BASELINE_ARCH=${_oberin_linux_baseline}")
    endif()
  endforeach()
  if(TEST oberin_creature_runtime_snapshots)
    set_property(TEST oberin_creature_runtime_snapshots APPEND PROPERTY ENVIRONMENT
      "OBERIN_CREATURES_BASELINE_ARCH=${_oberin_linux_baseline}")
  endif()
endif()
