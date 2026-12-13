# Stage the native package license and notice inventory.
# Usage: cmake -DGAME_DIR=<OberinGame> -DBUILD_DIR=<configured build>
#              -DDEST_DIR=<package>/Legal -P stage_package_notices.cmake
cmake_minimum_required(VERSION 3.25)

foreach(_arg GAME_DIR BUILD_DIR DEST_DIR)
  if(NOT DEFINED ${_arg} OR "${${_arg}}" STREQUAL "")
    message(FATAL_ERROR "Notice staging requires -D${_arg}=<directory>")
  endif()
  get_filename_component(${_arg} "${${_arg}}" ABSOLUTE)
endforeach()
get_filename_component(_repository "${GAME_DIR}" DIRECTORY)
if(NOT EXISTS "${BUILD_DIR}/CMakeCache.txt")
  message(FATAL_ERROR "Notice staging needs the configured native build: ${BUILD_DIR}/CMakeCache.txt")
endif()

# Read data, never execute the build cache. Resolve the same source layout as
# the build, including the supported shared dependency-cache settings.
load_cache("${BUILD_DIR}" READ_WITH_PREFIX _notice_cache_
  OBERIN_EXTERNAL_CACHE_ROOT OBERIN_EXTERNAL_THIRDPARTY_ROOT
  OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT OBERIN_EXTERNAL_LOCAL_ROOT
  nlohmann_json_SOURCE_DIR VCPKG_TARGET_TRIPLET CURL_DIR CURL_INCLUDE_DIR)
foreach(_setting OBERIN_EXTERNAL_CACHE_ROOT OBERIN_EXTERNAL_THIRDPARTY_ROOT
    OBERIN_EXTERNAL_THIRDPARTY_SOURCE_ROOT OBERIN_EXTERNAL_LOCAL_ROOT)
  set(${_setting} "${_notice_cache_${_setting}}")
endforeach()
set(CMAKE_BINARY_DIR "${BUILD_DIR}")
include("${GAME_DIR}/cmake/oberin_external_cache_paths.cmake")
foreach(_dependency sdl3 sdl3_ttf freetype tiff)
  oberin_external_source_dir(_source_${_dependency} thirdparty
    "${_dependency}" "${_dependency}")
endforeach()
set(_source_json "${_notice_cache_nlohmann_json_SOURCE_DIR}")
if("${_source_json}" STREQUAL "")
  message(FATAL_ERROR "nlohmann_json_SOURCE_DIR is absent from the native build cache; configure/build the applications before packaging")
endif()

function(_require_notice source)
  if(NOT EXISTS "${source}" OR IS_DIRECTORY "${source}")
    message(FATAL_ERROR
      "Required package notice is missing: ${source}\n"
      "Restore the matching vendor/build source notice and rebuild as needed; do not distribute an incomplete notice bundle.")
  endif()
endfunction()

function(_copy_notice source relative)
  _require_notice("${source}")
  get_filename_component(_parent "${DEST_DIR}/${relative}" DIRECTORY)
  file(MAKE_DIRECTORY "${_parent}")
  file(COPY_FILE "${source}" "${DEST_DIR}/${relative}" ONLY_IF_DIFFERENT)
endfunction()

# Some upstream single-file libraries embed their entire notice in a comment.
# Preserve that comment verbatim without putting source code into the package.
function(_copy_notice_comment source marker relative)
  _require_notice("${source}")
  file(READ "${source}" _text)
  string(FIND "${_text}" "${marker}" _marker)
  if(_marker LESS 0)
    message(FATAL_ERROR "Expected notice marker '${marker}' is missing in ${source}; review the updated dependency")
  endif()
  string(SUBSTRING "${_text}" 0 ${_marker} _prefix)
  string(FIND "${_prefix}" "/*" _begin REVERSE)
  if(_begin LESS 0)
    message(FATAL_ERROR "Expected notice comment opening is missing in ${source}")
  endif()
  string(SUBSTRING "${_text}" ${_begin} -1 _tail)
  string(FIND "${_tail}" "*/" _end)
  math(EXPR _marker_in_comment "${_marker} - ${_begin}")
  if(_end LESS _marker_in_comment)
    message(FATAL_ERROR "Expected notice comment ending is missing in ${source}")
  endif()
  math(EXPR _length "${_end} + 2")
  string(SUBSTRING "${_tail}" 0 ${_length} _notice)
  get_filename_component(_parent "${DEST_DIR}/${relative}" DIRECTORY)
  file(MAKE_DIRECTORY "${_parent}")
  file(WRITE "${DEST_DIR}/${relative}" "${_notice}\n")
endfunction()

foreach(_file LICENSE ASSETS_LICENSE.md TRADEMARKS.md)
  _copy_notice("${_repository}/${_file}" "${_file}")
endforeach()
_copy_notice("${GAME_DIR}/cmake/package_notices/README.txt" "README.txt")
_copy_notice("${GAME_DIR}/lib/pomme/LICENSE.md" "ThirdParty/Pomme/LICENSE.md")
_copy_notice("${GAME_DIR}/cmake/package_notices/LGPL-2.1.txt" "ThirdParty/Pomme/LGPL-2.1.txt")
_copy_notice("${GAME_DIR}/lib/openplay/MODIFICATIONS.md" "ThirdParty/OpenPlay/MODIFICATIONS.md")
_copy_notice("${GAME_DIR}/lib/openplay/Documentation/APPLE_LICENSE.txt" "ThirdParty/OpenPlay/APPLE_LICENSE.txt")
_copy_notice_comment("${GAME_DIR}/lib/openplay/Source/OpenPlayLib/Common/openplay.cpp"
  "@APPLE_LICENSE_HEADER_START@" "ThirdParty/OpenPlay/openplay-source-notice.txt")
_copy_notice("${GAME_DIR}/lib/imgui/LICENSE.txt" "ThirdParty/DearImGui/LICENSE.txt")
_copy_notice("${GAME_DIR}/lib/argon2/LICENSE" "ThirdParty/Argon2/LICENSE")
_copy_notice_comment("${GAME_DIR}/lib/pomme/src/SoundFormats/minimp3.h"
  "To the extent possible under law" "ThirdParty/Pomme/minimp3-notice.txt")
foreach(_file stb_image.h stb_image_write.h)
  _copy_notice_comment("${GAME_DIR}/lib/${_file}"
    "This software is available under 2 licenses" "ThirdParty/stb/${_file}-notice.txt")
endforeach()
foreach(_file imstb_rectpack.h imstb_textedit.h imstb_truetype.h)
  _copy_notice_comment("${GAME_DIR}/lib/imgui/${_file}"
    "This software is available under 2 licenses" "ThirdParty/DearImGui/${_file}-notice.txt")
endforeach()
_copy_notice_comment("${GAME_DIR}/src/md5.h"
  "Copyright (C) 1990, RSA Data Security" "ThirdParty/RSA-MD5/NOTICE.txt")
_copy_notice("${GAME_DIR}/assets/fonts/README.md" "ThirdParty/Fonts/README.md")
foreach(_file DancingScript/OFL.txt FiraMono/OFL.txt Tangerine/OFL.txt
    NotoSansJP/OFL.txt NotoSansJP/COPYRIGHT.txt NotoSansJP-Variable/OFL.txt
    TeXGyreChorus/GUST-FONT-LICENSE.txt TeXGyreChorus/LPPL-1.3c.txt
    TeXGyreChorus/README-TeX-Gyre-Chorus.txt
    TeXGyreChorus/MANIFEST-TeX-Gyre-Chorus.txt BlackChancery/NOTICE.txt)
  _copy_notice("${GAME_DIR}/assets/fonts/licenses/${_file}"
    "ThirdParty/Fonts/licenses/${_file}")
endforeach()

_copy_notice("${_source_sdl3}/LICENSE.txt" "ThirdParty/SDL3/LICENSE.txt")
foreach(_file LICENSE.txt LICENSE-bsd.txt LICENSE-gpl3.txt LICENSE-orig.txt)
  _copy_notice("${_source_sdl3}/src/hidapi/${_file}" "ThirdParty/SDL3/hidapi/${_file}")
endforeach()
_copy_notice("${_source_sdl3}/src/video/yuv2rgb/LICENSE" "ThirdParty/SDL3/yuv2rgb/LICENSE")
_copy_notice("${_source_sdl3_ttf}/LICENSE.txt" "ThirdParty/SDL3_ttf/LICENSE.txt")
_copy_notice("${_source_tiff}/LICENSE.md" "ThirdParty/TIFF/LICENSE.md")
_copy_notice("${_source_json}/LICENSE.MIT" "ThirdParty/nlohmann-json/LICENSE.MIT")
# The Windows CI triplet embeds curl in the applications. Resolve its notice
# from the same installation selected by FindCURL, including module-mode builds.
if(_notice_cache_VCPKG_TARGET_TRIPLET MATCHES "-windows-static(-|$)")
  if(_notice_cache_CURL_DIR AND NOT _notice_cache_CURL_DIR MATCHES "-NOTFOUND$")
    set(_curl_notice "${_notice_cache_CURL_DIR}/copyright")
  elseif(_notice_cache_CURL_INCLUDE_DIR AND NOT _notice_cache_CURL_INCLUDE_DIR MATCHES "-NOTFOUND$")
    get_filename_component(_curl_prefix "${_notice_cache_CURL_INCLUDE_DIR}" DIRECTORY)
    set(_curl_notice "${_curl_prefix}/share/curl/copyright")
  else()
    message(FATAL_ERROR "Static Windows curl notice requires CURL_DIR or CURL_INCLUDE_DIR from the configured build")
  endif()
  _copy_notice("${_curl_notice}" "ThirdParty/curl/copyright")
endif()
foreach(_file LICENSE.TXT docs/FTL.TXT docs/GPLv2.TXT subprojects/dlg/LICENSE
    src/bdf/README src/pcf/README)
  _copy_notice("${_source_freetype}/${_file}" "ThirdParty/FreeType/${_file}")
endforeach()
_copy_notice_comment("${_source_freetype}/src/gzip/zlib.h"
  "Copyright (C) 1995" "ThirdParty/FreeType/zlib-notice.txt")
_copy_notice_comment("${_source_freetype}/src/base/fthash.c"
  "Copyright 2000" "ThirdParty/FreeType/fthash-notice.txt")
foreach(_file ft-hb-ft.c ft-hb-decls.h ft-hb-types.h hb-script-list.h)
  _copy_notice_comment("${_source_freetype}/src/autofit/${_file}"
    "Copyright" "ThirdParty/FreeType/${_file}-notice.txt")
endforeach()
message(STATUS "Staged native package notices in ${DEST_DIR}; see README.txt for the notice inventory")
