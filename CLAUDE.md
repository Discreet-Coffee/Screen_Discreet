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
  version and memory readings at the bottom of Defaults and Tuning. Add 1 to the last number for
  every flashed build; never change the middle number without asking Skorch.
- File names: every file in the sketch starts with `screen_discreet_` (except the `.ino`,
  which must match its folder), so they are never confused with the machine's files.
- Libraries: `../../libraries/screen_libraries/` (in the workspace, outside git) only (LVGL 8.4.0 + `lv_conf.h`, ArduinoJson 7.4.3,
  Screen Libs from Waveshare). Never use `../../libraries/discreet_libraries/`.
- Git: its own repository, https://github.com/Discreet-Coffee/Screen_Discreet

## Ring fence

This project is separate from the machine firmware (`../Discreet_V2.0/`, its own repo).
- Only change this code when Skorch asks for screen work.
- Never copy files between the two projects, and never share libraries.
- The screen talks to the machine only through the machine's standard `/api/...` addresses
  (since 2026-12-02): `/api/status`, `/api/alerts`, `/api/adjust`, `/api/command` and
  `/api/config` (see `screen_discreet_net.h`), and since V1.3.1 `/api/wifi`: MACHINE WI-FI
  (Defaults > WI-FI) sends the machine new Wi-Fi details (Skorch's decision, 2026-12-09). It
  never reads the machine's Wi-Fi details back.

## Secrets

Since V1.2.0 there are no Wi-Fi details in the code: they are chosen on the touchscreen (the
Wi-Fi setup screen, the "Wi-Fi setup" section of `screen_discreet_ui.cpp`; it opens by itself
when none are saved, and from Defaults > WI-FI, the No Wi-Fi banner and pop-up) and kept in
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

## Pressure profiles

The Profiles tab lists the profiles on the machine (Classic first) with a graph of the
chosen one, and Use / Edit / Copy / Delete, + New and From template. The editor (page 5,
no tab: the Profiles tab stays lit and leads back, dropping unsaved changes) has the name
(on-screen keyboard), temperature, stop weight, dump or ramp down, the graph and a row
of step cards; tapping a card opens the step panel. The machine checks every profile it
is sent (its profile.h) and the screen shows its reason if it refuses one. The Brew
page's profile line opens the Profiles tab, and the Controls tiles a profile sets are
greyed out. Code: the "pressure profiles" section of `screen_discreet_ui.cpp`, and the
profile calls in `screen_discreet_net.cpp`.

## Limits and calibration

The setting limits come from the machine (`/api/limits`, read once it is found; the same
values are built in as a fallback). The Defaults page has a scale calibration card that
always uses 400 g. The Brew page has PROFILES at the top and TARE and FLUSH at the bottom (Pause never worked mid-shot and is gone). Flush mode is a full-screen card (`flush_` code in `screen_discreet_ui.cpp`); error E10 gets a CONTINUE WITH SHOT button in the pop-up.

## Open work

Skorch will check the screen against
`docs/machine_test_checklist.html` in the machine repo (sections P and S).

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

V1.3.1 (needs machine V2.2.1): the top bar says "Discreet AP" on the machine's network. The
Wi-Fi setup screen has MACHINE WI-FI: the same list, but the details go to the machine
(`net_machine_wifi`, POST `/api/wifi`), which saves and joins them at once while keeping
"Discreet Coffee" on. The screen follows `wifi.tryId` / `wifi.tryState` in `/api/status`: joined,
it saves the same network for itself and moves to it (the machine closes its own network 15 s
later); failed, nothing changes. Until then the screen also tries that network if the
machine's disappears. Released 2026-12-09 (v1.3.1, full flash file on the Release); MACHINE WI-FI tested by Skorch the same day: wrong password, right password, restart; all worked.

V1.3.2 (2026-12-09, flashed to Skorch's screen, not tested yet): when Wi-Fi setup opened by itself (nothing saved,
no network for 30 s, e.g. the screen switched on before the machine), it scans again every 15 s
and closes by itself once "Discreet Coffee" appears, so the screen joins the machine. It stays
open once the user taps a network or MACHINE WI-FI, and is never closed when opened by hand.

V1.3.3 (2026-12-10, built, not flashed or tested yet): Wi-Fi scan fix. A new screen with nothing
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

V1.4.0 (2026-12-11, in development on the `dev` branch, `main` stays at the released version: not flashed or tested; needs machine
V2.3.0): predicted weight. The weight tile shows PREDICT when the machine predicts the weight with no
scale (`/api/status` scaleSource "predict"), and has an ON/OFF switch bottom left (commands
`weightOn` / `weightOff`, saved on the machine, ignored while the brew switch is on; WEIGHT OFF on the
label). E10's button says CONTINUE WITH PREDICT when the machine's advice mentions predicted weight
(once its numbers are measured), else CONTINUE WITH SHOT. App file in the workspace:
`tools/test_round_V2.3.0/Screen_Discreet_V1.4.0_app.bin`.

## Photo frame (2026-12-17, branch `photo-frame`, built, not flashed or tested)

Skorch's design, asked one question at a time: when the machine has been out of reach for 1 minute
(switched off; the screen has its own USB supply) and nobody has touched the screen for 1 minute, the
screen shows the `.jpg`/`.jpeg` photos in the root of its own SD card: shuffled (no repeats until all
have shown), 10 s each, the whole photo with black bars, a short fade through black. Only the machine
coming back stops it; taps do nothing (no on/off switch: Skorch switches the screen off at the wall).
No card or no photos: nothing changes (it looks again every minute). Card FAT32 only (exFAT is off in
this board package). Up to 1,000 photos; phone photos are turned by their EXIF tag; progressive JPEGs
are skipped. Code: `screen_discreet_photos.cpp` (a "photos" task on core 0 decodes with the chip's ROM
JPEG decoder into one of two 1024x600 pictures in PSRAM while the other shows, on `lv_layer_sys()`),
`screen_discreet_photo_fit.h` (fit, turn and EXIF maths, checked on a PC), settings `PHOTO_...` in
`screen_discreet_config.h`. `photos_status()` (in the photos file) gives a "Photos: ..." line saying why
nothing shows; it is off the info bar since V1.4.6. SD slot: MOSI 11, SCK 12, MISO 13, card select EXIO4 on the IO extension,
held low (the card runs with no CS pin of its own). Memory (about 2.5 MB PSRAM) and the card are used
only while it runs. A firmware update hides it (`photos_hold`).
