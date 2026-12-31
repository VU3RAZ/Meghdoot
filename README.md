# Meghdoot

An APRS client and iGate for Linux by VU3RAZ, written in Blood. The name is the "cloud messenger" of Kalidasa's poem. Xastir is the model for its features.

![Meghdoot showing the street map around Delhi; map © OpenStreetMap contributors](docs/screenshot.png)

## Install

Needs a 64-bit Intel/AMD Linux desktop with glibc 2.38 or newer (Ubuntu 24.04, Debian 13 or later). From the
[releases page](https://github.com/VU3RAZ/Meghdoot/releases):

- Debian, Ubuntu, Mint: `sudo apt install ./meghdoot_1.0_amd64.deb`, then start Meghdoot from the menu.
- Others: unpack the `.tar.gz` and start `./run.sh`. `curl` must be installed for the street map.

First enter your callsign under Setup, then switch on what you need under Ports. You need an amateur radio licence to send.

## Build

Needs [Blood](https://github.com/anomalyco/blood) 0.0.28, clang, bubblewrap, curl and unzip, on Debian or Ubuntu.

    ./setup.sh                  once: fetch headers and wgpu-native into .sysroot (no sudo needed)
    ./build.sh                  build it
    ./run.sh                    start it
    packaging/package.sh        make the .deb and .tar.gz
    . ./env.sh && MEGHDOOT_DATA=$PWD/data blood test
    ./run.sh --decode FILE      run captured APRS-IS lines through the decoder

- `aprs-core/` decoder, station and message store (`stations`), AX.25/KISS/AGWPE/TNC text and iGate rules (`radio`), GPS and weather (`sensors`), login. No window or network code.
- `aprs-app/` one task per interface (`net`), street map (`tiles`), map file (`mapdata`), settings (`config`), state (`main`), window (`draw`).
- `tools/` makes `data/world.amap` and `data/symbols.bin`.
- `.sysroot/` window library headers and wgpu-native v29.0.1.1, used by `build.sh` and `run.sh`.
- Settings are in `~/.config/meghdoot.conf`. `MEGHDOOT_CONFIG` names another file.

Close it with the X in the title bar, the Quit button or Ctrl+Q.

## Interfaces (Ports tab, up to 8)

Every kind takes a host name, or a serial port when the address starts with `/`.

| Kind | Use |
|---|---|
| APRS-IS | internet servers |
| KISS TNC | Direwolf port 8001, or a KISS TNC on a serial port |
| AGWPE | Direwolf port 8000, or AGWPE and its relatives |
| Text-mode TNC | TNC2-style TNC with `cmd:` prompt |
| GPS | gpsd port 2947, or an NMEA receiver on a serial port |
| Weather station | Peet Bros Ultimeter (`$ULTW` or `!!`), or lines that are APRS weather already |

iGate: air to internet follows the APRS-IS rules (not TCPIP, TCPXX, NOGATE, RFONLY or queries). Internet to air
passes messages only, to stations heard by radio within the hour, at most 6 a minute.
Opening a serial port raises RTS and DTR, which can key a radio.

Tested against Direwolf 1.8.1 and simulated serial devices, not yet with a real TNC, GPS, weather station or radio.

Sending is off for each interface until it is switched on there. Packets go out with the experimental id APZBLD.
Test sending against a local server, not the live network.

Street map: from zoom level 7 on, pictures from tile.openstreetmap.org, fetched as they come into view and kept in
`~/.cache/meghdoot/tiles`. Their server allows no fetching of whole regions in advance. The credit must stay visible.

Offline map: Natural Earth, public domain, India's view of its borders.
Symbols: from [Xastir](https://github.com/Xastir/Xastir), GPLv2.

## Licence

GNU General Public License, version 2: see `LICENSE`. wgpu-native and the Blood libraries are under the MIT licence, see `packaging/licenses`.

## Station details (Setup tab)

Power, antenna height, gain and beam go out as the standard PHG code in front of the position comment; name, town, radio
and antenna as a status packet. Only when "Send station details" is on; the tab shows the exact text.

## Not done yet
Sending objects, periodic position reports, digipeating, weather alerts, logging to file, Windows build.
Xastir interfaces left out: Linux kernel AX.25, SQL databases, other makes of weather station, TNC with a GPS on the same port.
