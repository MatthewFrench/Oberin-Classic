cmake_minimum_required(VERSION 3.21)
project(OpenPlay LANGUAGES C CXX)

# Detect MSVC-like frontends (MSVC or clang-cl) to avoid passing GCC/Clang flags to cl.
if(MSVC OR CMAKE_C_SIMULATE_ID MATCHES "MSVC" OR CMAKE_CXX_SIMULATE_ID MATCHES "MSVC")
    set(OPENPLAY_MSVC_LIKE ON)
else()
    set(OPENPLAY_MSVC_LIKE OFF)
endif()

# ========================================================================================================
# IMPORTANT: DO NOT REVERT TO XCODEBUILD APPROACH
# 
# The OpenPlay64.xcodeproj is kept only as REFERENCE to understand which files are included and what
# build settings to replicate in pure CMake. We must achieve a working pure CMake build, not fall back
# to calling xcodebuild. This ensures:
# 1. Consistent cross-platform build system
# 2. Proper CMake dependency management
# 3. Debug symbol control through CMake variables
# 4. Integration with the unified Oberin build system
#
# Use the Xcode project to understand what we need to replicate, but implement it in CMake.
# ========================================================================================================

# Option for debug symbols
option(OPENPLAY_DEBUG_SYMBOLS "Enable debug symbols and disable optimization for OpenPlay library debugging" OFF)

# Option to treat compile warnings as errors for OpenPlay and tcpip module
option(OPENPLAY_WARNINGS_AS_ERRORS "Treat compile warnings as errors when building OpenPlay and tcpip module" OFF)

# Option to build example/demo applications
# Default OFF to avoid code signing failures in example apps (OPExample1, OPDownloadHTTP, etc.)
# The OpenPlay framework and tcpip module build successfully; examples are not needed for Oberin
option(OPENPLAY_BUILD_EXAMPLES "Build OpenPlay example and demo applications" OFF)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    set(OPENPLAY_LINUX_SYSTEM_LIBS "${CMAKE_DL_LIBS};Threads::Threads")
endif()

if(APPLE)
    set(OPENPLAY_HAVE_OBERIN_ICON_ASSETS FALSE)
    foreach(OPENPLAY_OBERIN_ROOT_CANDIDATE
            "${CMAKE_SOURCE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../..")
        get_filename_component(OPENPLAY_OBERIN_ROOT_CANDIDATE_ABS "${OPENPLAY_OBERIN_ROOT_CANDIDATE}" ABSOLUTE)
        set(OPENPLAY_FRAMEWORK_ICON_CANDIDATE "${OPENPLAY_OBERIN_ROOT_CANDIDATE_ABS}/rsrc/OberinClient.json_resources/icns/128.icns")
        set(OPENPLAY_MODULE_ICON_CANDIDATE "${OPENPLAY_OBERIN_ROOT_CANDIDATE_ABS}/rsrc/OberinClient.json_resources/icns/129.DataFork.icns")
        if(EXISTS "${OPENPLAY_FRAMEWORK_ICON_CANDIDATE}" AND EXISTS "${OPENPLAY_MODULE_ICON_CANDIDATE}")
            set(OPENPLAY_FRAMEWORK_ICON_SOURCE "${OPENPLAY_FRAMEWORK_ICON_CANDIDATE}")
            set(OPENPLAY_MODULE_ICON_SOURCE "${OPENPLAY_MODULE_ICON_CANDIDATE}")
            set(OPENPLAY_HAVE_OBERIN_ICON_ASSETS TRUE)
            break()
        endif()
    endforeach()
    if(NOT OPENPLAY_HAVE_OBERIN_ICON_ASSETS)
        set(OPENPLAY_HAVE_OBERIN_ICON_ASSETS FALSE)
        message(STATUS "OpenPlay: Oberin icon assets not found; OpenPlay/tcpip bundle icons disabled")
    endif()

    # Respect parent-superbuild arch/deployment settings when provided.
    # Fallback remains universal + 10.9 to preserve standalone parity.
    set(OPENPLAY_APPLE_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    if(NOT OPENPLAY_APPLE_DEPLOYMENT_TARGET)
        set(OPENPLAY_APPLE_DEPLOYMENT_TARGET "10.9")
    endif()

    set(OPENPLAY_APPLE_ARCHITECTURES "${CMAKE_OSX_ARCHITECTURES}")
    if(NOT OPENPLAY_APPLE_ARCHITECTURES)
        set(OPENPLAY_APPLE_ARCHITECTURES "arm64;x86_64")
    endif()

    set(OPENPLAY_REZ_ARCH_ARGS)
    foreach(OPENPLAY_REZ_ARCH IN LISTS OPENPLAY_APPLE_ARCHITECTURES)
        list(APPEND OPENPLAY_REZ_ARCH_ARGS -arch "${OPENPLAY_REZ_ARCH}")
    endforeach()
    if(NOT OPENPLAY_REZ_ARCH_ARGS)
        set(OPENPLAY_REZ_ARCH_ARGS -arch arm64 -arch x86_64)
    endif()
endif()

function(openplay_apply_apple_target_settings target_name)
    if(APPLE)
        set_target_properties(${target_name} PROPERTIES
            MACOSX_DEPLOYMENT_TARGET "${OPENPLAY_APPLE_DEPLOYMENT_TARGET}"
            OSX_ARCHITECTURES "${OPENPLAY_APPLE_ARCHITECTURES}"
        )
    endif()
endfunction()

# Include exactly the same source files as OpenPlay64.xcodeproj OpenPlay Framework target
set(OPENPLAY_FRAMEWORK_SOURCES
    # OpenPlayLib Core
    "Source/OpenPlayLib/Common/openplay.cpp"
    "Source/OpenPlayLib/Common/op_packet.cpp"
    "Source/OpenPlayLib/Common/op_hi.cpp"
    "Source/OpenPlayLib/Common/op_module_mgmt.cpp"
    "Source/OpenPlayLib/Common/op_endpoint.cpp"
    "Source/OpenPlayLib/Common/module_management.cpp"
    
    # NetSprocket Library
    "Source/NetSprocketLib/NetSprocketLib.cpp"
    "Source/NetSprocketLib/NSp_InterruptSafeList.cpp"
    "Source/NetSprocketLib/NSpProtocolRef.cpp"
    "Source/NetSprocketLib/NSpLists_OP.cpp"
    "Source/NetSprocketLib/NSpGameSlave.cpp"
    "Source/NetSprocketLib/NSpGamePrivate.cpp"
    "Source/NetSprocketLib/NSpGameMaster.cpp"
    "Source/NetSprocketLib/NSpGame.cpp"
    "Source/NetSprocketLib/EntryPoint.cpp"
    "Source/NetSprocketLib/CIPEndpoint_OP.cpp"
    "Source/NetSprocketLib/CEndpoint_OP.cpp"
    "Source/NetSprocketLib/CATEndpoint_OP.cpp"
    
    # Utilities  
    "Source/Utilities/ByteSwapping.cpp"
    "Source/Utilities/DebugPrint.cpp"
    "Source/Utilities/ERObject.cpp"
    "Source/Utilities/machine_lock.cpp"
    "Source/Utilities/OPUtils.cpp"
    "Source/Utilities/String_Utils.cpp"
    "Source/Utilities/TPointerArray.cpp"
)

# Add platform-specific source files
if(WIN32)
    list(APPEND OPENPLAY_FRAMEWORK_SOURCES
        "Source/OpenPlayLib/Windows/openplay_win32.cpp"
        "Source/OpenPlayLib/Windows/binaries.rc"
        "Source/Utilities/Windows/dll_utils_windows.cpp"
        "Source/Utilities/Windows/find_files_win32.cpp"
    )
else()
    list(APPEND OPENPLAY_FRAMEWORK_SOURCES
        "Source/OpenPlayLib/Posix/openplay_posix.cpp"
        "Source/OpenPlayLib/Posix/op_dlopen.c"
        "Source/Utilities/Posix/dll_utils_posix.cpp"
        "Source/Utilities/Posix/find_files_posix.cpp"
    )
endif()

# Include TCP/IP module sources - POSIX module is used on ALL platforms (Windows, macOS, Linux)
# The VC project confirms Windows uses posix/TCP_IP sources, not Windows/TCP_IP
set(TCPIP_MODULE_SOURCES
    "Source/OPNetModules/Posix/TCP_IP/tcp_module_main.cpp"
    "Source/OPNetModules/Posix/TCP_IP/tcp_module_enumeration.cpp"
    "Source/OPNetModules/Posix/TCP_IP/tcp_module_config.cpp"
    "Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp"
    
    # Common Modules
    "Source/OPNetModules/Common/ip_enumeration.c"
    "Source/OPNetModules/Common/configuration.c"
    
    # Utilities
    "Source/Utilities/machine_lock.cpp"
    "Source/Utilities/String_Utils.cpp"
    "Source/Utilities/DebugPrint.cpp"
    "Source/Utilities/OPUtils.cpp"
)

# Add Windows-specific GUI file
if(WIN32)
    list(APPEND TCPIP_MODULE_SOURCES
        "Source/OPNetModules/Posix/TCP_IP/tcp_module_gui_win.cpp"
    )
endif()

# Build OpenPlay Framework
add_library(OpenPlay SHARED ${OPENPLAY_FRAMEWORK_SOURCES})

# OpenPlay needs to wait for tcpip to be completely built before copying it
add_dependencies(OpenPlay tcpip)

# Platform-specific configuration
if(WIN32)
    # OpenPlay is legacy code and intentionally uses classic CRT APIs; suppress
    # MSVC CRT "secure" deprecation noise so /WX remains useful for real issues.
    set(OPENPLAY_WINDOWS_COMPILE_DEFINITIONS
        WIN32
        OPENPLAY_DLLEXPORT
        _WINDOWS
        _MBCS
        _USRDLL
        FD_SETSIZE=1024  # Increase from Windows default 64 to allow more sockets
        _CRT_SECURE_NO_WARNINGS
        _WINSOCK_DEPRECATED_NO_WARNINGS
    )
    target_compile_definitions(OpenPlay PRIVATE
        ${OPENPLAY_WINDOWS_COMPILE_DEFINITIONS}
        OPENPLAYLIB_EXPORTS
    )
    target_include_directories(OpenPlay PRIVATE
        "Source/NetSprocketLib/Common"
        "Source/OpenPlayLib/Common"
        "Source/OpenPlayLib/Windows"
        "Source/Utilities/Windows"
        "Source/OPNetModules/Common"
        "Source/OPNetModules/Windows"
    )
    target_link_libraries(OpenPlay PRIVATE ws2_32)
else()
    # Configure compilation to match OpenPlay64.xcodeproj exactly on macOS only.
    # On Linux, project_builder incorrectly selects Mac Carbon headers in OpenPlay.h.
    if(APPLE)
        target_compile_definitions(OpenPlay PRIVATE project_builder=1)  # Xcode preprocessor definition
    endif()
endif()
# Add comprehensive Xcode warning flags to match exactly on Clang/GCC-style toolchains.
if(NOT OPENPLAY_MSVC_LIKE)
    target_compile_options(OpenPlay PRIVATE
        -Wno-trigraphs -Wno-missing-field-initializers -Wno-missing-prototypes
        -Wno-return-type -Wno-non-virtual-dtor -Wno-overloaded-virtual
        -Wno-exit-time-destructors -Wno-missing-braces -Wparentheses -Wswitch
        -Wno-unused-function -Wno-unused-label -Wno-unused-parameter -Wno-unused-variable
        -Wunused-value -Wno-empty-body -Wno-uninitialized -Wno-unknown-pragmas
        -Wno-shadow -Wno-four-char-constants -Wno-conversion -Wno-constant-conversion
        -Wno-int-conversion -Wno-bool-conversion -Wno-enum-conversion -Wno-float-conversion
        -Wno-non-literal-null-conversion -Wno-objc-literal-conversion
        -Wno-newline-eof -Wno-implicit-fallthrough -fstrict-aliasing
        -Wdeprecated-declarations -Winvalid-offsetof -Wno-sign-conversion
        -Wno-infinite-recursion -Wno-move -Wno-comma -Wno-block-capture-autoreleasing
        -Wno-strict-prototypes -Wno-range-loop-analysis -Wno-semicolon-before-method-body)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(OpenPlay PRIVATE -Wshorten-64-to-32)
    endif()
endif()

# Apple SDKs mark sprintf/vsprintf as deprecated, which floods legacy OpenPlay with
# platform-policy warnings unrelated to packet layout correctness.
if(APPLE)
    target_compile_options(OpenPlay PRIVATE -Wno-deprecated-declarations)
endif()

# Add debug symbols and optimization to match Xcode exactly
if(OPENPLAY_DEBUG_SYMBOLS)
    if(OPENPLAY_MSVC_LIKE)
        target_compile_options(OpenPlay PRIVATE /Z7 /Od)
        message(STATUS "OpenPlay: Debug symbols enabled (/Z7 /Od)")
    else()
        target_compile_options(OpenPlay PRIVATE -g -Og)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(OpenPlay PRIVATE -fno-limit-debug-info)
        endif()
        message(STATUS "OpenPlay: Debug symbols enabled (-g -Og with full debug info)")
    endif()
    target_compile_definitions(OpenPlay PRIVATE DEBUG=1 DEBUGCALLCHAIN=0)
    if(CMAKE_GENERATOR STREQUAL "Xcode")
        # Xcode-specific debug symbol handling
        set_target_properties(OpenPlay PROPERTIES
            XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
            XCODE_ATTRIBUTE_STRIP_INSTALLED_PRODUCT YES
            XCODE_ATTRIBUTE_STRIP_STYLE debugging
        )
    endif()
else()
    if(OPENPLAY_MSVC_LIKE)
        target_compile_options(OpenPlay PRIVATE /O2)
        message(STATUS "OpenPlay: Release build (/O2 optimization)")
    else()
        target_compile_options(OpenPlay PRIVATE -O3)  # Maximum optimization
        message(STATUS "OpenPlay: Release build (-O3 maximum optimization)")
    endif()
    target_compile_definitions(OpenPlay PRIVATE NDEBUG)
    if(CMAKE_GENERATOR STREQUAL "Xcode")
        set_target_properties(OpenPlay PROPERTIES
            XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"  # Show as "Fastest" in Xcode
        )
    endif()
endif()

# Keep OpenPlay arch/deployment aligned with the parent configure lane.
openplay_apply_apple_target_settings(OpenPlay)

# Link system libraries/frameworks
if(APPLE)
    target_link_libraries(OpenPlay PRIVATE
        "-framework Carbon" "-framework CoreFoundation")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(OpenPlay PRIVATE ${OPENPLAY_LINUX_SYSTEM_LIBS})
endif()

# Export list and framework properties
if(APPLE)
    set(OPENPLAY_EXP "${CMAKE_CURRENT_SOURCE_DIR}/Source/OpenPlayLib/Posix/openplay_darwin64.exp")
    target_link_options(OpenPlay PRIVATE -exported_symbols_list "${OPENPLAY_EXP}")
    set_target_properties(OpenPlay PROPERTIES
        FRAMEWORK TRUE
        FRAMEWORK_VERSION A
        MACOSX_FRAMEWORK_IDENTIFIER com.apple.OpenPlay
        MACOSX_FRAMEWORK_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info-OpenPlay_Framework-CMake.plist"
        PUBLIC_HEADER "Interfaces/OpenPlay.h"
        VERSION "1.0.0"
        SOVERSION "1.0.0"
        MACOSX_FRAMEWORK_BUNDLE_VERSION "1.0.0"
        LINK_FLAGS "-install_name @executable_path/../Frameworks/OpenPlay.framework/Versions/A/OpenPlay -compatibility_version 1.0.0 -current_version 1.0.0 -Xlinker -reproducible -Xlinker -no_deduplicate -Xlinker -no_adhoc_codesign")
    if(OPENPLAY_HAVE_OBERIN_ICON_ASSETS)
        set_target_properties(OpenPlay PROPERTIES
            MACOSX_FRAMEWORK_ICON_FILE "128.icns"
        )
    endif()
elseif(WIN32)
    # Windows: Use .def file for exports
    set(OPENPLAY_DEF "${CMAKE_CURRENT_SOURCE_DIR}/Source/OpenPlayLib/Windows/OpenPlay.def")
    set_target_properties(OpenPlay PROPERTIES
        LINK_FLAGS "/DEF:${OPENPLAY_DEF}"
    )
endif()

# Include directories
target_include_directories(OpenPlay PRIVATE
    "Source/OpenPlayLib/Common"
    "Source/OpenPlayLib/Posix"
    "Source/Utilities"
    "Source/NetSprocketLib"
    "Source/OPNetModules"
    "Source/OPNetModules/Common"
    "Source/OPNetModules/Posix"
    "Interfaces"
)

# Build tcpip network module target
add_library(tcpip MODULE ${TCPIP_MODULE_SOURCES})

# Configure tcpip compilation
if(WIN32)
    target_compile_definitions(tcpip PRIVATE 
        ${OPENPLAY_WINDOWS_COMPILE_DEFINITIONS}
        OPNETMODULESWIN_EXPORTS
    )
else()
    if(APPLE)
        target_compile_definitions(tcpip PRIVATE project_builder=1)  # Xcode preprocessor definition
    endif()
    target_compile_options(tcpip PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)  # Xcode warning flags
    if(APPLE)
        target_compile_options(tcpip PRIVATE -Wno-deprecated-declarations)
    endif()
endif()

if(OPENPLAY_DEBUG_SYMBOLS)
    if(OPENPLAY_MSVC_LIKE)
        target_compile_options(tcpip PRIVATE /Z7 /Od)
    else()
        target_compile_options(tcpip PRIVATE -g -Og)  # Fast debug iteration
    endif()
    target_compile_definitions(tcpip PRIVATE DEBUG=1)
    # Create separate dSYM like Xcode for tcpip bundle
    set_target_properties(tcpip PROPERTIES
        XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym"
        XCODE_ATTRIBUTE_STRIP_INSTALLED_PRODUCT YES
        XCODE_ATTRIBUTE_STRIP_STYLE non-global
    )
else()
    if(OPENPLAY_MSVC_LIKE)
        target_compile_options(tcpip PRIVATE /O2)
    else()
        target_compile_options(tcpip PRIVATE -O3)  # Maximum optimization
    endif()
    target_compile_definitions(tcpip PRIVATE NDEBUG)
    if(CMAKE_GENERATOR STREQUAL "Xcode")
        set_target_properties(tcpip PROPERTIES
            XCODE_ATTRIBUTE_GCC_OPTIMIZATION_LEVEL "3"  # Show as "Fastest" in Xcode
        )
    endif()
endif()

# clang-cl on modern Windows SDKs surfaces legacy OpenPlay socket/integer casts and
# Win32 handle casts as diagnostics. Keep /WX for OpenPlay, but suppress only these
# known compatibility warnings for this third-party codebase.
if(WIN32 AND OPENPLAY_MSVC_LIKE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    set(OPENPLAY_CLANGCL_WARNING_SUPPRESSIONS
        -Wno-constant-conversion
        -Wno-tautological-constant-out-of-range-compare
        -Wno-int-to-pointer-cast
    )
    target_compile_options(OpenPlay PRIVATE ${OPENPLAY_CLANGCL_WARNING_SUPPRESSIONS})
    target_compile_options(tcpip PRIVATE ${OPENPLAY_CLANGCL_WARNING_SUPPRESSIONS})
endif()

if(OPENPLAY_WARNINGS_AS_ERRORS)
    if(OPENPLAY_MSVC_LIKE)
        target_compile_options(OpenPlay PRIVATE /WX)
        target_compile_options(tcpip PRIVATE /WX)
    else()
        target_compile_options(OpenPlay PRIVATE -Werror)
        target_compile_options(tcpip PRIVATE -Werror)
    endif()
    message(STATUS "OpenPlay: compile warnings are treated as errors")
endif()

# Keep tcpip arch/deployment aligned with the parent configure lane.
openplay_apply_apple_target_settings(tcpip)

# TCP/IP module configuration
if(APPLE)
    set(TCPIP_EXP "${CMAKE_CURRENT_SOURCE_DIR}/Source/OPNetModules/Posix/NetModuleDarwin64.exp")
    target_link_options(tcpip PRIVATE -exported_symbols_list "${TCPIP_EXP}")
    set_target_properties(tcpip PROPERTIES
        BUNDLE TRUE
        OUTPUT_NAME "tcpip.so"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info-IP_Module-CMake.plist"
    )
    if(OPENPLAY_HAVE_OBERIN_ICON_ASSETS)
        set_target_properties(tcpip PROPERTIES
            MACOSX_BUNDLE_ICON_FILE "129.DataFork.icns"
        )
    endif()
elseif(WIN32)
    set(TCPIP_DEF "${CMAKE_CURRENT_SOURCE_DIR}/Source/OPNetModules/Windows/NetModuleWin.def")
    set_target_properties(tcpip PROPERTIES
        OUTPUT_NAME "TCPIP"
        LINK_FLAGS "/DEF:${TCPIP_DEF}"
    )
else()
    set_target_properties(tcpip PROPERTIES
        OUTPUT_NAME "tcpip"
    )
endif()

# Link system libraries/frameworks for tcpip module
if(APPLE)
    target_link_libraries(tcpip PRIVATE
        "-framework Carbon" "-framework CoreFoundation")
elseif(WIN32)
    target_link_libraries(tcpip PRIVATE ws2_32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(tcpip PRIVATE ${OPENPLAY_LINUX_SYSTEM_LIBS})
endif()

target_include_directories(tcpip PRIVATE
    "Source/OPNetModules"
    "Source/OPNetModules/Common"
    "Source/OPNetModules/Posix"
    "Source/Utilities"
    "Source/NetSprocketLib"
    "Source/OpenPlayLib/Common"
    "Source/OpenPlayLib/Posix"
    "Interfaces"
)

# Create imported targets that Oberin can link against (same interface as before)
add_library(OpenPlay::OpenPlay SHARED IMPORTED GLOBAL)
set_target_properties(OpenPlay::OpenPlay PROPERTIES
    IMPORTED_LOCATION "$<TARGET_FILE:OpenPlay>"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/Interfaces"
)

# Ensure build order
add_dependencies(OpenPlay::OpenPlay OpenPlay)

# Copy tcpip bundle to correct location for symlink resolution (macOS only)
if(APPLE)
  add_custom_command(TARGET OpenPlay POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E
              copy_directory "$<TARGET_BUNDLE_DIR:tcpip>"
                             "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/modules/tcpip.so.bundle"
      COMMENT "Copying tcpip.so.bundle to Versions/A/Resources/modules for symlink compatibility"
  )
endif()

# Add resource compilation like Xcode (Rez files → .rsrc)
if(APPLE)
    if(OPENPLAY_HAVE_OBERIN_ICON_ASSETS)
        add_custom_command(TARGET OpenPlay POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${OPENPLAY_FRAMEWORK_ICON_SOURCE}"
                "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/128.icns"
            COMMENT "Adding OpenPlay framework icon"
            VERBATIM
        )
    endif()

    add_custom_command(TARGET OpenPlay POST_BUILD
        COMMAND /Applications/Xcode.app/Contents/Developer/usr/bin/Rez 
            -o "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/OpenPlay.rsrc"
            -d SystemSevenOrLater=1 -useDF -script Roman
            ${OPENPLAY_REZ_ARCH_ARGS}
            -i "${CMAKE_CURRENT_SOURCE_DIR}/Source"
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/NetSprocketLib/Macintosh/NetSprocketMachO.r"
        COMMENT "Compiling OpenPlay.rsrc resource file"
        VERBATIM
    )
    
    # Debug format configuration to match Xcode exactly
    # Xcode Debug: DEBUG_INFORMATION_FORMAT=dwarf (embedded), no dSYM for Debug builds
    
    # Add English localization files like Xcode
    add_custom_command(TARGET OpenPlay POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/English.lproj"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/English.lproj/InfoPlist.strings"
            "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/English.lproj/"
        COMMENT "Adding English localization"
        VERBATIM
    )
    
    add_custom_command(TARGET tcpip POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:tcpip>/Contents/Resources"
        COMMAND /Applications/Xcode.app/Contents/Developer/usr/bin/Rez
            -o "$<TARGET_BUNDLE_DIR:tcpip>/Contents/Resources/tcpip.so.rsrc"
            -d SystemSevenOrLater=1 -useDF -script Roman
            ${OPENPLAY_REZ_ARCH_ARGS}
            -i "${CMAKE_CURRENT_SOURCE_DIR}/Source"
            "${CMAKE_CURRENT_SOURCE_DIR}/Source/OPNetModules/Posix/TCP_IP/tcp_module_mac.r"
        COMMENT "Compiling tcpip.so.rsrc resource file"
        VERBATIM
    )

    if(OPENPLAY_HAVE_OBERIN_ICON_ASSETS)
        add_custom_command(TARGET tcpip POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:tcpip>/Contents/Resources"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${OPENPLAY_MODULE_ICON_SOURCE}"
                "$<TARGET_BUNDLE_DIR:tcpip>/Contents/Resources/129.DataFork.icns"
            COMMENT "Adding tcpip.so bundle icon"
            VERBATIM
        )
    endif()

    # Keep OpenPlay.framework module contents in sync when tcpip rebuilds incrementally.
    add_custom_command(TARGET tcpip POST_BUILD
        # Sign the generated module before copying it into the framework.
        # File Provider/Finder metadata can otherwise make codesign reject it.
        COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_DIR:tcpip>"
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:tcpip>"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/modules"
        COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/modules/tcpip.so.bundle"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "$<TARGET_BUNDLE_DIR:tcpip>"
            "$<TARGET_BUNDLE_DIR:OpenPlay>/Versions/A/Resources/modules/tcpip.so.bundle"
        COMMENT "Syncing tcpip.so.bundle into OpenPlay.framework module path"
        VERBATIM
    )
endif()

# Code sign OpenPlay artifacts for all macOS generators (Xcode + Ninja).
# Hardened runners can reject unsigned frameworks during dlopen/dyld resolution.
if(APPLE)
    add_custom_command(TARGET OpenPlay POST_BUILD
        COMMAND /usr/bin/xattr -cr "$<TARGET_BUNDLE_DIR:OpenPlay>"
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:OpenPlay>"
        COMMENT "Code signing OpenPlay.framework"
    )
endif()

# =====================================================================================================
# EXAMPLE APPLICATION TARGETS - Complete Xcode Parity Implementation
# All 7 example applications exactly as built by OpenPlay64.xcodeproj
# =====================================================================================================

# Demo applications are macOS-specific
if(APPLE)
if(OPENPLAY_BUILD_EXAMPLES)

# MiniNSpApp - Minimal NetSprocket application  
set(MININSPAPP_SOURCES
    "Source/Demos/NSpMiniApp/Mini_NSp_App.cpp"
    "Source/Utilities/OPUtils.cpp"
    "Source/Utilities/String_Utils.cpp"
)

add_executable(MiniNSpApp MACOSX_BUNDLE ${MININSPAPP_SOURCES})
set_target_properties(MiniNSpApp PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-MiniNSpApp.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(MiniNSpApp PRIVATE project_builder=1)
target_compile_options(MiniNSpApp PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(MiniNSpApp PRIVATE "Interfaces" "Source/Utilities")
target_link_options(MiniNSpApp PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(MiniNSpApp PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(MiniNSpApp OpenPlay)



# MiniPlay - Simple OpenPlay demonstration
set(MINIPLAY_SOURCES
    "Source/Demos/OPMiniDemo/miniplay.c"
    "Source/Utilities/OPUtils.cpp"
)

add_executable(MiniPlay MACOSX_BUNDLE ${MINIPLAY_SOURCES})
set_target_properties(MiniPlay PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-MiniPlay.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(MiniPlay PRIVATE project_builder=1)
target_compile_options(MiniPlay PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(MiniPlay PRIVATE "Interfaces" "Source/Utilities")
target_link_options(MiniPlay PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(MiniPlay PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(MiniPlay OpenPlay)

# NSpExample1 - NetSprocket Example (uses OPExample1 sources per Xcode project)
set(NSPEXAMPLE1_SOURCES
    "Source/Demos/OPExample1/main.c"
    "Source/Demos/OPExample1/nsp_network.c"
    "Source/Utilities/OPUtils.cpp"
)

add_executable(NSpExample1 MACOSX_BUNDLE ${NSPEXAMPLE1_SOURCES})
set_target_properties(NSpExample1 PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-NSpExample1.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(NSpExample1 PRIVATE project_builder=1)
target_compile_options(NSpExample1 PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(NSpExample1 PRIVATE "Interfaces" "Source/Utilities")
target_link_options(NSpExample1 PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(NSpExample1 PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(NSpExample1 OpenPlay)

# NSpTest - NetSprocket Test Application
set(NSPTEST_SOURCES
    "Source/Demos/NSpTestApp/NSpTestApp.cpp"
    "Source/Utilities/OPUtils.cpp"
)

add_executable(NSpTest MACOSX_BUNDLE ${NSPTEST_SOURCES})
set_target_properties(NSpTest PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-NSpTest.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(NSpTest PRIVATE project_builder=1)
target_compile_options(NSpTest PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(NSpTest PRIVATE "Interfaces" "Source/Utilities")
target_link_options(NSpTest PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(NSpTest PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(NSpTest OpenPlay)

# OPDownloadHTTP - HTTP Download Example  
set(OPDOWNLOADHTTP_SOURCES
    "Source/Demos/OPDownloadHTTP/OPDownloadHTTP.cpp"
    "Source/Demos/OPDownloadHTTP/OPGetURL.cpp"
    "Source/Utilities/String_Utils.cpp"
)

add_executable(OPDownloadHTTP MACOSX_BUNDLE ${OPDOWNLOADHTTP_SOURCES})
set_target_properties(OPDownloadHTTP PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-OPDownloadHTTP.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(OPDownloadHTTP PRIVATE project_builder=1)
target_compile_options(OPDownloadHTTP PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(OPDownloadHTTP PRIVATE "Interfaces" "Source/Utilities")
target_link_options(OPDownloadHTTP PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(OPDownloadHTTP PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(OPDownloadHTTP OpenPlay)

# OPEnumTest - OpenPlay Enumeration Test
set(OPENUMTEST_SOURCES
    "Source/Demos/OPEnumTest/OPEnumTest.cpp"
    "Source/Utilities/OPUtils.cpp"
)

add_executable(OPEnumTest MACOSX_BUNDLE ${OPENUMTEST_SOURCES})
set_target_properties(OPEnumTest PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-OPEnumTest.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(OPEnumTest PRIVATE project_builder=1)
target_compile_options(OPEnumTest PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(OPEnumTest PRIVATE "Interfaces" "Source/Utilities")
target_link_options(OPEnumTest PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(OPEnumTest PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(OPEnumTest OpenPlay)

# OPExample1 - Basic OpenPlay Example
set(OPEXAMPLE1_SOURCES
    "Source/Demos/OPExample1/main.c"
    "Source/Demos/OPExample1/op_network.cpp"
    "Source/Utilities/OPUtils.cpp"
)

add_executable(OPExample1 MACOSX_BUNDLE ${OPEXAMPLE1_SOURCES})
set_target_properties(OPExample1 PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Project_Files/xcode/Info-OPExample1.plist"
    MACOSX_DEPLOYMENT_TARGET "10.9"
    OSX_ARCHITECTURES "arm64;x86_64"
)
target_compile_definitions(OPExample1 PRIVATE project_builder=1)
target_compile_options(OPExample1 PRIVATE -Wno-four-char-constants -Wno-unknown-pragmas)
target_include_directories(OPExample1 PRIVATE "Interfaces" "Source/Utilities")
target_link_options(OPExample1 PRIVATE "-F${CMAKE_CURRENT_BINARY_DIR}" "-Wl,-rpath,@loader_path/../Frameworks")
target_link_libraries(OPExample1 PRIVATE "-framework OpenPlay" "-framework Carbon" "-framework CoreFoundation")
add_dependencies(OPExample1 OpenPlay)

# Copy OpenPlay framework to all example application bundles for runtime (macOS only)
if(APPLE)
  set(EXAMPLE_APPS MiniNSpApp MiniPlay NSpTest OPDownloadHTTP OPEnumTest OPExample1)
  foreach(APP ${EXAMPLE_APPS})
      add_custom_command(TARGET ${APP} POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:${APP}>/Frameworks"
          COMMAND cp -R "${CMAKE_CURRENT_BINARY_DIR}/OpenPlay.framework" "$<TARGET_BUNDLE_CONTENT_DIR:${APP}>/Frameworks/"
          COMMENT "Embedding OpenPlay.framework in ${APP}"
      )
  endforeach()
endif()

endif() # OPENPLAY_BUILD_EXAMPLES

endif() # NOT WIN32 - end of demo applications

# Build All - Aggregate target that builds all targets like Xcode
if(WIN32)
    add_custom_target(BuildAll ALL
        DEPENDS OpenPlay tcpip
        COMMENT "Building all OpenPlay targets (Windows: library and module only)"
    )
else()
    if(OPENPLAY_BUILD_EXAMPLES)
        add_custom_target(BuildAll ALL
            DEPENDS OpenPlay tcpip MiniNSpApp MiniPlay NSpTest OPDownloadHTTP OPEnumTest OPExample1
            COMMENT "Building all OpenPlay targets (matches Xcode Build All)"
        )
    else()
        add_custom_target(BuildAll ALL
            DEPENDS OpenPlay tcpip
            COMMENT "Building OpenPlay framework and modules only (examples disabled)"
        )
    endif()
endif()
