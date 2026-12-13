# Purpose: Canonical native Windows package staging logic for required CI lanes.
# Runs: Windows packaging step in required CI lane and local required-lane runner.
# What: Stages client/server runtime trees, OpenPlay/SDL libs, icons, and helper scripts.
# Why: Avoids Bash/WSL path/shell dependency and keeps Windows packaging deterministic.
cmake_minimum_required(VERSION 3.20)

set(_required_vars
  VARIANT
  GAME_DIR
  OUT_ROOT
  ARCH
  CLIENT_RUNTIME_SRC
  SERVER_RUNTIME_SRC
  CLIENT_OPENPLAY_SRC
  SERVER_OPENPLAY_SRC
)
foreach(_var IN LISTS _required_vars)
  if(NOT DEFINED ${_var} OR "${${_var}}" STREQUAL "")
    message(FATAL_ERROR "Missing required -D${_var}=... for package_windows_bundle.cmake")
  endif()
endforeach()

set(_runtime_asset_stage_script "${GAME_DIR}/cmake/stage_runtime_assets.cmake")

if(NOT VARIANT STREQUAL "debug" AND NOT VARIANT STREQUAL "release")
  message(FATAL_ERROR "Unsupported VARIANT='${VARIANT}' (expected debug|release)")
endif()

if(NOT DEFINED COPY_WINDOWS_DEBUG_SYMBOLS OR "${COPY_WINDOWS_DEBUG_SYMBOLS}" STREQUAL "")
  set(COPY_WINDOWS_DEBUG_SYMBOLS OFF)
endif()

include("${GAME_DIR}/cmake/windows_crt.cmake")
oberin_resolve_windows_crt(_windows_crt_directory)

function(copy_required src dst)
  if(NOT EXISTS "${src}")
    message(FATAL_ERROR "Missing expected artifact: ${src}")
  endif()

  get_filename_component(_dst_parent "${dst}" DIRECTORY)
  file(MAKE_DIRECTORY "${_dst_parent}")

  if(IS_DIRECTORY "${src}")
    get_filename_component(_src_name "${src}" NAME)
    get_filename_component(_dst_name "${dst}" NAME)
    file(COPY "${src}" DESTINATION "${_dst_parent}")
    if(NOT "${_src_name}" STREQUAL "${_dst_name}")
      if(EXISTS "${dst}")
        file(REMOVE_RECURSE "${dst}")
      endif()
      file(RENAME "${_dst_parent}/${_src_name}" "${dst}")
    endif()
  else()
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${src}" "${dst}"
      RESULT_VARIABLE _copy_result
    )
    if(NOT _copy_result EQUAL 0)
      message(FATAL_ERROR "Failed to copy required file '${src}' -> '${dst}'")
    endif()
  endif()
endfunction()

function(copy_optional src dst)
  if(NOT EXISTS "${src}")
    return()
  endif()
  copy_required("${src}" "${dst}")
endfunction()

function(resolve_existing_file out_var)
  foreach(_candidate IN LISTS ARGN)
    if(EXISTS "${_candidate}")
      set(${out_var} "${_candidate}" PARENT_SCOPE)
      return()
    endif()
  endforeach()

  list(GET ARGN 0 _first_candidate)
  set(${out_var} "${_first_candidate}" PARENT_SCOPE)
endfunction()

function(copy_dir_contents_required src dst)
  if(NOT IS_DIRECTORY "${src}")
    message(FATAL_ERROR "Missing expected directory: ${src}")
  endif()
  file(MAKE_DIRECTORY "${dst}")
  file(GLOB _entries RELATIVE "${src}" "${src}/*")
  foreach(_entry IN LISTS _entries)
    copy_required("${src}/${_entry}" "${dst}/${_entry}")
  endforeach()
endfunction()

function(stage_filtered_runtime_assets stage_kind src dst)
  execute_process(
    COMMAND "${CMAKE_COMMAND}"
      "-DOBERIN_STAGE_KIND=${stage_kind}"
      "-DOBERIN_STAGE_SOURCE_DIR=${src}"
      "-DOBERIN_STAGE_DEST_DIR=${dst}"
      -P "${_runtime_asset_stage_script}"
    RESULT_VARIABLE _stage_result
  )
  if(NOT _stage_result EQUAL 0)
    message(FATAL_ERROR "Failed to stage filtered ${stage_kind} assets from '${src}' to '${dst}'")
  endif()
endfunction()

function(stage_client_runtime runtime_src runtime_dst)
  copy_required("${runtime_src}/Oberin Client.exe" "${runtime_dst}/Oberin Client.exe")
  copy_required("${GAME_DIR}/assets/Healthbar Settings.txt" "${runtime_dst}/Healthbar Settings.txt")
  stage_filtered_runtime_assets("graphics" "${GAME_DIR}/assets/Oberin Graphics" "${runtime_dst}/Oberin Graphics")
  stage_filtered_runtime_assets("sounds" "${GAME_DIR}/assets/Oberin Sounds" "${runtime_dst}/Oberin Sounds")
  copy_required("${GAME_DIR}/assets/Oberin World" "${runtime_dst}/Oberin World")
  copy_required("${GAME_DIR}/assets/fonts" "${runtime_dst}/fonts")
  copy_required("${GAME_DIR}/rsrc/OberinClient.rsrc" "${runtime_dst}/OberinClient.rsrc")
  copy_required("${GAME_DIR}/rsrc/OberinClient.rsrc.rsrc" "${runtime_dst}/OberinClient.rsrc.rsrc")
  file(MAKE_DIRECTORY "${runtime_dst}/Oberin Logs")
endfunction()

function(stage_server_runtime runtime_src runtime_dst)
  copy_required("${runtime_src}/Oberin Server.exe" "${runtime_dst}/Oberin Server.exe")
  execute_process(
    COMMAND "${CMAKE_COMMAND}"
      "-DSOURCE_DIR=${GAME_DIR}/serversettings"
      "-DDEST_DIR=${runtime_dst}"
      -P "${GAME_DIR}/cmake/stage_server_seed.cmake"
    COMMAND_ERROR_IS_FATAL ANY
  )
  copy_required("${GAME_DIR}/assets/Healthbar Settings.txt" "${runtime_dst}/Healthbar Settings.txt")
  stage_filtered_runtime_assets("graphics" "${GAME_DIR}/assets/Oberin Graphics" "${runtime_dst}/Oberin Graphics")
  copy_required("${GAME_DIR}/assets/Oberin World" "${runtime_dst}/Oberin World")
  copy_required("${GAME_DIR}/assets/fonts" "${runtime_dst}/fonts")
  copy_required("${GAME_DIR}/rsrc/OberinServer.rsrc" "${runtime_dst}/OberinServer.rsrc")
  copy_required("${GAME_DIR}/rsrc/OberinServer.rsrc.rsrc" "${runtime_dst}/OberinServer.rsrc.rsrc")
  file(MAKE_DIRECTORY
    "${runtime_dst}/Oberin Logs"
    "${runtime_dst}/AKA IP"
    "${runtime_dst}/AKA Mac"
    "${runtime_dst}/CC Logs"
    "${runtime_dst}/GM Logs"
    "${runtime_dst}/Oberin Containers"
  )
endfunction()

function(copy_windows_runtime_libs runtime_src openplay_src runtime_dst)
  resolve_existing_file(_openplay_dll
    "${openplay_src}/OpenPlay.dll"
    "${runtime_src}/OpenPlay.dll"
  )
  resolve_existing_file(_tcpip_dll
    "${openplay_src}/TCPIP.dll"
    "${openplay_src}/OpenPlay Modules/TCPIP.dll"
    "${runtime_src}/OpenPlay Modules/TCPIP.dll"
  )
  resolve_existing_file(_openplay_manifest
    "${openplay_src}/OpenPlay.dll.manifest"
    "${runtime_src}/OpenPlay.dll.manifest"
  )
  resolve_existing_file(_tcpip_manifest
    "${openplay_src}/TCPIP.dll.manifest"
    "${openplay_src}/OpenPlay Modules/TCPIP.dll.manifest"
    "${runtime_src}/OpenPlay Modules/TCPIP.dll.manifest"
  )

  copy_required("${runtime_src}/SDL3.dll" "${runtime_dst}/SDL3.dll")
  copy_required("${_openplay_dll}" "${runtime_dst}/OpenPlay.dll")
  copy_required("${_tcpip_dll}" "${runtime_dst}/OpenPlay Modules/TCPIP.dll")
  copy_optional("${_openplay_manifest}" "${runtime_dst}/OpenPlay.dll.manifest")
  copy_optional("${_tcpip_manifest}" "${runtime_dst}/OpenPlay Modules/TCPIP.dll.manifest")
endfunction()

function(copy_windows_debug_symbols_if_present runtime_src openplay_src runtime_dst app_base)
  resolve_existing_file(_openplay_pdb
    "${openplay_src}/OpenPlay.pdb"
    "${runtime_src}/OpenPlay.pdb"
  )
  resolve_existing_file(_tcpip_pdb
    "${openplay_src}/TCPIP.pdb"
    "${openplay_src}/OpenPlay Modules/TCPIP.pdb"
    "${runtime_src}/OpenPlay Modules/TCPIP.pdb"
  )

  copy_optional("${runtime_src}/${app_base}.pdb" "${runtime_dst}/${app_base}.pdb")
  copy_optional("${_openplay_pdb}" "${runtime_dst}/OpenPlay.pdb")
  copy_optional("${_tcpip_pdb}" "${runtime_dst}/OpenPlay Modules/TCPIP.pdb")
endfunction()

function(add_windows_app_icon_sidecar app_dir icon_source)
  if(NOT IS_DIRECTORY "${app_dir}")
    return()
  endif()
  copy_required("${icon_source}" "${app_dir}/OberinAppIcon.ico")
endfunction()

function(add_windows_asset_file_icon_support app_dir icon_source)
  if(NOT IS_DIRECTORY "${app_dir}")
    return()
  endif()

  copy_required("${icon_source}" "${app_dir}/OberinAssetFile.ico")

  set(_apply_script "${app_dir}/Apply Asset File Icons.bat")
  file(WRITE "${_apply_script}" "@echo off\r\n")
  file(APPEND "${_apply_script}" "setlocal\r\n")
  file(APPEND "${_apply_script}" "set \"ICON=%~dp0OberinAssetFile.ico\"\r\n")
  file(APPEND "${_apply_script}" "if not exist \"%ICON%\" (\r\n")
  file(APPEND "${_apply_script}" "  echo Missing icon file: %ICON%\r\n")
  file(APPEND "${_apply_script}" "  exit /b 1\r\n")
  file(APPEND "${_apply_script}" ")\r\n")
  file(APPEND "${_apply_script}" "call :register \".pxt\" \"Oberin.PXT\" \"Oberin PXT Asset\"\r\n")
  file(APPEND "${_apply_script}" "call :register \".pct\" \"Oberin.PCT\" \"Oberin PCT Asset\"\r\n")
  file(APPEND "${_apply_script}" "call :register \".sds\" \"Oberin.SDS\" \"Oberin SDS Asset\"\r\n")
  file(APPEND "${_apply_script}" "echo Applied Oberin asset icons for .pxt .pct .sds under HKCU\\Software\\Classes.\r\n")
  file(APPEND "${_apply_script}" "echo Extensionless files (Oberin World, music 1-6) cannot be assigned per-file icons in Explorer.\r\n")
  file(APPEND "${_apply_script}" "echo Sign out/in or restart Explorer if icons do not refresh immediately.\r\n")
  file(APPEND "${_apply_script}" "exit /b 0\r\n")
  file(APPEND "${_apply_script}" "\r\n")
  file(APPEND "${_apply_script}" ":register\r\n")
  file(APPEND "${_apply_script}" "set \"EXT=%~1\"\r\n")
  file(APPEND "${_apply_script}" "set \"CLASS=%~2\"\r\n")
  file(APPEND "${_apply_script}" "set \"LABEL=%~3\"\r\n")
  file(APPEND "${_apply_script}" "reg add \"HKCU\\Software\\Classes\\%EXT%\" /ve /d \"%CLASS%\" /f >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "reg add \"HKCU\\Software\\Classes\\%CLASS%\" /ve /d \"%LABEL%\" /f >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "reg add \"HKCU\\Software\\Classes\\%CLASS%\\DefaultIcon\" /ve /d \"%ICON%,0\" /f >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "exit /b 0\r\n")
endfunction()

function(apply_windows_folder_icon_metadata runtime_root icon_source)
  if(NOT IS_DIRECTORY "${runtime_root}")
    return()
  endif()

  copy_required("${icon_source}" "${runtime_root}/OberinFolder.ico")
  file(WRITE "${runtime_root}/desktop.ini" "[.ShellClassInfo]\r\nIconResource=.\\OberinFolder.ico,0\r\n")

  file(GLOB _top_entries LIST_DIRECTORIES true "${runtime_root}/*")
  foreach(_entry IN LISTS _top_entries)
    if(NOT IS_DIRECTORY "${_entry}")
      continue()
    endif()
    copy_required("${icon_source}" "${_entry}/OberinFolder.ico")
    file(WRITE "${_entry}/desktop.ini" "[.ShellClassInfo]\r\nIconResource=.\\OberinFolder.ico,0\r\n")
  endforeach()

  set(_apply_script "${runtime_root}/Apply Folder Icons.bat")
  file(WRITE "${_apply_script}" "@echo off\r\n")
  file(APPEND "${_apply_script}" "setlocal\r\n")
  file(APPEND "${_apply_script}" "for /D %%D in (*) do (\r\n")
  file(APPEND "${_apply_script}" "  if exist \"%%D\\desktop.ini\" (\r\n")
  file(APPEND "${_apply_script}" "    attrib +s +r \"%%D\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "    attrib +h +s \"%%D\\desktop.ini\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "    if exist \"%%D\\OberinFolder.ico\" attrib +h \"%%D\\OberinFolder.ico\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "  )\r\n")
  file(APPEND "${_apply_script}" ")\r\n")
  file(APPEND "${_apply_script}" "if exist \"desktop.ini\" (\r\n")
  file(APPEND "${_apply_script}" "  attrib +s +r \".\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "  attrib +h +s \"desktop.ini\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" "  if exist \"OberinFolder.ico\" attrib +h \"OberinFolder.ico\" >nul 2>&1\r\n")
  file(APPEND "${_apply_script}" ")\r\n")
  file(APPEND "${_apply_script}" "echo Applied Oberin folder icon attributes.\r\n")
endfunction()

set(runtime_root "${OUT_ROOT}/windows-${ARCH}")
set(client_root "${runtime_root}/Oberin Client")
set(server_root "${runtime_root}/Oberin Server")

set(windows_client_icon_source "${GAME_DIR}/assets/icons/windows/oberin-client.ico")
set(windows_server_icon_source "${GAME_DIR}/assets/icons/windows/oberin-server.ico")
set(windows_folder_icon_source "${GAME_DIR}/assets/icons/windows/oberin-folder.ico")
set(windows_asset_icon_source "${GAME_DIR}/assets/icons/windows/oberin-asset.ico")

stage_client_runtime("${CLIENT_RUNTIME_SRC}" "${client_root}")
stage_server_runtime("${SERVER_RUNTIME_SRC}" "${server_root}")

copy_windows_runtime_libs("${CLIENT_RUNTIME_SRC}" "${CLIENT_OPENPLAY_SRC}" "${client_root}")
copy_windows_runtime_libs("${SERVER_RUNTIME_SRC}" "${SERVER_OPENPLAY_SRC}" "${server_root}")
oberin_stage_windows_crt("${_windows_crt_directory}" "${client_root}")
oberin_stage_windows_crt("${_windows_crt_directory}" "${server_root}")

copy_optional("${CLIENT_RUNTIME_SRC}/Oberin Client.exe.manifest" "${client_root}/Oberin Client.exe.manifest")
copy_optional("${SERVER_RUNTIME_SRC}/Oberin Server.exe.manifest" "${server_root}/Oberin Server.exe.manifest")

if(COPY_WINDOWS_DEBUG_SYMBOLS)
  copy_windows_debug_symbols_if_present("${CLIENT_RUNTIME_SRC}" "${CLIENT_OPENPLAY_SRC}" "${client_root}" "Oberin Client")
  copy_windows_debug_symbols_if_present("${SERVER_RUNTIME_SRC}" "${SERVER_OPENPLAY_SRC}" "${server_root}" "Oberin Server")
endif()

add_windows_app_icon_sidecar("${client_root}" "${windows_client_icon_source}")
add_windows_app_icon_sidecar("${server_root}" "${windows_server_icon_source}")
add_windows_asset_file_icon_support("${client_root}" "${windows_asset_icon_source}")
add_windows_asset_file_icon_support("${server_root}" "${windows_asset_icon_source}")
apply_windows_folder_icon_metadata("${client_root}" "${windows_folder_icon_source}")
apply_windows_folder_icon_metadata("${server_root}" "${windows_folder_icon_source}")

message(STATUS "Packaged windows-${ARCH} (${VARIANT}) at ${runtime_root}")
