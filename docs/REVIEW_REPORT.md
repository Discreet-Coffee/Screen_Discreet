# Overnight audit: touchscreen (Screen_Discreet)

Branch `audit/optimisation-2026-12-15`, made from `dev` at `bda0d22` (V1.4.0 in development).
Safety tag `pre-audit-2026-12-15` marks the starting point. Nothing was pushed, tagged for
release, flashed or uploaded. `dev` and `main` were not changed. The combined summary of both
repos is in `../AUDIT_SUMMARY.md` (the `GIT` folder, outside both repos). The machine's own
report is `docs/REVIEW_REPORT.md` in the machine repository (Discreet_v2.0).

This file is updated as the work goes, so it is current even if the session stops early.

## Answers given before the run (2026-12-15, about 23:58)

1. Start from `dev` and audit from there, including the predicted-weight work (V1.4.0), which is written but untested.
2. Ignore v1.7.1 completely. Version 2 only.
3. Fix obvious safety bugs, and put every one in this report.
4. (No answer given. Default used.) Serial messages stay exactly as they are.
5. (Machine only.) The web pages stay on the machine's SD card.
6. The predicted-weight additions may be reviewed **and edited** (fully untested).
7. The website repo is out of scope.

## 1. TL;DR

- The screen's code is in good shape. LVGL is used safely and every text copy is bounded.
  19 findings, none dangerous in normal use.
- 5 fixes: taps made while the machine was off were sent later (SC-01), error pop-ups could
  hide behind other screens (SC-02), plus 3 small ones (SC-04, SC-07, SC-13).
- 9 tidy-ups that behave exactly the same, including redrawing only what changed (E7).
- Warnings 21 → 0. Flash 516 bytes less. RAM 2,000 bytes more (longer alert texts). Lines 4,501 → 4,512.
- For you to decide (section 7): the public update password (SC-03), missing settings saved
  as 0 (SC-10), and alerts after two quick restarts (SC-05).
- Nothing flashed, pushed or tagged. Test on the screen first (section 10), mainly E7 and E4.

## 2. Baseline vs final metrics

Measured on this PC with Waveshare's esp32-XIP 3.1.1 package (the FQBN in CLAUDE.md), the screen's
libraries only, built into a scratch folder, with all warnings on (`-Wall -Wextra`, which does not
change the code produced).

Final: a clean build (`--clean`, about 4 minutes) of the last code commit, `2aff062`. Its
firmware matches the last quick build except for the build date and time that the ESP32 core
writes in.

| Metric | Baseline (`pre-audit-2026-12-15`) | Final |
| --- | --- | --- |
| Code lines (`Screen_Discreet/`: .ino, .h, .cpp, without the logo) | 4,501 | 4,512 (+11: the fixes added 22, the tidy-ups removed 35, E7 added 24) |
| Logo image data (`screen_discreet_logo.c`, generated) | 286 lines | 286 lines (not changed: E17 not applied) |
| Flash used by the program | 1,515,002 bytes (48% of 3,145,728) | 1,514,486 bytes (48%): 516 bytes less |
| Internal RAM used by global variables | 219,868 bytes (67% of 327,680) | 221,868 bytes (67%): 2,000 bytes more. That is the longer alert texts (SC-04, +2,024) less E1's unused fields (-24) |
| Compiler warnings in the screen's own files | 21: 18 are the older ArduinoJson style of call, 2 are possible text truncations (`screen_discreet_ui.cpp` lines 1533 and 1827), 1 is an unused variable (`g_lastSeq`, line 198) | **0** |
| Compiler warnings in libraries and the ESP32 core | 10 (not ours, not changed) | 10, the same ones: 1 in Screen Libs `gt911.cpp`, 9 in LVGL's examples (see E18) |
| Host-side tests | none exist for the screen | none (no test harness or hardware tonight) |

<details><summary>Lines per file</summary>

| File | Baseline | Final |
| --- | --- | --- |
| Screen_Discreet.ino | 109 | 108 |
| screen_discreet_config.h | 52 | 51 |
| screen_discreet_net.cpp | 1037 | 1022 |
| screen_discreet_net.h | 190 | 193 |
| screen_discreet_ui.cpp | 3100 | 3125 |
| screen_discreet_ui.h | 4 | 4 |
| screen_discreet_version.h | 9 | 9 |
| screen_discreet_logo.c | 286 | 286 |

</details>

## 3. Architecture and bird's-eye view

Line numbers in sections 3, 4 and 7 are for the end of the audit (the last commit on this branch).

### Files

| File | Lines | What it does |
| --- | --- | --- |
| `Screen_Discreet.ino` | 108 | Start-up: serial port, touch, screen, backlight, LVGL, the network task, then the UI. The loop handles updates over Wi-Fi (ArduinoOTA). |
| `screen_discreet_config.h` | 51 | Settings: the machine's name (`discreet.local`), the machine's own network, poll rate (250 ms), HTTP timeout (600 ms), dark mode, graph time, OTA name and password. |
| `screen_discreet_net.h` / `.cpp` | 193 / 1,022 | Everything on the network, in its own task: Wi-Fi, finding the machine, polling, the command queue, settings, limits, profiles, calibration and MACHINE WI-FI. |
| `screen_discreet_ui.h` / `.cpp` | 4 / 3,125 | The whole touchscreen: top bar, 4 tabs, 6 pages (each built the first time it opens), pop-ups and full-screen cards. One timer, `ui_tick`, updates everything every 50 ms. |
| `screen_discreet_version.h` | 9 | `SCREEN_VERSION` (V1.4.0, not changed by the audit). |
| `screen_discreet_logo.c` | 286 | The 60x60 logo. Only its 16-bit block is compiled (about 10.8 KB of flash). |

### Tasks (jobs that run side by side)

| Task | Core | Stack | Priority | What it does |
| --- | --- | --- | --- | --- |
| `lvgl` (the Screen Libs adapter) | 1 | 6 KB | 2 | Draws the screen, reads touch, runs `ui_tick` and every button handler. |
| `net` (`screen_discreet_net.cpp:875`) | 0 | 10 KB | 1 | All Wi-Fi and HTTP. Waiting on the network here never freezes the screen. |
| `loopTask` (Arduino) | 1 | 8 KB | 1 | Updates over Wi-Fi (ArduinoOTA). |

### LVGL thread safety: OK

LVGL (the graphics library) must only be used by one task at a time. Every LVGL call runs on
the `lvgl` task, or while holding the adapter's lock: `ui_init()` in `setup()` and the update
progress screen from the loop task. The net task never calls LVGL. The two tasks share data in
three ways: copies made under one FreeRTOS mutex (a lock), single-word flags, and a 16-place
command queue.

### Data flow

```mermaid
flowchart LR
  T["Touch"] --> L["lvgl task, core 1<br/>ui_tick every 50 ms<br/>button handlers"]
  L -->|"commands: queue of 16,<br/>dropped after 3 s (SC-01)"| N["net task, core 0<br/>all HTTP"]
  L -->|"requests: flags"| N
  N -->|"copies under one lock:<br/>status, alerts, settings,<br/>limits, profiles"| L
  N <-->|"HTTP, a new connection<br/>for every request"| M["The machine<br/>/api/..."]
  O["loop task<br/>ArduinoOTA"] -.->|"update screen,<br/>under the LVGL lock"| L
```

### The protocol with the machine

Every request opens a new TCP connection. The screen finds the machine by its name
(`discreet.local`), or uses the gateway (192.168.4.1) on the machine's own network. The
connect timeout is 600 ms for everything. Every key the screen reads was checked against the
machine's source (web_api.cpp, control.cpp, profile.cpp): names and types match.

| Request | When | Read timeout | If it fails |
| --- | --- | --- | --- |
| GET /api/status | every 250 ms | 600 ms | After 3 failures in a row: "No machine" banner, then a pop-up after 5 s. After 15 s it tries the machine's own network (at most once a minute). |
| GET /api/alerts | every 1 s while online | 600 ms | Skipped quietly. |
| GET /api/limits | every 5 s until it works, then never again | 600 ms | The built-in limits are used. |
| GET /api/config | Defaults or Tuning opened, REVERT, after a save | 600 ms | The page keeps showing "Loading...". |
| POST /api/config | SAVE (two taps) | 4 s | Shows FAILED. |
| POST /api/adjust and /api/command | +/- tiles and buttons, through the queue | 4 s | The reply is not checked (SC-18). Taps older than 3 s are dropped (SC-01). |
| GET /api/profiles, GET, POST and DELETE /api/profile, POST /api/profiles/select | Profiles page and editor | 4 s | Shows the machine's reason. Gives up after 12 s. |
| POST /api/calibrate, GET /api/calibration | CALIBRATE | 4 s | Shows the machine's reason, or "no answer" after 15 s. |
| POST /api/wifi | MACHINE WI-FI | 4 s | 404 means "machine too old", otherwise the machine's reason. |

**Fragile points** (where a change on the machine could break the screen without warning):
- The E10 button label is chosen by searching the advice text for "predicted weight", although
  /api/status already sends `predictReady` (SC-08).
- The alert lists have fixed sizes (9 active, 8 recent events). If the machine ever keeps more
  than 8 events, the screen keeps the oldest 8, not the newest (SC-09).
- Alert numbers restart at 1 when the machine restarts, and /api/alerts has no "boot number".
  The screen only notices a restart when the newest number goes down (SC-05).
- Limits are read once. A machine updated while the screen stays on keeps the old limits on the
  screen until the screen restarts.
- A setting missing from GET /api/config becomes 0 and would be saved back (SC-10).
- Replies to buttons are not checked, so a refused command looks like it did nothing (SC-18).
- The predicted-weight tuning question (`predictAsk`, POST /api/predict) is not on the screen
  (SC-16). Only the web page can answer it.

### Memory

- **Internal RAM for globals: 221,868 bytes (67%).** The biggest part is LVGL's own heap,
  128 KB (`LV_MEM_SIZE` in lv_conf.h, outside the repo).
- About 32 KB more are copies of the shared data, kept so that each task reads its own copy.
  For example, the alerts are held 3 times (about 15 KB) and the profile data about 7 times.
  This is the price of the simple "copy under the lock" design. Merging them (E19) would save
  about 6 KB, but the lock would be held longer. Not done.
- The screen's two picture buffers (about 2.4 MB) are in PSRAM, not in internal RAM.
- The `lvgl` task has 6 KB of stack, and nothing measures how much is left (SC-19).

### How the screen is redrawn

- `ui_tick` runs every 50 ms. It reads the latest copy of the machine's data and updates the
  labels, rings, needle, buttons and banner. LVGL then redraws only the parts marked as
  changed. The screen uses "direct mode" with two full-screen buffers, refreshed at most every
  30 ms. LVGL keeps both buffers in step.
- Text was already set only when it changed (`set_text`). **Colours, opacity and "show" were
  set again every 50 ms, even when nothing had changed.** LVGL redraws an object each time,
  so at idle the temperature ring, weight ring, needle, mode buttons and status dot were
  redrawn 20 times a second. The banner was too while it showed ("No machine", for example,
  whenever the machine is off). In flush mode the whole screen was. Commit `2aff062` (E7)
  changes these only when they differ from what is already set. The picture is the same and
  less is redrawn (section 5).
- The graph adds a point every 500 ms and is redrawn then. That is needed.
- While Defaults or Tuning is open, the info line is rebuilt every 50 ms, and it changes
  whenever the Wi-Fi signal strength changes (SC-15, not changed).

## 4. Findings

Every line of the sketch was read. For the protocol, the machine's source was read too (not
changed). Everything below was confirmed by reading the code, except where it says "suspected".
"Safety" means the finding could make the machine do something nobody asked for, or hide an
error from the user.

| ID | Severity | Safety | File:line | What is wrong (plain English) | Status |
| --- | --- | --- | --- | --- | --- |
| SC-01 | MEDIUM | Yes | `screen_discreet_net.cpp:16, 694-708, 885` | Buttons tapped while the machine was out of reach were kept and sent later, maybe hours later. Example: STEAM tapped while the machine was off turned steam on the next morning, or a stale TARE zeroed the scale mid-shot. | Fixed: `f664523` (dropped if older than 3 s, D-201) |
| SC-02 | MEDIUM | Yes | `screen_discreet_ui.cpp:2382, 2448` | A machine error pop-up could open behind a full-screen card opened later (Wi-Fi setup, step panel, keyboard), so the error was not seen until that card closed. | Fixed: `16219fe` (D-202) |
| SC-03 | MEDIUM | Yes (indirect) | `screen_discreet_config.h:52`, `Screen_Discreet.ino:31`, `screen_discreet_config.h:21-22` | The password for updates over Wi-Fi ("screen") is in the public repo, and the machine's own network password is public too. Anyone in Wi-Fi range of a machine on its own network can put new firmware on the screen. That firmware could send any command the machine accepts. | Needs human decision (section 7) |
| SC-05 | LOW | Yes | `screen_discreet_ui.cpp:2552-2556` | Alert numbers restart at 1 when the machine restarts. The screen only notices when the newest number goes down. After two quick restarts, a new error that reuses an old number may not pop up (the red banner still shows it). | Needs human decision (section 7) |
| SC-10 | LOW (suspected trigger) | Yes | `screen_discreet_net.cpp:250-256, 288` | A setting missing from the machine's reply becomes 0 and is saved back on SAVE (for example PID Kp = 0: the boiler would not heat). A "saved, but a value was reset to its default" reply is shown as plain success. Today's machine always sends every key. | Needs human decision (section 7) |
| SC-04 | LOW | No | `screen_discreet_net.h:74`, `screen_discreet_ui.cpp:2321` | Error E2's advice (225 characters) was cut to 223, so the pop-up ended "...plug and wirin". | Fixed: `b469969` (D-205) |
| SC-06 | LOW | No | `screen_discreet_ui.cpp:1364`, `screen_discreet_net.cpp:97` | While steaming, the Controls BREW TEMP tile shows the steam target (for example 135 with a full ring), and its +/- buttons do nothing on the machine. | Not fixed: it changes what the screen shows. Backlog (section 10). |
| SC-07 | LOW | No | `screen_discreet_net.cpp:97` | The target temperature was cut, not rounded (92.99 showed as 92, and the graph and colours were 1 degree off). | Fixed: `a12391b` (D-204) |
| SC-08 | LOW | No | `screen_discreet_ui.cpp:2373-2374` | The E10 button text depends on the wording of the machine's advice. Rewording the advice would silently change the button. The machine already sends `predictReady`. | Not fixed: right today, and the fix reads a new field. Backlog. |
| SC-09 | LOW | No | `screen_discreet_net.h:83, 85`, `screen_discreet_net.cpp:171, 175` | Fixed list sizes (9 active errors, 8 events) with the numbers typed in twice. If the machine ever keeps more than 8 events, the newest are the ones lost. | Not fixed: harmless with today's machine (it keeps 8). Backlog. |
| SC-11 | LOW (speed) | No | `screen_discreet_ui.cpp:224-249` and the 50 ms updates | Colours and "show" were set again every 50 ms even when unchanged, so large parts of the screen were redrawn 20 times a second for nothing (the whole screen in flush mode). | Fixed: `2aff062` (E7, D-216) |
| SC-12 | LOW | No | comments in `.ino`, `ui.cpp`, `net.h` | Out-of-date comments: "PROFILES empty for now", driver files said to be in the folder, 4 commands missing from the list, a comment on the wrong line. | Fixed: `9dd0929` (E16, D-215) |
| SC-13 | LOW | No | `screen_discreet_net.cpp:664-665, 937-938` | The machine's address was shared between two tasks without the lock, so the info line could show a garbled address. | Fixed: `325abac` (D-203) |
| SC-14 | LOW | No | `screen_discreet_net.cpp:720, 796-797` | SCAN AGAIN during a scan: the older scan's list answers the new request, so the list can be a few seconds out of date. | Not fixed: rare and harmless. Backlog. |
| SC-15 | LOW (speed) | No | `screen_discreet_ui.cpp:1437`, `screen_discreet_net.cpp:933-943` | The info line on Defaults and Tuning is rebuilt every 50 ms and redrawn whenever the signal strength changes. | Not fixed: refreshing it less often changes what the screen shows and when (E14, D-222). Backlog. |
| SC-18 | LOW | No | `screen_discreet_net.cpp:708` | The machine's answer to a button is not checked. A refused command (for example WEIGHT OFF on a machine older than V2.3.0) looks like it did nothing. | Not fixed: new feedback is a behaviour change. Backlog. |
| SC-19 | LOW (suspected) | No | Screen Libs `esp_lv_adapter_arduino.h:27` (6 KB); `screen_discreet_ui.cpp:2042, 2075, 2093` | Nobody knows how much of the `lvgl` task's 6 KB stack is left. Some tap handlers build a whole page while holding a 1 KB profile copy. Not seen to fail. | Not fixed: needs measuring on the screen. Backlog. |
| SC-16 | INFO | No | (missing) | The predicted-weight tuning question is not on the screen. Only the web page can answer it. | Not fixed: feature work, Skorch's call. Backlog. |
| SC-17 | - | - | `screen_discreet_net.cpp:250-256` | Same as SC-10. | Merged into SC-10 |

Checked and fine: timer roll-over (all comparisons are safe), every text copy and `snprintf`
is bounded, no uninitialised reads, every loop has a limit, no division by zero, the Wi-Fi
password is never printed or read back from the machine, LVGL is only used from its own task,
and the predicted-weight additions (V1.4.0) are sound apart from SC-01 (fixed) and SC-08.

## 5. Optimisation changes

The rule for this phase: only changes that can be shown to behave exactly the same (same
picture, same requests, same timing, same serial messages). Each one is its own commit, was
built before committing, and can be undone on its own with `git revert <commit>`. Lines are the
7 code files counted with `wc -l` (the logo is not included). Flash and RAM are the compiler's
"Sketch uses" and "Global variables use" numbers. Warnings are in the screen's own files.

The 5 safety fixes before these (`f664523` to `b469969`, section 4) took the code from 4,501 to
4,523 lines, flash from 1,515,002 to 1,517,050 bytes and globals from 219,868 to 221,892 bytes
(almost all of it SC-04's longer alert texts). The SC-04 fix also added a 22nd warning, removed
by E3.

| Commit | What | Lines before → after | Flash before → after (bytes) | Globals before → after (bytes) | Warnings | Build | How it was shown to be the same |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `b0df491` | E1: removed code nothing uses: `STEAM_THRESHOLD_C`, `g_lastSeq`, the status copies of Kp/Ki/Kd/steam temperature and `seq` (written, never read), and an `#include` Arduino.h already makes | 4,523 → 4,512 | 1,517,050 → 1,516,750 | 221,892 → 221,868 | 22 → 21 | OK | grep: each name was only defined or written, never read. The only other change in the program is a line number inside the start-up error check. |
| `8669ac4` | E2: ArduinoJson 7 names (`JsonDocument`, `to<JsonArray>()`, `add<JsonObject>()`) | 4,512 → 4,512 | 1,516,750 → 1,516,910 | 221,868 → 221,868 | 21 → 3 | OK | In ArduinoJson 7.4.3 the old names are thin wrappers round the new ones (library source). The +160 bytes is the compiler choosing to inline one function (symbol sizes compared). |
| `d90652f` | E3: three text buffers made big enough for the worst case | 4,512 → 4,512 | 1,516,910 → 1,516,926 | 221,868 → 221,868 | 3 → 0 | OK | The longest possible texts were worked out (values 20 steps at most; the machine's longest advice is 225 characters): they always fitted, so nothing shown changes. |
| `d76a79d` | E5: one `copyText()` helper for the 8 "copy text into a fixed buffer" places | 4,512 → 4,508 | 1,516,926 → 1,516,858 | 221,868 → 221,868 | 0 | OK | The same copy as before (cut to fit, always ending in 0), and every caller passes real text. |
| `319956b` | E4: one HTTP routine instead of three. Timeouts kept exactly: 600 ms connect for all, 600 ms read for the polls, 4 s for the rest | 4,508 → 4,489 | 1,516,858 → 1,515,566 | 221,868 → 221,868 | 0 | OK | The same HTTPClient calls in the same order (checked in the ESP32 core source). The polls still read the reply only when it is 200, so even how the connection closes is unchanged. |
| `62f8118` | E12: one pair of helpers for the screen's saved settings (graph time, dark mode) | 4,489 → 4,479 | 1,515,566 → 1,514,394 | 221,868 → 221,868 | 0 | OK | Same keys, same types (a number and an on/off), same order, same defaults and limits. |
| `faa56eb` | E11: one helper for the BREW / STEAM / PROFILES button colours on the Brew and Controls pages | 4,479 → 4,481 | 1,514,394 → 1,514,202 | 221,868 → 221,868 | 0 | OK | The same five calls in the same order. |
| `9dd0929` | E16: comments brought up to date (SC-12) | 4,481 → 4,488 | 1,514,202 → 1,514,202 | 221,868 → 221,868 | 0 | OK | The compiled firmware is byte-for-byte the same (every section compared). |
| `2aff062` | E7: colours, opacity and "show" are set only when they change, and the needle moves only when its value changes (SC-11) | 4,488 → 4,512 | 1,514,202 → 1,514,486 | 221,868 → 221,868 | 0 | OK | See below. |

**Why E7 gives the same picture.** The comparison is against the value LVGL itself keeps for
that object, which is exactly what the code last set there. It is better than a separate saved
copy because it cannot go out of date, whichever code set it. In the LVGL 8.4 source,
setting a colour or opacity to the value it already has only marks the object for redrawing.
There is no layout, size or event change for these properties. Showing an object that is
already shown also only marks it for redrawing, and hiding a hidden one already did nothing.
Everything that really changes still marks itself (labels, rings, chart), and LVGL keeps the
two screen buffers in step. Nothing else changes: no requests, no timing, no serial messages.
What it saves: at idle on the Brew page, about 10 areas were redrawn 20 times a second, two of
them 250x250-pixel rings. Now only what changes is redrawn. In flush mode it was the whole
1024x600 screen 20 times a second. One leftover: during SCALE PROBLEM, ZEROING SCALE and NO
WEIGHT STOP, the weight source label is still written twice per update, as before.

**Not applied** (decisions D-210, D-212 and D-217 to D-224 in section 6): E6 (no lines saved),
E8 (as long, harder to read), E9, E10 and E13 (screen layout helpers: out of scope tonight),
E14 (changes what the screen shows), E15 (renaming layout numbers: many layout lines touched for
no change), E17 (logo trim: a builder with different LVGL settings would get a compile error
instead of a logo), E18 (LVGL settings, outside the repo: suggestions in section 10), E19 (holds
the lock longer).

## 6. DECISIONS LOG

Format: D-number | repo | file or area | question | option A | option B | option C | recommended
and implemented | commit | how to undo. Screen decisions are numbered from D-201 (machine from D-101).
"Not applied" means the code was left as it was; nothing to undo.

| D | Repo | File or area | Question | Option A | Option B | Option C | Recommended and implemented | Commit | How to undo |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D-201 | Screen_Discreet | `net.cpp` command queue (SC-01) | Taps made while the machine is out of reach were sent later, maybe hours later. What should happen to them? | Drop any command older than 3 s (`CMD_MAX_AGE_MS`) | Empty the queue whenever the link is not online | Leave as is | A. Trade-off: a tap made during a slow save (up to 4 s) may be dropped, and the user taps again. Safer than acting late. Adds one serial line: `[net] not sent (tapped N s ago): name`. | `f664523` | `git revert f664523` |
| D-202 | Screen_Discreet | `ui.cpp` alerts (SC-02) | Machine error pop-ups could sit behind full-screen cards opened later. | Bring the machine's pop-ups and heads-up box to the front when shown; the screen's own notes keep their place | Close the other cards when an error arrives | Leave as is | A | `16219fe` | `git revert 16219fe` |
| D-203 | Screen_Discreet | `net.cpp` machine address (SC-13) | The address was shared between tasks without the lock. | Write and read it under the lock | Add a change counter | Leave (display only) | A | `325abac` | `git revert 325abac` |
| D-204 | Screen_Discreet | `net.cpp` target temperature (SC-07) | The target was cut, not rounded (92.99 → 92). | Round it (`lroundf`) | Keep one decimal place | Leave as is | A | `a12391b` | `git revert a12391b` |
| D-205 | Screen_Discreet | `net.h`, `ui.cpp` advice text (SC-04) | E2's 225-character advice was cut to 223. | Buffers 224 → 256 (about +2 KB RAM) | Shorten the machine's text (machine repo, out of reach) | Leave as is | A | `b469969` | `git revert b469969` |
| D-206 | Screen_Discreet | `config.h`, `net.h/.cpp`, `ui.cpp`, `.ino` (E1) | Remove code nothing uses? | Remove it (proved unused by grep) | Keep it with a comment | Leave as is | A | `b0df491` | `git revert b0df491` |
| D-207 | Screen_Discreet | `net.cpp` JSON (E2) | Move to the ArduinoJson 7 names (18 warnings)? | New names | Hide the warnings | Leave as is | A | `8669ac4` | `git revert 8669ac4` |
| D-208 | Screen_Discreet | `ui.cpp` text buffers (E3) | Three buffers the compiler says could cut text (they never did). | Make them big enough for the worst case | Hide the warnings | Leave as is | A | `d90652f` | `git revert d90652f` |
| D-209 | Screen_Discreet | `net.cpp` text copies (E5) | One helper for "copy text into a fixed buffer"? | `copyText()` everywhere | `strlcpy()` | Leave as is | A | `d76a79d` | `git revert d76a79d` |
| D-210 | Screen_Discreet | `net.cpp` error texts (E6) | One helper for "the machine's error text, or a fallback"? | A helper | - | Leave as is | C: not applied. It saves no lines, and each place has its own rule (the Wi-Fi one treats 404 specially). | - | - |
| D-211 | Screen_Discreet | `net.cpp` HTTP (E4) | Merge the three HTTP routines, keeping every timeout? | One `httpRequest()`: 600 ms connect; 600 ms read for the polls, 4 s for the rest; polls read the reply only when it is 200 | Keep three routines | - | A | `319956b` | `git revert 319956b` |
| D-212 | Screen_Discreet | `net.cpp` `loadLimits` (E8) | Read the limits from a table? | A table of keys and ranges | - | Leave as is | C: not applied. It is already 12 short lines; a table would be as long and harder to read. | - | - |
| D-213 | Screen_Discreet | `ui.cpp` saved settings (E12) | One pair of helpers for the screen's saved settings? | `pref_get` / `pref_put`, same keys and types | - | Leave as is | A | `62f8118` | `git revert 62f8118` |
| D-214 | Screen_Discreet | `ui.cpp` mode buttons (E11) | One helper for the BREW / STEAM / PROFILES colours? | `set_mode_btns()` | - | Leave as is | A | `faa56eb` | `git revert faa56eb` |
| D-215 | Screen_Discreet | comments (E16, SC-12) | Fix the out-of-date comments? | Fix them | - | Leave as is | A | `9dd0929` | `git revert 9dd0929` |
| D-216 | Screen_Discreet | `ui.cpp` 50 ms updates (E7, SC-11) | Skip redrawing things that did not change? | Compare with the value LVGL keeps for the object (always exact) | A saved copy per call (can go out of date) | Leave as is | A | `2aff062` | `git revert 2aff062` |
| D-217 | Screen_Discreet | `ui.cpp` full-screen cards (E9) | One builder for the 5 full-screen cards? | A helper | - | Leave as is | C: not applied. Screen layout is out of scope tonight, and each card differs in padding and colour. | - | - |
| D-218 | Screen_Discreet | `ui.cpp` dial tiles (E10) | One builder for the dial tiles on Controls and Defaults? | A helper with the sizes as parameters | - | Leave as is | C: not applied (screen layout; the tiles differ in size). | - | - |
| D-219 | Screen_Discreet | `ui.cpp` keyboards (E13) | One builder for the profile name and Wi-Fi password keyboards? | A helper | - | Leave as is | C: not applied (screen layout). | - | - |
| D-220 | Screen_Discreet | `screen_discreet_logo.c` (E17) | Keep only the 16-bit image block (about 190 lines less)? | Trim it, with a clear compile error for other colour settings | - | Leave as is | C: not applied. It saves no flash, and a builder whose LVGL settings differ would get a compile error instead of a logo. Skorch's call. | - | - |
| D-221 | Screen_Discreet | `lv_conf.h` (E18, outside the repo) | Change LVGL's settings? | The suggestions in section 10 | - | Leave as is | C: suggestions only (the file is not in the repo, and builders install it by hand). | - | - |
| D-222 | Screen_Discreet | `ui.cpp` info line (E14, SC-15) | Update the info line once a second instead of every 50 ms? | Once a second | - | Leave as is | C: not applied. It changes what the screen shows and when. | - | - |
| D-223 | Screen_Discreet | `ui.cpp` layout numbers (E15) | Give names to the layout numbers (253, 252, 242...)? | Name them | - | Leave as is | C: not applied. It touches many layout lines for no change in behaviour. | - | - |
| D-224 | Screen_Discreet | `net.cpp` copies of shared data (E19) | Fewer copies of the big structures (about 6 KB RAM)? | Read straight into the shared copy | - | Leave as is | C: not applied. The lock would be held longer while parsing. | - | - |
| D-225 | Screen_Discreet | serial messages | Change the serial port messages? | Keep them exactly as they are (answer 4 before the run) | Tidy them | - | A. The 13 original messages are unchanged (checked against the start tag). The only new one is SC-01's "not sent" line (D-201). | - | - |

## 7. NEEDS HUMAN DECISION - SAFETY

None of these was changed. Each changes how the screen behaves, so it is Skorch's call.

### SC-03: the update password is public (MEDIUM)

- **Where:** `screen_discreet_config.h:52` (`OTA_PASSWORD "screen"`), used at
  `Screen_Discreet.ino:31`. The screen accepts updates over Wi-Fi whenever it has a network
  address.
- **Who can reach it:** anyone on the same network. On home Wi-Fi that is anyone on the home
  network. On the machine's own network "Discreet Coffee" it is anyone in Wi-Fi range, because
  that password ("discreetcoffee", `screen_discreet_config.h:22`) is published by design.
- **What they could do:** put their own firmware on the screen. That firmware could send any
  command the machine accepts: steam on, flush, or settings changes inside the machine's limits.
  The machine still enforces its own limits and error checks, so the screen cannot push it past
  them. But it could act unasked, or show false readings.
- **How likely:** low. Someone nearby would need the intent and the know-how. The impact is
  medium.
- **Options:**
  - A) **Updates only on request.** An "Allow update" button on Defaults opens updates for
    10 minutes, and never while on the machine's own network. The password can stay "screen",
    so the Arduino IDE steps do not change. Cost: one tap before each update.
  - B) **A password for each screen.** It is made up at first start, kept on the screen and
    shown on Defaults, and typed into the IDE. Cost: every screen has a different password,
    and builders read it from the screen.
  - C) **Leave as is,** and say in the instructions that the update password is public.
- **Recommended: A.** Closed by default, nothing secret to manage. The machine has the same
  question for its own updates: see the machine's report.

### SC-10: a missing setting is saved as 0 (LOW, suspected trigger)

- **Where:** `screen_discreet_net.cpp:250-256` reads the settings. A key that is missing from
  the machine's reply becomes 0 (brew temperature and weight excepted). `:288` treats any 200
  reply as success.
- **What could happen:** a machine version that leaves out a key (for example `pidKp`) shows 0
  on Tuning. The next SAVE writes 0 back. With Kp = 0 the boiler would not heat properly until
  someone notices, and the machine's heating error would follow. Today's machine always sends
  every key, so this needs mismatched versions.
- **Also:** when the machine replaces an out-of-range value with its default, it answers
  "savedWithDefaults". The screen just shows SAVED.
- **Options:**
  - A) If any key is missing, show "Could not read all settings" and keep SAVE off. For
    "savedWithDefaults", show "Saved. A value was out of range and was reset to its default".
  - B) Send back only the settings that were read. This needs a check that the machine accepts
    a partial save.
  - C) Leave as is: the machine and screen are released together.
- **Recommended: A.**

### SC-05: a new error may not pop up after the machine restarts twice quickly (LOW)

- **Where:** `screen_discreet_ui.cpp:2552-2556`.
- **What could happen:** alert numbers start again at 1 each time the machine starts. The screen
  only notices a restart when the newest number goes down. After two quick restarts the
  numbers may not go down. A new error that reuses a number the user dismissed earlier then
  does not pop up. The red banner still shows it, and the machine still beeps and protects
  itself.
- **Options:**
  - A) The machine adds a "boot number" to /api/alerts that changes every start, and the screen
    starts afresh when it changes. Needs both repos. This is the clean fix.
  - B) Screen only: start afresh whenever the screen goes from "No machine" back to online.
    Side effect: after a Wi-Fi drop, a pop-up the user already dismissed may show once more.
  - C) Leave as is.
- **Recommended: A,** with B as a stopgap if wanted before the machine changes.

## 8. SCOPE QUESTIONS

- None for the screen. (v1.7.1 belongs to the version 1 machine repo and was not touched.)

## 9. Things I could not verify

- No hardware: nothing was flashed or run on the screen. There are no host-side tests for the
  screen, so "behaviour-identical" claims rest on compiling and on reading the code, as stated
  against each change.
- How each change was shown to be the same is in section 5. Two kinds of proof were used:
  - Reading the library and ESP32 core source: ArduinoJson 7.4.3 (E2), the core's HTTPClient
    (E4) and LVGL 8.4 (E7).
  - Comparing the compiled firmware section by section: identical for E16; for E1, identical
    apart from one line number.
- **E7 is the change most worth watching on the real screen**, because it is about drawing.
  The LVGL source says the picture is the same, but it has not been seen.
- **E4 is the change most worth watching on the network.** It has the same calls and
  timeouts, but it has not been run against the machine.
- The protocol was checked against the machine's source code, not against a running machine.
- How much of the `lvgl` task's 6 KB stack is left (SC-19) can only be measured on the screen.
- `lv_conf.h` (LVGL's settings) is in the workspace's `libraries/screen_libraries`, outside the
  repo, so changes there are only suggestions.

## 10. Suggested next steps

1. **Test the audit branch on the screen** (a clean build, flashed by Skorch, with a new
   version number). Check:
   - The Brew page at idle and during a shot: needle, both rings and their colours, the timer
     turning blue, the weight ring turning green at the target, and the weight label
     (SCALE PROBLEM, ZEROING SCALE..., NO WEIGHT STOP, WEIGHT OFF, PREDICT).
   - STEAM and BREW: the buttons swap colours on both pages, and PROFILES greys out.
   - A pressure profile in use: the Controls tiles grey out, and the "Profile in use" card
     shows, then hides with Classic.
   - Flush mode: the card opens, "Flushing N s" counts, and STOP closes it.
   - The banner: machine off (amber), Wi-Fi off (red), a machine error (red with codes), and
     that it hides when all is well.
   - SAVE on Defaults and Tuning, profile save, delete and select, CALIBRATE and MACHINE WI-FI
     (all now go through the merged HTTP routine, E4).
   - Dark mode and the graph time are remembered after a restart (E12).
   - A button tapped while the machine is off is not acted on when it comes back (SC-01).
2. **Decide the three items in section 7** (SC-03, SC-10, SC-05).
3. **Backlog** (not changed tonight, roughly in order of value):
   - SC-18: a short "Not done" note when the machine refuses a button.
   - SC-19: show how much stack the `lvgl` and `net` tasks have left in the info line, and
     make the 1 KB profile copies in the tap handlers static.
   - SC-06: dim the BREW TEMP tile, or show "--", while steaming.
   - SC-08: use `predictReady` for the E10 button text instead of searching the advice.
   - SC-09: keep the newest events if the machine ever sends more than 8, with one named size.
   - SC-15 / E14: refresh the info line once a second.
   - SC-14: a request counter for SCAN AGAIN.
   - SC-16: the predicted-weight tuning question on the screen (feature work).
   - Read the limits again after the machine restarts (fragile point in section 3).
   - E7 follow-up: decide the weight label's text and colour first, then write them once per
     update.
   - Deferred tidy-ups: E9, E10 and E13 (layout helpers, when layout work is wanted), E15
     (named layout numbers), E17 (logo trim), E19 (fewer copies of shared data).
4. **LVGL settings (E18, `lv_conf.h`, outside the repo; builders install it by hand):**
   - `LV_BUILD_EXAMPLES 0` and every `LV_USE_DEMO_*` 0. Builds get faster and the 9 library
     warnings from LVGL's examples go away. Flash most likely does not change.
   - Switch off the widgets the screen never uses: calendar, colorwheel, menu, msgbox, spinbox,
     spinner, tabview, tileview, win, table, roller, dropdown, list, led, span, canvas, animimg,
     imgbtn, checkbox, slider and bar. A search finds no calls to any of them. The screen uses
     arc, button, label, image, line, chart, meter, switch, textarea and keyboard, which needs
     btnmatrix. This probably saves flash, because the default theme refers to every enabled
     widget. Measure it with a build.
   - `LV_FONT_MONTSERRAT_26` 0: no screen text uses it.
   - Optional: move LVGL's 128 KB heap to PSRAM (`LV_MEM_CUSTOM`). It frees internal RAM but
     drawing gets slower, so only do this if RAM ever runs short.

## 11. How to roll everything back

Nothing on `dev` or `main` was changed, so the simplest way back is: `git switch dev`.
To throw the audit away completely: `git switch dev` then `git branch -D audit/optimisation-2026-12-15`.
To undo one change and keep the rest: on the audit branch, `git revert <commit>` (commits are listed in sections 5 and 6).
If something on the screen is drawn wrongly after flashing this branch, revert E7 first (`git revert 2aff062`).
If saving, profiles, calibration or MACHINE WI-FI misbehave, revert E4 first (`git revert 319956b`).
To reset the audit branch to the start: `git reset --hard pre-audit-2026-12-15` (only on the audit branch).
