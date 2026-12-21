# Building and flashing (the maintainer's setup)

Builders only need the README (flash a release, or build in the Arduino IDE). This page is the
exact recipe used to make each version, so any tagged version can be rebuilt on a new PC:
`git checkout v1.4.12`, then the steps below.

## Folder layout

```
<workspace>/
  GIT/Screen_Discreet/             this repository
  libraries/screen_libraries/      LVGL 8.4.0 + lv_conf.h, ArduinoJson 7.4.3, Screen Libs (Waveshare)
  tools/screen_build/              made by the script: build output and logs (outside git)
```

Never use the machine's libraries (`libraries/discreet_libraries`).

## One-off setup

1. Install the Arduino IDE and Waveshare's **esp32-XIP 3.1.1** board package in it (the board
   "Waveshare ESP32S3 XIP"; not Espressif's 3.3.x and not the machine's 2.0.17).
2. Put the screen's libraries in `<workspace>/libraries/screen_libraries/`.

## Every build

`bash tools/build_screen.sh <label> [clean]` (Git Bash, from this repository). It uses the IDE's
board packages with an empty Arduino user folder, so only the screen's libraries are seen, and
writes the firmware to `<workspace>/tools/screen_build/sb/Screen_Discreet.ino.bin` and the log to
`tools/screen_build/logs/screen_<label>.log`. Build with `clean` before flashing (about 4
minutes). Expect `sketch_warnings=0`.

## Flashing over Wi-Fi

```
<Arduino15>/packages/esp32-XIP-3.1.1/hardware/esp32/3.1.1/tools/espota.exe -i <screen address> -I <this PC's address> -a <update password> -f <workspace>/tools/screen_build/sb/Screen_Discreet.ino.bin -r
```

Find the screen with `arp -a` (it answers as `discreet-screen`). "No response" is usually a
Windows firewall pop-up on the PC.

## Every flashed version

See CLAUDE.md, "Every version": a CHANGELOG.md entry, a "V1.x.y: ..." commit and a `v1.x.y` tag.
