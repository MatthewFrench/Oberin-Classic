# Stage distributable game settings, never an operator's accounts or audit logs.
cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED SOURCE_DIR OR NOT DEFINED DEST_DIR)
  message(FATAL_ERROR "stage_server_seed requires SOURCE_DIR and DEST_DIR")
endif()

set(seed_entries
  "Chests Settings" "Creature Settings" "Custom Trade Settings" "Item Settings"
  "Lighting Areas" "Login Message" "NPC Settings" "Oberin Config"
  "Oberin Halls" "Oberin Containers" "Oberin Signs" "Server Settings" "Weapon Settings")
file(MAKE_DIRECTORY "${DEST_DIR}" "${DEST_DIR}/Accounts")
foreach(entry IN LISTS seed_entries)
  if(NOT EXISTS "${SOURCE_DIR}/${entry}")
    message(FATAL_ERROR "Missing required server seed: ${SOURCE_DIR}/${entry}")
  endif()
  file(COPY "${SOURCE_DIR}/${entry}" DESTINATION "${DEST_DIR}")
endforeach()
