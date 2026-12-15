# Overnight audit: touchscreen (Screen_Discreet)

Branch `audit/optimisation-2026-12-15`, made from `dev` at `bda0d22` (V1.4.0 in development).
Safety tag `pre-audit-2026-12-15` marks the starting point. Nothing was pushed, tagged for
release, flashed or uploaded. `dev` and `main` were not changed. The combined summary of both
repos is in `../AUDIT_SUMMARY.md` (the `GIT` folder, outside both repos). The machine's own
report is `../Discreet_V2.0/REVIEW_REPORT.md` on its audit branch.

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

(Written at the end.)

## 2. Baseline vs final metrics

Measured on this PC with Waveshare's esp32-XIP 3.1.1 package (the FQBN in CLAUDE.md), the screen's
libraries only, built into a scratch folder, with all warnings on (`-Wall -Wextra`, which does not
change the code produced).

| Metric | Baseline (`pre-audit-2026-12-15`) | Final |
| --- | --- | --- |
| Code lines (`Screen_Discreet/`: .ino, .h, .cpp, without the logo) | 4,501 | (at the end) |
| Logo image data (`screen_discreet_logo.c`, generated) | 286 lines | (at the end) |
| Flash used by the program | 1,515,002 bytes (48% of 3,145,728) | (at the end) |
| Internal RAM used by global variables | 219,868 bytes (67% of 327,680) | (at the end) |
| Compiler warnings in the screen's own files | 21: 18 are the older ArduinoJson style of call, 2 are possible text truncations (`screen_discreet_ui.cpp` lines 1533 and 1827), 1 is an unused variable (`g_lastSeq`, line 198) | (at the end) |
| Compiler warnings in libraries and the ESP32 core | 10 (not ours, not changed) | (at the end) |
| Host-side tests | none exist for the screen | |

<details><summary>Baseline lines per file</summary>

| File | Lines |
| --- | --- |
| Screen_Discreet.ino | 109 |
| screen_discreet_config.h | 52 |
| screen_discreet_net.cpp | 1037 |
| screen_discreet_net.h | 190 |
| screen_discreet_ui.cpp | 3100 |
| screen_discreet_ui.h | 4 |
| screen_discreet_version.h | 9 |
| screen_discreet_logo.c | 286 |

</details>

## 3. Architecture and bird's-eye view

(Phase 1, in progress.)

## 4. Findings

(Phase 2, in progress.)

## 5. Optimisation changes

(Phase 3, not started.)

## 6. DECISIONS LOG

Format: D-number | repo | file or area | question | option A | option B | option C | recommended
and implemented | commit | how to undo. Screen decisions are numbered from D-201 (machine from D-101).

## 7. NEEDS HUMAN DECISION - SAFETY

(None yet.)

## 8. SCOPE QUESTIONS

- None for the screen. (v1.7.1 belongs to the version 1 machine repo and was not touched.)

## 9. Things I could not verify

- No hardware: nothing was flashed or run on the screen. There are no host-side tests for the
  screen, so "behaviour-identical" claims rest on compiling and on reading the code, as stated
  against each change.
- `lv_conf.h` (LVGL's settings) is in the workspace's `libraries/screen_libraries`, outside the
  repo, so changes there are only suggestions.

## 10. Suggested next steps

(Written at the end.)

## 11. How to roll everything back

Nothing on `dev` or `main` was changed, so the simplest way back is: `git switch dev`.
To throw the audit away completely: `git switch dev` then `git branch -D audit/optimisation-2026-12-15`.
To undo one change and keep the rest: on the audit branch, `git revert <commit>` (commits are listed in sections 5 and 6).
To reset the audit branch to the start: `git reset --hard pre-audit-2026-12-15` (only on the audit branch).
