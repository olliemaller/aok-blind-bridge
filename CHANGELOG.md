# Changelog

## [1.12.0] - Unreleased

### Fixed
- **Stop also cancels moves that were waiting.** Turning a blind round sends Stop, waits 0.7 s, then sends the other direction, and a move to a position from an unknown one goes to an end first. *Stop* for all blinds, for a group, for channels, or on the hand remote stopped the motor but left that second move waiting, so the blind set off again by itself. Any Stop now drops the waiting moves of every blind and group it reaches (except an awning's way in for wind, see below), and a hand remote press the repeater hasn't passed on yet. Stopping one blind of a group cancels the group's waiting move.
- **A newer move replaces one that was waiting.** *Close* for all blinds, a group or channels, or on the hand remote, right after turning a blind round closed it and then sent it off to the older target. The same goes for a press the repeater hasn't passed on yet; blinds the newer move leaves out still get that press.
- **Turning a blind round to a part-way position gets it there.** The timed Stop went out right after the new move started, so the blind moved for about half a second and the bridge showed it at the target.
- **An awning that's out always comes in for wind.** It relies on the position the bridge knows: if the bridge counts it as closed, the wind alarm sends nothing, so use *Close* for all blinds if it's still out. A group's timed Stop, a Stop for more than the awning itself, or a press on the hand remote during the 0.7 s before it turns round could leave it out. While the wind alarm is on it can now also be closed by hand, all the way, even when it's locked. Every other move is still refused, and an open window doesn't stop it on its way in.
- A blind that's locked while its group is moving stops at the group's next command or timed Stop.
- **Groups respect each blind's own lock, open window and wind alarm.** A group only looked at its own, so closing a group closed a locked blind in it, or one over an open window, and could send out an awning that was in for wind. The group now moves its other blinds, leaves the held ones out, and says which: in the page, in the log, and as `note` in the API's answer. It answers with an error only when every blind in it is held. Scenes, schedules, *All blinds*, `channels/set`, the channel test and calibration follow the same rule. Stop still goes to every blind.
- A blind that starts a move of its own while its group is moving, such as an awning coming in for wind, isn't stopped by the group's timed Stop any more.
- A move that was waiting checks the lock, window and wind again before it starts.
- Restoring a backup used most of the main task's memory (stack). It now has 16 KB instead of 8.
- **MQTT works on an Ethernet cable alone.** The WT32-ETH01 build only connected to the broker, searched for it and tested it while Wi-Fi was connected too.
- Blinds or schedules too large to store are refused with a message. Before, they seemed to save and were gone after the next restart.
- **Pairing to the bridge's own ID survives a new hand remote.** The own ID borrowed the hand remote's prefix and button codes every time it sent, so learning a different remote (after losing the old one, the case pairing is for) changed what the bridge sent, and motors paired to the own ID stopped answering. The bridge now keeps its own copy of the prefix and codes, taken when the first motor is paired, and saves it with the remote and in backups. Settings from 1.6.0 to 1.10.3 are carried over as they are.
- **A channel only switches to the bridge's ID once you say the motor jogged.** Before, the channel switched as soon as the bridge sent the final Up, whether the motor took it or not; a motor that missed the pairing then ignored the bridge until *Use the hand remote's ID again*. The page now asks *It jogged* or *It didn't*. Until you answer, and after a restart, the channel keeps the hand remote's ID, which the motor still knows.
- Nothing else is sent on a channel while it's being paired (a command from Home Assistant between P, P and Up would spoil the pairing), and a second pairing can't start while one runs.
- Blinds whose channels are all on the bridge's own ID send and stay *online* in Home Assistant while the hand remote is forgotten or half learned.

### Security
- **A web request can't use up the memory or hold up the bridge.** Requests are limited to 24 KB and 5 s, before the password check as well, and blinds still stop on time while one is coming in. After refusing one, the bridge reads on for up to a second, so the browser gets to see why. Before, anyone on the network could restart or block the bridge without a password.
- **The remote's codes aren't shown before there's an admin password.** The status, the settings and the log gave them to anyone on the network, and with them any transmitter can move the blinds.
- **A new MQTT broker address needs the password again.** The saved password was sent to whatever address was entered, also by *Test connection* and after restoring a backup.
- **Backups are checked before anything is restored:** GPIOs, frequency, codes, times, sizes and counts. A file that can't work is refused with the reason and changes nothing, where it could leave the bridge restarting over and over. The settings, blinds, remote and wiring are checked the same way when they're saved.
- **Firmware files are checked for this chip, this project and this board** before the bridge switches to them, and the page says what's wrong. Releases from before 1.12.0 can still go back on. Files aren't signed: this stops the wrong file, not a forged one.
- The page shows a broker's name and a schedule's action as text. A made-up name on the network, or a prepared backup, could run a script in the page.

### Changed
- **Going back to 1.10.3 after learning another hand remote:** download a backup first. 1.10.3 doesn't keep the bridge's own copy of the prefix and codes, so motors paired to the bridge's own ID can stop answering, also after updating again. Restoring the 1.12.0 backup brings the codes back.
- `POST /update` takes the firmware file as the request body (`curl --data-binary @file -H 'Content-Type: application/octet-stream'`), not as a form. After updating, reload a page that was already open.
- **Pairing to the bridge's own ID is no longer experimental.** The ESPHome `aok_rf.pair` stays experimental.

### Added
- `test/run_bridge.sh` runs the whole firmware on a computer, with the framework's own web server and a fake radio, in CI for the ESP32 and WT32-ETH01 builds.
- `POST /api/pair` takes `confirm` and `cancel`. The state's `pairing.confirm` is the channel waiting for an answer (0 for none).
- Host test for picking the own ID (`test/test_logic.cpp`, `include/aok_pairing.h`).

## [1.10.3] - 2026-12-07

### Fixed
- **Check for updates installs the right file on ESP32-S3 boards.** The bridge only knew the classic ESP32 and the WT32-ETH01 Ethernet builds, so an ESP32-S3 bridge downloaded the classic ESP32 update file, which it can't run. Each build now knows which one it is (ESP32, ESP32-S3 or WT32-ETH01) and asks the update manifest for its own file. The manifest lists the ESP32-S3 file as `ota_s3`. An ESP32-S3 bridge on 1.10.2 or older still asks for the classic file: update it once by uploading `aok-blind-bridge-1.10.3-s3-ota.bin` in *Settings → Firmware*, or over USB with the web installer.
- Host test `test/test_logic.cpp` checks each build's manifest key and that the release workflow publishes it, for all three builds, in CI.

## [1.10.2] - 2026-12-05

### Fixed
- **The bridge rejoins your Wi-Fi after an outage.** When the Wi-Fi dropped (a router restart, for one), the setup Wi-Fi opened at once instead of after 45 s, and if the router turned the bridge away while it was still starting up, the bridge never tried your network again: it sat in *Setup mode* until it was restarted, which looked like it had forgotten the Wi-Fi password. The saved network and password were never erased. The bridge now keeps trying your network itself, every 15 s, doubling to once a minute, with the setup Wi-Fi open or not, and closes the setup Wi-Fi as soon as it is back on.

### Security
- **The open setup Wi-Fi can't change a saved Wi-Fi.** Without an admin password, anyone who joined the setup Wi-Fi (for example while your router was off) could change the bridge's Wi-Fi network from the page. Once a network is saved, settings changes over the setup Wi-Fi now need a signed-in admin. First-time setup works as before. To change the Wi-Fi without signing in, use the web installer over USB (Improv). The page on your home network is unchanged.
- **The web installer no longer loads code from a CDN.** ESP Web Tools 10.5.2 is served from the installer's own site instead of unpkg.com, copied from the npm package after checking it against the registry's checksum.
- Improv replies can't write past their buffer if a reply ever grows past 250 bytes.

## [1.10.1] - 2026-11-29

### Fixed
- **Updating from the page works.** The check that the uploaded file is ESP32 firmware looked at the start of the second piece of the upload as well as the first, so every update from *Settings → Firmware* (and the *Install* button) was refused with "That file isn't ESP32 firmware". It now checks only the file's first byte. 1.9.0 and 1.10.0 have this bug: update them over USB with the web installer (choose not to erase, so blinds and settings are kept), or, on 1.9.0 only, with espota from a computer on the same network.

### Changed
- **The whole page is black and white**, matching the sign-in screen: black buttons, switches, selected tab and logo tile in light mode, white in dark mode, greys for everything else. Green, amber and red only for status. Links are underlined text, focus rings grey, and time fields now follow dark mode.

## [1.10.0] - 2026-11-29

### Added
- **A sign-in page.** The page has its own sign-in screen instead of the browser's login pop-up. *Keep me signed in on this device* keeps the browser signed in for 30 days, across restarts of the bridge; without it, signing in lasts until 12 hours without use. *Settings → Device → Sign out* signs this browser out.
- **The password never crosses the network.** The page works out a key from the password (PBKDF2-HMAC-SHA256, 10,000 rounds, its own random salt) and signs in by sending HMAC-SHA256 of that key and a one-time code from the bridge. Each code works once, for 2 minutes. Changing the password sends the new key wrapped with the old one, so someone watching the network can't read it. Before, the browser sent the password with every request (Basic auth, base64 over plain http).
- **The bridge no longer stores the password.** Settings keep only the salt and the key. A password saved by 1.9.0 or older is turned into them on the first start of 1.10.0, then removed.
- **Wrong passwords slow down.** After 5 wrong tries from one address, the next waits 30 s, doubling to 15 minutes. A right password, or an hour without a wrong one, resets it.
- The sign-in uses an `HttpOnly`, `SameSite=Strict` cookie, which scripts can't read and other sites can't send. Up to 6 browsers can be signed in at once; a seventh signs out the one used least recently.
- Host test `test/test_auth.cpp` (SHA-256, HMAC and PBKDF2 against FIPS 180-2, RFC 4231 and RFC 7914, plus the sign-in, challenges, sessions and lockout), run in CI.

### Changed
- **Sign in once after updating.** The old browser login doesn't carry over. Your password is the same.
- Changing the password signs every other browser out; the browser that changed it stays signed in. Signing out or changing the password also reconnects every page's live updates with a new token.
- Firmware upload from the page needs a signed-in browser (it needed the password before).
- The page can't be shown in a frame on another site (`X-Frame-Options: DENY` and `frame-ancestors 'none'`).
- The sign-in screen is black and white: a black *Sign in* button and logo in light mode, white in dark mode, with a grey focus ring.

### Removed
- **PlatformIO/espota network updates** and the `hw395_ota` environment. espota sent the update without encryption, checked by the password in a weak digest, and needed the password stored as plain text. Update from the page instead (*Settings → Firmware*), or over USB.

## [1.9.0] - 2026-11-24

### Added
- **Other names for the page.** *Settings → Device → Other names* takes up to 4 extra names (comma-separated), such as a router's `aok-blinds.lan`, that the DNS-rebinding check lets in. Each is checked as a DNS name. Only the admin can change the list. It is saved with the network settings and in backups.
- **Drift correction.** The bridge counts, per blind, the moves that stopped part way since the blind last reached an end stop. After *Re-sync after* of them (10 by default, 0 turns it off), the next move to fully open or closed waits the whole run time before it counts the blind as there. With *Re-sync through an end stop* on (off by default), a move to a middle position goes to the nearer end first and then on. The count is saved with the positions, so it adds no flash writes, and shows as `partial_moves` in the cover's attributes.
- Host test `test/test_logic.cpp` for the drift decisions and the host name checks, run in CI.

### Changed
- **Home Assistant device discovery.** One message per blind on `<prefix>/device/<base>_<blind>/config` and one for the bridge on `<prefix>/device/<base>/config`, with the entities under `cmps`. Each blind is still its own device. The unique IDs haven't changed. The first connection after upgrading sends `{"migrate_discovery":true}` to the old per-entity topics, then the device messages, then clears the old topics, so entities keep their history and aren't created twice. Needs Home Assistant 2025.1 or later.
- The MQTT buffer is 6 kB, to fit a device message.

### Fixed
- Saving scenes now updates Home Assistant straight away. Before, the new scenes only appeared after the next MQTT reconnect.

### Not added
- An "All blinds" entity: Home Assistant's cover group helper does this. The README and `docs/home-assistant.md` show how.
- Sun-based schedules: these were already there (sunrise or sunset with an offset of up to 4 hours).

## [1.8.0] - 2026-11-24

### Security
- **The web page needs an admin password before it does anything but setup.** Until one is set, only Wi-Fi setup, setting the password, the status, the settings form and the logs work. Blind control, MQTT settings, backup, restore, firmware upload (`/update`) and the other settings answer *403* with a message saying to set a password.
- **Upgrading with no password:** Home Assistant and MQTT keep working exactly as before, whatever the web password state is. The page shows a banner with a password form on every tab until you set one, and its other buttons stop working until then. Nothing is lost: blinds, remote, scenes and schedules stay as they were.
- **DNS rebinding blocked:** the API and the live updates on port 81 only answer requests addressed to the bridge's own IP address, its `.local` name or the setup Wi-Fi address.
- **Status needs the login once a password is set:** `/api/state` and the WebSocket on port 81 (which carry the Wi-Fi name and IP address) now need the login. The page passes the WebSocket a token it gets from `/api/state`.
- **Changing or removing the admin password needs the current one.** *Remove password* is under *Settings → Device*.
- The setup Wi-Fi stays open (no Wi-Fi password) so the browser installer keeps working. Without an admin password it only offers setup. The README explains the risk.

### Fixed
- **Home Assistant refused the cover discovery.** Covers sent both an `availability` list and `availability_topic`, which Home Assistant treats as mutually exclusive. Covers now send only the list; every other entity sends only `availability_topic`.
- **The frequency scan no longer freezes the bridge for about 4 seconds.** It runs one step at a time in the background, so the page, MQTT and blind timing keep running. A command sent during the scan stops it with a message. The ESPHome `aok_rf.frequency_scan` works the same way, so ESPHome's loop watchdog isn't hit.
- **MQTT reconnects block for at most about 2 seconds** instead of up to 3 or more, and still never while a blind is moving.
- **Faster MQTT commands:** Wi-Fi power saving is turned off once connected. With it on, the radio sleeps between beacons and each incoming command can wait for the next wake-up.

### Added
- **ESP32-S3 build** (`…-s3-factory.bin` and `…-s3-ota.bin`), built in CI and by `tools/package.sh`.
- The status shows the largest free memory block next to free memory (`heap_max_block`), which shows memory fragmentation.
- README sections on security, reset and removal (factory reset, removing the bridge from Home Assistant and clearing its retained MQTT messages), and troubleshooting (serial log, safe mode, MQTT login).
- A bug report form for GitHub issues.

### Changed
- ArduinoJson (7.4.3) and PubSubClient (2.8) are pinned to exact versions, and CI pins ESPHome to 2026.11.0. The ESPHome component now says clearly that it needs the Arduino framework.
- The firmware stays on `espressif32@6.12.0` (Arduino core 2.x). Moving to Arduino core 3 (pioarduino) is planned.
- The PlatformIO over-the-air target is now `aok-blinds.local` (it was still the old `motolux-blinds.local`).
- Only pairing to the bridge's own ID is experimental; the README now says so.

## [1.7.1] - 2026-11-22

### Fixed
- A schedule set for a time the bridge never saw that day now still runs, as soon as the bridge notices: the hour the clocks go forward for daylight saving (a 02:30 schedule on the first Sunday in October in Australia never ran), or minutes lost to a long firmware update. After a restart only schedules from that minute on run, so a power cut doesn't replay the morning.

## [1.7.0] - 2026-11-21

### Added
- **Somfy RTS motors on the same bridge.** A blind can now be a *Somfy RTS* motor (433.42 MHz) instead of an A-OK one, so a house with both kinds needs one ESP32 and one CC1101. Each Somfy blind gets its own bridge address and rolling code; pair it by holding PROG on its Somfy remote until it jogs, then pressing *Pair*. Positions, calibration, scenes, schedules, locks, the window interlock, wind protection, *All blinds* and Home Assistant discovery work the same as for A-OK blinds. Stop is sent as *My* only while the motor is moving, so a stopped motor is never sent to its My position by accident; set *My position* and the favourite button uses it.
- **Follow a Somfy remote:** the bridge learns a Situo or Telis remote's address (up to 3 per blind) and moves the position when that remote is used. Its presses also fire the *Remote button* event, with `somfy_remote` and `somfy_command`.
- **One receiver for both:** with any Somfy blind set up, the CC1101 listens half way between the A-OK frequency and 433.42 MHz with an 812 kHz bandwidth and decodes both protocols from the same signal. *Receive bandwidth* in the radio settings overrides this. Sending retunes to each motor's exact frequency.
- The Activity tab shows Somfy frames (button, remote address and rolling code).
- `POST /api/somfy` with `pair`, `learn`, `cancel`, `forget_remotes`, `resync` and `send` (raw up/down/my/prog, for testing).

### ESPHome component
- `aok_rf` now has the bridge's radio features: `extra_remotes`, `on_long_press`, an `rssi:` sensor, `repeat_remote`, `aok_rf.frequency_scan`, and pairing to the component's own ID (`own_id`, `own_channels`, `aok_rf.pair`, `program:` in `remote:`).
- New `esphome/full-example.yaml` doing scenes, schedules with sunrise/sunset, named positions, a lock, a window interlock and wind protection in YAML. CI checks and compiles it. The table at the end of `docs/esphome.md` maps each bridge feature to its ESPHome version.

### Notes
- Rolling codes are written to flash before every send and are part of the backup. Restoring a backup never moves a code backwards. *Resync* skips a code ahead by 20, only needed if a motor stops answering after restoring onto a new board.
- The ESPHome `aok_rf` component is still A-OK only. For Somfy in ESPHome use the firmware, or ESPSomfy-RTS.

## [1.6.0] - 2026-11-17

### Added
- **Pair motors to the bridge's own ID (experimental):** the bridge learns your remote's P button when you press it, then *Pair automatically* sends P, P and Up from its own remote ID on a channel. That motor then keeps working from Home Assistant even if the hand remote is lost or replaced. Without the P button learned, press P twice on the hand remote and use *Pair now*. Not yet confirmed on every A-OK motor: if the motor doesn't jog at the end, nothing has changed.
- **Repeater:** *Repeat the hand remote* sends each press again from the bridge, for a motor at the edge of the remote's range.
- **Frequency scan:** hold a remote button and press *Scan*. The bridge measures 433.42 to 434.42 MHz and offers to tune to where your remote is strongest.
- **Tilt** for venetian blinds: set a *Tilt time* and Home Assistant gets a tilt slider (`<base>/<blind>/tilt/set`, or `TILT:<0-100>`).
- **Live updates:** the page gets the state pushed over a WebSocket (port 81) several times a second while blinds move, instead of polling. Polling stays as the fallback.
- **Ethernet build** for the WT32-ETH01 (`…-eth-factory.bin` / `…-eth-ota.bin`). *Check for updates* picks the right build.

## [1.5.0] - 2026-11-17

### Added
- **Scenes:** move several blinds to set positions in one go (up to 8). Each scene appears in Home Assistant as a scene, on the Blinds tab as a button, and over MQTT at `<base>/scene/set`.
- **Schedules on the bridge:** at a time, or at sunrise or sunset with an offset, on chosen days, for all blinds, one blind or a scene (up to 12). They keep working when Home Assistant or the internet is down. Set the location for sunrise and sunset; *Use this device's location* fills it in from a phone.
- **Named positions:** up to four per blind (for example *Privacy 30 %*), as buttons on the blind's menu and in Home Assistant, or `PRESET:<n>` over MQTT.
- **Lock** per blind (menu, Home Assistant switch, or `LOCK`/`UNLOCK`): Home Assistant, scenes, schedules and *All blinds* leave a locked blind alone. The hand remote and Stop still work.
- **Window interlock:** `<base>/<blind>/interlock` `ON` from a window or door sensor stops the blind closing (and stops it if it's closing).
- **Wind protection:** `<base>/wind` `ON` retracts every blind set to *Awning* and holds it there until `OFF`.
- **Other remotes:** *Add another remote* on the Remote tab follows a second hand remote or wall switch (up to 3), so positions stay right whichever remote is used.
- **Long presses:** the remote event fires `open_long`, `close_long` or `stop_long` when a button is held for 1.5 s or more.
- **Signal strength** of every received frame (Activity) and a *Remote signal* sensor in Home Assistant.
- **Any channels over MQTT:** `<base>/channels/set` with `1,3:OPEN` or `2-5:CLOSE`.
- **Per-blind availability** in Home Assistant: a blind shows unavailable while the radio isn't working or the remote isn't learned.
- **Safe mode:** after three crashes in a row the bridge starts without the radio and MQTT, so its page, logs and updates still work. It's back to normal after a restart once fixed.
- Scenes and schedules are included in the backup.

## [1.4.0] - 2026-11-17

### Security
- **Only the bridge's own page can change things.** Before, any website opened on a phone or computer on your network could send the bridge commands, or even new firmware, without you seeing it (cross-site requests). Every change now needs a header that only the bridge's page sends. Other sites can't add it.
- **PlatformIO over-the-air updates need the admin password.** With no password they're now off. Updates from the web page keep working.
- **Firmware uploads are checked as they arrive.** A file that isn't ESP32 firmware, a failed write or a cancelled upload stops straight away with a clear message in the log.
- A warning on the dashboard while no admin password is set.

### Fixed
- **Blinds went past their target when the MQTT broker was down.** The bridge froze for a few seconds each time it retried the broker. If that happened during a "go to 30 %" run, the Stop was sent late. Broker retries now wait until no blind is moving, back off to once a minute, and time out sooner. *Find broker* and *Test connection* wait for the blinds to stop too.
- **A neighbour's remote could wipe remote learning.** A learning session now sticks to the first remote it hears, and the page says when it ignored another one.

### Added
- **Safe reversing.** Asking a moving blind to go the other way now stops it, waits 0.7 s, then reverses, instead of flipping the motor's direction in one go.
- **Reference run.** Asking for a position like 40 % when the bridge doesn't know where the blind is now runs it to the nearer end first, then on to 40 %, instead of refusing.
- **Start-up delay** per blind (*Set up blinds*): the time the motor takes to start after a command. Short moves land closer to the target.

## [1.3.0] - 2026-11-14

### Added
- **Find broker** in *Settings → Home Assistant*: the bridge looks for MQTT brokers on your network (`_mqtt._tcp` services, and Home Assistant itself via `_home-assistant._tcp` or `homeassistant.local`), then checks that port 1883 answers. Click a result to fill in the address. It runs on its own when MQTT isn't set up yet.
- **Test connection**: tries the address, username and password on the page before you save. It says plainly whether the broker can't be reached or rejected the login.

## [1.2.0] - 2026-11-14

First public release.

### Added
- **Web installer** on GitHub Pages: flash from Chrome or Edge, then set Wi-Fi over USB (Improv).
- **Check for updates** in Settings: the page fetches the latest release from GitHub and installs it. The bridge itself doesn't need internet access.
- **ESPHome component** `aok_rf` for people who'd rather run ESPHome ([docs/esphome.md](docs/esphome.md)).
- **All blinds** bar: Open all / Stop / Close all in one radio frame. Also available over MQTT at `<base>/all/set`. *Not yet tested on real motors.*
- **Rooms**: blinds are grouped by room on the dashboard, and Home Assistant suggests that area.
- **Backup and restore** of blinds, remote codes, pins and settings (no passwords).
- **Blind brand** setting for the title, setup Wi-Fi name and Home Assistant names. It defaults to A-OK; upgraded Motolux bridges keep Motolux.
- **Time zone** setting, filled in automatically from the browser.
- MQTT discovery now includes an `origin` block linking to this project.

### Changed
- Frequent polls use a light state (`/api/state?lite=1`). Activity frames and the calibration log are fetched only when they change.
- Positions are saved to flash 3 s after blinds stop, not on every command, to save flash wear.
- The page is cached by the browser with an ETag, so repeat visits are instant.
- New devices default to `aok-blinds` / `aok_blinds` and a `homeassistant.local` broker. Upgraded devices keep their settings.

## [1.1.0] - 2026-11-14

### Added
- New dashboard:
  - **Blinds**: positions animate smoothly while moving, with a drawn window for each blind.
  - **Remote**: learning steps tick off, a channel-to-blind map, and a channel tester.
  - **Set up blinds**: collapsible editors with test buttons.
  - **Calibrate**: live timer, plus a calibration log kept on the device.
  - **Activity**: names buttons the bridge doesn't act on, and separates your remote from other remotes.
  - **Logs**: the last 120 events, downloadable.
  - **Settings**: everything in one place.
- Remembers which channels the remote has used, and offers to add blinds for them.
- NTP time for the log and the calibration history.

## [1.0.2] - 2026-11-14

### Changed
- Renamed to Motolux Blind Bridge in the page, setup Wi-Fi, hostname, MQTT topics and Home Assistant.

## [1.0.1] - 2026-11-14

### Added
- Status chips link to their tabs.
- Wi-Fi scan on the Network tab.

### Fixed
- Captive-portal probes from phones and Windows filled the log with "request handler not found". They're now answered directly.

## [1.0.0] - 2026-11-07

First version:
- Learns the hand remote on the device.
- Follows the remote live.
- Timed positions with separate up and down travel times.
- Groups, favourite position and calibration.
- MQTT discovery for Home Assistant.
- Web setup and a Wi-Fi setup portal.
