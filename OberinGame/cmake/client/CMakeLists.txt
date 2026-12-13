if(APPLE)
    enable_language(OBJC)
    find_library(OBERIN_APPKIT AppKit REQUIRED)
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
include("${CMAKE_SOURCE_DIR}/cmake/client/fx_runtime_harness.cmake")
include("${CMAKE_SOURCE_DIR}/cmake/client/creature_runtime_harness.cmake")

function(oberin_client_openplay_build_dir out_var variant)
  if("${variant}" STREQUAL "debug")
    set(${out_var} "${OPENPLAY_DEBUG_BUILD_DIR}" PARENT_SCOPE)
  elseif("${variant}" STREQUAL "asan")
    set(${out_var} "${OPENPLAY_ASAN_BUILD_DIR}" PARENT_SCOPE)
  elseif("${variant}" STREQUAL "release")
    set(${out_var} "${OPENPLAY_RELEASE_BUILD_DIR}" PARENT_SCOPE)
  else()
    message(FATAL_ERROR "Unsupported OpenPlay client variant '${variant}'")
  endif()
endfunction()

oberin_assert_source_paths_exist("client-source-layout" ${OBERIN_CLIENT_SOURCE_REQUIRED_PATHS})
set(OBERIN_CLIENT_EXECUTABLE_NAME "Oberin Client")
set(OBERIN_CLIENT_BUNDLE_ICON_SOURCE "${CMAKE_SOURCE_DIR}/rsrc/OberinClient.json_resources/icns/128.icns")
set(OBERIN_CLIENT_WINDOWS_ICON_SOURCE "${CMAKE_SOURCE_DIR}/assets/icons/windows/oberin-client.ico")
set(OBERIN_RUNTIME_ASSET_STAGE_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/stage_runtime_assets.cmake")
set(OBERIN_FX_RUNTIME_HARNESS_EXECUTABLE_NAME "Oberin FX Runtime Harness")
set(OBERIN_FX_RUNTIME_HARNESS_TARGET_NAME "client_fx_runtime_harness_debug")
set(OBERIN_CREATURE_RUNTIME_HARNESS_EXECUTABLE_NAME "Oberin Creature Runtime Harness")
set(OBERIN_CREATURE_RUNTIME_HARNESS_TARGET_NAME "client_creature_runtime_harness_debug")

set(SOURCES
    "${CMAKE_SOURCE_DIR}/src/Action.c"
    "${CMAKE_SOURCE_DIR}/src/Async Sound.c"
    "${CMAKE_SOURCE_DIR}/src/BuildCompatibility.cpp"
    "${CMAKE_SOURCE_DIR}/src/Common.c"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp"
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationClient.cpp"
    "${CMAKE_SOURCE_DIR}/src/NativeCharacterCreator.cpp"
    "${CMAKE_SOURCE_DIR}/src/OberinPasswordInput.c"
    "${CMAKE_SOURCE_DIR}/src/Creatures.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureSpecialAttacks.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureTargetSpellTrainingPolicy.c"
    "${CMAKE_SOURCE_DIR}/src/CreatureTriggers.c"
    "${CMAKE_SOURCE_DIR}/src/CustomTrades.c"
    "${CMAKE_SOURCE_DIR}/src/EffectsSnapshotRuntime.cpp"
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
    "${CMAKE_SOURCE_DIR}/src/Shell.c"
    "${CMAKE_SOURCE_DIR}/src/Shops.c"
    "${CMAKE_SOURCE_DIR}/src/Skills.c"
    "${CMAKE_SOURCE_DIR}/src/Splash.c"
    "${CMAKE_SOURCE_DIR}/src/TileHighlight.c"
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
    "${CMAKE_SOURCE_DIR}/src/CharacterCreationClient.h"
    "${CMAKE_SOURCE_DIR}/src/NativeCharacterCreator.h"
    "${CMAKE_SOURCE_DIR}/src/OberinPasswordInput.h"
    "${CMAKE_SOURCE_DIR}/src/Creatures.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureSpecialAttacks.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureTargetSpellTrainingPolicy.h"
    "${CMAKE_SOURCE_DIR}/src/CreatureTriggers.h"
    "${CMAKE_SOURCE_DIR}/src/CustomTrades.h"
    "${CMAKE_SOURCE_DIR}/src/EffectsSnapshotRuntime.h"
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
    "${CMAKE_SOURCE_DIR}/src/Shell.h"
    "${CMAKE_SOURCE_DIR}/src/Shops.h"
    "${CMAKE_SOURCE_DIR}/src/Skills.h"
    "${CMAKE_SOURCE_DIR}/src/Splash.h"
    "${CMAKE_SOURCE_DIR}/src/SplashServerSelector.h"
    "${CMAKE_SOURCE_DIR}/src/TileHighlight.h"
    "${CMAKE_SOURCE_DIR}/src/Toolbox.h"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementSolver.h"
    "${CMAKE_SOURCE_DIR}/src/WindowPlacementBatchPlanner.h"
) 

# All .c files use C++ headers (via Globals.h -> POMME/SDL3) so must compile as C++
# Proper extern "C" linkage added to function declarations in headers
foreach(src IN LISTS SOURCES)
  if(NOT src STREQUAL "${CMAKE_SOURCE_DIR}/src/SelectedServerState.c")
    set_source_files_properties(${src} PROPERTIES LANGUAGE CXX)
  endif()
endforeach()

# Create client targets
if(CREATE_SEPARATE_DEBUG_RELEASE_TARGETS)
  # Create explicit client targets
  add_executable(client_app_debug
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )

  add_executable(client_app_release
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )
  
  add_executable(client_app_asan
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )

  # Set client_app_TARGETS for compatibility with existing foreach loops
  set(client_app_TARGETS "client_app_debug;client_app_release;client_app_asan")

  # Xcode can drop a small subset of mixed-language Oberin sources from the
  # app target's link inputs when they are also referenced by other targets.
  # Re-assert them explicitly so native app builds keep the same object set as
  # Ninja, including compatibility-token and creature render planner code.
  foreach(TARGET client_app_debug client_app_release client_app_asan)
    target_sources(${TARGET} PRIVATE
      "${CMAKE_SOURCE_DIR}/src/BuildCompatibility.cpp"
      "${CMAKE_SOURCE_DIR}/src/CharacterCreationAvailability.cpp"
      "${CMAKE_SOURCE_DIR}/src/CharacterCreationClient.cpp"
      "${CMAKE_SOURCE_DIR}/src/NativeCharacterCreator.cpp"
      "${CMAKE_SOURCE_DIR}/src/CreatureRenderPlanner.c"
      "${CMAKE_SOURCE_DIR}/src/NetworkThrottlePolicy.c"
    )
  endforeach()

  # Dedicated runtime-FX harness executable:
  # Uses the exact production create/update/render path but bypasses normal gameplay loop.
  oberin_add_fx_runtime_harness(
    TARGET_NAME "${OBERIN_FX_RUNTIME_HARNESS_TARGET_NAME}"
    BUNDLE_FLAG "${BUNDLE_FLAG}"
  )

  # Dedicated runtime creature harness executable:
  # Uses the explicit creature snapshot rendering path with real runtime assets.
  oberin_add_creature_runtime_harness(
    TARGET_NAME "${OBERIN_CREATURE_RUNTIME_HARNESS_TARGET_NAME}"
    BUNDLE_FLAG "${BUNDLE_FLAG}"
  )

  # Configure debug target
  set_target_properties(client_app_debug PROPERTIES
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "g"  # Use -Og for fast debug iteration
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "DEBUG=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "YES"
  )
  target_compile_definitions(client_app_debug PRIVATE DEBUG=1)

  # Configure release target
  set_target_properties(client_app_release PROPERTIES
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "NDEBUG=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "NO"
  )
  
  # Windows: Configure release build with proper iterator debug level
  if(WIN32)
    target_compile_definitions(client_app_release PRIVATE NDEBUG _ITERATOR_DEBUG_LEVEL=0)
    target_compile_options(client_app_release PRIVATE /O2 /DNDEBUG /D_ITERATOR_DEBUG_LEVEL=0)
  endif()
  
  # Configure ASan target (AddressSanitizer for memory error detection)
  set_target_properties(client_app_asan PROPERTIES
    XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
    XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "0"  # Use -O0 for full debuggability
    XCODE_ATTRIBUTE_GCC_PREPROCESSOR_DEFINITIONS "DEBUG=1"
    XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH "YES"
  )
  target_compile_options(client_app_asan PRIVATE -g -O0 -fsanitize=address -fno-omit-frame-pointer)
  target_link_options(client_app_asan PRIVATE -fsanitize=address)
else()
  # Create single client target
  add_executable(client_app
    ${BUNDLE_FLAG}
    ${SOURCES}
    ${HEADERS}
  )
  
  set(client_app_TARGETS "client_app")
endif()

foreach(TARGET ${client_app_TARGETS})
  set_target_properties(${TARGET} PROPERTIES
    OUTPUT_NAME "${OBERIN_CLIENT_EXECUTABLE_NAME}"
  )
  if(APPLE)
    target_sources(${TARGET} PRIVATE "${CMAKE_SOURCE_DIR}/src/MacWindowFrame.m")
    target_link_libraries(${TARGET} PRIVATE "${OBERIN_APPKIT}")
    set_target_properties(${TARGET} PROPERTIES
      XCODE_ATTRIBUTE_PRODUCT_NAME "${OBERIN_CLIENT_EXECUTABLE_NAME}"
    )
  endif()
endforeach()

if(WIN32)
  foreach(TARGET ${client_app_TARGETS})
    oberin_attach_windows_app_icon(${TARGET} "${OBERIN_CLIENT_WINDOWS_ICON_SOURCE}")
  endforeach()
endif()

# Keep per-variant runtime outputs isolated to avoid cross-config contamination.
function(oberin_set_client_runtime_layout target)
  if("${target}" MATCHES ".*_debug")
    set(client_variant_dir "debug")
  elseif("${target}" MATCHES ".*_asan")
    set(client_variant_dir "asan")
  elseif("${target}" MATCHES ".*_release")
    set(client_variant_dir "release")
  else()
    string(TOLOWER "${CMAKE_BUILD_TYPE}" client_build_type_lc)
    if(client_build_type_lc STREQUAL "debug")
      set(client_variant_dir "debug")
    elseif(client_build_type_lc STREQUAL "release")
      set(client_variant_dir "release")
    else()
      set(client_variant_dir "release")
    endif()
  endif()

  set(client_runtime_dir "${CMAKE_BINARY_DIR}/client/${client_variant_dir}")
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${client_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${client_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${client_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${client_runtime_dir}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${client_runtime_dir}"
    PDB_OUTPUT_DIRECTORY "${client_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_DEBUG "${client_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_RELEASE "${client_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_RELWITHDEBINFO "${client_runtime_dir}"
    PDB_OUTPUT_DIRECTORY_MINSIZEREL "${client_runtime_dir}"
  )

  if(APPLE)
    set_target_properties(${target} PROPERTIES
      BUNDLE_OUTPUT_DIRECTORY "${client_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_DEBUG "${client_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELEASE "${client_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${client_runtime_dir}"
      BUNDLE_OUTPUT_DIRECTORY_MINSIZEREL "${client_runtime_dir}"
    )
  endif()
endfunction()

foreach(TARGET ${client_app_TARGETS})
  oberin_set_client_runtime_layout(${TARGET})
endforeach()


if(TARGET ${OBERIN_FX_RUNTIME_HARNESS_TARGET_NAME})
  oberin_configure_fx_runtime_harness(
    TARGET_NAME "${OBERIN_FX_RUNTIME_HARNESS_TARGET_NAME}"
    EXECUTABLE_NAME "${OBERIN_FX_RUNTIME_HARNESS_EXECUTABLE_NAME}"
    BUNDLE_ICON_SOURCE "${OBERIN_CLIENT_BUNDLE_ICON_SOURCE}"
    WINDOWS_ICON_SOURCE "${OBERIN_CLIENT_WINDOWS_ICON_SOURCE}"
  )
endif()

if(TARGET ${OBERIN_CREATURE_RUNTIME_HARNESS_TARGET_NAME})
  oberin_configure_creature_runtime_harness(
    TARGET_NAME "${OBERIN_CREATURE_RUNTIME_HARNESS_TARGET_NAME}"
    EXECUTABLE_NAME "${OBERIN_CREATURE_RUNTIME_HARNESS_EXECUTABLE_NAME}"
    BUNDLE_ICON_SOURCE "${OBERIN_CLIENT_BUNDLE_ICON_SOURCE}"
    WINDOWS_ICON_SOURCE "${OBERIN_CLIENT_WINDOWS_ICON_SOURCE}"
  )
endif()

# Apply common settings to all client targets
foreach(TARGET ${client_app_TARGETS})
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

  target_compile_definitions(${TARGET} PRIVATE
    OBERIN_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  )

  
  # Link to appropriate SDL3, POMME, TIFF, Freetype, SDL3_TTF, OpenPlay, and ImGui versions based on target name
  if(${TARGET} MATCHES ".*_debug")
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_Debug POMME::POMME_Debug OpenPlay::OpenPlay_Debug TIFF::TIFF_Debug SDL3_TTF::SDL3_TTF_Debug Freetype::Freetype_Debug imgui_debug)
    add_dependencies(${TARGET} SDL3_Debug POMME_Debug OpenPlay_Debug TIFF_Debug Freetype_Debug SDL3_TTF_Debug)
  elseif(${TARGET} MATCHES ".*_asan")
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_ASan POMME::POMME_ASan OpenPlay::OpenPlay_ASan TIFF::TIFF_ASan SDL3_TTF::SDL3_TTF_ASan Freetype::Freetype_ASan imgui_asan)
    add_dependencies(${TARGET} SDL3_ASan POMME_ASan OpenPlay_ASan TIFF_ASan Freetype_ASan SDL3_TTF_ASan)
  else()
    target_link_libraries(${TARGET} PRIVATE SDL3::SDL3_Release POMME::POMME_Release OpenPlay::OpenPlay_Release TIFF::TIFF_Release SDL3_TTF::SDL3_TTF_Release Freetype::Freetype_Release imgui_release)  
    add_dependencies(${TARGET} SDL3_Release POMME_Release OpenPlay_Release TIFF_Release Freetype_Release SDL3_TTF_Release)
  endif()

  if(TARGET Oberin::Curl)
    target_compile_definitions(${TARGET} PRIVATE OBERIN_HAVE_LIBCURL=1)
    target_link_libraries(${TARGET} PRIVATE Oberin::Curl)
  endif()
  find_package(Threads REQUIRED)
  target_link_libraries(${TARGET} PRIVATE Threads::Threads)
  if(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(${TARGET} PRIVATE nlohmann_json::nlohmann_json)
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
endforeach()

# ——— macOS‐only bundle setup ———
if(APPLE)
  # Apply bundle settings to all client targets
  foreach(TARGET ${client_app_TARGETS})
    # Generate the final plist before signing. Post-build plist edits are lost
    # when CMake regenerates the bundle without relinking the executable.
    set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS
      "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in"
      "${CMAKE_SOURCE_DIR}/cmake/OberinVersion.cmake")
    set_target_properties(${TARGET} PROPERTIES
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/cmake/Info.plist.in"
      MACOSX_BUNDLE_BUNDLE_NAME "Oberin Client"
      MACOSX_BUNDLE_ICON_FILE "128.icns"
      MACOSX_BUNDLE_GUI_IDENTIFIER "com.oberin.client"
      MACOSX_BUNDLE_BUNDLE_VERSION "${OBERIN_APP_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${OBERIN_APP_VERSION}"
      MACOSX_BUNDLE_COPYRIGHT "Copyright © 2026 Oberin"
      BUILD_RPATH "@loader_path/../Frameworks"
      XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.oberin.client"
    )
  endforeach()

  # copy SDL3 dylib into the bundle for all targets
  foreach(TARGET ${client_app_TARGETS})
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
          "${OBERIN_CLIENT_BUNDLE_ICON_SOURCE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/128.icns"
      COMMENT "Embedding SDL3 into the ${TARGET} .app bundle"
      VERBATIM
    )
  endforeach()
else()
    # Windows: Copy runtime DLLs to exe directory
    if(WIN32)
      foreach(TARGET ${client_app_TARGETS})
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
# Apply OpenPlay settings to all client targets
foreach(TARGET ${client_app_TARGETS})
  # Make OpenPlay headers visible
  target_include_directories(${TARGET} PRIVATE
    "${CMAKE_SOURCE_DIR}/lib/openplay/Interfaces"
  )
  
  # Link OpenPlay based on platform and target variant
  if(APPLE)
    # macOS: Use framework linking
    if(${TARGET} MATCHES ".*_debug")
      oberin_client_openplay_build_dir(_openplay_build_dir "debug")
      target_link_options(${TARGET} PRIVATE "-F${_openplay_build_dir}")
      add_dependencies(${TARGET} OpenPlay_Debug)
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
      oberin_client_openplay_build_dir(_openplay_build_dir "asan")
      target_link_options(${TARGET} PRIVATE "-F${_openplay_build_dir}")
      add_dependencies(${TARGET} OpenPlay_ASan)
      set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
    else()
      oberin_client_openplay_build_dir(_openplay_build_dir "release")
      target_link_options(${TARGET} PRIVATE "-F${_openplay_build_dir}")
      add_dependencies(${TARGET} OpenPlay_Release)
      set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
    endif()
  else()
    # Windows/Linux: Link to imported target directly
    if(${TARGET} MATCHES ".*_debug")
      oberin_client_openplay_build_dir(_openplay_build_dir "debug")
      target_link_libraries(${TARGET} PRIVATE OpenPlay::OpenPlay_Debug)
      set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
      if(WIN32)
        # Windows: Copy TCPIP.dll to OpenPlay Modules folder for debug target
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
      oberin_client_openplay_build_dir(_openplay_build_dir "asan")
      target_link_libraries(${TARGET} PRIVATE OpenPlay::OpenPlay_ASan)
      set_target_properties(${TARGET} PROPERTIES OPENPLAY_BUILD_DIR "${_openplay_build_dir}")
      if(WIN32)
        # Windows: Copy TCPIP.dll to OpenPlay Modules folder for ASan target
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
      oberin_client_openplay_build_dir(_openplay_build_dir "release")
      target_link_libraries(${TARGET} PRIVATE OpenPlay::OpenPlay_Release)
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
  endif()
endforeach()

# 3) Copy the OpenPlay framework into the app bundle
if(APPLE)
  foreach(TARGET ${client_app_TARGETS})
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

# Copy client assets and settings into bundle resources
foreach(TARGET ${client_app_TARGETS})
  set_property(TARGET ${TARGET} APPEND PROPERTY LINK_DEPENDS ${OBERIN_FONT_RESOURCES})
  if(APPLE)
    add_custom_command(TARGET ${TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources"
    # Copy essential assets into .app/Contents/Resources so Finder launches
    # and translocated runs resolve data relative to the executable.
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/assets/Healthbar Settings.txt"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Healthbar Settings.txt"
    # Stage only the graphics files the runtime can actually open.
    COMMAND ${CMAKE_COMMAND}
      "-DOBERIN_STAGE_KIND=graphics"
      "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Graphics"
      "-DOBERIN_STAGE_DEST_DIR=$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Oberin Graphics"
      -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
    # Copy classic client RSRC files needed for legacy UI PICTs (e.g., minimap 22xx)
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/rsrc/OberinClient.rsrc"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/OberinClient.rsrc"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/rsrc/OberinClient.rsrc.rsrc"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/OberinClient.rsrc.rsrc"
    COMMAND ${CMAKE_COMMAND}
      "-DOBERIN_STAGE_KIND=sounds"
      "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Sounds"
      "-DOBERIN_STAGE_DEST_DIR=$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Oberin Sounds"
      -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/assets/Oberin World"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Oberin World"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_SOURCE_DIR}/assets/Oberin Logs"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Oberin Logs"
    # Copy fonts for cross-platform Mac Classic text rendering
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_SOURCE_DIR}/assets/fonts"
      "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/fonts"
    # Copied classic assets can materialize Finder/resource-fork metadata that
    # causes the final app-bundle codesign step to fail under Xcode.
    COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_DIR:${TARGET}>"

      COMMENT "Copying client assets and fonts into ${TARGET} bundle resources"
      VERBATIM
    )

    add_custom_command(TARGET ${TARGET} POST_BUILD
      # Sign the finished app bundle after resources and embedded code are in
      # place so packaged Ninja builds remain launchable under Gatekeeper.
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
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/assets/Healthbar Settings.txt"
        "$<TARGET_FILE_DIR:${TARGET}>/Healthbar Settings.txt"
      COMMAND ${CMAKE_COMMAND}
        "-DOBERIN_STAGE_KIND=graphics"
        "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Graphics"
        "-DOBERIN_STAGE_DEST_DIR=$<TARGET_FILE_DIR:${TARGET}>/Oberin Graphics"
        -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/rsrc/OberinClient.rsrc"
        "$<TARGET_FILE_DIR:${TARGET}>/OberinClient.rsrc"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/rsrc/OberinClient.rsrc.rsrc"
        "$<TARGET_FILE_DIR:${TARGET}>/OberinClient.rsrc.rsrc"
      COMMAND ${CMAKE_COMMAND}
        "-DOBERIN_STAGE_KIND=sounds"
        "-DOBERIN_STAGE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/assets/Oberin Sounds"
        "-DOBERIN_STAGE_DEST_DIR=$<TARGET_FILE_DIR:${TARGET}>/Oberin Sounds"
        -P "${OBERIN_RUNTIME_ASSET_STAGE_SCRIPT}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/assets/Oberin World"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin World"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/Oberin Logs"
        "$<TARGET_FILE_DIR:${TARGET}>/Oberin Logs"
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/fonts"
        "$<TARGET_FILE_DIR:${TARGET}>/fonts"
      COMMENT "Copying client assets and fonts alongside ${TARGET} executable"
      VERBATIM
    )

  endif()
endforeach()

foreach(TARGET ${client_app_TARGETS})
  if(APPLE)
    set(client_runtime_root "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources")
    oberin_add_runtime_layout_check(${TARGET}
      ROOT "${client_runtime_root}"
      LABEL "${TARGET}-client-runtime"
      REQUIRED_FILES ${OBERIN_CLIENT_RUNTIME_REQUIRED_FILES}
      REQUIRED_DIRS ${OBERIN_CLIENT_RUNTIME_REQUIRED_DIRS}
    )

    oberin_add_runtime_layout_check(${TARGET}
      ROOT "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>"
      LABEL "${TARGET}-openplay-bundle"
      REQUIRED_FILES ${OBERIN_OPENPLAY_BUNDLE_REQUIRED_FILES}
      REQUIRED_DIRS ${OBERIN_OPENPLAY_BUNDLE_REQUIRED_DIRS}
    )
  else()
    set(client_runtime_files ${OBERIN_CLIENT_RUNTIME_REQUIRED_FILES})
    set(client_runtime_dirs ${OBERIN_CLIENT_RUNTIME_REQUIRED_DIRS})

    if(WIN32)
      list(APPEND client_runtime_files "OpenPlay.dll")
      list(APPEND client_runtime_files "OpenPlay Modules/TCPIP.dll")
      list(APPEND client_runtime_dirs "OpenPlay Modules")
    endif()

    oberin_add_runtime_layout_check(${TARGET}
      ROOT "$<TARGET_FILE_DIR:${TARGET}>"
      LABEL "${TARGET}-client-runtime"
      REQUIRED_FILES ${client_runtime_files}
      REQUIRED_DIRS ${client_runtime_dirs}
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
  foreach(TARGET ${client_app_TARGETS})
    target_compile_options(${TARGET} PRIVATE -Wreturn-type -Werror=return-type)
  endforeach()
endif()
