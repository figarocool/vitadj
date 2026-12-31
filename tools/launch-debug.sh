#!/bin/sh
cd /home/stefano/Scrivania/sorgenti/vitadj || exit 1
printf 'DISPLAY=%s WAYLAND_DISPLAY=%s\n' "$DISPLAY" "$WAYLAND_DISPLAY" > /tmp/vitadj-launch.log
SDL_VIDEODRIVER=x11 ./build/vitadj >> /tmp/vitadj-launch.log 2>&1
