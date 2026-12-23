# Building and flashing (the maintainer's setup)

Builders only need the README (flash a release, or build in the Arduino IDE). This page is the
exact recipe used to make each version, so any tagged version can be rebuilt on a new PC:
`git checkout v1.4.12`, then the steps below.

## Folder layout

```
<workspace>/
  GIT/Screen_Discreet/             this repository
  libraries/screen_libraries/      LVGL 8.4.0 + lv_conf.h (a copy of lvgl_settings/lv_conf.h), ArduinoJson 7.4.3, Screen Libs (Waveshare)
  tools/screen_build/              made by the script: build output and logs (outside git)
```

Never use the machine's libraries (`libraries/discreet_libraries`).

## One-off setup

1. Install the Arduino IDE and Waveshare's **esp32-XIP 3.1.1** board package in it (the board
   "Waveshare ESP32S3 XIP"; not Espressif's 3.3.x and not the machine's 2.0.17).
2. Put the screen's libraries in `<workspace>/libraries/screen_libraries/`.

## LVGL's settings (`lvgl_settings/lv_conf.h`)

LVGL has its own block of memory for everything on the screen. As standard that is 128 KB of the chip's small internal
memory, and when it runs out the screen freezes. All the pages and cards together take about 185 KB (measured 2026-12-23,
`tests/run_all.sh`), so since V1.5.0 LVGL has 512 KB of the board's 8 MB PSRAM, and restarts the screen instead of freezing
if something still goes wrong. The code refuses to build with less than 384 KB. After changing the file, copy it to
`libraries/screen_libraries/` too: the build script checks that the two are the same.

## The tests

`bash tests/run_all.sh` in WSL: draws every page on the PC, presses the buttons, and checks the text and the memory
(`tests/README.md`). About 3 minutes; the pictures are in `tests/out/`. GitHub runs it on every push. Look at the pictures
after any change to a page.

## Every build

`bash tools/build_screen.sh <label> [clean]` (Git Bash, from this repository). It uses the IDE's
board packages with an empty Arduino user folder, so only the screen's libraries are seen, and
writes the firmware to `<workspace>/tools/screen_build/sb/Screen_Discreet.ino.bin` and the log to
`tools/screen_build/logs/screen_<label>.log`. The script maps drives V: (the workspace) and U: (the
folder that holds Arduino15), so no personal folder name ends up in the .bin; it refuses one that has any. Build with `clean` before flashing (about 4
minutes). Expect `sketch_warnings=0`.

## The full flash file for a release

Take `Screen_Discreet.ino.merged.bin` from the build folder and cut off the blank space (0xFF) from the
next 4 KB after the app: 1.7 MB instead of 16 MB, the same bytes. Check that 0x9000 to 0xE000 is blank
(that is where a saved Wi-Fi would be).

## Flashing over Wi-Fi

```
<Arduino15>/packages/esp32-XIP-3.1.1/hardware/esp32/3.1.1/tools/espota.exe -i <screen address> -I <this PC's address> -a <update password> -f <workspace>/tools/screen_build/sb/Screen_Discreet.ino.bin -r
```

Find the screen with `arp -a` (it answers as `discreet-screen`). "No response" is usually a
Windows firewall pop-up on the PC.

## Every flashed version

See CLAUDE.md, "Every version": a CHANGELOG.md entry, a "V1.x.y: ..." commit and a `v1.x.y` tag.
