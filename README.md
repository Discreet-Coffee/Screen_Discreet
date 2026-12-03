# Discreet Screen

The touchscreen for **Discreet**, the Gaggia Classic controller. It runs on a
**Waveshare ESP32-S3 Touch LCD 7B** (7 inch, 1024 x 600) and talks to the machine
over Wi-Fi: it shows temperature, pressure and the shot graph, and sends the
button presses to the machine.

![Brew screen](preview_brew.png)

## What you need

- A Waveshare ESP32-S3 Touch LCD 7B
- A Discreet machine running **Discreet V2** firmware, on the same Wi-Fi network
  (the screen uses V2's `/api/...` addresses, and shows its error pop-ups)
- The Arduino IDE with Waveshare's **ESP32 XIP board package, version 3.1.1**
  (the board appears as "Waveshare ESP32S3 XIP")
- The screen libraries (from the Discreet Discord, `screen_libraries.zip`):
  - LVGL 8.4.0, with its settings file `lv_conf.h`
  - ArduinoJson 7.4.3
  - Screen Libs (the Waveshare display, touch and I2C drivers)

### Machine still on version 1?

This version needs Discreet V2 on the machine. For a machine running **Discreet
version 1**, use the tag **`v1-compatible`** (backwards compatible with v1):
[download it as a ZIP](https://github.com/Discreet-Coffee/Screen_Discreet/archive/refs/tags/v1-compatible.zip),
or on GitHub choose **Tags → v1-compatible**. It has everything except the alert
pop-ups, which need V2. Its own README has the build steps.

## Board settings (Arduino IDE, Tools menu)

| Setting | Value |
|---|---|
| Board | Waveshare ESP32S3 XIP |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| PSRAM | OPI PSRAM |
| USB CDC On Boot | Enabled |
| Flash Mode | QIO 80MHz |

## First build

1. Copy the libraries into your Arduino `libraries` folder.
2. In the `Screen_Discreet` folder, copy `screen_discreet_wifi_secrets_example.h` to
   `screen_discreet_wifi_secrets.h` and put in your Wi-Fi name and password. This file
   is never uploaded to GitHub.
3. Check `Screen_Discreet/screen_discreet_config.h`. The defaults find the machine at
   `discreet.local`.
4. Open the `Screen_Discreet` folder (`Screen_Discreet.ino`) in the Arduino IDE, choose
   the board settings above and upload over USB.

After the first upload, updates can go over Wi-Fi: the screen shows up in the
Arduino IDE port list as `discreet-screen`.

## Related

The machine firmware is a separate project: [Discreet-Coffee/Discreet_v2.0](https://github.com/Discreet-Coffee/Discreet_v2.0).
