# Meghdoot

An APRS client and iGate for Linux and Windows by VU3RAZ, written in Blood. The name is the "cloud messenger" of Kalidasa's poem. Xastir is the model for its features.

![Meghdoot showing the street map around Delhi; map © OpenStreetMap contributors](docs/screenshot.png)

## Install

**Windows** 10 or 11, 64-bit Intel/AMD: run `Meghdoot-1.3.1-windows-x64-setup.exe` (no administrator rights needed), or
unpack the `.zip`. The installer is not signed, so Windows may warn about an unknown publisher.

**Linux:** needs a 64-bit Intel/AMD desktop with glibc 2.38 or newer (Ubuntu 24.04, Debian 13 or later). From the
[releases page](https://github.com/VU3RAZ/Meghdoot/releases):

- Debian, Ubuntu, Mint: `sudo apt install ./meghdoot_1.3.1_amd64.deb`, then start Meghdoot from the menu.
- Others: unpack the `.tar.gz` and start `./run.sh`. `curl` must be installed for the street map and the warnings.

First enter your callsign under Setup, then switch on what you need under Interfaces. You need an amateur radio licence to send.

## Build

Needs [Blood](https://github.com/anomalyco/blood) 0.0.28, clang, bubblewrap, curl and unzip, on Debian or Ubuntu.

    ./setup.sh                  once: fetch headers and wgpu-native into .sysroot (no sudo needed)
    ./build.sh                  build it
    ./run.sh                    start it
    packaging/package.sh        make the .deb and .tar.gz
    . ./env.sh && MEGHDOOT_DATA=$PWD/data blood test
    ./run.sh --hear MODE FILE.wav            packets in a recording; MODE is 300, 1200, 2400a, 2400b, 4800p, 4800, 9600 or 19200
    ./run.sh --sound MODE FILE.wav PACKET    a packet as a sound file
    ./run.sh --decode FILE      run captured APRS-IS lines, or a log file, through the decoder

- `aprs-core/` decoder, station and message store (`stations`), AX.25/KISS/AGWPE/TNC text and iGate rules (`radio`), sound modem (`modem`, `wave`), digipeater (`digi`), objects, GPS and weather (`sensors`, `wxstation`), warnings (`alerts`), login. No window or network code.
- `aprs-app/` one task per interface (`net`), sound cards and push-to-talk (`sound`, `native/host.c`), street map (`tiles`), log and databases (`records`), warnings (`warn`), map file (`mapdata`), settings (`config`), state (`main`), window (`draw`).
- `tools/` makes `data/world.amap` and `data/symbols.bin`.
- `.sysroot/` window library headers and wgpu-native v29.0.1.1, used by `build.sh` and `run.sh`.
- Settings are in `~/.config/meghdoot.conf`, on Windows in `%APPDATA%\Meghdoot`. `MEGHDOOT_CONFIG` names another file.

Close it with the X in the title bar, the Quit button or Ctrl+Q.

## Look (Setup, page Display)

Dark, light, or as the computer is set (Auto), and large text, a fifth bigger: also with `Aa` at the top, Ctrl + and Ctrl −.
A lit amber lamp marks what is switched on. TX at the top is red while any interface sends, and each interface has its own.

## Interfaces (Interfaces tab, up to 8)

The left side shows a short card for each: state, frequency, Start, Sending. What can be set opens in a window over the map:
**Settings…** on a card, "Add an interface…", "iGate, digipeater…", and Setup. Save keeps the changes, Undo takes those of an
interface back, and Close or Esc brings back the map. "Remove this interface…" (page More) asks
first and is saved at once. Keys that need a connection, such as Go to or Send my position, are grey until
there is one.

The arrow on each card hides everything but its state.

Every kind takes a host name, or a serial port when the address starts with `/` or is a COM port such as `COM3`.

| Kind | Use |
|---|---|
| APRS-IS | internet servers |
| Sound modem | a radio at the sound card, without any TNC or other program, see below |
| KISS TNC | Direwolf port 8001, or a KISS TNC on a serial port |
| AGWPE | Direwolf port 8000, or AGWPE and its relatives |
| Text-mode TNC | TNC2-style TNC with `cmd:` prompt, also with a GPS on the same serial port |
| Linux AX.25 | a network interface of the kernel such as `ax0`, see below |
| GPS | gpsd port 2947, or an NMEA receiver on a serial port |
| Weather station | Peet Bros Ultimeter (`$ULTW` or `!!`), Davis Vantage Pro/Pro2/Vue, Radio Shack WX-200 and Oregon WM-918, Ecowitt or Fine Offset gateway (port 45000), a `WXNOW.TXT` file as Cumulus or WeeWX write it, or lines that are APRS weather already |

iGate: air to internet follows the APRS-IS rules (not TCPIP, TCPXX, NOGATE, RFONLY or queries). Internet to air
passes messages only, to stations heard by radio within the hour, at most 6 a minute.
Opening a serial port raises RTS and DTR, which can key a radio.

## Sound modem

Interfaces, "Sound modem": connects an HF, VHF or UHF radio through a sound card or the radio's own USB sound.

| Modulation | Use |
|---|---|
| 300 AFSK, 1600/1800 Hz | HF in SSB |
| 1200 AFSK, 1200/2200 Hz (Bell 202) | VHF and UHF in FM, the usual one for APRS |
| 2400 QPSK (V.26 A or B), 4800 8PSK (V.27) | FM through the microphone and speaker sockets |
| 4800, 9600, 19200 G3RUH | FM through the 9600 data port; 19200 needs a sound card with 96000 samples per second |

On short wave (300 baud) Meghdoot keeps to the customs there: no digipeater path unless you write one, no digipeating, and
position reports while moving at most every 10 minutes. Where you stopped is told as soon as the 10 minutes are over.

Speed, tones, carrier and sample rate can be changed, so other AFSK pairs work, too (2110/2310 Hz for example).
For HF several decoders listen side by side, 30 Hz apart, for stations that are off frequency; the status line says how
far off the last one was.

- **Input and output** are separate: any card, left, right or both. "Change…" on the page Sound lists them (ALSA names on Linux).
- **Push-to-talk:** VOX, RTS or DTR of a serial port, CI-V (Icom), Hamlib's `rigctld`, and on Linux a CM108 chip
  (`/dev/hidraw...`, which your user must be allowed to write).
- **Timing:** TXDELAY, TXTAIL, SLOTTIME, PERSIST and full duplex, as in a TNC, but in milliseconds.
- **Level:** receiving, a last packet of 20 to 80 % is good. For sending use the level test: turn up the output until the radio
  is fully driven, then back; on SSB the ALC must not move. Switch the radio's speech processor off.

Every interface has a number, and its own settings: several can be open at once, and a change goes to that interface only.
If two sound modems want the same sound card or push-to-talk port, the cards say so.

A radio on CI-V, Yaesu, Kenwood, FT-817 or Hamlib control is asked for its frequency and mode while the modem runs, and the
card shows them, folded or not. For this the port is opened with sending off, too; choose VOX to leave it alone.

A card says "Changed, not in use yet" while an interface still runs with its old settings; **Save** beside it puts the new
ones to use. If a radio found by the scan is set to VOX, the card offers to key it by the radio's own commands.

The **Monitor** key plays what the radio hears on the computer's speaker while the modem decodes. Volume and key act at once;
Save keeps them. The sound card for it is on the page Sound, "To your ears". It never plays into a card that leads
to a transmitter, and is silent while Meghdoot sends.

The **Signal** key shows what the modem hears: for AFSK a spectrum with the two tones marked, for PSK the constellation of
the phase steps, for G3RUH the eye. The last two stay as they were at the last packet.

**Scan for radios** (Settings, page Radio, or "Add an interface…") asks the serial ports for Icom and Xiegu (CI-V), Yaesu (also the FT-817, FT-857 and
FT-897), Kenwood and Elecraft radios, and for Baofeng handhelds on a programming cable. **Use this radio** sets a sound
modem up for it: port, speed, address, 300 baud for a short wave radio or 1200 for others, and on Linux the sound card
inside the radio. Sending stays off until you switch it on. Opening a port can key a radio for a moment if its
push-to-talk hangs on RTS or DTR. Ports of other interfaces, ports in use, and (on Linux) USB devices that are no radio
cable are left alone. A Baofeng cannot be tuned from a computer: use VOX and set the frequency by hand.

The **Frequencies** key lists the usual APRS frequencies for the chosen mode, and has a field for one of your own.
**Go to** sets the radio to the frequency and to USB (below 30 MHz) or FM, with its data mode where it has one, and then
asks the radio whether it is there. That needs CI-V, Yaesu, Kenwood, FT-817 or Hamlib's rigctld as push-to-talk; for other radios set the dial by
hand. It works with the modem stopped and with sending off, too. At 300 baud the dial follows the tones you have set.

Sending is off until you switch it on, and until then the push-to-talk port is not opened. A packet waits while the channel
is busy, at most a minute. The radio is let go two seconds after a transmission should have ended, whatever happens to the sound
card, and when the program ends. With CI-V or rigctld a crash or a lost cable can leave it keyed, so set the time-out timer of the radio.
FX.25, IL2P and connected-mode packet are not there. Tested with Direwolf 1.8.1 in both directions, not yet with a radio.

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

## Messages

**Send through** in the Messages tab: all interfaces that are connected with sending on, or only one. A message keeps its choice
when it is repeated (up to five times, until the other station confirms it). Positions and objects always go through all.

## Station details (Setup, page Details)

Power, antenna height, gain and beam go out as the standard PHG code in front of the position comment; name, town, radio
and antenna as a status packet. Only when "Send station details" is on; the tab shows the exact text.

## On the move (Setup, page Reports)

With "Send position while moving" on, the GPS position goes out by itself with course, speed and height: every 30 s when
walking, 10 s from 15 km/h, 5 s from 40 km/h and 1 s from 80 km/h, and once more after stopping. Moving means a steady
real speed and at least 30 m from the resting place, so the wander of a GPS at rest sends nothing. A radio channel is
slow and shared: there the reports are at least 30 s apart, adjustable down to 10.

## At rest (Setup, page Reports)

"Send position regularly" sends position, or weather when a station is connected, every 30 minutes or at another interval
of 10 minutes or more. It pauses while the reports of a moving station go out.


The card of a GPS shows the coordinates, the speed, and a compass with the heading. The needle turns only while you really
move; at rest it stays, pale, at the last heading.

## Digipeater (Interfaces, "iGate, digipeater…")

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

## Log (Setup, page Log)

- A text file for each day in `~/.local/share/meghdoot/logs` (Windows: `%LOCALAPPDATA%\Meghdoot\logs`): time in UTC,
  interface, `rx` or `tx`, packet.
- SQLite, built in: `aprs.db` in the same place. It also brings back the stations of the last hours at the start.
- PostgreSQL or MySQL/MariaDB, through their programs `psql` or `mysql`, which must be installed. Passwords belong in
  `~/.pgpass` or `~/.my.cnf`. The table is `aprs_packets`.

All of these, and all kinds of sending, are off until switched on.

## Windows build

`.github/workflows/windows.yml` builds, tests and tries the installer. COM ports have not been tested with real devices.
