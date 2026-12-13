include_guard(GLOBAL)

if(DEFINED OBERIN_SOURCE_DIR AND NOT OBERIN_SOURCE_DIR STREQUAL "")
  set(_oberin_source_root "${OBERIN_SOURCE_DIR}")
elseif(DEFINED CMAKE_SOURCE_DIR AND NOT CMAKE_SOURCE_DIR STREQUAL "")
  set(_oberin_source_root "${CMAKE_SOURCE_DIR}")
else()
  get_filename_component(_oberin_source_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

set(OBERIN_COMMON_SOURCE_PATHS
  "${_oberin_source_root}/assets/Healthbar Settings.txt"
  "${_oberin_source_root}/assets/Oberin Graphics"
  "${_oberin_source_root}/assets/Oberin Graphics/General.pxt"
  "${_oberin_source_root}/assets/Oberin Graphics/Emblems.pxt"
  "${_oberin_source_root}/assets/Oberin World"
  "${_oberin_source_root}/assets/Oberin Logs"
  "${_oberin_source_root}/assets/fonts"
)

set(OBERIN_CLIENT_AUDIO_SOURCE_PATHS
  "${_oberin_source_root}/assets/Oberin Sounds"
  "${_oberin_source_root}/assets/Oberin Sounds/Sounds.sds"
)

set(OBERIN_CLIENT_SOURCE_REQUIRED_PATHS
  ${OBERIN_COMMON_SOURCE_PATHS}
  ${OBERIN_CLIENT_AUDIO_SOURCE_PATHS}
  "${_oberin_source_root}/rsrc/OberinClient.rsrc"
  "${_oberin_source_root}/rsrc/OberinClient.rsrc.rsrc"
)

set(OBERIN_CLIENT_RUNTIME_REQUIRED_FILES
  "Healthbar Settings.txt"
  "OberinClient.rsrc"
  "OberinClient.rsrc.rsrc"
  "Oberin World"
  "Oberin Graphics/General.pxt"
  "Oberin Graphics/Emblems.pxt"
  "Oberin Sounds/Sounds.sds"
)

set(OBERIN_CLIENT_RUNTIME_REQUIRED_DIRS
  "Oberin Graphics"
  "Oberin Sounds"
  "Oberin Logs"
  "fonts"
)

# Accounts is created empty by runtime staging, never supplied as source data.
set(OBERIN_SERVER_SOURCE_SETTINGS_PATHS
  "${_oberin_source_root}/serversettings/Chests Settings"
  "${_oberin_source_root}/serversettings/Creature Settings"
  "${_oberin_source_root}/serversettings/Custom Trade Settings"
  "${_oberin_source_root}/serversettings/Item Settings"
  "${_oberin_source_root}/serversettings/Lighting Areas"
  "${_oberin_source_root}/serversettings/Login Message"
  "${_oberin_source_root}/serversettings/NPC Settings"
  "${_oberin_source_root}/serversettings/Oberin Halls"
  "${_oberin_source_root}/serversettings/Oberin Signs"
  "${_oberin_source_root}/serversettings/Server Settings"
  "${_oberin_source_root}/serversettings/Weapon Settings"
)

set(OBERIN_SERVER_SOURCE_REQUIRED_PATHS
  ${OBERIN_SERVER_SOURCE_SETTINGS_PATHS}
  ${OBERIN_COMMON_SOURCE_PATHS}
  "${_oberin_source_root}/rsrc/OberinServer.rsrc"
  "${_oberin_source_root}/rsrc/OberinServer.rsrc.rsrc"
)

set(OBERIN_SERVER_RUNTIME_REQUIRED_FILES
  "Chests Settings"
  "Custom Trade Settings"
  "Item Settings"
  "Lighting Areas"
  "Login Message"
  "NPC Settings"
  "Oberin Config/Server Runtime Config.json"
  "Server Settings"
  "Weapon Settings"
  "Oberin World"
  "Healthbar Settings.txt"
  "OberinServer.rsrc"
  "OberinServer.rsrc.rsrc"
  "Oberin Graphics/General.pxt"
)

set(OBERIN_SERVER_RUNTIME_REQUIRED_DIRS
  "Accounts"
  "Creature Settings"
  "Oberin Halls"
  "Oberin Signs"
  "Oberin Logs"
  "Oberin Config"
  "Oberin Graphics"
  "fonts"
  "AKA IP"
  "AKA Mac"
  "CC Logs"
  "GM Logs"
  "Oberin Containers"
)

set(OBERIN_OPENPLAY_BUNDLE_REQUIRED_FILES
  "Frameworks/OpenPlay.framework/OpenPlay"
  "Frameworks/OpenPlay.framework/Resources/modules/tcpip.so.bundle/Contents/MacOS/tcpip.so"
  "PlugIns/tcpip.so.bundle/Contents/MacOS/tcpip.so"
)

set(OBERIN_OPENPLAY_BUNDLE_REQUIRED_DIRS
  "Frameworks/OpenPlay.framework"
  "Frameworks/OpenPlay.framework/Resources/modules/tcpip.so.bundle"
  "PlugIns/tcpip.so.bundle"
)

set(OBERIN_OPENPLAY_POSIX_MODULE_REQUIRED_FILES
  "libOpenPlay.so"
  "libtcpip.so"
)
