# The libraries inside this firmware, and their licences

Discreet's own code is under the [PolyForm Noncommercial licence](LICENSE). The firmware files (`.bin`) also contain these
libraries, which are other people's work and keep their own licences. Thank you to everyone who wrote them.

| Library | Version | Licence | Copyright |
| --- | --- | --- | --- |
| [LVGL](https://lvgl.io), and its settings file `lvgl_settings/lv_conf.h` | 8.4.0 | MIT | Copyright (c) 2021 LVGL Kft |
| Montserrat font, in LVGL | | [SIL Open Font License 1.1](https://openfontlicense.org) | The Montserrat Project Authors |
| [ArduinoJson](https://arduinojson.org) | 7.4.3 | MIT | Copyright (c) 2014-2026, Benoit Blanchon |
| GT911 touch driver | | Apache 2.0 | Copyright 2015-2024 Espressif Systems (Shanghai) CO LTD |
| Display, touch and I2C drivers for the board | | published by Waveshare for its board, no licence stated | Waveshare |
| [ESP32 Arduino core](https://github.com/espressif/arduino-esp32), Waveshare's XIP build | 3.1.1 | LGPL 2.1, with ESP-IDF (Apache 2.0) | Espressif Systems and contributors |

**LGPL 2.1 parts.** You may change those libraries and build the firmware again: the source is in this repository and the steps
are in `BUILDING.md`. You may also reverse engineer the firmware to find faults in such changes. The full text is in
[`licenses/LGPL-2.1.txt`](licenses/LGPL-2.1.txt).

**Apache 2.0 parts.** The full text is in [`licenses/Apache-2.0.txt`](licenses/Apache-2.0.txt).

## The MIT licence

It applies to the libraries marked MIT above, with the copyright line of each.

```
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```
