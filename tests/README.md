# The touchscreen's tests

They run on a PC, with no touchscreen: the real drawing code (`Screen_Discreet/screen_discreet_ui.cpp`) and the real
graphics library (LVGL 8.4.0, with `lvgl_settings/lv_conf.h`), with a pretend machine behind them. The scenes open every
page and card, press the real buttons, and check what the screen sends to the machine.

```
LVGL=/path/to/lvgl bash tests/run_all.sh            all of it (Linux or WSL: g++, python3, and the 32-bit parts of g++)
LVGL=/path/to/lvgl bash tests/run_all.sh brew_shot  only these scenes
```

In the maintainer's workspace (BUILDING.md) it finds LVGL by itself. GitHub runs it on every push.

It plays the scenes four times:

1. **light** and 2. **dark**: a picture of every page goes to `tests/out/` and `tests/out/dark/`. On each one it looks for
   text that is cut off, or that lies over other text or a button.
3. **with a memory-error checker** (AddressSanitizer), for the mistakes that otherwise show up as a crash now and then.
4. **as a 32-bit program**, like the ESP32: how much of LVGL's own memory do the pages take? When that runs out the
   touchscreen freezes, so it must stay under 70%.

The files: `scenes.cpp` (what is pressed and checked: add a scene for every new page or card), `preview.cpp` (time, touches,
pictures, the checks on the text), `fake_net.cpp` (the pretend machine: it takes the place of `screen_discreet_net.cpp`),
`stubs/` (stand-ins for the ESP32's own headers), `data/` (a few of Skorch's logged shots, and one OPV test).

**Not tested here:** the Wi-Fi and everything in `screen_discreet_net.cpp`, the photo frame, the touch panel and the
display itself, and how fast it draws.
