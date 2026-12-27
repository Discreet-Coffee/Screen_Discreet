# Discreet Screen: project context for Claude Code

The touchscreen for the Discreet coffee machine controller, built by Skorch (not a
professional embedded developer, so explain things in plain English).

- Board: **Waveshare ESP32-S3 Touch LCD 7B** (1024 x 600), LVGL 8.4.
- Build: Waveshare's **esp32-XIP 3.1.1** board package (in the IDE's Arduino15 folder), not the
  machine's 2.0.17 and not the IDE's standard 3.3.12. FQBN:
  `esp32-XIP-3.1.1:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc,FlashMode=qio`
  Compile with arduino-cli using a config whose `user` folder is empty, plus
  `--libraries <workspace>/libraries/screen_libraries`, so only the screen's libraries are seen.
  A full build takes about 4 minutes (LVGL). Build with `--clean` before flashing.
- Version: `SCREEN_VERSION` in `screen_discreet_version.h` (V1.x.y), shown with the machine's
  version and memory readings at the bottom of the Settings pages. Add 1 to the last number for
  every flashed build; never change the middle number without asking Skorch.
- File names: every file in the sketch starts with `screen_discreet_` (except the `.ino`,
  which must match its folder), so they are never confused with the machine's files.
- Libraries: `../../libraries/screen_libraries/` (in the workspace, outside git) only (LVGL 8.4.0 + `lv_conf.h`, ArduinoJson 7.4.3,
  Screen Libs from Waveshare). Never use `../../libraries/discreet_libraries/`.
- Git: its own repository, https://github.com/Discreet-Coffee/Screen_Discreet

## Tests, and seeing the pages without the touchscreen (2026-12-23)

`bash tests/run_all.sh` in WSL (from Windows: `tools/run_screen_tests_wsl.sh` in the workspace) draws every page and card on
the PC with the real drawing code, presses the real buttons, and saves pictures in `tests/out/` (dark mode in `out/dark/`).
Expect `== 4 of 4 passed ==`. **After any change to a page: run it and look at the pictures.** Add a scene to `tests/scenes.cpp`
for every new page or card. It found, on its first day, that the screen could freeze: LVGL's 128 KB ran out after opening a few
pages (V1.4.16 and older), and V1.5.0 with the tank cards would have crashed on opening the profile editor. LVGL now has 512 KB
in PSRAM (`lvgl_settings/lv_conf.h`, BUILDING.md); the test fails when the pages take over 70% of it. It can't test the Wi-Fi code,
the photo frame, the touch panel, or how fast it draws.

## Branches and commits (Skorch, 2026-12-21)

- `main` = the last public release (what builders get). `dev` = all work in progress: commit
  here. When the dev work is finished and released, dev is merged into main. A short-lived
  branch only for an experiment that might be thrown away. On GitHub, main, dev and the `v*`
  tags cannot be deleted or force-pushed (rulesets), so history is never lost.
- Commit subjects: a flashed version is "V2.x.y: what it does" (screen "V1.x.y: ..."); anything
  else is "fix: / feat: / docs: / test: / chore: what it does". Every code change has a body
  saying why and how it was tested.

## Every version: changelog, commit, tag (Skorch, 2026-12-21)

Each flashed version gets an entry in CHANGELOG.md (what changed, why, checked, the machine
version it needs), one commit named "V1.x.y: ..." and an annotated tag `v1.x.y`, pushed with
the branch.

## Ring fence

This project is separate from the machine firmware (`../Discreet_V2.0/`, its own repo).
- Only change this code when Skorch asks for screen work.
- Never copy files between the two projects, and never share libraries.
- The screen talks to the machine only through the machine's standard `/api/...` addresses
  (since 2026-12-02): `/api/status`, `/api/alerts`, `/api/adjust`, `/api/command` and
  `/api/config` (see `screen_discreet_net.h`), and since V1.3.1 `/api/wifi`: MACHINE WI-FI
  (Settings > WI-FI) sends the machine new Wi-Fi details (Skorch's decision, 2026-12-09). It
  never reads the machine's Wi-Fi details back.

## Licence

Non-commercial: PolyForm Noncommercial 1.0.0 (Skorch, 2026-12-23, from V1.5.0). Never call the project open source, and never add a
library or code under the GPL: it could not be shared under these terms. New libraries go in THIRD_PARTY_LICENSES.md.

## Secrets

Since V1.2.0 there are no Wi-Fi details in the code: they are chosen on the touchscreen (the
Wi-Fi setup screen, the "Wi-Fi setup" section of `screen_discreet_ui.cpp`; it opens by itself
when none are saved, and from Settings > WI-FI, the No Wi-Fi banner and pop-up) and kept in
Preferences ("discreet": wifiSsid, wifiPass), saved only once they have joined. A screen
updated from an older version reuses the network the Wi-Fi chip remembers. So the firmware
file can be published (full flash image on the GitHub Release). Still check any .bin for a
real Wi-Fi name or password before publishing it. `.gitignore` still lists the old
`screen_discreet_wifi_secrets.h`, in case an old copy is lying around: it is no longer used.

## Alerts

The screen pops up the machine's errors (OK button, then a red banner while active) and
shows heads-ups and good news at the top for 3 s, plus its own "No Wi-Fi" and "Machine not found"
(after 5 s). Same rules as the machine's web page (`alerts.js`). Code: the alerts section
of `screen_discreet_ui.cpp`.

## Limits and calibration

The setting limits come from the machine (`/api/limits`, read once it is found; the same
values are built in as a fallback). Pages (Skorch, 2026-12-20, V1.4.9): the Settings tab (called Defaults, then Tuning until 2026-12-24; the code still says tuning) has brew temp,
steam temp, brew weight, SAVE; PID, ADVANCED, Wi-Fi, dark mode (V1.4.10). PID: Kp, Ki, Kd, SAVE; PID only, BACK.
ADVANCED: temp offset, weight offset, graph time, SAVE; scale calibration (always 400 g), the OPV
check (TEST OPV: a full-screen card, `opv_` code, `/api/opvcheck`, machine V2.3.8+), PREDICTED WEIGHT
(V1.4.11, machine V2.3.9: "Use predicted weight", off by default, switching it on shows a warning
`pw_warn_`, saved with SAVE; CALIBRATE opens a full-screen card, `pwc_` code, `net_pcal_` calls,
`/api/flowtest`), BACK. V1.4.13 (machine V2.3.12, learning): the second switch is LEARNING, sent at once
(`{"action":"log"}`), read from the status `predictAsk` (learning, shots, need, done); locked on during the
first 5 shots. After a learning shot, once the brew switch is off, the `pd_` pop-up asks what was in the cup
(no scale, `/api/predict`) or reports the scale's weight against the prediction (OK = skip); after the first
5, I'M HAPPY saves and switches learning off. The Brew page has PROFILES at the top and TARE and FLUSH at the bottom (Pause never worked mid-shot and is gone). Flush mode is a full-screen card (`flush_` code in `screen_discreet_ui.cpp`); error E10 gets a CONTINUE WITH SHOT button in the pop-up.

V1.4.14 (machine V2.3.13): the scale tile is 3-WAY VALVE / LOAD CELL with the relay switch (`relay_cb`, commands
`valveRelayOn`/`Off`; the OPV check and predicted weight need it on). NEW INSTALL above BACK on ADVANCED opens the
`inst_` card (`/api/installtest`, `net_inst_` calls); it is read only while open, and the machine stops heating if
nobody asks for 5 minutes. `maint_`: a shot in Maintenance waits for CANCEL or CONTINUE. `note_show()` is a small
message with OK. V1.5.2 (machine V2.4.2): `steam_`, the card while steam is on, with its own two-minute graph (fed all the time by
`steam_point`; since V1.5.3 with the boiler pressure, `steam.boilerBar`); it follows the status `steam` (`steamState`), and the flush screen shows the boiler's temperature. V1.4.15: the card's status (`g_instStatus`) is under START. The profile list's first `builtIn` names (Maintenance) cannot be edited or deleted.

## Open work

In the machine repo's `TODO.md`, which lists both projects' open points.

## The machine's own Wi-Fi (V1.3.0, needs machine V2.2.0)

With no Wi-Fi, or when it can't join yours, the machine runs its own network "Discreet Coffee"
(password "discreetcoffee"; `OWN_WIFI_NAME` in `screen_discreet_config.h`, must match the
machine's `config.h`). The screen tries your saved Wi-Fi first, then that network; and if it
is on your Wi-Fi but the machine hasn't been found there for 15 s, it tries the machine's
network (at most once a minute). On it, the machine is the gateway (192.168.4.1) and the top
bar says "Online - direct". From the machine's `/api/status` "wifi": an amber pop-up with OK
while the machine is on its own network, and "Your Wi-Fi is back" with STAY / SWITCH BACK
(commands `wifiStayOwn` / `wifiUseHome`; SWITCH BACK needs the screen to know your Wi-Fi, else
it opens Wi-Fi setup first). Wi-Fi setup no longer opens by itself unless neither network is
found for 30 s, and "Discreet Coffee" in its list can't be saved as your Wi-Fi. Updates over
Wi-Fi restart whenever the screen's network changes. Tested by Skorch 2026-12-09: all worked.

V1.3.3 (2026-12-10): Wi-Fi scan fix, kept here as a warning. A new screen with nothing
saved, near a machine already on home Wi-Fi, listed no networks at all (a builder's report): the
Wi-Fi library retries "network not found" in the background for ever (auto-reconnect), so the chip
was always busy joining "Discreet Coffee" and every scan failed. Now a failed join is stopped
(`stopJoining()`: auto-reconnect off, disconnect; joinWait turns it back on for the next join), and
the scan waits for the chip and tries up to 3 times, printing "[net] Wi-Fi scan" to the serial port.
Workaround on older versions: a phone hotspot named "Discreet Coffee", password "discreetcoffee".
Released 2026-12-10 as v1.3.3 (Latest; the website's screen download points at it). The release's
full flash file is the arduino-cli `.ino.merged.bin` with the trailing blank (0xFF) space cut off
at the next 4 KB after the app (1.5 MB, not 16 MB): same bytes, and esptool-js "Erase all" wipes
the rest. Do the same for future releases.

## Photo frame (2026-12-17, branch `photo-frame`, built, not flashed or tested)

Skorch's design, asked one question at a time: when the machine has been out of reach for 1 minute
(switched off; the screen has its own USB supply) and nobody has touched the screen for 1 minute, the
screen shows the `.jpg`/`.jpeg` photos in the root of its own SD card: shuffled (no repeats until all
have shown), 10 s each, the whole photo with black bars, a short fade through black. The machine
coming back stops it, and since 2026-12-23 (V1.5.0) so does a tap: Skorch could not get to the Wi-Fi page past it. They start
again after a minute with no touch.
No card or no photos: nothing changes (it looks again every minute). Card FAT32 only (exFAT is off in
this board package). Up to 1,000 photos; phone photos are turned by their EXIF tag; progressive JPEGs
are skipped. Code: `screen_discreet_photos.cpp` (a "photos" task on core 0 decodes with the chip's ROM
JPEG decoder into one of two 1024x600 pictures in PSRAM while the other shows, on `lv_layer_sys()`),
`screen_discreet_photo_fit.h` (fit, turn and EXIF maths, checked on a PC), settings `PHOTO_...` in
`screen_discreet_config.h`. `photos_status()` (in the photos file) gives a "Photos: ..." line saying why
nothing shows; it is off the info bar since V1.4.6. SD slot: MOSI 11, SCK 12, MISO 13, card select EXIO4 on the IO extension,
held low (the card runs with no CS pin of its own). Memory (about 2.5 MB PSRAM) and the card are used
only while it runs. A firmware update hides it (`photos_hold`).
