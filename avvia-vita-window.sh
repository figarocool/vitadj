#!/usr/bin/env bash
set -e
cd "$(dirname "$(readlink -f "$0")")"
export DISPLAY="${DISPLAY:-:0}"
export XAUTHORITY="${XAUTHORITY:-$HOME/.Xauthority}"
export SDL_VIDEODRIVER=x11
exec ./build/vitadj --vita-window "$@"
