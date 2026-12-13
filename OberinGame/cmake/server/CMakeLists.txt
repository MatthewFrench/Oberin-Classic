if(APPLE)
    set(BUNDLE_FLAG MACOSX_BUNDLE)
    set(CMAKE_MACOSX_RPATH ON)
    set(CMAKE_INSTALL_RPATH "@loader_path/../Frameworks")
    set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
else()
  set(BUNDLE_FLAG "")              # no-op on non-mac
endif()

include("${CMAKE_SOURCE_DIR}/cmake/resource_verification.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/resource_manifest.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/platform_icons.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/runtime_asset_filtering.cmake")

function(oberin_server_openplay_build_dir out_var variant)
  if("${variant}" STREQUAL "debug")
    set(${out_var} "${OPENPLAY_DEBUG_BUILD_DIR}" PARENT_SCOPE)
  elseif("${variant}" STREQUAL "asan")
    set(${out_var} "${OPENPLAY_ASAN_BUILD_DIR}" PARENT_SCOPE)
  elseif("${variant}" STREQUAL "release")
    set(${out_var} "${OPENPLAY_RELEASE_BUILD_DIR}" PARENT_SCOPE)
  else()
    message(FATAL_ERROR "Unsupported OpenPlay server variant '${variant}'")
  endif()
endfunction()

oberin_assert_source_paths_exist("server-source-layout" ${OBERIN_SERVER_SOURCE_REQUIRED_PATHS})
set(OBERIN_SERVER_EXECUTABLE_NAME "Oberin Server")
set(OBERIN_SERVER_BUNDLE_ICON_SOURCE "${CMAKE_SOURCE_DIR}/rsrc/OberinServer.json_resources/icns/128.ServerIcon.icns")
set(OBERIN_SERVER_WINDOWS_ICON_SOURCE "${CMAKE_SOURCE_DIR}/assets/icons/windows/oberin-server.ico")
set(OBERIN_RUNTIME_ASSET_STAGE_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/stage_runtime_assets.cmake")

set(SOURCES
    "${CMAKE_SOURCE_DIR}/src/Action.c"
    "${CMAKE_SOURCE_DIR}/src/Async Sound.c"
    "${CMAKE_SOURCE_DIR}/src/BuildCompatibility.cpp"
    "${CMAKE_SOURCE_DIR}/src/Common.c"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.cpp"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.cpp"
    "${CMAKE_SOURCE_DIR}/src/Creatures.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureSpecialAttacks.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureTargetSpellTrainingPolicy.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureTriggers.c"
    "${CMAKE_SOURCE_DIR}/src/CustomTrades.c"
    "${CMAKE_SOURCE_DIR}/src/FileIO.c"
    "${CMAKE_SOURCE_DIR}/src/FX.c"
    "${CMAKE_SOURCE_DIR}/src/FXRuntimeContext.c"
    "${CMAKE_SOURCE_DIR}/src/GameText.c"
    "${CMAKE_SOURCE_DIR}/src/Graphics.c"
    "${CMAKE_SOURCE_DIR}/src/GraphicsLocalFX.c"
    "${CMAKE_SOURCE_DIR}/src/GroundEffects.c"
    "${CMAKE_SOURCE_DIR}/src/GuildHalls.c"
    "${CMAKE_SOURCE_DIR}/src/Inventory.c"
    "${CMAKE_SOURCE_DIR}/src/Items.c"
    "${CMAKE_SOURCE_DIR}/src/ItemDefinitions.cpp"
    "${CMAKE_SOURCE_DIR}/src/md5.c"
    "${CMAKE_SOURCE_DIR}/src/MissingFunctionality.c"
    "${CMAKE_SOURCE_DIR}/src/MusicVolume.c"
    "${CMAKE_SOURCE_DIR}/src/Network.c"
    "${CMAKE_SOURCE_DIR}/src/NetworkThrottlePolicy.c"
    "${CMAKE_SOURCE_DIR}/src/Npc.c"
    "${CMAKE_SOURCE_DIR}/src/PlayerHotkeys.c"
    "${CMAKE_SOURCE_DIR}/src/Players.c"
    "${CMAKE_SOURCE_DIR}/src/Quest.c"
    "${CMAKE_SOURCE_DIR}/src/Resource.c"
    "${CMAKE_SOURCE_DIR}/src/RuntimePaths.c"
    "${CMAKE_SOURCE_DIR}/src/SelectedServerConnectionInfo.cpp"
    "${CMAKE_SOURCE_DIR}/src/SelectedServerState.c"
    "${CMAKE_SOURCE_DIR}/src/SplashServerSelector.c"
    "${CMAKE_SOURCE_DIR}/src/ServerDirectoryBootstrapService.cpp"
    "${CMAKE_SOURCE_DIR}/src/ServerRuntimeLocalSupport.cpp"
    "${CMAKE_SOURCE_DIR}/src/ServerControlService.cpp"
    "${CMAKE_SOURCE_DIR}/src/ServerNotificationService.cpp"
    "${CMAKE_SOURCE_DIR}/src/ServerSocketWake.cpp"
    "${CMAKE_SOURCE_DIR}/src/Shell.c"
    "${CMAKE_SOURCE_DIR}/src/Shops.c"
    "${CMAKE_SOURCE_DIR}/src/Skills.c"
    "${CMAKE_SOURCE_DIR}/src/Splash.c"
    "${CMAKE_SOURCE_DIR}/src/Toolbox.c"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementSolver.c"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementBatchPlanner.c"
)

set_source_files_properties(
  "${CMAKE_SOURCE_DIR}/src/SelectedServerState.c"
  PROPERTIES LANGUAGE C
)

set(HEADERS
    "${CMAKE_SOURCE_DIR}/src/Action.h"
    "${CMAKE_SOURCE_DIR}/src/Async Sound.h"
    "${CMAKE_SOURCE_DIR}/src/BuildCompatibility.h"
    "${CMAKE_SOURCE_DIR}/src/ByteUtil.h"
    "${CMAKE_SOURCE_DIR}/src/Common.h"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.h"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationCore.h"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationHttpService.h"
    "${CMAKE_SOURCE_DIR}/src/Creatures.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureSpecialAttacks.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureTargetSpellTrainingPolicy.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureTriggers.h"
    "${CMAKE_SOURCE_DIR}/src/CustomTrades.h"
    "${CMAKE_SOURCE_DIR}/src/FileIO.h"
    "${CMAKE_SOURCE_DIR}/src/FX.h"
    "${CMAKE_SOURCE_DIR}/src/FXRuntimeContext.h"
    "${CMAKE_SOURCE_DIR}/src/GameText.h"
    "${CMAKE_SOURCE_DIR}/src/Globals.h"
    "${CMAKE_SOURCE_DIR}/src/Graphics.h"
    "${CMAKE_SOURCE_DIR}/src/GroundEffects.h"
    "${CMAKE_SOURCE_DIR}/src/GuildHalls.h"
    "${CMAKE_SOURCE_DIR}/src/Inventory.h"
    "${CMAKE_SOURCE_DIR}/src/Items.h"
    "${CMAKE_SOURCE_DIR}/src/Keys.h"
    "${CMAKE_SOURCE_DIR}/src/md5.h"
    "${CMAKE_SOURCE_DIR}/src/MissingFunctionality.h"
    "${CMAKE_SOURCE_DIR}/src/MusicVolume.h"
    "${CMAKE_SOURCE_DIR}/src/Network.h"
    "${CMAKE_SOURCE_DIR}/src/Npc.h"
    "${CMAKE_SOURCE_DIR}/src/PlayerHotkeys.h"
    "${CMAKE_SOURCE_DIR}/src/Players.h"
    "${CMAKE_SOURCE_DIR}/src/Quest.h"
    "${CMAKE_SOURCE_DIR}/src/Remap.h"
    "${CMAKE_SOURCE_DIR}/src/Resource.h"
    "${CMAKE_SOURCE_DIR}/src/RuntimePaths.h"
    "${CMAKE_SOURCE_DIR}/src/SelectedServerConnectionInfo.h"
    "${CMAKE_SOURCE_DIR}/src/ServerDirectoryBootstrapService.h"
    "${CMAKE_SOURCE_DIR}/src/ServerRuntimeLocalSupport.h"
    "${CMAKE_SOURCE_DIR}/src/ServerControlService.h"
    "${CMAKE_SOURCE_DIR}/src/ServerNotificationService.h"
    "${CMAKE_SOURCE_DIR}/src/ServerSocketWake.h"
    "${CMAKE_SOURCE_DIR}/src/Shell.h"
    "${CMAKE_SOURCE_DIR}/src/Shops.h"
    "${CMAKE_SOURCE_DIR}/src/Skills.h"
    "${CMAKE_SOURCE_DIR}/src/Splash.h"
    "${CMAKE_SOURCE_DIR}/src/SplashServerSelector.h"
    "${CMAKE_SOURCE_DIR}/src/Toolbox.h"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementSolver.h"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementBatchPlanner.h"
) 

# All .c files must compile as C++ because Globals.h includes C++ headers (POMME/SDL3)
# extern "C" guards added to headers to maintain C linkage for symbols
foreach(src IN LISTS SOURCES)
  if(NOT src STREQUAL "${CMAKE_SOURCE_DIR}/src/SelectedServerState.c")
    set_source_files_properties(${src} PROPERTIES LANGUAGE CXX)
  endif()
endforeach()

# Create server targets
if(CREATE_SEPARATE_DEBUG_RELEASE_TARGETS)
  # Create explicit server targets (debug, release, asan)
  add_executable(server_app_debug
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )

  add_executable(server_app_release
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )
  
  add_executable(server_app_asan
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )

  # Set server_app_TARGETS for compatibility with existing foreach loops
  set(server_app_TARGETS "server_app_debug;server_app_release;server_app_asan")

  # Configure debug target with server-specific defines
  set_target_properties(server_app_debug PROPERTIES
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "g"  # Use -Og for fast debug iteration
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "DEBUG=1 _SERVER=1 _SERVERONLY=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "YES"
  )
  target_compile_definitions(server_app_debug PRIVATE DEBUG=1)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_options(server_app_debug PRIVATE /Zi /Od)
  else()
    target_compile_options(server_app_debug PRIVATE -g -Og)
  endif()

  # Configure release target with server-specific defines
  set_target_properties(server_app_release PROPERTIES
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "NDEBUG=1 _SERVER=1 _SERVERONLY=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "NO"
  )
  target_compile_definitions(server_app_release PRIVATE NDEBUG _ITERATOR_DEBUG_LEVEL=0)
  if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    target_compile_options(server_app_release PRIVATE /O2 /DNDEBUG /D_ITERATOR_DEBUG_LEVEL=0)
  else()
    target_compile_options(server_app_release PRIVATE -O3)
  endif()
  
  # Configure ASan target (AddressSanitizer for memory error detection)
  set_target_properties(server_app_asan PROPERTIES
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "0"  # Use -O0 for full debuggability
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "DEBUG=1 _SERVER=1 _SERVERONLY=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "YES"
  )
  target_compile_options(server_app_asan PRIVATE -g -O0 -fsanitize=address -fno-omit-frame-pointer)
  target_link_options(server_app_asan PRIVATE -fsanitize=address)
else()
  # Create single server target
  add_executable(server_app
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )
  
  # Apply server-specific defines to single target
  target_compile_definitions(server_app PRIVATE _SERVER _SERVERONLY)
  
  set(server_app_TARGETS "server_app")
endif()

foreach(TARGET ${server_app_TARGETS})
  set_target_properties(${TARGET} PROPERTIES
    OUTPUT_NAME "${OBERIN_SERVER_EXECUTABLE_NAME}"
  )
  if(APPLE)
    set_target_properties(${TARGET} PROPERTIES
      XCODE_ATTRIBUTE_PRODUCT_NAME "${OBERIN_SERVER_EXECUTABLE_NAME}"
    )
  endif()
endforeach()

if(WIN32)
  foreach(TARGET ${server_app_TARGETS})
    oberin_attach_windows_app_icon(${TARGET} "${OBERIN_SERVER_WINDOWS_ICON_SOURCE}")
  endforeach()
endif()

# Keep per-variant runtime outputs isolated to avoid cross-config contamination.
function(oberin_set_server_runtime_layout target)
  if("${target}" MATCHES ".*_debug")
    set(server_variant_dir "debug")
  elseif("${target}" MATCHES ".*_asan")
    set(server_variant_dir "asan")
  elseif("${target}" MATCHES ".*_release")
    set(server_variant_dir "release")
  else()
    string(TOLOWER "${CMAKE_BUILD_TYPE}" server_build_type_lc)
    if(server_build_type_lc STREQUAL "debug")
      set(server_variant_dir "debug")
    elseif(server_build_type_lc STREQUAL "release")
      set(server_variant_dir "release")
    else()
      set(server_variant_dir "release")
    endif()
  endif()

  set(server_runtime_dir "${CMAKE_BINARY_DIR}/server/${server_variant_dir}")
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${server_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${server_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${server_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${server_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${server_runtime_dir}"
    PDB_OUTPUT_DIRECTORY "${server_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_DEBUG "${server_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_RELEASE "${server_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_RELWITHDEBINFO "${server_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_MINSIZEREL "${server_runtime_dir}"
  )

  if(APPLE)
    set_target_properties(${target} PROPERTIES
      BUNDLE_OUTPUT_DIRECTORY "${server_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_DEBUG "${server_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELEASE "${server_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${server_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_MINSIZEREL "${server_runtime_dir}"
    )
  endif()
endfunction()

foreach(TARGET ${server_app_TARGETS})
  oberin_set_server_runtime_layout(${TARGET})
endforeach()

# Apply common settings to all server targets
foreach(TARGET ${server_app_TARGETS})
  # Apply server-specific preprocessor definitions to ALL server targets
  target_compile_definitions(${TARGET} PRIVATE _SERVER _SERVERONLY)
  
  # Windows: Prevent conflicts between Mac Classic API names and Windows headers
  if(WIN32)
    target_compile_definitions(${TARGET} PRIVATE
      WIN32_LEAN_AND_MEAN
      NOGDI
      NOUSER
      NOMINMAX
      _CRT_SECURE_NO_WARNINGS
      _CRT_NONSTDC_NO_WARNINGS
    )
  endif()

  if(OBERIN_WARNINGS_AS_ERRORS)
    if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
      target_compile_options(${TARGET} PRIVATE /WX)
    else()
      target_compile_options(${TARGET} PRIVATE -Werror)
    endif()
  endif()
  
  # Link to appropriate SDL3, POMME, TIFF, Freetype, SDL3_TTF, OpenPlay, and ImGui versions based on target name
  if(${TARGET} MATCHES ".*_debug")
    oberin_server_openplay_build_dir(_openplay_build_dir "debug")
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_Debug POMME::POMME_Debug OpenPlay::OpenPlay_Debug TIFF::TIFF_Debug SDL3_TTF::SDL3_TTF_Debug Freetype::Freetype_Debug imgui_debug)
    add_dependencies(${TARGET} SDL3_Debug POMME_Debug OpenPlay_Debug TIFF_Debug Freetype_Debug SDL3_TTF_Debug)
    set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
    
    # Windows: Copy TCPIP.dll to OpenPlay Modules folder for debug target
    if(WIN32)
      add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${_openplay_build_dir}/TCPIP.dll"
          "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules/TCPIP.dll"
        COMMENT "Copying TCPIP.dll NetModule for ${TARGET}"
        VERBATIM
      )
    endif()
  elseif(${TARGET} MATCHES ".*_asan")
    oberin_server_openplay_build_dir(_openplay_build_dir "asan")
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_ASan POMME::POMME_ASan OpenPlay::OpenPlay_ASan TIFF::TIFF_ASan SDL3_TTF::SDL3_TTF_ASan Freetype::Freetype_ASan imgui_asan)
    add_dependencies(${TARGET} SDL3_ASan POMME_ASan OpenPlay_ASan TIFF_ASan Freetype_ASan SDL3_TTF_ASan)
    set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
    
    # Windows: Copy TCPIP.dll to OpenPlay Modules folder for asan target
    if(WIN32)
      add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${_openplay_build_dir}/TCPIP.dll"
          "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules/TCPIP.dll"
        COMMENT "Copying TCPIP.dll NetModule for ${TARGET}"
        VERBATIM
      )
    endif()
  else()
    oberin_server_openplay_build_dir(_openplay_build_dir "release")
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_Release POMME::POMME_Release OpenPlay::OpenPlay_Release TIFF::TIFF_Release SDL3_TTF::SDL3_TTF_Release Freetype::Freetype_Release imgui_release)
    add_dependencies(${TARGET} SDL3_Release POMME_Release OpenPlay_Release TIFF_Release Freetype_Release SDL3_TTF_Release)
    set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
    
    # Windows: Copy TCPIP.dll to OpenPlay Modules folder for release target
    if(WIN32)
      add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${_openplay_build_dir}/TCPIP.dll"
          "$<TARGET_FILE_DIR:${TARGET}>/OpenPlay Modules/TCPIP.dll"
        COMMENT "Copying TCPIP.dll NetModule for ${TARGET}"
        VERBATIM
      )
    endif()
  endif()

  if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(${TARGET} PRIVATE Threads::Threads)
  else()
    target_link_libraries(${TARGET} PRIVATE ws2_32)
  endif()

  if(TARGET Oberin::Curl)
    target_compile_definitions(${TARGET} PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(${TARGET} PRIVATE Oberin::Curl)
  endif()

  # ServerDirectoryBootstrapService uses nlohmann/json directly. Link the
  # imported target on every server binary so the header include path follows
  # the same dependency model as the dedicated bootstrap tests.
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(${TARGET} PRIVATE nlohmann_json::nlohmann_json)
  endif()

  if(TARGET oberin_account_persistence)
    target_link_libraries(${TARGET} PRIVATE oberin_account_persistence)
  endif()
  if(TARGET oberin_server_runtime_config)
    target_link_libraries(${TARGET} PRIVATE oberin_server_runtime_config)
  endif()
  
  # Add POST_BUILD command to merge compile commands after all libraries are built
  # Note: Only run for generators that support compile_commands.json (Ninja, Makefiles)
  if(Python3_FOUND AND NOT CMAKE_GENERATOR STREQUAL "Xcode" AND NOT DEFINED ENV{OBERIN_SKIP_MERGE_COMPILE_COMMANDS})
    add_custom_command(TARGET ${TARGET} POST_BUILD
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/merge_compile_commands.py ${CMAKE_BINARY_DIR}
      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
      COMMENT "Merging compile_commands.json files for language server support"
      VERBATIM
    )
  endif()
  
  # Add external library source files directly to Xcode targets for proper go-to-definition
  if(CMAKE_GENERATOR STREQUAL "Xcode")
    # Get all external library source files
    file(GLOB_RECURSE POMME_SOURCE_FILES
      "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.cpp"
      "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.c"
      "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.h"
      "${CMAKE_SOURCE_DIR}/lib/pomme/src/*.hpp"
    )
    
    file(GLOB_RECURSE OPENPLAY_SOURCE_FILES
      "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.cpp"
      "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.c"
      "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.h"
      "${CMAKE_SOURCE_DIR}/lib/openplay/Source/*.hpp"
      "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces/*.h"
      "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces/*.hpp"
    )
    
    file(GLOB_RECURSE IMGUI_SOURCE_FILES
      "${CMAKE_SOURCE_DIR}/lib/imgui/*.cpp"
      "${CMAKE_SOURCE_DIR}/lib/imgui/*.c"
      "${CMAKE_SOURCE_DIR}/lib/imgui/*.h"
      "${CMAKE_SOURCE_DIR}/lib/imgui/*.hpp"
    )
    
    # Add source files to target for Xcode indexing but mark as HEADER_FILE_ONLY to prevent duplicate compilation
    target_sources(${TARGET} PRIVATE ${POMME_SOURCE_FILES} ${OPENPLAY_SOURCE_FILES} ${IMGUI_SOURCE_FILES})
    
    # Mark all external library source files as HEADER_FILE_ONLY to prevent compilation
    foreach(f ${POMME_SOURCE_FILES} ${OPENPLAY_SOURCE_FILES} ${IMGUI_SOURCE_FILES})
      set_source_files_properties(${f} PROPERTIES HEADER_FILE_ONLY TRUE)
    endforeach()
    
    # Organize in source groups for clean Xcode navigator
    source_group("External Libraries/POMME" FILES ${POMME_SOURCE_FILES})
    source_group("External Libraries/OpenPlay" FILES ${OPENPLAY_SOURCE_FILES})
    source_group("External Libraries/Dear ImGui" FILES ${IMGUI_SOURCE_FILES})
    
    # Add header search paths for external libraries so Xcode can find definitions
    target_include_directories(${TARGET} PRIVATE
      "${CMAKE_BINARY_DIR}/generated"
      "${CMAKE_SOURCE_DIR}/lib/pomme/src"
      "${CMAKE_SOURCE_DIR}/lib/imgui"
      "${CMAKE_SOURCE_DIR}/lib/imgui/backends"
    )
    
    # Add conditional SDL3 and TIFF include paths based on target type
    if(${TARGET} MATCHES ".*_debug")
      target_include_directories(${TARGET} PRIVATE
        "${CMAKE_BINARY_DIR}/sdl3_debug/include"
        "${CMAKE_BINARY_DIR}/tiff_debug/include"
        "${CMAKE_BINARY_DIR}/sdl3_ttf_debug/include"
      )
    elseif(${TARGET} MATCHES ".*_asan")
      target_include_directories(${TARGET} PRIVATE
        "${CMAKE_BINARY_DIR}/sdl3_asan/include"
        "${CMAKE_BINARY_DIR}/tiff_asan/include"
        "${CMAKE_BINARY_DIR}/sdl3_ttf_asan/include"
      )
    else()
      target_include_directories(${TARGET} PRIVATE
        "${CMAKE_BINARY_DIR}/sdl3_release/include"
        "${CMAKE_BINARY_DIR}/tiff_release/include"
        "${CMAKE_BINARY_DIR}/sdl3_ttf_release/include"
      )
    endif()
    
    # Set Xcode-specific properties to improve indexing and go-to-definition
    set_target_properties(${TARGET} PROPERTIES
      XCODE_ATTRIBUTE_CLANG_INDEX_STORE_ENABLE "YES"
      XCODE_ATTRIBUTE_COMPILER_INDEX_STORE_ENABLE "YES"
    )
  endif()
  
  # Increase stack size to ARM64 maximum for large static arrays (like CodeWarrior application heap size)
  if(APPLE)
    target_link_options(${TARGET} PRIVATE "-Wl,-stack_size,0x20000000")  # 512MB stack (ARM64 maximum)
  elseif(WIN32)
    target_link_options(${TARGET} PRIVATE "/STACK:536870912")  # 512MB in bytes for Windows linker
  endif()
endforeach()

# ——— macOS‐only bundle setup ———
if(APPLE)
  # Apply bundle settings to all server targets
  foreach(TARGET ${server_app_TARGETS})
    # Generate the final plist before signing. Post-build plist edits are lost
    # when CMake regenerates the bundle without relinking the executable.
    set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS
      "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in"
      "${CMAKE_SOURCE_DIR}/cmake/OberinVersion.cmake")
    set_target_properties(${TARGET} PROPERTIES
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in"
      MACOSX_BUNDLE_BUNDLE_NAME "Oberin Server"
      MACOSX_BUNDLE_ICON_FILE "128.ServerIcon.icns"
      MACOSX_BUNDLE_GUI_IDENTIFIER "com.oberin.server"
      MACOSX_BUNDLE_BUNDLE_VERSION "${OBERIN_APP_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${OBERIN_APP_VERSION}"
      MACOSX_BUNDLE_COPYRIGHT "Copyright © 2026 Oberin"
      BUILD_RPATH "@loader_path/../Frameworks"
      XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.oberin.server"
    )
  endforeach()

  # copy SDL3 dylib into the bundle for all targets
  foreach(TARGET ${server_app_TARGETS})
    # Determine which SDL3 library to copy based on target name
    if(${TARGET} MATCHES ".*_debug")
      set(SDL3_TARGET_TO_COPY "SDL3::SDL3_Debug")
    elseif(${TARGET} MATCHES ".*_asan")
      set(SDL3_TARGET_TO_COPY "SDL3::SDL3_ASan")
    else()
      set(SDL3_TARGET_TO_COPY "SDL3::SDL3_Release")
    endif()
    
    add_custom_command(TARGET ${TARGET} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory
          "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E make_directory
          "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_FILE:${SDL3_TARGET_TO_COPY}>"
          "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${OBERIN_SERVER_BUNDLE_ICON_SOURCE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/128.ServerIcon.icns"
      COMMENT "Embedding SDL3 into the ${TARGET} .app bundle"
      VERBATIM
    )
  endforeach()
else()
    # Windows: Copy runtime DLLs to exe directory
    if(WIN32)
      foreach(TARGET ${server_app_TARGETS})
        add_custom_command(TARGET ${TARGET} POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${TARGET}>
            $<TARGET_FILE_DIR:${TARGET}>
          COMMAND_EXPAND_LISTS
          COMMENT "Copying runtime DLLs for ${TARGET}"
          VERBATIM
        )
      endforeach()
    endif()
endif()

## OpenPlay (Source-Built)

# OpenPlay is built as external project in main CMakeLists.txt
# Apply OpenPlay settings to all server targets
foreach(TARGET ${server_app_TARGETS})
  # Make OpenPlay headers visible
  target_include_directories(${TARGET} PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces"
    "${CMAKE_SOURCE_DIR}/lib/imgui"
    "${CMAKE_SOURCE_DIR}/lib/imgui/backends"
  )
  
  # Link against the appropriate OpenPlay build based on target name
  if(APPLE)
    # macOS: Use framework linking  
    if(${TARGET} MATCHES ".*_debug")
      oberin_server_openplay_build_dir(_openplay_build_dir "debug")
      target_link_options(${TARGET} PRIVATE
        "-F${_openplay_build_dir}"
      )
      add_dependencies(${TARGET} OpenPlay_Debug)
    else()
      oberin_server_openplay_build_dir(_openplay_build_dir "release")
      target_link_options(${TARGET} PRIVATE
        "-F${_openplay_build_dir}"
      )
      add_dependencies(${TARGET} OpenPlay_Release)
    endif()
  endif()
endforeach()

# 3) Copy the OpenPlay framework into the app bundle
if(APPLE)
  foreach(TARGET ${server_app_TARGETS})
    # Get OpenPlay build directory stored as target property
    get_target_property(OPENPLAY_DIR ${TARGET} OPENPLAY_BUILD_DIR)
    # A transport-only rebuild must also refresh the signed app's plug-ins.
    if(CMAKE_GENERATOR MATCHES "Ninja")
      set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS
        "${OPENPLAY_DIR}/tcpip.so.bundle/Contents/MacOS/tcpip.so")
    endif()
    # Xcode places framework outputs under config subdirs (Debug/Release),
    # while Ninja outputs directly in OPENPLAY_DIR.
    set(OPENPLAY_CONFIG_SUBDIR "$<$<STREQUAL:${CMAKE_GENERATOR},Xcode>:$<CONFIG>/>")
    
    add_custom_command(TARGET ${TARGET} POST_BUILD
      # make sure the bundle dirs exist
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/PlugIns"
      COMMAND ${CMAKE_COMMAND} -E rm -rf
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks/OpenPlay.framework"
      COMMAND ${CMAKE_COMMAND} -E rm -rf
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/PlugIns/tcpip.so.bundle"

      # copy appropriate OpenPlay.framework (preserve symlinks)
      # For Xcode, select the active config subdir (Debug/Release); for Ninja, no subdir.
      COMMAND /usr/bin/ditto
        "${OPENPLAY_DIR}/${OPENPLAY_CONFIG_SUBDIR}OpenPlay.framework"
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks/OpenPlay.framework"

      # copy appropriate tcpip.so.bundle
      # For Xcode, select the active config subdir (Debug/Release); for Ninja, no subdir.
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${OPENPLAY_DIR}/${OPENPLAY_CONFIG_SUBDIR}tcpip.so.bundle"
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/PlugIns/tcpip.so.bundle"

      # OpenPlay loads the TCP/IP module from inside the framework resources, so
      # that nested bundle must be re-signed before the framework and app.
      COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks/OpenPlay.framework"
      COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/PlugIns/tcpip.so.bundle"
      COMMAND /usr/bin/codesign --force --sign - --timestamp=none
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks/OpenPlay.framework/Resources/modules/tcpip.so.bundle"
      COMMAND /usr/bin/codesign --force --sign - --timestamp=none
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Frameworks/OpenPlay.framework"
      COMMAND /usr/bin/codesign --force --sign - --timestamp=none
        "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/PlugIns/tcpip.so.bundle"

      VERBATIM
    )
  endforeach()
endif()

# Copy server settings and create runtime folders.
# On macOS we mirror the packaged seed payload into Contents/Resources so the
# runtime never depends on sibling-of-bundle files for startup correctness.
foreach(TARGET ${server_app_TARGETS})
  set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS ${OBERIN_FONT_RESOURCES})
  if(APPLE)
    set(server_bundle_resources "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources")
    add_custom_command(TARGET ${TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}"
    # Keep all runtime assets inside .app/Contents/Resources so Finder launches
    # and translocated runs resolve data relative to the executable.
    # Accounts belong to each operator's writable runtime, never release seeds.
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/Accounts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Chests Settings"
      "${server_bundle_resources}/Chests Settings"
    COMMAND cp -R
      "${CMAKE_SOURCE_DIR}/serversettings/Creature Settings"
      "${server_bundle_resources}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Custom Trade Settings"
      "${server_bundle_resources}/Custom Trade Settings"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Item Settings"
      "${server_bundle_resources}/Item Settings"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Lighting Areas"
      "${server_bundle_resources}/Lighting Areas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Login Message"
      "${server_bundle_resources}/Login Message"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/Oberin Config"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Oberin Config/Server Runtime Config.json"
      "${server_bundle_resources}/Oberin Config/Server Runtime Config.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Oberin Config/Server Runtime Config.example.json"
      "${server_bundle_resources}/Oberin Config/Server Runtime Config.example.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/NPC Settings"
      "${server_bundle_resources}/NPC Settings"
    COMMAND cp -R
      "${CMAKE_SOURCE_DIR}/serversettings/Oberin Halls"
      "${server_bundle_resources}"
    COMMAND cp -R
      "${CMAKE_SOURCE_DIR}/serversettings/Oberin Containers"
      "${server_bundle_resources}"
    COMMAND cp -R
      "${CMAKE_SOURCE_DIR}/serversettings/Oberin Signs"
      "${server_bundle_resources}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Server Settings"
      "${server_bundle_resources}/Server Settings"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/serversettings/Weapon Settings"
      "${server_bundle_resources}/Weapon Settings"

    # Use cp -R to preserve resource forks for asset folders
    COMMAND cp -R
      "${CMAKE_SOURCE_DIR}/assets/Oberin Logs"
      "${server_bundle_resources}"
    COMMAND cp
      "${CMAKE_SOURCE_DIR}/assets/Oberin World"
      "${server_bundle_resources}"
    # Server no longer ships client audio; clear any stale bundle content from
    # older build trees before the runtime layout check and final packaging copy.
    COMMAND ${CMAKE_COMMAND} -E rm -rf
      "${server_bundle_resources}/Oberin Sounds"

    # Copy client assets that server also needs (graphics and settings).
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/assets/Healthbar Settings.txt"
      "${server_bundle_resources}/Healthbar Settings.txt"
    COMMAND ${CMAKE_COMMAND}
      "-DOBERIN_STAGE_KIND=graphics"
      "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Graphics"
      "-DOBERIN_STAGE_DEST_DIR=${server_bundle_resources}/Oberin Graphics"
      -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
    # Copy server-specific resource files (contains Picture 10000 for server background)
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/rsrc/OberinServer.rsrc"
      "${server_bundle_resources}/OberinServer.rsrc"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/rsrc/OberinServer.rsrc.rsrc"
      "${server_bundle_resources}/OberinServer.rsrc.rsrc"
    # Copy fonts for cross-platform Mac Classic text rendering
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_SOURCE_DIR}/assets/fonts"
      "${server_bundle_resources}/fonts"

    # Create empty runtime folders that server expects
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/AKA IP"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/AKA Mac"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/CC Logs"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/GM Logs"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${server_bundle_resources}/Oberin Containers"

      COMMENT "Copying server settings and assets into ${TARGET} bundle resources"
      VERBATIM
    )

    add_custom_command(TARGET ${TARGET} POST_BUILD
      # The app bundle itself must be signed after all resources and embedded
      # code are copied in, otherwise dyld can reject nested loads with
      # code-signing invalid page faults on launch.
      COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_DIR:${TARGET}>"
      COMMAND /usr/bin/codesign --force --sign - --timestamp=none --deep
        "$<TARGET_BUNDLE_DIR:${TARGET}>"
      COMMAND /usr/bin/codesign --verify --deep --strict
        "$<TARGET_BUNDLE_DIR:${TARGET}>"
      COMMENT "Signing ${TARGET} app bundle after resource/embed staging"
      VERBATIM
    )
  else()
    # Windows: Copy resources next to exe
    add_custom_command(TARGET ${TARGET} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:${TARGET}>/Accounts"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Chests Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Chests Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/serversettings/Creature Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Creature Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Custom Trade Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Custom Trade Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Item Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Item Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Lighting Areas"
        "$<TARGET_FILE_DIR:${TARGET}>/Lighting Areas"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Login Message"
        "$<TARGET_FILE_DIR:${TARGET}>/Login Message"
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Config"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Oberin Config/Server Runtime Config.json"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Config/Server Runtime Config.json"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Oberin Config/Server Runtime Config.example.json"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Config/Server Runtime Config.example.json"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/NPC Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/NPC Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/serversettings/Oberin Halls"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Halls"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/serversettings/Oberin Containers"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Containers"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/serversettings/Oberin Signs"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Signs"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Server Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Server Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/serversettings/Weapon Settings"
        "$<TARGET_FILE_DIR:${TARGET}>/Weapon Settings"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/Oberin Logs"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Logs"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/assets/Oberin World"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin World"
      COMMAND ${CMAKE_COMMAND} -E rm -rf
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Sounds"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/assets/Healthbar Settings.txt"
        "$<TARGET_FILE_DIR:${TARGET}>/Healthbar Settings.txt"
      COMMAND ${CMAKE_COMMAND}
        "-DOBERIN_STAGE_KIND=graphics"
        "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Graphics"
        "-DOBERIN_STAGE_DEST_DIR=$<TARGET_FILE_DIR:${TARGET}>/Oberin Graphics"
        -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/rsrc/OberinServer.rsrc"
        "$<TARGET_FILE_DIR:${TARGET}>/OberinServer.rsrc"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/rsrc/OberinServer.rsrc.rsrc"
        "$<TARGET_FILE_DIR:${TARGET}>/OberinServer.rsrc.rsrc"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/fonts"
        "$<TARGET_FILE_DIR:${TARGET}>/fonts"
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/AKA IP"
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/AKA Mac"
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/CC Logs"
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/GM Logs"
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET}>/Oberin Containers"
      COMMENT "Copying server settings alongside ${TARGET} executable"
      VERBATIM
    )
  endif()
endforeach()

foreach(TARGET ${server_app_TARGETS})
  if(APPLE)
    set(server_runtime_root "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources")
    oberin_add_runtime_layout_check(${TARGET}
      ROOT "${server_runtime_root}"
      LABEL "${TARGET}-server-runtime"
      REQUIRED_FILES ${OBERIN_SERVER_RUNTIME_REQUIRED_FILES}
      REQUIRED_DIRS ${OBERIN_SERVER_RUNTIME_REQUIRED_DIRS}
    )

    oberin_add_runtime_layout_check(${TARGET}
      ROOT "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>"
      LABEL "${TARGET}-openplay-bundle"
      REQUIRED_FILES ${OBERIN_OPENPLAY_BUNDLE_REQUIRED_FILES}
      REQUIRED_DIRS ${OBERIN_OPENPLAY_BUNDLE_REQUIRED_DIRS}
    )
  else()
    set(server_runtime_files ${OBERIN_SERVER_RUNTIME_REQUIRED_FILES})
    set(server_runtime_dirs ${OBERIN_SERVER_RUNTIME_REQUIRED_DIRS})

    if(WIN32)
      list(APPEND server_runtime_files "OpenPlay.dll")
      list(APPEND server_runtime_files "OpenPlay Modules/TCPIP.dll")
      list(APPEND server_runtime_dirs "OpenPlay Modules")
    endif()

    oberin_add_runtime_layout_check(${TARGET}
      ROOT "$<TARGET_FILE_DIR:${TARGET}>"
      LABEL "${TARGET}-server-runtime"
      REQUIRED_FILES ${server_runtime_files}
      REQUIRED_DIRS ${server_runtime_dirs}
    )

    if(NOT WIN32)
      get_target_property(OPENPLAY_DIR ${TARGET} OPENPLAY_BUILD_DIR)
      if(OPENPLAY_DIR)
        oberin_add_runtime_layout_check(${TARGET}
          ROOT "${OPENPLAY_DIR}"
          LABEL "${TARGET}-openplay-posix-module"
          REQUIRED_FILES ${OBERIN_OPENPLAY_POSIX_MODULE_REQUIRED_FILES}
        )
      endif()
    endif()
  endif()
endforeach()



# Make Xcode builds strict to match Ninja behavior
if(CMAKE_GENERATOR STREQUAL "Xcode")
  foreach(TARGET ${server_app_TARGETS})
    target_compile_options(${TARGET} PRIVATE -Wreturn-type -Werror=return-type)
  endforeach()
endif()
