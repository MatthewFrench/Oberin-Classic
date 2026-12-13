#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat <<'EOF'
Usage:
  package_platform_bundle.sh \
    --platform <macos|linux|windows> \
    --variant <debug|release> \
    --game-dir <path> \
    --out-root <path> \
    --arch <value> \
    --client-runtime-src <path> \
    --server-runtime-src <path> \
    [--client-openplay-src <path>] \
    [--server-openplay-src <path>] \
    [--copy-windows-debug-symbols] \
    [--setfile-cmd <path>]

Description:
  Stages one platform runtime bundle tree under:
    <out-root>/<platform>-<arch>/

  Includes Oberin app/folder/file icon metadata where supported.
EOF
}

copy_required() {
  local src="$1"
  local dst="$2"
  [ -e "$src" ] || {
    echo "Missing expected artifact: $src" >&2
    exit 1
  }
  mkdir -p "$(dirname "$dst")"
  cp -R "$src" "$dst"
}

copy_dir_contents_required() {
  local src="$1"
  local dst="$2"
  [ -d "$src" ] || {
    echo "Missing expected directory: $src" >&2
    exit 1
  }
  mkdir -p "$dst"
  cp -R "$src"/. "$dst"
}

copy_optional() {
  local src="$1"
  local dst="$2"
  if [ -e "$src" ]; then
    mkdir -p "$(dirname "$dst")"
    cp -R "$src" "$dst"
  fi
}

stage_filtered_runtime_assets() {
  local stage_kind="$1"
  local src="$2"
  local dst="$3"
  local cmake_bin_local="${OBERIN_CMAKE_BIN:-$(command -v cmake)}"

  [ -n "$cmake_bin_local" ] || {
    echo "cmake is required to stage filtered runtime assets" >&2
    exit 1
  }

  "$cmake_bin_local" \
    "-DOBERIN_STAGE_KIND=$stage_kind" \
    "-DOBERIN_STAGE_SOURCE_DIR=$src" \
    "-DOBERIN_STAGE_DEST_DIR=$dst" \
    -P "$game_dir/cmake/stage_runtime_assets.cmake"
}

copy_runtime_binary_with_bundle_fallback() {
  local runtime_src="$1"
  local runtime_dst="$2"
  local src_binary_name="$3"
  local staged_binary_name="$4"
  local app_bundle_name="${src_binary_name}.app"
  local bundle_binary="$runtime_src/$app_bundle_name/Contents/MacOS/$src_binary_name"

  if [ -e "$runtime_src/$src_binary_name" ]; then
    copy_required "$runtime_src/$src_binary_name" "$runtime_dst/$staged_binary_name"
    return
  fi

  if [ -e "$bundle_binary" ]; then
    copy_required "$bundle_binary" "$runtime_dst/$staged_binary_name"
    return
  fi

  echo "Missing expected artifact: $runtime_src/$src_binary_name" >&2
  if [ -d "$runtime_src/$app_bundle_name" ]; then
    echo "Bundle fallback was present but missing executable: $bundle_binary" >&2
  fi
  exit 1
}

copy_openplay_linux_module_with_fallback() {
  local openplay_src="$1"
  local runtime_dst="$2"
  local staged_name="$3"
  local flat_name="$4"
  local bundle_fallback="$5"
  local resolved_src=""

  if [ -e "$openplay_src/$flat_name" ]; then
    resolved_src="$openplay_src/$flat_name"
  elif [ -e "$openplay_src/OpenPlay Modules/$flat_name" ]; then
    resolved_src="$openplay_src/OpenPlay Modules/$flat_name"
  elif [ -e "$openplay_src/$bundle_fallback" ]; then
    resolved_src="$openplay_src/$bundle_fallback"
  else
    echo "Missing expected artifact: $openplay_src/$flat_name" >&2
    if [ -e "$openplay_src" ]; then
      echo "Bundle fallback was also missing: $openplay_src/$bundle_fallback" >&2
    fi
    exit 1
  fi

  mkdir -p "$runtime_dst/OpenPlay Modules"
  rm -f "$runtime_dst/OpenPlay Modules/$staged_name"
  cp -L "$resolved_src" "$runtime_dst/OpenPlay Modules/$staged_name"
}

resolve_windows_openplay_file() {
  local openplay_src="$1"
  local flat_name="$2"

  if [ -e "$openplay_src/$flat_name" ]; then
    printf '%s\n' "$openplay_src/$flat_name"
    return 0
  fi

  if [ -e "$openplay_src/OpenPlay Modules/$flat_name" ]; then
    printf '%s\n' "$openplay_src/OpenPlay Modules/$flat_name"
    return 0
  fi

  echo "Missing expected artifact: $openplay_src/$flat_name" >&2
  exit 1
}

stage_client_runtime() {
  local runtime_src="$1"
  local runtime_dst="$2"
  local src_binary_name="$3"
  local staged_binary_name="$4"

  rm -rf "$runtime_dst"
  copy_runtime_binary_with_bundle_fallback "$runtime_src" "$runtime_dst" "$src_binary_name" "$staged_binary_name"
  copy_required "$game_dir/assets/Healthbar Settings.txt" "$runtime_dst/Healthbar Settings.txt"
  stage_filtered_runtime_assets "graphics" "$game_dir/assets/Oberin Graphics" "$runtime_dst/Oberin Graphics"
  stage_filtered_runtime_assets "sounds" "$game_dir/assets/Oberin Sounds" "$runtime_dst/Oberin Sounds"
  copy_required "$game_dir/assets/Oberin World" "$runtime_dst/Oberin World"
  copy_required "$game_dir/assets/fonts" "$runtime_dst/fonts"
  copy_required "$game_dir/rsrc/OberinClient.rsrc" "$runtime_dst/OberinClient.rsrc"
  copy_required "$game_dir/rsrc/OberinClient.rsrc.rsrc" "$runtime_dst/OberinClient.rsrc.rsrc"
  mkdir -p "$runtime_dst/Oberin Logs"
}

stage_server_runtime() {
  local runtime_src="$1"
  local runtime_dst="$2"
  local src_binary_name="$3"
  local staged_binary_name="$4"

  rm -rf "$runtime_dst"
  copy_runtime_binary_with_bundle_fallback "$runtime_src" "$runtime_dst" "$src_binary_name" "$staged_binary_name"
  "${OBERIN_CMAKE_BIN:-cmake}" "-DSOURCE_DIR=$game_dir/serversettings" "-DDEST_DIR=$runtime_dst" -P "$game_dir/cmake/stage_server_seed.cmake"
  copy_required "$game_dir/assets/Healthbar Settings.txt" "$runtime_dst/Healthbar Settings.txt"
  stage_filtered_runtime_assets "graphics" "$game_dir/assets/Oberin Graphics" "$runtime_dst/Oberin Graphics"
  copy_required "$game_dir/assets/Oberin World" "$runtime_dst/Oberin World"
  copy_required "$game_dir/assets/fonts" "$runtime_dst/fonts"
  copy_required "$game_dir/rsrc/OberinServer.rsrc" "$runtime_dst/OberinServer.rsrc"
  copy_required "$game_dir/rsrc/OberinServer.rsrc.rsrc" "$runtime_dst/OberinServer.rsrc.rsrc"
  mkdir -p \
    "$runtime_dst/Oberin Logs" \
    "$runtime_dst/AKA IP" \
    "$runtime_dst/AKA Mac" \
    "$runtime_dst/CC Logs" \
    "$runtime_dst/GM Logs" \
    "$runtime_dst/Oberin Containers"
}

stage_macos_app_bundle() {
  local runtime_src="$1"
  local runtime_dst="$2"
  local app_bundle_name="$3"

  mkdir -p "$runtime_dst"
  rm -rf "$runtime_dst/$app_bundle_name"
  copy_required "$runtime_src/$app_bundle_name" "$runtime_dst/$app_bundle_name"
}

assert_macos_client_bundle_layout() {
  local app_bundle="$1"
  local resources_root="$app_bundle/Contents/Resources"
  local required_entries=(
    "Healthbar Settings.txt"
    "Oberin Graphics"
    "Oberin Sounds"
    "Oberin World"
    "Oberin Logs"
    "fonts"
    "OberinClient.rsrc"
    "OberinClient.rsrc.rsrc"
  )

  [ -d "$app_bundle" ] || {
    echo "Missing expected macOS app bundle: $app_bundle" >&2
    exit 1
  }

  for entry in "${required_entries[@]}"; do
    [ -e "$resources_root/$entry" ] || {
      echo "Missing expected client bundle resource: $resources_root/$entry" >&2
      exit 1
    }
  done
}

assert_macos_server_bundle_layout() {
  local app_bundle="$1"
  local resources_root="$app_bundle/Contents/Resources"
  local required_entries=(
    "Accounts"
    "Chests Settings"
    "Creature Settings"
    "Custom Trade Settings"
    "Item Settings"
    "Lighting Areas"
    "Login Message"
    "NPC Settings"
    "Oberin Config/Server Runtime Config.json"
    "Oberin Halls"
    "Oberin Signs"
    "Server Settings"
    "Weapon Settings"
    "Healthbar Settings.txt"
    "Oberin Graphics"
    "Oberin World"
    "Oberin Logs"
    "fonts"
    "OberinServer.rsrc"
    "OberinServer.rsrc.rsrc"
    "AKA IP"
    "AKA Mac"
    "CC Logs"
    "GM Logs"
    "Oberin Containers"
  )

  [ -d "$app_bundle" ] || {
    echo "Missing expected macOS app bundle: $app_bundle" >&2
    exit 1
  }

  for entry in "${required_entries[@]}"; do
    [ -e "$resources_root/$entry" ] || {
      echo "Missing expected server bundle resource: $resources_root/$entry" >&2
      exit 1
    }
  done
}

copy_linux_openplay_modules() {
  local openplay_src="$1"
  local runtime_dst="$2"
  copy_openplay_linux_module_with_fallback \
    "$openplay_src" \
    "$runtime_dst" \
    "libOpenPlay.so" \
    "libOpenPlay.so" \
    "OpenPlay.framework/OpenPlay"
  copy_openplay_linux_module_with_fallback \
    "$openplay_src" \
    "$runtime_dst" \
    "libtcpip.so" \
    "libtcpip.so" \
    "tcpip.so.bundle/Contents/MacOS/tcpip.so"
}

resolve_linux_sdl3_runtime_lib_dir() {
  local runtime_src="$1"
  local sdl_variant_dir="$2"
  local build_root
  local family_root_candidate=""
  local external_root_candidate=""
  local legacy_root_candidate=""

  if [ -n "${OBERIN_EXTERNAL_THIRDPARTY_ROOT:-}" ]; then
    family_root_candidate="${OBERIN_EXTERNAL_THIRDPARTY_ROOT}/families/sdl3/install/${sdl_variant_dir}/lib"
    if [ -d "$family_root_candidate" ]; then
      printf '%s\n' "$family_root_candidate"
      return 0
    fi

    external_root_candidate="${OBERIN_EXTERNAL_THIRDPARTY_ROOT}/install/${sdl_variant_dir}/lib"
    if [ -d "$external_root_candidate" ]; then
      printf '%s\n' "$external_root_candidate"
      return 0
    fi
  fi

  build_root="$(CDPATH= cd -- "$runtime_src/../.." && pwd)"
  legacy_root_candidate="$build_root/${sdl_variant_dir}/lib"
  if [ -d "$legacy_root_candidate" ]; then
    printf '%s\n' "$legacy_root_candidate"
    return 0
  fi

  echo "Missing expected SDL3 runtime directory: ${family_root_candidate:-<unset>} or ${external_root_candidate:-<unset>} or $legacy_root_candidate" >&2
  exit 1
}

copy_linux_sdl3_runtime_libs() {
  local runtime_src="$1"
  local runtime_dst="$2"
  local sdl_lib_dir
  local sdl_variant_dir

  sdl_variant_dir="sdl3_${variant}"
  sdl_lib_dir="$(resolve_linux_sdl3_runtime_lib_dir "$runtime_src" "$sdl_variant_dir")"

  copy_required "$sdl_lib_dir/libSDL3.so" "$runtime_dst/libSDL3.so"
  copy_required "$sdl_lib_dir/libSDL3.so.0" "$runtime_dst/libSDL3.so.0"

  for versioned_lib in "$sdl_lib_dir"/libSDL3.so.*; do
    [ -e "$versioned_lib" ] || continue
    case "$(basename "$versioned_lib")" in
      libSDL3.so|libSDL3.so.0)
        continue
        ;;
    esac
    copy_required "$versioned_lib" "$runtime_dst/$(basename "$versioned_lib")"
  done
}

copy_windows_runtime_libs() {
  local runtime_src="$1"
  local openplay_src="$2"
  local runtime_dst="$3"
  local openplay_dll
  local tcpip_dll

  openplay_dll="$(resolve_windows_openplay_file "$openplay_src" "OpenPlay.dll")"
  tcpip_dll="$(resolve_windows_openplay_file "$openplay_src" "TCPIP.dll")"

  copy_required "$runtime_src/SDL3.dll" "$runtime_dst/SDL3.dll"
  copy_required "$openplay_dll" "$runtime_dst/OpenPlay.dll"
  copy_required "$tcpip_dll" "$runtime_dst/OpenPlay Modules/TCPIP.dll"
  copy_optional "$openplay_src/OpenPlay.dll.manifest" "$runtime_dst/OpenPlay.dll.manifest"
  copy_optional "$openplay_src/TCPIP.dll.manifest" "$runtime_dst/OpenPlay Modules/TCPIP.dll.manifest"
  copy_optional "$openplay_src/OpenPlay Modules/TCPIP.dll.manifest" "$runtime_dst/OpenPlay Modules/TCPIP.dll.manifest"
}

copy_windows_debug_symbols_if_present() {
  local runtime_src="$1"
  local openplay_src="$2"
  local runtime_dst="$3"
  local src_app_base="$4"
  local staged_app_base="$5"

  copy_optional "$runtime_src/$src_app_base.pdb" "$runtime_dst/$staged_app_base.pdb"
  copy_optional "$openplay_src/OpenPlay.pdb" "$runtime_dst/OpenPlay.pdb"
  copy_optional "$openplay_src/TCPIP.pdb" "$runtime_dst/OpenPlay Modules/TCPIP.pdb"
  copy_optional "$openplay_src/OpenPlay Modules/TCPIP.pdb" "$runtime_dst/OpenPlay Modules/TCPIP.pdb"
}

add_linux_app_icon_and_launcher() {
  local app_dir="$1"
  local icon_source="$2"
  local app_name="$3"
  local app_exec="$4"
  local launcher_script_name="$5"

  [ -d "$app_dir" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Linux app icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$app_dir/OberinAppIcon.png"

  local launcher_script="$app_dir/$launcher_script_name"
  printf '%s\n' \
    '#!/usr/bin/env sh' \
    'set -eu' \
    'cd "$(dirname "$0")"' \
    'export LD_LIBRARY_PATH="$(pwd):$(pwd)/OpenPlay Modules${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"' \
    "OPENPLAY_LIB=\"./OpenPlay Modules\" exec \"./$app_exec\" \"\$@\"" \
    > "$launcher_script"
  chmod +x "$launcher_script"

  python3 "$game_dir/tools/linux_desktop_launcher.py" --write "$app_dir" "$launcher_script_name"
}

add_windows_app_icon_sidecar() {
  local app_dir="$1"
  local icon_source="$2"
  [ -d "$app_dir" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Windows app icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$app_dir/OberinAppIcon.ico"
}

add_linux_asset_file_icon_support() {
  local app_dir="$1"
  local icon_source="$2"
  [ -d "$app_dir" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Linux asset icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$app_dir/OberinAssetFile.png"

  local install_script="$app_dir/Install Asset File Icons.sh"
  printf '%s\n' \
    '#!/usr/bin/env sh' \
    'set -eu' \
    'share_root="${XDG_DATA_HOME:-$HOME/.local/share}"' \
    'mime_root="$share_root/mime"' \
    'icon_root="$share_root/icons/hicolor/128x128/mimetypes"' \
    'script_dir="$(CDPATH= cd -- "$(dirname "$0")" && pwd)"' \
    'icon_source="$script_dir/OberinAssetFile.png"' \
    'if [ ! -f "$icon_source" ]; then' \
    '  echo "Missing icon file: $icon_source" >&2' \
    '  exit 1' \
    'fi' \
    'mkdir -p "$mime_root/packages" "$icon_root"' \
    'cp "$icon_source" "$icon_root/application-x-oberin-pxt.png"' \
    'cp "$icon_source" "$icon_root/application-x-oberin-pct.png"' \
    'cp "$icon_source" "$icon_root/application-x-oberin-sds.png"' \
    'cp "$icon_source" "$icon_root/application-x-oberin-world.png"' \
    'cp "$icon_source" "$icon_root/application-x-oberin-soundtrack.png"' \
    'cat > "$mime_root/packages/oberin-asset-icons.xml" <<'"'"'XML'"'"'' \
    '<?xml version="1.0" encoding="UTF-8"?>' \
    '<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">' \
    '  <mime-type type="application/x-oberin-pxt">' \
    '    <comment>Oberin PXT Asset</comment>' \
    '    <glob pattern="*.pxt"/>' \
    '  </mime-type>' \
    '  <mime-type type="application/x-oberin-pct">' \
    '    <comment>Oberin PCT Asset</comment>' \
    '    <glob pattern="*.pct"/>' \
    '  </mime-type>' \
    '  <mime-type type="application/x-oberin-sds">' \
    '    <comment>Oberin SDS Asset</comment>' \
    '    <glob pattern="*.sds"/>' \
    '  </mime-type>' \
    '  <mime-type type="application/x-oberin-world">' \
    '    <comment>Oberin World File</comment>' \
    '    <glob pattern="Oberin World"/>' \
    '  </mime-type>' \
    '  <mime-type type="application/x-oberin-soundtrack">' \
    '    <comment>Oberin Sound Track</comment>' \
    '    <glob pattern="music 1"/>' \
    '    <glob pattern="music 2"/>' \
    '    <glob pattern="music 3"/>' \
    '    <glob pattern="music 4"/>' \
    '    <glob pattern="music 5"/>' \
    '    <glob pattern="music 6"/>' \
    '  </mime-type>' \
    '</mime-info>' \
    'XML' \
    'if command -v update-mime-database >/dev/null 2>&1; then' \
    '  update-mime-database "$mime_root"' \
    'else' \
    '  echo "warning: update-mime-database not found; install shared-mime-info" >&2' \
    'fi' \
    'if command -v gtk-update-icon-cache >/dev/null 2>&1; then' \
    '  gtk-update-icon-cache -q -f "$share_root/icons/hicolor" >/dev/null 2>&1 || true' \
    'fi' \
    'echo "Installed Oberin asset file icons for .pxt, .pct, .sds, Oberin World, and music 1-6."' \
    > "$install_script"
  chmod +x "$install_script"
}

add_windows_asset_file_icon_support() {
  local app_dir="$1"
  local icon_source="$2"
  [ -d "$app_dir" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Windows asset icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$app_dir/OberinAssetFile.ico"

  local apply_script="$app_dir/Apply Asset File Icons.bat"
  printf '%s\r\n' \
    '@echo off' \
    'setlocal' \
    'set "ICON=%~dp0OberinAssetFile.ico"' \
    'if not exist "%ICON%" (' \
    '  echo Missing icon file: %ICON%' \
    '  exit /b 1' \
    ')' \
    'call :register ".pxt" "Oberin.PXT" "Oberin PXT Asset"' \
    'call :register ".pct" "Oberin.PCT" "Oberin PCT Asset"' \
    'call :register ".sds" "Oberin.SDS" "Oberin SDS Asset"' \
    'echo Applied Oberin asset icons for .pxt .pct .sds under HKCU\Software\Classes.' \
    'echo Extensionless files (Oberin World, music 1-6) cannot be assigned per-file icons in Explorer.' \
    'echo Sign out/in or restart Explorer if icons do not refresh immediately.' \
    'exit /b 0' \
    '' \
    ':register' \
    'set "EXT=%~1"' \
    'set "CLASS=%~2"' \
    'set "LABEL=%~3"' \
    'reg add "HKCU\Software\Classes\%EXT%" /ve /d "%CLASS%" /f >nul 2>&1' \
    'reg add "HKCU\Software\Classes\%CLASS%" /ve /d "%LABEL%" /f >nul 2>&1' \
    'reg add "HKCU\Software\Classes\%CLASS%\DefaultIcon" /ve /d "%ICON%,0" /f >nul 2>&1' \
    'exit /b 0' \
    > "$apply_script"
}

apply_linux_folder_icon_metadata() {
  local runtime_root="$1"
  local icon_source="$2"
  [ -d "$runtime_root" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Linux folder icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$runtime_root/.oberin-folder.png"
  printf '%s\n' '[Desktop Entry]' 'Icon=./.oberin-folder.png' > "$runtime_root/.directory"

  local top_entry
  for top_entry in "$runtime_root"/*; do
    [ -d "$top_entry" ] || continue
    copy_required "$icon_source" "$top_entry/.oberin-folder.png"
    printf '%s\n' '[Desktop Entry]' 'Icon=./.oberin-folder.png' > "$top_entry/.directory"
  done
}

apply_windows_folder_icon_metadata() {
  local runtime_root="$1"
  local icon_source="$2"
  [ -d "$runtime_root" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing Windows folder icon source: $icon_source" >&2
    exit 1
  }
  copy_required "$icon_source" "$runtime_root/OberinFolder.ico"
  printf '%s\r\n' '[.ShellClassInfo]' 'IconResource=.\\OberinFolder.ico,0' > "$runtime_root/desktop.ini"

  local top_entry
  for top_entry in "$runtime_root"/*; do
    [ -d "$top_entry" ] || continue
    copy_required "$icon_source" "$top_entry/OberinFolder.ico"
    printf '%s\r\n' '[.ShellClassInfo]' 'IconResource=.\\OberinFolder.ico,0' > "$top_entry/desktop.ini"
  done

  local apply_script="$runtime_root/Apply Folder Icons.bat"
  printf '%s\r\n' \
    '@echo off' \
    'setlocal' \
    'for /D %%D in (*) do (' \
    '  if exist "%%D\\desktop.ini" (' \
    '    attrib +s +r "%%D" >nul 2>&1' \
    '    attrib +h +s "%%D\\desktop.ini" >nul 2>&1' \
    '    if exist "%%D\\OberinFolder.ico" attrib +h "%%D\\OberinFolder.ico" >nul 2>&1' \
    '  )' \
    ')' \
    'if exist "desktop.ini" (' \
    '  attrib +s +r "." >nul 2>&1' \
    '  attrib +h +s "desktop.ini" >nul 2>&1' \
    '  if exist "OberinFolder.ico" attrib +h "OberinFolder.ico" >nul 2>&1' \
    ')' \
    'echo Applied Oberin folder icon attributes.' \
    > "$apply_script"
}

apply_macos_folder_icon_if_possible() {
  local runtime_root="$1"
  local icon_source="$2"
  [ -d "$runtime_root" ] || return 0
  [ -f "$icon_source" ] || {
    echo "Missing folder icon source: $icon_source" >&2
    exit 1
  }

  local setfile_local="$setfile_cmd"
  if [ -z "$setfile_local" ]; then
    if command -v SetFile >/dev/null 2>&1; then
      setfile_local="$(command -v SetFile)"
    elif [ -x /Applications/Xcode.app/Contents/Developer/Tools/SetFile ]; then
      setfile_local="/Applications/Xcode.app/Contents/Developer/Tools/SetFile"
    else
      echo "warning: SetFile not found; skipping custom folder icons for $runtime_root" >&2
      return 0
    fi
  fi

  local top_entry
  for top_entry in "$runtime_root"/*; do
    [ -d "$top_entry" ] || continue
    local base
    base="$(basename "$top_entry")"
    case "$base" in
      *.app|OpenPlay\ Modules) continue
      ;;
    esac
    local icon_target="$top_entry/Icon"$'\r'
    cp "$icon_source" "$icon_target"
    "$setfile_local" -a C "$top_entry"
    "$setfile_local" -a V "$icon_target"
  done
}

platform=""
variant=""
game_dir=""
out_root=""
arch=""
client_runtime_src=""
server_runtime_src=""
client_openplay_src=""
server_openplay_src=""
copy_windows_debug_symbols="false"
setfile_cmd=""

while [ "$#" -gt 0 ]; do
  case "$1" in
    --platform)
      platform="${2:-}"
      shift 2
      ;;
    --variant)
      variant="${2:-}"
      shift 2
      ;;
    --game-dir)
      game_dir="${2:-}"
      shift 2
      ;;
    --out-root)
      out_root="${2:-}"
      shift 2
      ;;
    --arch)
      arch="${2:-}"
      shift 2
      ;;
    --client-runtime-src)
      client_runtime_src="${2:-}"
      shift 2
      ;;
    --server-runtime-src)
      server_runtime_src="${2:-}"
      shift 2
      ;;
    --client-openplay-src)
      client_openplay_src="${2:-}"
      shift 2
      ;;
    --server-openplay-src)
      server_openplay_src="${2:-}"
      shift 2
      ;;
    --copy-windows-debug-symbols)
      copy_windows_debug_symbols="true"
      shift
      ;;
    --setfile-cmd)
      setfile_cmd="${2:-}"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown argument: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

[ -n "$platform" ] || {
  echo "Missing required --platform" >&2
  usage >&2
  exit 1
}
[ -n "$variant" ] || {
  echo "Missing required --variant" >&2
  usage >&2
  exit 1
}
[ -n "$game_dir" ] || {
  echo "Missing required --game-dir" >&2
  usage >&2
  exit 1
}
[ -n "$out_root" ] || {
  echo "Missing required --out-root" >&2
  usage >&2
  exit 1
}
[ -n "$arch" ] || {
  echo "Missing required --arch" >&2
  usage >&2
  exit 1
}
[ -n "$client_runtime_src" ] || {
  echo "Missing required --client-runtime-src" >&2
  usage >&2
  exit 1
}
[ -n "$server_runtime_src" ] || {
  echo "Missing required --server-runtime-src" >&2
  usage >&2
  exit 1
}

case "$platform" in
  macos|linux|windows) ;;
  *)
    echo "Unsupported platform '$platform' (expected macos|linux|windows)" >&2
    exit 1
    ;;
esac

case "$variant" in
  debug|release) ;;
  *)
    echo "Unsupported variant '$variant' (expected debug|release)" >&2
    exit 1
    ;;
esac

runtime_root="$out_root/$platform-$arch"
client_root="$runtime_root/Oberin Client"
server_root="$runtime_root/Oberin Server"

mac_folder_icon_source="$game_dir/assets/Oberin Graphics/MacFolderIcon_Resource/icns/-16455.icns"
linux_client_icon_source="$game_dir/assets/icons/linux/oberin-client.png"
linux_server_icon_source="$game_dir/assets/icons/linux/oberin-server.png"
linux_folder_icon_source="$game_dir/assets/icons/linux/oberin-folder.png"
linux_asset_icon_source="$game_dir/assets/icons/linux/oberin-asset.png"
windows_client_icon_source="$game_dir/assets/icons/windows/oberin-client.ico"
windows_server_icon_source="$game_dir/assets/icons/windows/oberin-server.ico"
windows_folder_icon_source="$game_dir/assets/icons/windows/oberin-folder.ico"
windows_asset_icon_source="$game_dir/assets/icons/windows/oberin-asset.ico"

case "$platform" in
  macos)
    stage_macos_app_bundle "$client_runtime_src" "$client_root" "Oberin Client.app"
    stage_macos_app_bundle "$server_runtime_src" "$server_root" "Oberin Server.app"
    assert_macos_client_bundle_layout "$client_root/Oberin Client.app"
    assert_macos_server_bundle_layout "$server_root/Oberin Server.app"
    apply_macos_folder_icon_if_possible "$client_root" "$mac_folder_icon_source"
    apply_macos_folder_icon_if_possible "$server_root" "$mac_folder_icon_source"
    ;;
  linux)
    [ -n "$client_openplay_src" ] || {
      echo "Linux packaging requires --client-openplay-src" >&2
      exit 1
    }
    [ -n "$server_openplay_src" ] || {
      echo "Linux packaging requires --server-openplay-src" >&2
      exit 1
    }
    stage_client_runtime "$client_runtime_src" "$client_root" "Oberin Client" "Oberin Client"
    stage_server_runtime "$server_runtime_src" "$server_root" "Oberin Server" "Oberin Server"
    copy_linux_sdl3_runtime_libs "$client_runtime_src" "$client_root"
    copy_linux_sdl3_runtime_libs "$server_runtime_src" "$server_root"
    copy_linux_openplay_modules "$client_openplay_src" "$client_root"
    copy_linux_openplay_modules "$server_openplay_src" "$server_root"
    add_linux_app_icon_and_launcher "$client_root" "$linux_client_icon_source" "Oberin Client" "Oberin Client" "launch-oberin-client.sh"
    add_linux_app_icon_and_launcher "$server_root" "$linux_server_icon_source" "Oberin Server" "Oberin Server" "launch-oberin-server.sh"
    add_linux_asset_file_icon_support "$client_root" "$linux_asset_icon_source"
    add_linux_asset_file_icon_support "$server_root" "$linux_asset_icon_source"
    apply_linux_folder_icon_metadata "$client_root" "$linux_folder_icon_source"
    apply_linux_folder_icon_metadata "$server_root" "$linux_folder_icon_source"
    ;;
  windows)
    [ -n "$client_openplay_src" ] || {
      echo "Windows packaging requires --client-openplay-src" >&2
      exit 1
    }
    [ -n "$server_openplay_src" ] || {
      echo "Windows packaging requires --server-openplay-src" >&2
      exit 1
    }
    stage_client_runtime "$client_runtime_src" "$client_root" "Oberin Client.exe" "Oberin Client.exe"
    stage_server_runtime "$server_runtime_src" "$server_root" "Oberin Server.exe" "Oberin Server.exe"
    copy_windows_runtime_libs "$client_runtime_src" "$client_openplay_src" "$client_root"
    copy_windows_runtime_libs "$server_runtime_src" "$server_openplay_src" "$server_root"
    copy_optional "$client_runtime_src/Oberin Client.exe.manifest" "$client_root/Oberin Client.exe.manifest"
    copy_optional "$server_runtime_src/Oberin Server.exe.manifest" "$server_root/Oberin Server.exe.manifest"
    if [ "$copy_windows_debug_symbols" = "true" ]; then
      copy_windows_debug_symbols_if_present "$client_runtime_src" "$client_openplay_src" "$client_root" "Oberin Client" "Oberin Client"
      copy_windows_debug_symbols_if_present "$server_runtime_src" "$server_openplay_src" "$server_root" "Oberin Server" "Oberin Server"
    fi
    add_windows_app_icon_sidecar "$client_root" "$windows_client_icon_source"
    add_windows_app_icon_sidecar "$server_root" "$windows_server_icon_source"
    add_windows_asset_file_icon_support "$client_root" "$windows_asset_icon_source"
    add_windows_asset_file_icon_support "$server_root" "$windows_asset_icon_source"
    apply_windows_folder_icon_metadata "$client_root" "$windows_folder_icon_source"
    apply_windows_folder_icon_metadata "$server_root" "$windows_folder_icon_source"
    ;;
esac

echo "Packaged $platform-$arch ($variant) at $runtime_root"
