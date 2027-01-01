# Discreet Screen

> **Latest release: V1.5.7 (31 Dec 2026),** for machine firmware [V2.4.15](https://github.com/Discreet-Coffee/Discreet_v2.0/releases/tag/v2.4.15). Update both together ([release notes](https://github.com/Discreet-Coffee/Screen_Discreet/releases/latest)). Please report anything odd on the [Discord](https://discreetcoffee.co.uk/discord).

The touchscreen for **Discreet**, a free espresso machine controller. It runs on a
**Waveshare ESP32-S3 Touch LCD 7B** (7 inch, 1024 x 600) and talks to the machine
over Wi-Fi: it shows temperature, pressure and the shot graph, and sends the
button presses to the machine.

Website: [discreetcoffee.co.uk](https://discreetcoffee.co.uk) · Join the Discord: [discreetcoffee.co.uk/discord](https://discreetcoffee.co.uk/discord)

[![The touchscreen during a shot, in a web browser](images/guide/touch-it.jpg)](https://discreetcoffee.co.uk/touchscreen)

**Try it before you buy one:** [touch the real program](https://discreetcoffee.co.uk/touchscreen) in your browser.

![Brew screen](images/brew.png)

*Near the end of a Classic shot: 8 seconds of pre-infusion at 3 bar, then 9 bar until the weight
stop at 36 g. The pressure and weight are from a real shot. The pictures are drawn by the screen's own
code (`tests/`), and the machine's web page has the same pages.*

| Dark mode | Controls | Settings |
| --- | --- | --- |
| ![Dark mode](images/brew_dark.png) | ![Controls](images/controls.png) | ![Settings](images/settings.png) |

| Advanced | Profiles | Building a profile |
| --- | --- | --- |
| ![Advanced](images/advanced.png) | ![Profiles](images/profiles.png) | ![Profile editor](images/editor.png) |

| Editing a step | Low water: the shot waits | The OPV test |
| --- | --- | --- |
| ![Step panel](images/step.png) | ![The water tank question](images/tank.png) | ![The OPV test](images/opv.png) |

## The pages

- **Brew:**
  - temperature, pressure, weight and the shot graph;
  - the shot timer and pump power;
  - **Profiles** (greyed out while steaming), **Brew**, **Steam**, **Tare**, **Flush** and **Tank refilled** buttons. Flush fills the screen with "Flush mode on": the brew switch then just runs the pump, with no scale, profile or shot checks, until you tap Stop flush mode.
  - **Steaming:** Steam opens a card over nearly the whole screen, with the temperature, the boiler pressure and a graph of both. Close goes back to brew. When you shut the steam valve, the machine notices, beeps and goes back to brew by itself, and the card asks you to flush the boiler. The flush screen shows how hot the boiler still is.

    ![The steaming card, with the steam valve open](images/steaming.png)
  - **Low water:** there is no sensor, the machine counts the water it uses. When little is left, a shot waits and a card asks you to look in the tank: not empty yet (and it reminds you at the next shot, in 3 or in 5), it's empty, which teaches it how fast yours empties, or refilled already. Tap **Tank refilled** each time you fill it.
  - The weight card shows DISABLED with no scale, ZEROING SCALE... while the scale is checked before the pump starts, and NO WEIGHT STOP when a shot runs without it. If the scale will not zero, error E10 pops up with a Continue with shot button.

  The blue "Profile" line shows the profile in use (tap it to change it). During a profile shot, the card shows which step is running.
- **Controls:**
  - the Classic shot settings: brew temperature, pressure, pre-infusion, pre-infusion pressure, bloom and brew weight;
  - with a profile in use, everything except brew temperature is greyed out, because the profile sets it.
- **Settings:**
  - the saved brew temperature, steam temperature and brew weight, dark mode and Wi-Fi;
  - **PID:** the heater's Kp, Ki and Kd, and PID only mode;
  - **Advanced:** the offsets and graph time, the 3-way valve relay switch, load cell calibration (tare it empty, put exactly 400 g on, wait, then calibrate), the OPV test, the size of the water tank, predicted weight, and NEW INSTALL, the test for a newly built machine.

  The grey line at the bottom shows the addresses, the Wi-Fi signal, and the screen and machine versions.
- **Profiles:** pressure profiles kept on the machine's SD card. **Classic** is the standard pre-infusion, bloom and extraction shot. **Maintenance** (30 °C) is for working on the machine: a new machine starts in it, and a shot in it asks first.
  - Pick a profile to see its graph, then **Use this**, **Edit**, **Copy** or **Delete**.
  - **+ New** and **From template** (Blooming, Lever, Turbo, Simple) start a new one.
  - **The editor** sets the name, temperature, stop weight, and whether the pressure is dumped or ramps down at the weight.
  - **Steps:** up to 20. Each is a pressure (jump or ramp to it) or pump off, for a time. A step can end early when the pressure or the weight in the cup reaches a value.
  - The machine checks every profile and the screen shows its reason if one is refused.

The screen reads its setting limits from the machine, so it never offers a value the
machine would refuse. Errors and warnings from the machine pop up on any page. If the
screen loses the machine during a shot, a bar says that the shot is still running, and whether it will stop by itself.

**Photo frame.** Put JPEG photos in the root of an SD card (FAT32) in the screen. When the machine
has been off for a minute, and nobody has touched the screen for a minute, it shows them for
10 seconds each until the machine comes back or you tap the screen. With no card or no photos, nothing changes.

## What you need

- A Waveshare ESP32-S3 Touch LCD 7B
- A Discreet machine running **V2.4.15** firmware, on the same Wi-Fi network. Update the two together:
  with an older machine, the new pages have nothing to talk to
- The Arduino IDE with Waveshare's **ESP32 XIP board package, version 3.1.1**
  (the board appears as "Waveshare ESP32S3 XIP")
- The screen libraries. You will need to install them manually:
  - LVGL 8.4.0, with this repository's settings file for it: copy `lvgl_settings/lv_conf.h` into your `libraries`
    folder, next to the `lvgl` folder. Any other `lv_conf.h` gives the pages too little memory, and it will not build
  - ArduinoJson 7.4.3
  - Screen Libs (the Waveshare display, touch and I2C drivers)

### Machine still on version 1?

This version needs Discreet V2 on the machine. For a machine running **Discreet
version 1**, use the tag **`v1-compatible`** (backwards compatible with v1):
[download it as a ZIP](https://github.com/Discreet-Coffee/Screen_Discreet/archive/refs/tags/v1-compatible.zip),
or on GitHub choose **Tags → v1-compatible**. It has everything except the alert
pop-ups, which need V2. Its own README has the build steps, but the libraries are not
shared as a zip: install them manually (the list above).

## Install without building (easiest)

**The easy way: [discreetcoffee.co.uk/screen-install](https://discreetcoffee.co.uk/screen-install).** In Chrome or Edge on a computer, one button
puts the firmware on the screen. On the back of the board, slide the small switch to **UART1** and use the USB-C port marked
**UART1**, not the one marked USB. If it doesn't work for you, do it by hand as below, and tell us on the
[Discord](https://discreetcoffee.co.uk/discord) what it said.

[![The install page: a photo of the UART1 switch and port, and one button for the firmware](images/guide/install.jpg)](https://discreetcoffee.co.uk/screen-install)

<details>
<summary><strong>Or do it by hand</strong></summary>

1. Download `Screen_Discreet_V1.x.x_full_flash_at_0x0.bin` from the
   [latest release](https://github.com/Discreet-Coffee/Screen_Discreet/releases/latest).
2. Slide the switch to **UART1** and plug the screen in by USB, in the UART1 port. In **Chrome or Edge**, open
   <https://espressif.github.io/esptool-js/>, set the baud rate to 921600, click
   **Connect** and pick the port.
   **If it says "Failed to connect":** set the baud rate to **115200**, then press and
   **hold the BOOT button** on the screen's board, click **Connect**, pick the port, and keep
   holding BOOT until the log shows the chip type (ESP32-S3). Then let go.
3. Set the flash address to **0x0**, choose the file, and click **Program**. When it reaches 100%, click
   **Disconnect** and press **RST** (or unplug and plug it back in) to start it.

</details>

**Then set the Wi-Fi:**

1. Start the coffee machine. With no Wi-Fi set (machine V2.2.1 or later, SD card copied as it
   is), it runs its own network **Discreet Coffee** and the screen joins it by itself: the top
   bar says **Discreet AP**.
2. Set the Wi-Fi for both: **Settings → WI-FI → MACHINE WI-FI**, tap your network and type its
   password. The machine joins it, and the screen saves the same network and moves too. If
   the password is wrong, nothing changes: try again.

**No Wi-Fi? It still works.** A machine with no Wi-Fi set, or that can't join yours, runs
Discreet Coffee, and the screen joins it by itself. If neither your Wi-Fi nor the machine's
network is found, Wi-Fi setup opens. To put the screen on a different network from the
machine: **Settings → WI-FI** and tap a network (that sets the screen's own Wi-Fi only).

The file holds no Wi-Fi details: they are typed in on the screen and kept in its own memory.
To change network later: **Settings → WI-FI**, or tap the red "No Wi-Fi" banner.

**Updating later.** The simplest way is the [install page](https://discreetcoffee.co.uk/screen-install) again, or the new full flash file by hand. The
screen forgets its Wi-Fi, so choose it again afterwards. Update the machine at the same time.

## Power it from the machine

The screen takes 5 V from the Discreet board, into its socket marked **POWER**: red to 5V, black to GND. **Not the socket
with only − and +:** that one is for a battery. Everything else goes over Wi-Fi. It is one of the steps of
[Wire it in](https://discreetcoffee.co.uk/wire-it-in), in 3D.

[![The back of the touchscreen: a red and black lead from the POWER socket to 5 V out on the Discreet board](images/guide/power.jpg)](https://discreetcoffee.co.uk/wire-it-in)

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
2. Check `Screen_Discreet/screen_discreet_config.h`. The defaults find the machine at
   `discreet.local`.
3. Open the `Screen_Discreet` folder (`Screen_Discreet.ino`) in the Arduino IDE, choose
   the board settings above and upload over USB.
4. On first start, choose your Wi-Fi on the screen (see above).

After the first upload, updates can go over Wi-Fi: the screen shows up in the
Arduino IDE port list as `discreet-screen`.

## Related

The machine firmware is a separate project: [Discreet-Coffee/Discreet_v2.0](https://github.com/Discreet-Coffee/Discreet_v2.0).

## License

**Free for your own machine. Not for making money.** From V1.5.0 the code is under the
[PolyForm Noncommercial License 1.0.0](LICENSE). In short:

- **You can** use it, change it, build it and share it, for your own machine, for fun, for study, or for a charity or school.
- **You can't** sell it, sell machines or kits with it, or use it in a business, without asking first. Have something in mind?
  [Get in touch](https://discreetcoffee.co.uk/contact).
- If you share it, pass on the licence and the "Required Notice" line at the top of it.

Versions before V1.5.0 were published under GPL v3 and stay under it. The libraries inside the firmware have their own licences:
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
