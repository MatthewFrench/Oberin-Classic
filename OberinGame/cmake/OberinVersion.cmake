# Canonical Oberin version source of truth.
#
# Compatibility versions are integer epochs. Player-facing versioning stays semver.
#
# Manual app-version sync sites that are still hardcoded today:
# - rsrc/OberinClient.json
# - rsrc/OberinServer.json
# Current application plists are generated from cmake/Info.plist.in.

set(OBERIN_APP_VERSION "0.1.25")
set(OBERIN_NETWORK_PROTOCOL_VERSION 2)
set(OBERIN_ACCOUNT_FILE_FORMAT_VERSION 1)
set(OBERIN_CONTENT_COMPATIBILITY_VERSION 1)

# Apply the same release plan in both configure and script-mode packaging.
if(NOT "$ENV{OBERIN_RELEASE_VERSION}" STREQUAL "")
  if(NOT "$ENV{OBERIN_RELEASE_VERSION}" MATCHES "^(0|[1-9][0-9]*)[.](0|[1-9][0-9]*)[.](0|[1-9][0-9]*)$")
    message(FATAL_ERROR "OBERIN_RELEASE_VERSION must be MAJOR.MINOR.PATCH")
  endif()
  set(OBERIN_APP_VERSION "$ENV{OBERIN_RELEASE_VERSION}")
endif()
