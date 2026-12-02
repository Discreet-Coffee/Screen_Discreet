# Discreet Screen: project context for Claude Code

The touchscreen for the Discreet coffee machine controller, built by Skorch (not a
professional embedded developer, so explain things in plain English).

- Board: **Waveshare ESP32-S3 Touch LCD 7B** (1024 x 600), LVGL 8.4.
- Build: ESP32 Arduino core **3.3.12** (not the machine's 2.0.17).
- Libraries: `../../libraries/screen_libraries/` (in the workspace, outside git) only (LVGL 8.4.0 + `lv_conf.h`, ArduinoJson 7.4.3,
  Screen Libs from Waveshare). Never use `../../libraries/discreet_libraries/`.
- Git: its own repository, https://github.com/Discreet-Coffee/Screen_Discreet

## Ring fence

This project is separate from the machine firmware (`../Discreet_V2.0/`, its own repo).
- Only change this code when Skorch asks for screen work.
- Never copy files between the two projects, and never share libraries.
- The screen talks to the machine only through the machine's web addresses. It still
  uses the OLD addresses (`/getValues`, `/adjust?var=&val=`, `/getConfig`, ...). The
  machine keeps them in `web_legacy.cpp` until the screen moves to the `/api/...` ones.

## Secrets

Wi-Fi details are in `wifi_secrets.h`, which `.gitignore` keeps off GitHub. Never put a
real name or password in any other file. `wifi_secrets_example.h` holds placeholders.

## Open work (from the machine side)

Move to POST requests and the `/api/...` addresses, add a load cell calibrate screen,
and match the screen's limits to `/api/limits` (the screen currently allows Kp to 500,
steam to 170, offset to -30 and weight offset to 20, wider than the machine accepts).
