# Purpose: centralize cacheable ExternalProject root resolution.
# Why: CI can point dependencies outside disposable build trees, while local
# defaults remain unchanged when no cache roots are configured.

set(
  OBERIN_EXTERNAL_CACHE_ROOT
  ""
  CACHE PATH
  "Optional shared root for cacheable ExternalProject state"
)
set(
  OBERIN_EXTERNAL_THIRDPARTY_ROOT
  ""
  CACHE PATH
  "Optional shared root for third-party ExternalProject state"
)
set(
  OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT
  ""
  CACHE PATH
  "Optional shared root for third-party ExternalProject source material"
)
set(
  OBERIN_EXTERNAL_LOCAL_ROOT
  ""
  CACHE PATH
  "Optional shared root for in-repo ExternalProject state"
)

function(oberin_resolve_external_class_root out_var dependency_class)
  if(dependency_class STREQUAL "thirdparty")
    set(_root "${OBERIN_EXTERNAL_THIRDPARTY_ROOT}")
    if("${_root}" STREQUAL "" AND DEFINED ENV{OBERIN_EXTERNAL_THIRDPARTY_ROOT} AND NOT "$ENV{OBERIN_EXTERNAL_THIRDPARTY_ROOT}" STREQUAL "")
      set(_root "$ENV{OBERIN_EXTERNAL_THIRDPARTY_ROOT}")
    endif()
  elseif(dependency_class STREQUAL "local")
    set(_root "${OBERIN_EXTERNAL_LOCAL_ROOT}")
    if("${_root}" STREQUAL "" AND DEFINED ENV{OBERIN_EXTERNAL_LOCAL_ROOT} AND NOT "$ENV{OBERIN_EXTERNAL_LOCAL_ROOT}" STREQUAL "")
      set(_root "$ENV{OBERIN_EXTERNAL_LOCAL_ROOT}")
    endif()
  else()
    message(FATAL_ERROR "Unknown dependency class '${dependency_class}'")
  endif()

  if("${_root}" STREQUAL "")
    set(_root "${OBERIN_EXTERNAL_CACHE_ROOT}")
    if("${_root}" STREQUAL "" AND DEFINED ENV{OBERIN_EXTERNAL_CACHE_ROOT} AND NOT "$ENV{OBERIN_EXTERNAL_CACHE_ROOT}" STREQUAL "")
      set(_root "$ENV{OBERIN_EXTERNAL_CACHE_ROOT}")
    endif()
    if(NOT "${_root}" STREQUAL "")
      set(_root "${_root}/${dependency_class}")
    endif()
  endif()

  if(NOT "${_root}" STREQUAL "" AND WIN32)
    # ExternalProject / FetchContent embed these paths into generated CMake
    # snippets on Windows. Normalize to forward-slash CMake paths so backslash
    # sequences from drive-rooted paths cannot be misparsed as escapes.
    file(TO_CMAKE_PATH "${_root}" _root)
  endif()

  set(${out_var} "${_root}" PARENT_SCOPE)
endfunction()

function(oberin_resolve_external_thirdparty_source_root out_var)
  set(_root "${OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT}")
  if("${_root}" STREQUAL "" AND DEFINED ENV{OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT} AND NOT "$ENV{OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT}" STREQUAL "")
    set(_root "$ENV{OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT}")
  endif()

  if(NOT "${_root}" STREQUAL "" AND WIN32)
    file(TO_CMAKE_PATH "${_root}" _root)
  endif()

  set(${out_var} "${_root}" PARENT_SCOPE)
endfunction()

function(oberin_resolve_external_family_root out_var dependency_class dependency_family)
  oberin_resolve_external_class_root(_class_root "${dependency_class}")
  if("${_class_root}" STREQUAL "" OR "${dependency_family}" STREQUAL "")
    set(${out_var} "" PARENT_SCOPE)
    return()
  endif()

  set(${out_var} "${_class_root}/families/${dependency_family}" PARENT_SCOPE)
endfunction()

function(oberin_external_prefix out_var dependency_class target_name)
  set(_dependency_family "")
  if(ARGC GREATER 3)
    set(_dependency_family "${ARGV3}")
  endif()

  oberin_resolve_external_class_root(_class_root "${dependency_class}")
  oberin_resolve_external_family_root(_family_root "${dependency_class}" "${_dependency_family}")

  if("${_family_root}" STREQUAL "")
    if("${_class_root}" STREQUAL "")
      set(_path "${CMAKE_BINARY_DIR}/external/${target_name}")
    else()
      set(_path "${_class_root}/prefix/${target_name}")
    endif()
  else()
    set(_path "${_family_root}/prefix/${target_name}")
  endif()
  set(${out_var} "${_path}" PARENT_SCOPE)
endfunction()

function(oberin_external_install_dir out_var dependency_class install_name)
  set(_dependency_family "")
  if(ARGC GREATER 3)
    set(_dependency_family "${ARGV3}")
  endif()

  oberin_resolve_external_class_root(_class_root "${dependency_class}")
  oberin_resolve_external_family_root(_family_root "${dependency_class}" "${_dependency_family}")

  if("${_family_root}" STREQUAL "")
    if("${_class_root}" STREQUAL "")
      set(_path "${CMAKE_BINARY_DIR}/${install_name}")
    else()
      set(_path "${_class_root}/install/${install_name}")
    endif()
  else()
    set(_path "${_family_root}/install/${install_name}")
  endif()
  set(${out_var} "${_path}" PARENT_SCOPE)
endfunction()

function(oberin_external_source_dir out_var dependency_class source_name)
  set(_dependency_family "")
  if(ARGC GREATER 3)
    set(_dependency_family "${ARGV3}")
  endif()

  oberin_resolve_external_class_root(_class_root "${dependency_class}")
  oberin_resolve_external_family_root(_family_root "${dependency_class}" "${_dependency_family}")

  # Shared git-based third-party sources are safest when their checkout lives
  # outside mutable configure/build/install state. CI can opt into a dedicated
  # source root via OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT while native/local
  # flows keep the historical combined layout.
  if(dependency_class STREQUAL "thirdparty")
    oberin_resolve_external_thirdparty_source_root(_thirdparty_source_root)
    if(NOT "${_thirdparty_source_root}" STREQUAL "")
      if("${_dependency_family}" STREQUAL "")
        set(_path "${_thirdparty_source_root}/source/${source_name}")
      else()
        set(_path "${_thirdparty_source_root}/families/${_dependency_family}/source/${source_name}")
      endif()
      set(${out_var} "${_path}" PARENT_SCOPE)
      return()
    endif()
  endif()

  if(NOT "${_family_root}" STREQUAL "")
    set(_path "${_family_root}/source/${source_name}")
  elseif("${_class_root}" STREQUAL "")
    set(_path "${CMAKE_BINARY_DIR}/external_sources/${source_name}")
  else()
    set(_path "${_class_root}/source/${source_name}")
  endif()

  set(${out_var} "${_path}" PARENT_SCOPE)
endfunction()

function(oberin_external_stamp_dir out_var prefix_path target_name)
  set(${out_var} "${prefix_path}/src/${target_name}-stamp" PARENT_SCOPE)
endfunction()

function(oberin_external_build_dir out_var prefix_path target_name)
  set(${out_var} "${prefix_path}/src/${target_name}-build" PARENT_SCOPE)
endfunction()
