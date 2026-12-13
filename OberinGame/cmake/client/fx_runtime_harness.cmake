# FX runtime harness target definition.
#
# This module owns all FX harness build wiring so the target does not inherit
# client-app loops (icons/assets/linkage/runtime layout) as side effects.

function(_oberin_fx_runtime_variant target out_variant)
  if("${target}" MATCHES ".*_asan")
    set(${out_variant} "asan" PARENT_SCOPE)
  elseif("${target}" MATCHES ".*_release")
    set(${out_variant} "release" PARENT_SCOPE)
  else()
    set(${out_variant} "debug" PARENT_SCOPE)
  endif()
endfunction()

function(oberin_add_fx_runtime_harness)
  set(options)
  set(oneValueArgs TARGET_NAME BUNDLE_FLAG)
  set(multiValueArgs)
  cmake_parse_arguments(OBERIN_FXRTH "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  if(NOT OBERIN_FXRTH_TARGET_NAME)
    message(FATAL_ERROR "oberin_add_fx_runtime_harness requires TARGET_NAME")
  endif()

  set(_harness_sources
    "${CMAKE_SOURCE_DIR}/src/EffectsSnapshotRuntime.cpp"
    "${CMAKE_SOURCE_DIR}/src/EffectsRuntimeContracts.cpp"
    "${CMAKE_SOURCE_DIR}/src/EffectsRuntimeHarnessMain.cpp"
    "${CMAKE_SOURCE_DIR}/src/EffectsRuntimeHarnessSupport.c"
    "${CMAKE_SOURCE_DIR}/src/FX.c"
    "${CMAKE_SOURCE_DIR}/src/FXRuntimeContext.c"
    "${CMAKE_SOURCE_DIR}/src/GraphicsLocalFX.c"
    "${CMAKE_SOURCE_DIR}/src/MissingFunctionality.c"
    "${CMAKE_SOURCE_DIR}/src/Toolbox.c"
    "${CMAKE_SOURCE_DIR}/src/md5.c"
  )

  # Oberin compiles legacy `.c` units as C++ in client targets today.
  # Keep harness language mode aligned with production until the shared source
  # set is migrated to true C compatibility across the codebase.
  foreach(src IN LISTS _harness_sources)
    set_source_files_properties(${src} PROPERTIES LANGUAGE CXX)
  endforeach()

  set(_bundle_args)
  if(NOT "${OBERIN_FXRTH_BUNDLE_FLAG}" STREQUAL "")
    list(APPEND _bundle_args "${OBERIN_FXRTH_BUNDLE_FLAG}")
  endif()

  add_executable(${OBERIN_FXRTH_TARGET_NAME}
    ${_bundle_args}
    ${_harness_sources}
  )

  set_target_properties(${OBERIN_FXRTH_TARGET_NAME} PROPERTIES
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "g"
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "DEBUG=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "YES"
  )

  target_compile_definitions(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
    DEBUG=1
    OBERIN_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    OBERIN_DISABLE_SHELL_MAIN=1
    OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS=1
  )

  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE /Gy /Gw)
    target_link_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE /OPT:REF)
  else()
    target_compile_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE -ffunction-sections -fdata-sections)
    if(APPLE)
      target_link_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE "-Wl,-dead_strip")
    else()
      target_link_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE "-Wl,--gc-sections")
    endif()
  endif()
endfunction()

function(oberin_configure_fx_runtime_harness)
  set(options)
  set(oneValueArgs
    TARGET_NAME
    EXECUTABLE_NAME
    BUNDLE_ICON_SOURCE
    WINDOWS_ICON_SOURCE
  )
  set(multiValueArgs)
  cmake_parse_arguments(OBERIN_FXRTH "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  if(NOT OBERIN_FXRTH_TARGET_NAME)
    message(FATAL_ERROR "oberin_configure_fx_runtime_harness requires TARGET_NAME")
  endif()
  if(NOT TARGET "${OBERIN_FXRTH_TARGET_NAME}")
    message(FATAL_ERROR "oberin_configure_fx_runtime_harness target not found: ${OBERIN_FXRTH_TARGET_NAME}")
  endif()

  if(NOT OBERIN_FXRTH_EXECUTABLE_NAME)
    message(FATAL_ERROR "oberin_configure_fx_runtime_harness requires EXECUTABLE_NAME")
  endif()

  _oberin_fx_runtime_variant("${OBERIN_FXRTH_TARGET_NAME}" _variant)

  set_target_properties(${OBERIN_FXRTH_TARGET_NAME} PROPERTIES
    OUTPUT_NAME "${OBERIN_FXRTH_EXECUTABLE_NAME}"
  )
  if(APPLE)
    set_target_properties(${OBERIN_FXRTH_TARGET_NAME} PROPERTIES
      XCODE_ATTRIBUTE_PRODUCT_NAME "${OBERIN_FXRTH_EXECUTABLE_NAME}"
    )
  endif()

  set(_runtime_dir "${CMAKE_BINARY_DIR}/client/${_variant}")
  set_target_properties(${OBERIN_FXRTH_TARGET_NAME} PROPERTIES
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
  if(APPLE)
    set_target_properties(${OBERIN_FXRTH_TARGET_NAME} PROPERTIES
      BUNDLE_OUTPUT_DIRECTORY "${_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_DEBUG "${_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELEASE "${_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_MINSIZEREL "${_runtime_dir}"
      MACOSX_BUNDLE_BUNDLE_NAME "${OBERIN_FXRTH_EXECUTABLE_NAME}"
      MACOSX_BUNDLE_DISPLAY_NAME "${OBERIN_FXRTH_EXECUTABLE_NAME}"
      MACOSX_BUNDLE_IDENTIFIER "com.oberin.client.fxruntimeharness"
      XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.oberin.client.fxruntimeharness"
      MACOSX_BUNDLE_EXECUTABLE_NAME "${OBERIN_FXRTH_EXECUTABLE_NAME}"
    )
  endif()

  if(WIN32)
    target_compile_definitions(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
      WIN32_LEAN_AND_MEAN
      NOGDI
      NOUSER
      NOMINMAX
      _CRT_SECURE_NO_WARNINGS
      _CRT_NONSTDC_NO_WARNINGS
    )
    if(OBERIN_FXRTH_WINDOWS_ICON_SOURCE)
      oberin_attach_windows_app_icon(${OBERIN_FXRTH_TARGET_NAME} "${OBERIN_FXRTH_WINDOWS_ICON_SOURCE}")
    endif()
  endif()

  if(OBERIN_WARNINGS_AS_ERRORS)
    if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
      target_compile_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE /WX)
    else()
      target_compile_options(${OBERIN_FXRTH_TARGET_NAME} PRIVATE -Werror)
    endif()
  endif()

  target_include_directories(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
    "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces"
  )

  if("${_variant}" STREQUAL "asan")
    target_link_libraries(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
      SDL3::SDL3_ASan
      POMME::POMME_ASan
      TIFF::TIFF_ASan
      SDL3_TTF::SDL3_TTF_ASan
      Freetype::Freetype_ASan
      imgui_asan
    )
    add_dependencies(${OBERIN_FXRTH_TARGET_NAME}
      SDL3_ASan POMME_ASan TIFF_ASan Freetype_ASan SDL3_TTF_ASan
    )
  elseif("${_variant}" STREQUAL "release")
    target_link_libraries(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
      SDL3::SDL3_Release
      POMME::POMME_Release
      TIFF::TIFF_Release
      SDL3_TTF::SDL3_TTF_Release
      Freetype::Freetype_Release
      imgui_release
    )
    add_dependencies(${OBERIN_FXRTH_TARGET_NAME}
      SDL3_Release POMME_Release TIFF_Release Freetype_Release SDL3_TTF_Release
    )
  else()
    target_link_libraries(${OBERIN_FXRTH_TARGET_NAME} PRIVATE
      SDL3::SDL3_Debug
      POMME::POMME_Debug
      TIFF::TIFF_Debug
      SDL3_TTF::SDL3_TTF_Debug
      Freetype::Freetype_Debug
      imgui_debug
    )
    add_dependencies(${OBERIN_FXRTH_TARGET_NAME}
      SDL3_Debug POMME_Debug TIFF_Debug Freetype_Debug SDL3_TTF_Debug
    )
  endif()


  if(APPLE)
    if("${_variant}" STREQUAL "asan")
      set(_sdl_target_to_copy "SDL3::SDL3_ASan")
    elseif("${_variant}" STREQUAL "release")
      set(_sdl_target_to_copy "SDL3::SDL3_Release")
    else()
      set(_sdl_target_to_copy "SDL3::SDL3_Debug")
    endif()

    add_custom_command(TARGET ${OBERIN_FXRTH_TARGET_NAME} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E make_directory
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Resources"
      COMMAND ${CMAKE_COMMAND} -E make_directory
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Resources/fonts"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:${_sdl_target_to_copy}>"
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${OBERIN_FXRTH_BUNDLE_ICON_SOURCE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Resources/128.icns"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${CMAKE_SOURCE_DIR}/assets/fonts"
          "$<TARGET_BUNDLE_CONTENT_DIR:${OBERIN_FXRTH_TARGET_NAME}>/Resources/fonts"
      COMMENT "Embedding SDL3 into FX runtime harness bundle"
      VERBATIM
    )

  elseif(WIN32)
    add_custom_command(TARGET ${OBERIN_FXRTH_TARGET_NAME} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:${OBERIN_FXRTH_TARGET_NAME}>
        $<TARGET_FILE_DIR:${OBERIN_FXRTH_TARGET_NAME}>
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/fonts"
        "$<TARGET_FILE_DIR:${OBERIN_FXRTH_TARGET_NAME}>/fonts"
      COMMAND_EXPAND_LISTS
      COMMENT "Copying runtime DLLs for FX runtime harness"
      VERBATIM
    )

  else()
    add_custom_command(TARGET ${OBERIN_FXRTH_TARGET_NAME} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/fonts"
        "$<TARGET_FILE_DIR:${OBERIN_FXRTH_TARGET_NAME}>/fonts"
      COMMENT "Copying runtime fonts for FX runtime harness"
      VERBATIM
    )

  endif()
endfunction()
