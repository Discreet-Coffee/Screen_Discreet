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
  `/api/config` (see `screen_discreet_net.h`). It never sends or receives the Wi-Fi details.

## Secrets

Wi-Fi details are in `screen_discreet_wifi_secrets.h`, which `.gitignore` keeps off GitHub.
Never put a real name or password in any other file. `screen_discreet_wifi_secrets_example.h`
holds placeholders. If that file is ever renamed, update `.gitignore` first.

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
