#!/bin/sh
# Run from Finder or Terminal. World data survives replacing this package.
set -eu
case "$0" in */*) package=${0%/*} ;; *) package=. ;; esac
CDPATH= cd -P -- "$package"
server='./Oberin Server.app/Contents/MacOS/Oberin Server'
if [ ! -x "$server" ]; then
    echo 'The packaged Oberin Server application is missing or not executable.' >&2
    exit 1
fi
case "${HOME:-}" in /*) ;; *) echo 'An absolute home directory is required.' >&2; exit 1 ;; esac
world_parent="$HOME/Library/Application Support/Oberin"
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
unset OPENPLAY_LIB DYLD_LIBRARY_PATH DYLD_FALLBACK_LIBRARY_PATH LD_LIBRARY_PATH
unset SDL_VIDEODRIVER SDL_VIDEO_DRIVER SDL_AUDIODRIVER SDL_AUDIO_DRIVER SDL_RENDER_DRIVER
export OBERIN_RUNTIME_SERVER_ROOT="$world"
export OBERIN_OPENPLAY_LOOPBACK_ONLY=1
export OBERIN_SERVER_TCP_PORT=44777
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
export OBERIN_CHARACTER_CREATION_PORT=44779
printf 'Starting your local world in %s\nConnect the client to 127.0.0.1.\n' "$world"
exec "$server"
