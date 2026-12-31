<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/olliemaller/aok-blind-bridge/main/images/banner-dark.png">
    <img src="https://raw.githubusercontent.com/olliemaller/aok-blind-bridge/main/images/banner.png" alt="A-OK Blind Bridge" width="100%">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/olliemaller/aok-blind-bridge/releases"><img src="https://img.shields.io/github/v/release/olliemaller/aok-blind-bridge?style=for-the-badge&color=FFFFFF&labelColor=000000" alt="Release"></a>
  <a href="https://github.com/olliemaller/aok-blind-bridge/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/olliemaller/aok-blind-bridge/ci.yml?branch=main&style=for-the-badge&label=checks&labelColor=000000" alt="Checks"></a>
  <a href="https://github.com/olliemaller/aok-blind-bridge/blob/main/LICENSE"><img src="https://img.shields.io/github/license/olliemaller/aok-blind-bridge?style=for-the-badge&label=licence&color=FFFFFF&labelColor=000000" alt="Licence"></a>
  <a href="https://maller.com.au/projects/aok-blind-bridge/"><img src="https://img.shields.io/badge/Read-the%20write--up-FFFFFF?style=for-the-badge&labelColor=000000" alt="Read the write-up"></a>
  <a href="https://maller.com.au/"><img src="https://img.shields.io/badge/Site-maller.com.au-FFFFFF?style=for-the-badge&labelColor=000000" alt="maller.com.au"></a>
</p>

<p align="center">
  <b>Local control of 433.92 MHz A-OK blind motors from Home Assistant.</b><br>
  An ESP32 and a CC1101 radio module, about A$15 of parts. Motorised blinds sold as <b>Motolux</b>, and under other brands, use these motors with remotes such as the AC127. <b>No cloud, no Tuya hub and no app.</b>
</p>

<p align="center">
  <a href="https://blinds.maller.com.au/"><img src="https://img.shields.io/badge/Install%20it%20from%20your%20browser%20%E2%86%92-FFFFFF?style=for-the-badge&logo=googlechrome&logoColor=000000" alt="Install it from your browser" height="36"></a>
</p>

---

<p align="center"><img src="docs/images/dashboard.png" alt="The bridge's dashboard" width="760"></p>

## What it does

- **Learns your remote.** Press Up, Down and Stop once. The bridge copies the remote, so the motors accept it like a second remote. Nothing on the motors changes, and nothing needs re-pairing.
- **Follows the hand remote.** When someone uses the remote on the wall, the bridge hears it, and the positions in Home Assistant move to match.
- **Positions, not just up and down.** Each blind gets a 0 to 100 % slider. The bridge times the travel and sends Stop at the right moment. Opening and closing have separate travel times.
- **Groups and all-blinds.** A blind on several channels moves them together in one radio frame (a frame is one short coded message, like a single press of a remote button). One button moves every blind.
- **Scenes and schedules on the bridge.** Scenes move several blinds to set positions. Schedules run at a time, at sunrise or at sunset (with an offset), on chosen days, even when Home Assistant is down.
- **Named positions, locks, windows and wind.** Up to four named positions per blind. Lock a blind so automations leave it alone. A window sensor can stop a blind closing, and a wind sensor retracts awnings.
- **Safe moves.** Reversing a moving blind stops it first. A blind in an unknown position goes to the nearer end first, then to the %. A start-up delay per blind makes short moves accurate.
- **Drift correction.** After 10 moves that stop part way (you can change the number, or set 0 to turn it off), the next move to fully open or closed waits the whole run time, so the end counts and the position is right again. With *Re-sync through an end stop* on, a part-way move goes to the nearer end first, then on to the position. That one is off by default, because you see the blind take the long way. Both are under *Settings → Device*.
- **Pairs motors to its own remote ID**, so a lost hand remote doesn't matter. The bridge keeps that ID if you learn a new remote, and a channel only switches to it after you confirm the motor jogged.
- **Also:** a repeater for far motors, a frequency scan, tilt for venetian blinds, live page updates, an Ethernet build for the WT32-ETH01 and a build for ESP32-S3 boards.
- **Follows more than one remote**, reports long presses, and shows the signal strength of each frame. After three crashes in a row it starts in safe mode, so the page and updates still work.
- **Shows up in Home Assistant on its own** through MQTT discovery. You get a cover per blind, put in the room you set, plus a remote-button event entity for automations. For one "All blinds" entity in Home Assistant, add a cover group: *Settings → Devices & services → Helpers → Create helper → Group → Cover group*, and pick the blinds.
- **Runs from its own web page:**
  - setup Wi-Fi portal
  - remote learning
  - blind set-up with test buttons
  - travel-time calibration with a log
  - a live view of what the radio hears
  - an event log
  - settings backup and restore
  - firmware updates
- **Somfy RTS too.** A blind can be a Somfy RTS motor (433.42 MHz) instead: the same CC1101 hears both kinds and the bridge pairs with the Somfy motor as one more remote. It follows your Situo or Telis remote as well.
- **Or use ESPHome.** The [`aok_rf` component](docs/esphome.md) gives you the radio as an ESPHome component instead.

## Hardware

| Part | Notes |
|---|---|
| ESP32 dev board | Classic ESP32, such as the HW-395 / ESP32-WROOM-32 DevKit (38 pins). ESP32-S3 boards (ESP32-S3-DevKitC-1) work with the `-s3-` build, wired SCK 12, MISO 13, MOSI 11, CSN 10, GDO0 14, GDO2 9. |
| CC1101 module, 433 MHz | The common blue 8-pin board ("CC1101 433M V2.0") with its spring or wire antenna. |
| 8 jumper wires | Female-female. |

Power the CC1101 from **3V3, never 5V**.

| CC1101 pin | ESP32 |
|---|---|
| 1 GND | GND |
| 2 VCC | 3V3 |
| 3 GDO0 (transmit) | GPIO 12 |
| 4 CSN | GPIO 5 |
| 5 SCK | GPIO 18 |
| 6 MOSI | GPIO 23 |
| 7 MISO | GPIO 19 |
| 8 GDO2 (receive) | GPIO 27 |

GPIO 12 is an ESP32 boot-strap pin. If the board won't start with the radio connected, move GDO0 to GPIO 4 and change it under *Settings → Radio*.

## Install

1. Open **[the web installer](https://blinds.maller.com.au/)** in Chrome or Edge.
2. Plug in the ESP32 and press **Install**. Enter your Wi-Fi when it asks.

To flash by hand, download `aok-blind-bridge-<version>-factory.bin` from [Releases](https://github.com/olliemaller/aok-blind-bridge/releases/latest). Write it at address `0x0` with [esptool-js](https://espressif.github.io/esptool-js/) or `esptool.py write_flash 0x0 …`. If the board has no Wi-Fi set, it opens a setup network called **AOK-Blinds-xxxx**.

## Set up

1. Open `http://aok-blinds.local`, or the IP address your router gave it. Set an admin password when the page asks: until you do, the page only does Wi-Fi setup (see [Security](#security)).
2. **Remote**: press *Start learning*, then press **Up**, **Down** and **Stop** on any channel of your remote.
3. **Set up blinds**: add a blind for each remote channel. The page offers to add the channels your remote has used. Give each blind a room.
4. **Calibrate**: time each blind closing and opening.
5. **Settings → Home Assistant**: enter your MQTT broker. The broker is the small message server that Home Assistant and the bridge both connect to, so they can pass commands and positions to each other. If you don't have one, install the Mosquitto add-on. The blinds then appear under *Settings → Devices & services → MQTT*.

More detail is in [docs/setup.md](docs/setup.md). Entities and MQTT topics are in [docs/home-assistant.md](docs/home-assistant.md).

## Updating

Go to *Settings → Firmware → Check for updates*. The page downloads the new version from GitHub and installs it. The bridge itself never needs internet access. You can also upload the `…-ota.bin` from a release. Your blinds, remote and settings are kept.

## Security

- **Admin password.** From 1.8.0 the web page only does Wi-Fi setup until you set an admin password. Until then, blind control, MQTT settings, backup, restore and firmware upload answer *403* with a message saying to set a password. From 1.12.0 the logs do too, and the status leaves out the remote's codes, the Somfy addresses and the frames it has heard. The setup Wi-Fi works as before.
- **Upgrading from 1.7.x with no password.** Nothing changes for Home Assistant: MQTT discovery, commands, scenes and schedules keep working whatever the web password state is. The page shows a banner with a password form on every tab, and its other buttons stop working until you fill it in. Once set, other browsers see the sign-in page.
- **Signing in (from 1.10.0).** The page has its own sign-in screen. The password never leaves the browser: the page works out a key from it (PBKDF2-HMAC-SHA256, 10,000 rounds, random salt) and proves it knows the key with a one-time code from the bridge. The bridge stores only the salt and key, never the password. After 5 wrong tries from one address, each further try waits 30 s, doubling to 15 minutes. *Keep me signed in on this device* lasts 30 days; otherwise 12 hours without use. The page is plain http, so someone who can watch your network traffic can still see the page and copy a signed-in cookie while it's valid, but not the password.
- **Changing or removing the password** is under *Settings → Device*, and needs the current password. Removing it puts the page back to setup only. Changing it signs every other browser out.
- **Forgotten password:** see [Reset and removal](#reset-and-removal). Backups never include passwords.
- **Other sites can't use the bridge.** It only answers API requests addressed to its own IP address or `.local` name, which blocks DNS rebinding (a trick where a web site points its own name at your bridge). With a password set, the status and the live updates on port 81 need a signed-in browser too, and other sites can't show the page in a frame.
- **Names from your router.** To open the page as `aok-blinds.lan` or another name your router or local DNS gives the bridge, add it under *Settings → Device → Other names* (up to 4, separated by commas; from 1.9.0). Only the admin can change the list. Add only names your own network answers: each one is a name the bridge trusts.
- **The setup Wi-Fi is open** (no Wi-Fi password), because people flash from the browser and have no way to read a printed code. It appears on first start, and again if the bridge can't join your Wi-Fi for 45 s. While it's up, anyone in range can join it and open the page. From 1.10.2, once the bridge has a Wi-Fi network saved, the setup Wi-Fi can't change any settings unless you're signed in as admin there; before 1.10.2, with no admin password, anyone on it could change the Wi-Fi settings and take the bridge off your network. First-time setup (no network saved yet) works as before. To change the saved Wi-Fi without signing in, for example after typing the password wrong or getting a new router, use the [web installer](https://blinds.maller.com.au/) over USB: it sets the Wi-Fi with Improv and keeps your settings if you choose not to erase. Set a password, and keep the bridge within range of your Wi-Fi.
- **Firmware files are checked, not signed (from 1.12.0).** An upload has to be this project's firmware for this chip and board. That catches the wrong file. It doesn't prove who made it, so download firmware only from this project's releases.

## Reset and removal

- **Factory reset:** erase the flash and install again. In the [web installer](https://blinds.maller.com.au/) choose *Erase device* when it asks, or run `esptool.py erase_flash` and then flash the factory file. This clears the Wi-Fi, admin password, remote codes and blinds. *Restore from file* puts back a backup.
- **Remove from Home Assistant:**
  1. Unplug the bridge first, or it publishes everything again when it reconnects.
  2. Clear the retained discovery and state messages from the broker. With the Mosquitto clients installed (base topic `aok_blinds`, discovery prefix `homeassistant`):
     ```bash
     mosquitto_sub -h homeassistant.local -u USER -P PASS -t 'homeassistant/+/+/config' -t 'aok_blinds/#' \
       --retained-only -W 3 -F '%t' | grep -E '^homeassistant/.*/aok_blinds|^aok_blinds/' |
       while read -r t; do mosquitto_pub -h homeassistant.local -u USER -P PASS -t "$t" -r -n; done
     ```
     MQTT Explorer can do the same by hand: delete each retained topic under `homeassistant/` that has `aok_blinds` in it, and everything under `aok_blinds/`.
  3. In Home Assistant, open *Settings → Devices & services → MQTT*, and delete the bridge and its blinds if any are left.

## Troubleshooting

- **Serial log.** Connect the ESP32 by USB and open a serial monitor at 115200 baud (`pio device monitor`, or *Logs & console* in the web installer). The bridge prints what it's doing from the moment it starts, including Wi-Fi and MQTT errors. The *Logs* tab shows the last 120 events once it's on the network.
- **Safe mode.** After three crashes in a row the bridge starts without the radio and MQTT, so its page, logs and updates still work. Check the logs, fix the setting or update the firmware, then restart it from the page. It starts normally after that restart.
- **MQTT login.** If the Home Assistant card says the username or password is wrong, the broker refused the login. For the Mosquitto add-on, use a Home Assistant user (or one in the add-on's *Logins*), not `homeassistant` or `addons`, which are reserved. *Test connection* tries the settings before you save them.
- **"Refused: open the bridge by its IP address or its .local name".** From 1.8.0 the bridge only answers its IP address, `aok-blinds.local` (or the device name you set) and the setup Wi-Fi address. A name from your router, such as `aok-blinds.lan`, is refused. Use the IP address or the `.local` name, or from 1.9.0 add the name under *Settings → Device → Other names*.
- **"Set an admin password first".** You're on 1.8.0 or later with no admin password. Set one in the banner at the top of the page.
- **Home Assistant says the cover's configuration is invalid** (before 1.8.0): update the firmware. Older versions sent two availability settings that Home Assistant now refuses.

## How the protocol works

[docs/protocol.md](docs/protocol.md) covers the frame layout, timings and channel encoding. It also explains the checksum that lets one press of each button address every channel. If you have a remote that behaves differently, please open an issue with the frames from the *Activity* tab.

## Tested with

- Motolux roller blinds with an AC127-06L 6-channel remote. Learning, up, down, stop, positions, calibration and pairing to the bridge's own ID all work.
- Groups work on the same blinds too (one frame with many channels), also with one blind locked or in for wind.
- Not yet tested: remotes other than the AC127, and moving real blinds from an ESP32-S3 or Ethernet (WT32-ETH01) board.

## Limits

- The motors don't report their position. Positions are estimated from travel time. If a blind is moved some other way, use *Mark as open/closed*.
- Only A-OK's 64-bit remotes are supported. Older formats show in the Activity tab but can't be sent.

## Development

The firmware is built on the Arduino core 2.x (`espressif32@6.12.0`). Moving to Arduino core 3 (pioarduino) is planned; until then the platform stays pinned.

```bash
pio run -e hw395                       # build (ui/index.html is gzipped into the firmware automatically)
tools/package.sh . dist                # factory + OTA images for ESP32, WT32-ETH01 and ESP32-S3
g++ -std=c++17 -I include test/test_protocol.cpp -o /tmp/t && /tmp/t   # protocol round-trip tests
g++ -std=c++17 -I include test/test_logic.cpp -o /tmp/l && /tmp/l      # drift correction and host name checks (test_sun, test_somfy the same way)
test/run_bridge.sh                                                       # the whole firmware on your computer, after a build
python3 tools/mock_bridge.py           # fake bridge API at http://localhost:8099 for working on the page
```

| Path | What's there |
|---|---|
| `src/main.cpp` | Firmware: radio, position model, MQTT, web API, Improv |
| `include/aok_protocol.h` | Protocol encode/decode, header-only and host-testable |
| `include/aok_drift.h`, `include/aok_hosts.h`, `include/aok_pairing.h` | Drift-correction decisions, the extra host name checks and the own-ID choice, host-tested by `test/test_logic.cpp` |
| `include/aok_hold.h`, `include/aok_request.h`, `include/aok_firmware.h`, `include/aok_pins.h` | Which blinds a group leaves out, web request limits, firmware file and GPIO checks, host-tested by `test/test_logic.cpp` and `test/test_bridge.cpp` |
| `ui/index.html` | The web dashboard |
| `esphome/` | ESPHome component and example |
| `site/` | Web installer (deployed to GitHub Pages by the release workflow). ESP Web Tools 10.5.2 is served from `site/vendor/`, copied from the npm package after checking it against the registry's sha512 |

Releases are automatic. Bump `FW_VERSION` in `src/main.cpp`, add a section to [CHANGELOG.md](CHANGELOG.md), and push to `main`. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- The A-OK frame format and checksum rules were first worked out by **pgnehm** in [ESP32-Orvibo-A-OK-HomeAssistant-Blind-Bridge](https://github.com/pgnehm/ESP32-Orvibo-A-OK-HomeAssistant-Blind-Bridge). This project is a separate implementation built on that research.
- CC1101 driver: [SmartRC-CC1101-Driver-Lib](https://github.com/LSatan/SmartRC-CC1101-Driver-Lib) by Little Satan (MIT).
- Web installer: [ESP Web Tools](https://esphome.github.io/esp-web-tools/).

## Licence

[MIT](LICENSE) © 2026 Oliver Maller
