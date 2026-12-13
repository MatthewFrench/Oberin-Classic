# Purpose: Canonical package finalization for CI/local packaging output trees.
# Runs: Linux and Windows packaging steps in CI and local packaging helpers.
# What: Removes noise files and writes MANIFEST.txt and SHA256SUMS.txt.
# Why: Keeps release artifacts deterministic and easy to verify/reproduce.
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED OUT_DIR OR "${OUT_DIR}" STREQUAL "")
  message(FATAL_ERROR "Missing required -DOUT_DIR=<path> for finalize_package_tree.cmake")
endif()

if(NOT IS_DIRECTORY "${OUT_DIR}")
  message(FATAL_ERROR "Package output directory does not exist: ${OUT_DIR}")
endif()

if(NOT DEFINED STRICT_ALLOWLIST OR "${STRICT_ALLOWLIST}" STREQUAL "")
  set(STRICT_ALLOWLIST ON)
endif()

function(remove_noise_file filename)
  file(GLOB_RECURSE _entries RELATIVE "${OUT_DIR}" "${OUT_DIR}/*")
  foreach(_entry IN LISTS _entries)
    if(IS_DIRECTORY "${OUT_DIR}/${_entry}")
      continue()
    endif()
    get_filename_component(_basename "${_entry}" NAME)
    if(_basename STREQUAL "${filename}")
      file(REMOVE "${OUT_DIR}/${_entry}")
    endif()
  endforeach()
endfunction()

set(OBERIN_PACKAGE_CLIENT_ALLOWED_ROOTS
  ".directory"
  ".oberin-folder.png"
  "Apply Asset File Icons.bat"
  "Apply Folder Icons.bat"
  "Healthbar Settings.txt"
  "README.txt"
  "Legal"
  "Install Asset File Icons.sh"
  "Launch Oberin Client.desktop"
  "Oberin Client"
  "Oberin Client.app"
  "Oberin Client.exe"
  "Oberin Client.exe.manifest"
  "Oberin Client.pdb"
  "Oberin Graphics"
  "Oberin Logs"
  "Oberin Sounds"
  "Oberin World"
  "OberinAppIcon.ico"
  "OberinAppIcon.png"
  "OberinAssetFile.ico"
  "OberinAssetFile.png"
  "OberinClient.rsrc"
  "OberinClient.rsrc.rsrc"
  "OberinFolder.ico"
  "OpenPlay Modules"
  "OpenPlay.dll"
  "OpenPlay.dll.manifest"
  "OpenPlay.pdb"
  "SDL3.dll"
  "libSDL3.so"
  "libSDL3.so.0"
  "libSDL3.so.0.2.10"
  "desktop.ini"
  "fonts"
  "launch-oberin-client.sh"
  "linux_desktop_launcher.py"
)

set(OBERIN_PACKAGE_SERVER_ALLOWED_ROOTS
  "Start Local World.cmd"
  "Start Local World.command"
  "start-local-world.sh"
  ".directory"
  ".oberin-folder.png"
  "AKA IP"
  "AKA Mac"
  "Apply Asset File Icons.bat"
  "Apply Folder Icons.bat"
  "CC Logs"
  "Chests Settings"
  "Creature Settings"
  "Custom Trade Settings"
  "GM Logs"
  "Healthbar Settings.txt"
  "README.txt"
  "Legal"
  "Install Asset File Icons.sh"
  "Item Settings"
  "Launch Oberin Server.desktop"
  "Lighting Areas"
  "Login Message"
  "NPC Settings"
  "Oberin Config"
  "Oberin Containers"
  "Oberin Graphics"
  "Oberin Halls"
  "Oberin Logs"
  "Oberin Server"
  "Oberin Server.app"
  "Oberin Server.exe"
  "Oberin Server.exe.manifest"
  "Oberin Server.pdb"
  "Oberin Signs"
  "Oberin World"
  "OberinAppIcon.ico"
  "OberinAppIcon.png"
  "OberinAssetFile.ico"
  "OberinAssetFile.png"
  "OberinFolder.ico"
  "OberinServer.rsrc"
  "OberinServer.rsrc.rsrc"
  "OpenPlay Modules"
  "OpenPlay.dll"
  "OpenPlay.dll.manifest"
  "OpenPlay.pdb"
  "SDL3.dll"
  "libSDL3.so"
  "libSDL3.so.0"
  "libSDL3.so.0.2.10"
  "Server Settings"
  "Weapon Settings"
  "desktop.ini"
  "fonts"
  "launch-oberin-server.sh"
  "linux_desktop_launcher.py"
  "tools"
)

include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/windows_crt.cmake")
list(APPEND OBERIN_PACKAGE_CLIENT_ALLOWED_ROOTS "Windows Runtime.txt" ${OBERIN_WINDOWS_CRT_NAMES})
list(APPEND OBERIN_PACKAGE_SERVER_ALLOWED_ROOTS "Windows Runtime.txt" ${OBERIN_WINDOWS_CRT_NAMES})

function(is_allowed_root_component role component out_var)
  if(role STREQUAL "client")
    list(FIND OBERIN_PACKAGE_CLIENT_ALLOWED_ROOTS "${component}" _idx)
  elseif(role STREQUAL "server")
    list(FIND OBERIN_PACKAGE_SERVER_ALLOWED_ROOTS "${component}" _idx)
  else()
    message(FATAL_ERROR "Unknown package role '${role}' in allowlist validation")
  endif()

  if(_idx GREATER -1)
    set(${out_var} TRUE PARENT_SCOPE)
  else()
    set(${out_var} FALSE PARENT_SCOPE)
  endif()
endfunction()

function(validate_manifest_allowlist)
  set(_unexpected_entries)

  foreach(_entry IN LISTS ARGN)
    if(_entry MATCHES "(^|/)Accounts/[^/]+")
      list(APPEND _unexpected_entries "${_entry} (player accounts must not be distributed)")
      continue()
    endif()
    if(_entry STREQUAL "MANIFEST.txt" OR _entry STREQUAL "SHA256SUMS.txt")
      continue()
    endif()

    if(NOT _entry MATCHES "^([^/]+)/([^/]+)/([^/]+)(/.*)?$")
      list(APPEND _unexpected_entries "${_entry} (unexpected package path shape)")
      continue()
    endif()

    set(_platform_root "${CMAKE_MATCH_1}")
    set(_bundle_name "${CMAKE_MATCH_2}")
    set(_root_component "${CMAKE_MATCH_3}")

    if(NOT _platform_root MATCHES "^(linux|windows|macos)-[A-Za-z0-9_]+$")
      list(APPEND _unexpected_entries "${_entry} (unexpected platform root '${_platform_root}')")
      continue()
    endif()

    if(_bundle_name STREQUAL "Oberin Client")
      set(_role "client")
    elseif(_bundle_name STREQUAL "Oberin Server")
      set(_role "server")
    else()
      list(APPEND _unexpected_entries "${_entry} (unexpected bundle root '${_bundle_name}')")
      continue()
    endif()

    is_allowed_root_component("${_role}" "${_root_component}" _allowed_component)
    if(NOT _allowed_component)
      list(APPEND _unexpected_entries "${_entry} (unexpected root entry '${_root_component}' for ${_bundle_name})")
      continue()
    endif()

  endforeach()

  if(_unexpected_entries)
    string(REPLACE ";" "\n  - " _unexpected_block "${_unexpected_entries}")
    message(FATAL_ERROR
      "Package allowlist validation failed for '${OUT_DIR}'. Unexpected files:\n"
      "  - ${_unexpected_block}\n"
      "Set -DSTRICT_ALLOWLIST=OFF to bypass temporarily."
    )
  endif()
endfunction()

remove_noise_file(".DS_Store")
remove_noise_file("imgui.ini")

# Legacy icon decoration touches every folder, including the intentionally
# empty account directory. Strip only its known decorative files before the
# stricter no-account-data release check below.
file(GLOB_RECURSE _staged_files "${OUT_DIR}/*")
foreach(_staged_file IN LISTS _staged_files)
  if(_staged_file MATCHES "/Accounts/(\\.directory|\\.oberin-folder\\.png|desktop\\.ini|OberinFolder\\.ico)$")
    file(REMOVE "${_staged_file}")
  endif()
endforeach()

# Linux launchers supply bundle-relative library paths. Remove build-tree
# RUNPATHs so an extracted package cannot silently use the developer's build.
file(GLOB _linux_runtime_binaries
  "${OUT_DIR}/linux-*/Oberin Client/Oberin Client"
  "${OUT_DIR}/linux-*/Oberin Server/Oberin Server"
  "${OUT_DIR}/linux-*/Oberin Client/*.so*"
  "${OUT_DIR}/linux-*/Oberin Server/*.so*"
  "${OUT_DIR}/linux-*/Oberin Client/OpenPlay Modules/*.so*"
  "${OUT_DIR}/linux-*/Oberin Server/OpenPlay Modules/*.so*"
)
foreach(_binary IN LISTS _linux_runtime_binaries)
  if(NOT IS_SYMLINK "${_binary}")
    file(RPATH_REMOVE FILE "${_binary}")
  endif()
endforeach()

set(_manifest_path "${OUT_DIR}/MANIFEST.txt")
set(_sha_path "${OUT_DIR}/SHA256SUMS.txt")

if(EXISTS "${_manifest_path}")
  file(REMOVE "${_manifest_path}")
endif()
if(EXISTS "${_sha_path}")
  file(REMOVE "${_sha_path}")
endif()

file(GLOB_RECURSE _all_entries RELATIVE "${OUT_DIR}" "${OUT_DIR}/*")
set(_manifest_entries)
foreach(_entry IN LISTS _all_entries)
  if(IS_DIRECTORY "${OUT_DIR}/${_entry}")
    continue()
  endif()
  if(_entry STREQUAL "SHA256SUMS.txt" OR _entry STREQUAL "MANIFEST.txt")
    continue()
  endif()
  list(APPEND _manifest_entries "${_entry}")
endforeach()
list(SORT _manifest_entries)

if(STRICT_ALLOWLIST)
  validate_manifest_allowlist(${_manifest_entries})
endif()

set(_manifest_content "")
foreach(_entry IN LISTS _manifest_entries)
  string(APPEND _manifest_content "./${_entry}\n")
endforeach()
file(WRITE "${_manifest_path}" "${_manifest_content}")

set(_hash_entries "${_manifest_entries}")
list(APPEND _hash_entries "MANIFEST.txt")
list(SORT _hash_entries)

set(_sha_content "")
foreach(_entry IN LISTS _hash_entries)
  set(_abs_path "${OUT_DIR}/${_entry}")
  if(NOT EXISTS "${_abs_path}" OR IS_DIRECTORY "${_abs_path}")
    continue()
  endif()

  # Hash in-process instead of starting a new CMake for every resource.
  file(SHA256 "${_abs_path}" _sha)
  string(APPEND _sha_content "${_sha}  ./${_entry}\n")
endforeach()

if(NOT "${_sha_content}" STREQUAL "")
  file(WRITE "${_sha_path}" "${_sha_content}")
endif()

message(STATUS "Finalized package tree at ${OUT_DIR}")
