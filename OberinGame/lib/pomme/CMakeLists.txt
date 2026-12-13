cmake_minimum_required(VERSION 3.13)
set(CMAKE_CXX_STANDARD 20)

# Set MSVC runtime library policy before project() call
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
    if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY OR CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "")
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" CACHE STRING "MSVC runtime library")
    endif()
endif()

project(Pomme CXX)

# Treat MSVC and clang-cl consistently when selecting flags.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_SIMULATE_ID MATCHES "MSVC"))
	set(POMME_MSVC_LIKE ON)
else()
	set(POMME_MSVC_LIKE OFF)
endif()

# Use -Og for Debug builds (optimize for debugging experience)
# Provides fast iteration while maintaining good debuggability
# Use -O0 only when deep debugging requires it (set CMAKE_CXX_FLAGS_DEBUG manually)
# Check if -Og is supported (older AppleClang may not support it)
include(CheckCXXCompilerFlag)
if(POMME_MSVC_LIKE)
	set(CMAKE_CXX_FLAGS_DEBUG "/Z7 /Od" CACHE STRING "Debug flags for MSVC-style toolchains" FORCE)
else()
	check_cxx_compiler_flag("-Og" HAS_FLAG_OG)
	if(HAS_FLAG_OG)
	    set(CMAKE_CXX_FLAGS_DEBUG "-g -Og" CACHE STRING "Debug flags with optimization for fast iteration" FORCE)
	else()
	    set(CMAKE_CXX_FLAGS_DEBUG "-g" CACHE STRING "Debug flags" FORCE)
	endif()
endif()

# Option to enable debug symbols for deep debugging of POMME library
option(POMME_DEBUG_SYMBOLS "Enable debug symbols and disable optimization for POMME library debugging" OFF)

# Option to treat compiler warnings as errors for POMME sources
option(POMME_WARNINGS_AS_ERRORS "Treat compile warnings as errors when building POMME" OFF)

# Option to build unit tests for POMME library
option(POMME_BUILD_TESTS "Build Pomme unit tests and benchmarks" OFF)

set(POMME_SRCDIR src)

set(POMME_SOURCES
	${POMME_SRCDIR}/Pomme.cpp
	${POMME_SRCDIR}/Pomme.h
	${POMME_SRCDIR}/PommeDebug.cpp
	${POMME_SRCDIR}/PommeDebug.h
	${POMME_SRCDIR}/PommeEnums.h
	${POMME_SRCDIR}/PommeFiles.h
	${POMME_SRCDIR}/PommeGraphics.h
	${POMME_SRCDIR}/PommeInit.h
	${POMME_SRCDIR}/PommeInput.h
	${POMME_SRCDIR}/PommeSound.h
	${POMME_SRCDIR}/PommeTypes.h
	${POMME_SRCDIR}/PommeVideo.h
	${POMME_SRCDIR}/Files/Files.cpp
	${POMME_SRCDIR}/Files/HostVolume.cpp
	${POMME_SRCDIR}/Files/HostVolume.h
	${POMME_SRCDIR}/Files/Resources.cpp
	${POMME_SRCDIR}/Files/Volume.h
	${POMME_SRCDIR}/Memory/Memory.cpp
	${POMME_SRCDIR}/Text/TextUtilities.cpp
	${POMME_SRCDIR}/Time/TimeManager.cpp
	${POMME_SRCDIR}/Utilities/bigendianstreams.cpp
	${POMME_SRCDIR}/Utilities/bigendianstreams.h
	${POMME_SRCDIR}/Utilities/FixedPool.h
	${POMME_SRCDIR}/Utilities/GrowablePool.h
	${POMME_SRCDIR}/Utilities/IEEEExtended.cpp
	${POMME_SRCDIR}/Utilities/IEEEExtended.h
	${POMME_SRCDIR}/Utilities/memstream.cpp
	${POMME_SRCDIR}/Utilities/memstream.h
	${POMME_SRCDIR}/Utilities/StringUtils.cpp
	${POMME_SRCDIR}/Utilities/StringUtils.h
	${POMME_SRCDIR}/Utilities/structpack.cpp
	${POMME_SRCDIR}/Utilities/structpack.h
	$<$<BOOL:${WIN32}>:${POMME_SRCDIR}/Platform/Windows/PommeWindows.cpp>
	$<$<BOOL:${WIN32}>:${POMME_SRCDIR}/Platform/Windows/PommeWindows.h>
)

if (NOT(POMME_NO_SOUND_FORMATS))
	list(APPEND POMME_SOURCES
		${POMME_SRCDIR}/SoundFormats/AIFF.cpp
		${POMME_SRCDIR}/SoundFormats/IMA4.cpp
		${POMME_SRCDIR}/SoundFormats/MACE.cpp
		${POMME_SRCDIR}/SoundFormats/Midi.cpp
		${POMME_SRCDIR}/SoundFormats/SoundFormats.cpp
		${POMME_SRCDIR}/SoundFormats/xlaw.cpp
	)
else()
	add_compile_definitions(POMME_NO_SOUND_FORMATS)
endif()

if (NOT(POMME_NO_MP3))
	list(APPEND POMME_SOURCES ${POMME_SRCDIR}/SoundFormats/mp3.cpp)
else()
	add_compile_definitions(POMME_NO_MP3)
endif()

if (NOT(POMME_NO_SOUND_MIXER))
	list(APPEND POMME_SOURCES
		${POMME_SRCDIR}/SoundMixer/ChannelImpl.cpp
		${POMME_SRCDIR}/SoundMixer/ChannelImpl.h
		${POMME_SRCDIR}/SoundMixer/cmixer.cpp
		${POMME_SRCDIR}/SoundMixer/cmixer.h
		${POMME_SRCDIR}/SoundMixer/SoundManager.cpp
	)
else()
	add_compile_definitions(POMME_NO_SOUND_MIXER)
endif()

if (NOT(POMME_NO_GRAPHICS))
	list(APPEND POMME_SOURCES
		${POMME_SRCDIR}/Graphics/ARGBPixmap.cpp
		${POMME_SRCDIR}/Graphics/Color.cpp
		${POMME_SRCDIR}/Graphics/ColorManager.cpp
		${POMME_SRCDIR}/Graphics/Graphics.cpp
		${POMME_SRCDIR}/Graphics/Icons.cpp
		${POMME_SRCDIR}/Graphics/PICT.cpp
		${POMME_SRCDIR}/Graphics/SysFont.h
		${POMME_SRCDIR}/Graphics/SystemPalettes.cpp
	)
else()
	add_compile_definitions(POMME_NO_GRAPHICS)
endif()

if (NOT(POMME_NO_INPUT))
	list(APPEND POMME_SOURCES
		${POMME_SRCDIR}/Input/SDLInput.cpp
	)
else()
	add_compile_definitions(POMME_NO_INPUT)
endif()

if (NOT(POMME_NO_VIDEO))
	list(APPEND POMME_SOURCES
		${POMME_SRCDIR}/Video/Cinepak.cpp
		${POMME_SRCDIR}/Video/Cinepak.h
		${POMME_SRCDIR}/Video/moov.cpp
	)
else()
	add_compile_definitions(POMME_NO_VIDEO)
endif()

if (NOT(POMME_NO_QD3D))
	list(APPEND POMME_SOURCES
			${POMME_SRCDIR}/QD3D/3DMFInternal.h
			${POMME_SRCDIR}/QD3D/3DMFParser.cpp
			${POMME_SRCDIR}/QD3D/QD3D.cpp
			${POMME_SRCDIR}/QD3D/QD3D.h
			${POMME_SRCDIR}/QD3D/QD3DMath.cpp
			${POMME_SRCDIR}/QD3D/QD3DMath.h
			)
else()
	add_compile_definitions(POMME_NO_QD3D)
endif()

add_library(${PROJECT_NAME} ${POMME_SOURCES})

# Input and SoundManager require SDL3.
# Linking with SDL3 will also expose its include directory to us.
# Test builds also need SDL3 for stb_image functionality.
if (NOT POMME_NO_INPUT OR NOT POMME_NO_SOUND_MIXER OR POMME_BUILD_TESTS)
	find_package(SDL3 REQUIRED)
	target_link_libraries(${PROJECT_NAME} PUBLIC SDL3::SDL3)
endif()

# TIFF support for QuickTime TIFF decompression in PICT files
# Prefer explicit TIFF vars from parent build when provided (avoids FindTIFF config warnings).
if (TIFF_INCLUDE_DIR AND TIFF_LIBRARY)
	message(STATUS "POMME: Adding TIFF support for QuickTime decompression (legacy vars)")
	target_include_directories(${PROJECT_NAME} PRIVATE ${TIFF_INCLUDE_DIR})
	target_link_libraries(${PROJECT_NAME} PRIVATE ${TIFF_LIBRARY})
	target_compile_definitions(${PROJECT_NAME} PRIVATE POMME_ENABLE_TIFF)
else()
	find_package(TIFF QUIET)
	if (TIFF_FOUND)
		message(STATUS "POMME: Adding TIFF support for QuickTime decompression (find_package)")
		target_link_libraries(${PROJECT_NAME} PRIVATE TIFF::TIFF)
		target_compile_definitions(${PROJECT_NAME} PRIVATE POMME_ENABLE_TIFF)
	else()
		message(STATUS "POMME: TIFF not found, QuickTime TIFF support disabled")
	endif()
endif()



add_compile_definitions("$<$<CONFIG:DEBUG>:_DEBUG>")

target_include_directories(${PROJECT_NAME} PUBLIC ${POMME_SRCDIR})

if (NOT POMME_NO_QD3D)
	target_include_directories(${PROJECT_NAME} PUBLIC ${POMME_SRCDIR}/QD3D)
endif()

if(POMME_MSVC_LIKE)
	# By default, MSVC may add /EHsc to CMAKE_CXX_FLAGS, which we don't want (we use /EHs below)
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})

	# By default, MSVC may add /W3 to CMAKE_CXX_FLAGS, which we don't want (we use /W4 below)
	# Note that this is not required with "cmake_minimum_required(VERSION 3.15)" or later
	string(REPLACE "/W3" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})

	# On Win32, we need NOGDI and NOUSER to be able to define some Mac functions
	# whose names are otherwise taken by Windows APIs.
	target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOGDI NOUSER NOMINMAX)

	target_compile_options(${PROJECT_NAME} PRIVATE
		/EHs	# synchronous exceptions; also, extern "C" functions may throw exceptions
		/W4
		/wd4068 # ignore unrecognized pragmas
		/wd4201 # nonstandard extension (nameless struct)
		/wd4244 # conversion from double to float
		/wd4458 # declaration of variable hides class member
		/MP		# multiprocessor compilation
	)
else()
	target_compile_options(${PROJECT_NAME} PRIVATE
		-fexceptions
		-Wall
		-Wextra
		-Wshadow
		-Wno-multichar
		-Wno-unknown-pragmas
	)
	
	# -Wstrict-aliasing=2 only supported on GCC, not Clang/AppleClang
	if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		target_compile_options(${PROJECT_NAME} PRIVATE -Wstrict-aliasing=2)
	endif()
	
	# Conditionally add debug symbols based on POMME_DEBUG_SYMBOLS option
	if(POMME_DEBUG_SYMBOLS)
		# Don't override CMAKE_CXX_FLAGS_DEBUG - it already has -g -Og
		# Just ensure debug symbols are present
		target_compile_options(${PROJECT_NAME} PRIVATE -g)
		message(STATUS "POMME: Debug symbols enabled (using CMAKE_CXX_FLAGS_DEBUG: -g -Og)")
	endif()
endif()

if(POMME_WARNINGS_AS_ERRORS)
	if(POMME_MSVC_LIKE)
		target_compile_options(${PROJECT_NAME} PRIVATE /WX)
	else()
		target_compile_options(${PROJECT_NAME} PRIVATE -Werror)
	endif()
	message(STATUS "POMME: compile warnings are treated as errors")
endif()

# Test framework integration
if(POMME_BUILD_TESTS)
	# Enable comprehensive testing with full Pomme functionality
	message(STATUS "POMME: Comprehensive testing enabled with full functionality")
	
	# Define testing flag to expose internal functions for direct unit testing
	add_compile_definitions(POMME_ENABLE_TESTING)
	
	# Enable testing for this project
	enable_testing()
	
	# Fetch Catch2 using CMake FetchContent (modern best practice)
	include(FetchContent)
	FetchContent_Declare(
		Catch2
		GIT_REPOSITORY https://github.com/catchorg/Catch2.git
		GIT_TAG        v3.5.1  # Use stable version
		GIT_SHALLOW    TRUE
	)
	FetchContent_MakeAvailable(Catch2)
	
	# Add tests subdirectory
	add_subdirectory(tests)
	
	message(STATUS "POMME: Unit tests enabled - use 'cmake --build . --target test' to run")
endif()
