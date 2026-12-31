#!/bin/bash
# Prepare .sysroot for build.sh: headers of the window libraries (from the Debian/Ubuntu archive)
# and wgpu-native. Everything stays in this folder; nothing is installed on the system.
set -e
cd "$(dirname "$(readlink -f "$0")")"
WGPU=v29.0.1.1
SUM=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a
A=x86_64-linux-gnu
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
R="$PWD/.sysroot/local"; mkdir -p "$R/lib" "$R/include" "$T/x"
(cd "$T" && apt-get download libwayland-dev libxkbcommon-dev libxcb1-dev libxcb-randr0-dev libxcb-render0-dev \
    libharfbuzz-dev libfontconfig-dev libfreetype-dev libdbus-1-dev
 for d in *.deb; do dpkg-deb -x "$d" x; done)
cp -r "$T/x/usr/include/." "$R/include/"
# These two are looked for without their folder names.
cp -r "$T/x/usr/include/freetype2/." "$T/x/usr/include/harfbuzz/." "$R/include/"
if [ -d "$R/include/$A" ]; then cp -r "$R/include/$A/." "$R/include/"; fi
find "$T/x" -name dbus-arch-deps.h -exec cp {} "$T/arch.h" \;
for d in "$R/include/dbus" "$R/include/dbus-1.0/dbus"; do mkdir -p "$d"; done
cp "$T"/x/usr/include/dbus-1.0/dbus/*.h "$T/arch.h" "$R/include/dbus/"; mv "$R/include/dbus/arch.h" "$R/include/dbus/dbus-arch-deps.h"
for l in dbus-1:3 fontconfig:1 freetype:6 harfbuzz:0 wayland-client:0 xcb-randr:0 xcb:1 xkbcommon:0; do
    ln -sf "/usr/lib/$A/lib${l%:*}.so.${l#*:}" "$R/lib/lib${l%:*}.so"
done
curl -fL -o "$T/w.zip" "https://github.com/gfx-rs/wgpu-native/releases/download/$WGPU/wgpu-linux-x86_64-release.zip"
echo "$SUM  $T/w.zip" | sha256sum -c -
unzip -q "$T/w.zip" -d "$T/w"
cp "$T/w/lib/libwgpu_native.so" "$R/lib/"; cp -r "$T/w/include/." "$R/include/"
# The window library builds without text or windows when a header is missing, so check here.
for h in ft2build.h hb.h hb-ft.h fontconfig/fontconfig.h dbus/dbus.h dbus/dbus-arch-deps.h xcb/xcb.h xcb/randr.h \
    xkbcommon/xkbcommon.h wayland-client.h webgpu/webgpu.h; do
    [ -f "$R/include/$h" ] || { echo "missing header: $h"; exit 1; }
done
echo "ready: now run ./build.sh"
