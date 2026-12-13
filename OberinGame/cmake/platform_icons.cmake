include_guard(GLOBAL)

# Attach a Windows .ico file to an executable target via a generated .rc file.
# This controls the executable/taskbar icon on Windows builds.
function(oberin_attach_windows_app_icon target icon_path)
  if(NOT WIN32)
    return()
  endif()

  if(NOT TARGET ${target})
    message(FATAL_ERROR "oberin_attach_windows_app_icon: target '${target}' does not exist")
  endif()

  if(IS_ABSOLUTE "${icon_path}")
    set(icon_abs "${icon_path}")
  else()
    get_filename_component(icon_abs "${icon_path}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
  endif()

  if(NOT EXISTS "${icon_abs}")
    message(FATAL_ERROR "oberin_attach_windows_app_icon: missing icon file for ${target}: ${icon_abs}")
  endif()

  string(MAKE_C_IDENTIFIER "${target}" target_id)
  set(rc_file "${CMAKE_CURRENT_BINARY_DIR}/${target_id}_app_icon.rc")

  # RC parser accepts forward slashes; normalize to avoid escaping backslashes.
  string(REPLACE "\\" "/" icon_for_rc "${icon_abs}")
  file(WRITE "${rc_file}" "IDI_APP_ICON ICON \"${icon_for_rc}\"\n")

  target_sources(${target} PRIVATE "${rc_file}")
endfunction()
