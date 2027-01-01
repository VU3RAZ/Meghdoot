#!/bin/bash
# Make dist/meghdoot_VERSION_amd64.deb and dist/Meghdoot-VERSION-linux-x86_64.tar.gz from a finished build.
set -e
cd "$(dirname "$(readlink -f "$0")")/.."
V=1.3.1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir -p dist
install -Dm755 -t "$T/d/usr/lib/meghdoot" meghdoot meghdoot-ax25
install -Dm644 -t "$T/d/usr/lib/meghdoot" .sysroot/local/lib/libwgpu_native.so
install -Dm644 -t "$T/d/usr/share/meghdoot" data/world.amap data/symbols.bin
install -Dm644 -t "$T/d/usr/share/doc/meghdoot" README.md packaging/licenses/*
install -Dm644 LICENSE "$T/d/usr/share/doc/meghdoot/copyright"
install -Dm644 -t "$T/d/usr/share/applications" packaging/meghdoot.desktop
install -Dm644 -t "$T/d/usr/share/icons/hicolor/scalable/apps" packaging/meghdoot.svg
mkdir -p "$T/d/usr/bin" "$T/d/DEBIAN"
cat > "$T/d/usr/bin/meghdoot" <<'X'
#!/bin/bash
export LD_LIBRARY_PATH="/usr/lib/meghdoot${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export MEGHDOOT_DATA="${MEGHDOOT_DATA:-/usr/share/meghdoot}"
# GNOME on Wayland gives this window no title bar; through X11 it gets one.
if [ -n "$DISPLAY" ] && [ -z "$MEGHDOOT_WAYLAND" ]; then unset WAYLAND_DISPLAY; fi
exec /usr/lib/meghdoot/meghdoot "$@"
X
chmod 755 "$T/d/usr/bin/meghdoot"
cat > "$T/d/DEBIAN/control" <<X
Package: meghdoot
Version: $V
Architecture: amd64
Section: hamradio
Priority: optional
Maintainer: VU3RAZ <10808818+VU3RAZ@users.noreply.github.com>
Homepage: https://github.com/VU3RAZ/Meghdoot
Installed-Size: $(du -sk "$T/d/usr" | cut -f1)
Depends: libc6 (>= 2.38), libgcc-s1, libwayland-client0, libxkbcommon0, libxcb1, libxcb-randr0, libharfbuzz0b, libfontconfig1, libfreetype6, libdbus-1-3, curl
Recommends: mesa-vulkan-drivers, libasound2t64 | libasound2
Suggests: gpsd, libhamlib-utils, libcap2-bin, postgresql-client, mariadb-client
Description: APRS client and iGate
 Map, stations, messages and iGate for amateur radio APRS, with APRS-IS,
 a sound modem, KISS, AGWPE, text-mode TNC, GPS and weather station interfaces.
X
dpkg-deb --root-owner-group -Zxz -b "$T/d" "dist/meghdoot_${V}_amd64.deb" >/dev/null
P="$T/Meghdoot-$V"; mkdir -p "$P/.sysroot/local/lib"
cp -r meghdoot meghdoot-ax25 run.sh data README.md LICENSE packaging/licenses "$P/"; cp .sysroot/local/lib/libwgpu_native.so "$P/.sysroot/local/lib/"
tar -C "$T" --owner=0 --group=0 -czf "dist/Meghdoot-$V-linux-x86_64.tar.gz" "Meghdoot-$V"
(cd dist && sha256sum meghdoot_* Meghdoot-* > SHA256SUMS; ls -l)
