# Discreet Screen

> **Stable release: V1.1.1 (5 Dec 2026),** for machine firmware [V2.1.2](https://github.com/Discreet-Coffee/Discreet_v2.0/releases/tag/v2.1.2). Tested over many shots on the developer's machine. Edge cases may still turn up, so please report anything odd on the [Discord](https://discreetcoffee.co.uk/discord).

The touchscreen for **Discreet**, the Gaggia Classic controller. It runs on a
**Waveshare ESP32-S3 Touch LCD 7B** (7 inch, 1024 x 600) and talks to the machine
over Wi-Fi: it shows temperature, pressure and the shot graph, and sends the
button presses to the machine.

Website: [discreetcoffee.co.uk](https://discreetcoffee.co.uk) · Join the Discord: [discreetcoffee.co.uk/discord](https://discreetcoffee.co.uk/discord)

![Brew screen](images/brew.png)

*Near the end of a blooming shot: pre-infusion, bloom, a ramp to 9 bar, a decline towards
6 bar, the weight stop at 36 g, then the pressure ramping down. The machine's web page looks
the same.*

| Dark mode | Controls | Defaults |
| --- | --- | --- |
| ![Dark mode](images/brew_dark.png) | ![Controls](images/controls.png) | ![Defaults](images/defaults.png) |

| Tuning | Profiles | Building a profile |
| --- | --- | --- |
| ![Tuning](images/tuning.png) | ![Profiles](images/profiles.png) | ![Profile editor](images/editor.png) |

| Editing a step |
| --- |
| ![Step panel](images/step.png) |

## The pages

- **Brew:**
  - temperature, pressure, weight and the shot graph;
  - the shot timer and pump power;
  - **Profiles** (greyed out while steaming), **Brew**, **Steam**, **Tare** and **Flush** buttons. Flush fills the screen with "Flush mode on": the brew switch then just runs the pump, with no scale, profile or shot checks, until you tap Stop flush mode.
  - The weight card shows DISABLED with no scale, ZEROING SCALE... while the scale is checked before the pump starts, and NO WEIGHT STOP when a shot runs without it. If the scale will not zero, error E10 pops up with a Continue with shot button.

  The blue "Profile" line shows the profile in use (tap it to change it). During a profile shot, the card shows which step is running.
- **Controls:**
  - the Classic shot settings: brew temperature, pressure, pre-infusion, pre-infusion pressure, bloom and brew weight;
  - with a profile in use, everything except brew temperature is greyed out, because the profile sets it.
- **Defaults:**
  - the saved brew temperature, steam temperature and brew weight;
  - **Tuning** (the heater's PID, temperature offset and weight offset);
  - **Scale calibration** for the load cell: tare the empty scale, put exactly 400 g on (a mug of water), wait, then calibrate.

  The grey line at the bottom shows the addresses, the Wi-Fi signal, and when the screen and machine firmware were built.
- **Profiles:** pressure profiles kept on the machine's SD card. **Classic** is the standard pre-infusion, bloom and extraction shot.
  - Pick a profile to see its graph, then **Use this**, **Edit**, **Copy** or **Delete**.
  - **+ New** and **From template** (Blooming, Lever, Turbo, Simple) start a new one.
  - **The editor** sets the name, temperature, stop weight, and whether the pressure is dumped or ramps down at the weight.
  - **Steps:** up to 20. Each is a pressure (jump or ramp to it) or pump off, for a time. A step can end early when the pressure or the weight in the cup reaches a value.
  - The machine checks every profile and the screen shows its reason if one is refused.

The screen reads its setting limits from the machine, so it never offers a value the
machine would refuse. Errors and warnings from the machine pop up on any page.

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
