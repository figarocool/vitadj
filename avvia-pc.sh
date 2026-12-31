#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
if [ ! -x build/vitadj ]; then
    cmake -S . -B build
    cmake --build build
fi
if [ -n "${DISPLAY:-}" ]; then
    export SDL_VIDEODRIVER=x11
elif [ -n "${WAYLAND_DISPLAY:-}" ]; then
    export SDL_VIDEODRIVER=wayland
else
    unset SDL_VIDEODRIVER
fi
exec ./build/vitadj "$@"
