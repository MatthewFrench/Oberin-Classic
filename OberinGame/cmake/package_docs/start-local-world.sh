#!/bin/sh
# Run in a graphical session. World data survives replacing this package.
set -eu
case "$0" in */*) package=${0%/*} ;; *) package=. ;; esac
CDPATH= cd -P -- "$package"
server='./launch-oberin-server.sh'
if [ ! -x "$server" ] || [ ! -x './Oberin Server' ]; then
    echo 'The packaged Oberin Server executable or launcher is missing.' >&2
    exit 1
fi
case "${HOME:-}" in /*) ;; *) echo 'An absolute home directory is required.' >&2; exit 1 ;; esac
base="${XDG_DATA_HOME:-$HOME/.local/share}"
case "$base" in /*) ;; *) echo 'XDG_DATA_HOME must be an absolute directory.' >&2; exit 1 ;; esac
world_parent="$base/Oberin"
world="$world_parent/Local World"
umask 077
mkdir -p -- "$world_parent"
if mkdir -- "$world" 2>/dev/null; then
    printf 'On\n' > "$world/CC Status"
elif [ ! -d "$world" ]; then
    echo 'Cannot create the local world directory.' >&2
    exit 1
fi
# Ignore settings inherited from a developer shell or another hosted world.
for variable in $(env | sed -n 's/^\(OBERIN_[A-Za-z0-9_]*\)=.*/\1/p'); do
    unset "$variable"
done
unset OPENPLAY_LIB LD_LIBRARY_PATH DYLD_LIBRARY_PATH DYLD_FALLBACK_LIBRARY_PATH
unset SDL_VIDEODRIVER SDL_VIDEO_DRIVER SDL_AUDIODRIVER SDL_AUDIO_DRIVER SDL_RENDER_DRIVER
export XDG_CONFIG_HOME="$world/config"
mkdir -p -- "$XDG_CONFIG_HOME"
export OBERIN_RUNTIME_SERVER_ROOT="$world"
export OBERIN_OPENPLAY_LOOPBACK_ONLY=1
export OBERIN_SERVER_TCP_PORT=44777
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
export OBERIN_CHARACTER_CREATION_PORT=44779
printf 'Starting your local world in %s\nConnect the client to 127.0.0.1.\n' "$world"
exec "$server"
