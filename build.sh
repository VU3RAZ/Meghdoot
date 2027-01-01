#!/bin/bash
# Build the app. The window libraries' headers are in .sysroot/local, mounted over /usr/local
# for this command only, so nothing has to be installed on the system.
cd "$(dirname "$(readlink -f "$0")")" && . ./env.sh
# The helper for AX.25 interfaces of the Linux kernel. A build takes its privilege away; see README.
new="$(mktemp)" && "${BLOOD_CC:-cc}" -std=c2x -O2 -Wall -Wextra -o "$new" aprs-app/native/ax25.c || exit 1
if cmp -s "$new" meghdoot-ax25; then rm "$new"; else chmod 755 "$new" && mv "$new" meghdoot-ax25; fi
exec bwrap --dev-bind / / --bind "$PWD/.sysroot/local" /usr/local --chdir "$PWD" \
    blood build aprs_app.main -o meghdoot "$@"
