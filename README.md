# Meghdoot

An APRS client and iGate for Linux and Windows by VU3RAZ, written in Blood. The name is the "cloud messenger" of Kalidasa's poem. Xastir is the model for its features.

![Meghdoot showing the street map around Delhi; map © OpenStreetMap contributors](docs/screenshot.png)

## Install

**Windows** 10 or 11, 64-bit Intel/AMD: run `Meghdoot-1.2-windows-x64-setup.exe` (no administrator rights needed), or
unpack the `.zip`. The installer is not signed, so Windows may warn about an unknown publisher.

**Linux:** needs a 64-bit Intel/AMD desktop with glibc 2.38 or newer (Ubuntu 24.04, Debian 13 or later). From the
[releases page](https://github.com/VU3RAZ/Meghdoot/releases):

- Debian, Ubuntu, Mint: `sudo apt install ./meghdoot_1.2_amd64.deb`, then start Meghdoot from the menu.
- Others: unpack the `.tar.gz` and start `./run.sh`. `curl` must be installed for the street map and the warnings.

First enter your callsign under Setup, then switch on what you need under Ports. You need an amateur radio licence to send.

## Build

Needs [Blood](https://github.com/anomalyco/blood) 0.0.28, clang, bubblewrap, curl and unzip, on Debian or Ubuntu.

    ./setup.sh                  once: fetch headers and wgpu-native into .sysroot (no sudo needed)
    ./build.sh                  build it
    ./run.sh                    start it
    packaging/package.sh        make the .deb and .tar.gz
    . ./env.sh && MEGHDOOT_DATA=$PWD/data blood test
    ./run.sh --decode FILE      run captured APRS-IS lines, or a log file, through the decoder

- `aprs-core/` decoder, station and message store (`stations`), AX.25/KISS/AGWPE/TNC text and iGate rules (`radio`), digipeater (`digi`), objects, GPS and weather (`sensors`, `wxstation`), warnings (`alerts`), login. No window or network code.
- `aprs-app/` one task per interface (`net`), street map (`tiles`), log and databases (`records`), warnings (`warn`), map file (`mapdata`), settings (`config`), state (`main`), window (`draw`).
- `tools/` makes `data/world.amap` and `data/symbols.bin`.
- `.sysroot/` window library headers and wgpu-native v29.0.1.1, used by `build.sh` and `run.sh`.
- Settings are in `~/.config/meghdoot.conf`, on Windows in `%APPDATA%\Meghdoot`. `MEGHDOOT_CONFIG` names another file.

Close it with the X in the title bar, the Quit button or Ctrl+Q.

## Interfaces (Ports tab, up to 8)

Every kind takes a host name, or a serial port when the address starts with `/` or is a COM port such as `COM3`.

| Kind | Use |
|---|---|
| APRS-IS | internet servers |
| KISS TNC | Direwolf port 8001, or a KISS TNC on a serial port |
| AGWPE | Direwolf port 8000, or AGWPE and its relatives |
| Text-mode TNC | TNC2-style TNC with `cmd:` prompt, also with a GPS on the same serial port |
| Linux AX.25 | a network interface of the kernel such as `ax0`, see below |
| GPS | gpsd port 2947, or an NMEA receiver on a serial port |
| Weather station | Peet Bros Ultimeter (`$ULTW` or `!!`), Davis Vantage Pro/Pro2/Vue, Radio Shack WX-200 and Oregon WM-918, Ecowitt or Fine Offset gateway (port 45000), a `WXNOW.TXT` file as Cumulus or WeeWX write it, or lines that are APRS weather already |

iGate: air to internet follows the APRS-IS rules (not TCPIP, TCPXX, NOGATE, RFONLY or queries). Internet to air
passes messages only, to stations heard by radio within the hour, at most 6 a minute.
Opening a serial port raises RTS and DTR, which can key a radio.

GPS behind a TNC: "At the TNC" asks for the position with Ctrl-E every 10 s; "HSP cable" switches between TNC and GPS
with the DTR line, and hears no packets while it listens to the GPS.

Linux AX.25: only privileged programs may use raw packets. The small helper `meghdoot-ax25` does this part; allow it once with
`sudo setcap cap_net_raw+ep /usr/lib/meghdoot/meghdoot-ax25` (or the copy next to `meghdoot`), again after each update.
Every user of the computer can then use its AX.25 interfaces, but no other network card.

Tested against Direwolf 1.8.1, simulated devices and the AX.25 driver of a real Linux kernel, not yet with a real TNC, weather
station or radio.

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

## On the move (Setup tab)

With "Send position while moving" on, the GPS position goes out by itself with course, speed and height: every 30 s when
walking, 10 s from 15 km/h, 5 s from 40 km/h and 1 s from 80 km/h, and once more after stopping. Moving means a steady
real speed and at least 30 m from the resting place, so the wander of a GPS at rest sends nothing. A radio channel is
slow and shared: there the reports are at least 30 s apart, adjustable down to 10.

## At rest (Setup tab)

"Send position regularly" sends position, or weather when a station is connected, every 30 minutes or at another interval
of 10 minutes or more. It pauses while the reports of a moving station go out.

## Digipeater (Ports tab)

Off, "My call" (packets that name my callsign), "Fill-in" (also `WIDE1-1`, right for most home stations) or "Wide" (up to
`WIDE3-3`, only for high places). It sends on the interface where it heard the packet, puts its own callsign in the path and
repeats the same packet once in 30 seconds. Ask your local group before you run one. A text-mode TNC cannot do this.

## Objects

Nets, repeaters or meeting points that others see on their maps, every 30 minutes or at another interval. Switching one off
takes it off the maps: that is sent three times within a minute, so leave the program running until then. A name that another
station already uses is refused.

## Alerts

Public warnings in the CAP format, looked at every 10 minutes; India's come from [NDMA's SACHET](https://sachet.ndma.gov.in).
Those whose area covers my position, or that name one of my words (a state, for example), come first, in red, with their outline
on the map. A click on another warning shows its area. Weather bulletins sent by APRS (`NWS-...`) are listed, too.
Do not rely on this alone in an emergency.

## Log

- A text file for each day in `~/.local/share/meghdoot/logs` (Windows: `%LOCALAPPDATA%\Meghdoot\logs`): time in UTC,
  interface, `rx` or `tx`, packet.
- SQLite, built in: `aprs.db` in the same place. It also brings back the stations of the last hours at the start.
- PostgreSQL or MySQL/MariaDB, through their programs `psql` or `mysql`, which must be installed. Passwords belong in
  `~/.pgpass` or `~/.my.cnf`. The table is `aprs_packets`.

All of these, and all kinds of sending, are off until switched on.

## Windows build

`.github/workflows/windows.yml` builds, tests and tries the installer. COM ports have not been tested with real devices.
