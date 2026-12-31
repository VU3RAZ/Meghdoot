#!/bin/bash
# Start Meghdoot
D="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$D/.sysroot/local/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export MEGHDOOT_DATA="${MEGHDOOT_DATA:-$D/data}"
# GNOME on Wayland gives this window no title bar; through X11 it gets one, with the close button.
if [ -n "$DISPLAY" ] && [ -z "$MEGHDOOT_WAYLAND" ]; then unset WAYLAND_DISPLAY; fi
exec "$D/meghdoot" "$@"
