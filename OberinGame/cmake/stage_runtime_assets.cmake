if(NOT DEFINED OBERIN_STAGE_KIND OR "${OBERIN_STAGE_KIND}" STREQUAL "")
  message(FATAL_ERROR "stage_runtime_assets.cmake requires -DOBERIN_STAGE_KIND=<graphics|sounds>")
endif()
if(NOT DEFINED OBERIN_STAGE_SOURCE_DIR OR "${OBERIN_STAGE_SOURCE_DIR}" STREQUAL "")
  message(FATAL_ERROR "stage_runtime_assets.cmake requires -DOBERIN_STAGE_SOURCE_DIR=<path>")
endif()
if(NOT DEFINED OBERIN_STAGE_DEST_DIR OR "${OBERIN_STAGE_DEST_DIR}" STREQUAL "")
  message(FATAL_ERROR "stage_runtime_assets.cmake requires -DOBERIN_STAGE_DEST_DIR=<path>")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/runtime_asset_filtering.cmake")

oberin_stage_runtime_assets(
  "${OBERIN_STAGE_KIND}"
  "${OBERIN_STAGE_SOURCE_DIR}"
  "${OBERIN_STAGE_DEST_DIR}"
)
