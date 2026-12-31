#!/bin/bash
# Build the app. The window libraries' headers are in .sysroot/local, mounted over /usr/local
# for this command only, so nothing has to be installed on the system.
cd "$(dirname "$(readlink -f "$0")")" && . ./env.sh
exec bwrap --dev-bind / / --bind "$PWD/.sysroot/local" /usr/local --chdir "$PWD" \
    blood build aprs_app.main -o meghdoot "$@"
