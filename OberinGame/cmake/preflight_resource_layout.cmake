if(NOT DEFINED OBERIN_SOURCE_DIR OR OBERIN_SOURCE_DIR STREQUAL "")
  get_filename_component(OBERIN_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

if(NOT DEFINED OBERIN_RESOURCE_SCOPE OR OBERIN_RESOURCE_SCOPE STREQUAL "")
  set(OBERIN_RESOURCE_SCOPE "all")
endif()

string(TOLOWER "${OBERIN_RESOURCE_SCOPE}" oberin_resource_scope_lower)

if(NOT oberin_resource_scope_lower STREQUAL "all"
   AND NOT oberin_resource_scope_lower STREQUAL "client"
   AND NOT oberin_resource_scope_lower STREQUAL "server")
  message(FATAL_ERROR
    "Invalid OBERIN_RESOURCE_SCOPE='${OBERIN_RESOURCE_SCOPE}'. "
    "Expected one of: all, client, server."
  )
endif()

include("${CMAKE_CURRENT_LIST_DIR}/resource_verification.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/resource_manifest.cmake")

if(oberin_resource_scope_lower STREQUAL "all" OR oberin_resource_scope_lower STREQUAL "client")
  oberin_assert_source_paths_exist("client-source-layout" ${OBERIN_CLIENT_SOURCE_REQUIRED_PATHS})
endif()

if(oberin_resource_scope_lower STREQUAL "all" OR oberin_resource_scope_lower STREQUAL "server")
  oberin_assert_source_paths_exist("server-source-layout" ${OBERIN_SERVER_SOURCE_REQUIRED_PATHS})
endif()

message(STATUS "[resource-preflight] Source layout check passed (scope=${oberin_resource_scope_lower})")
