# Discreet touchscreen: changelog

One entry per version, newest first. Each flashed version has a git tag of the same name
(for example `v1.4.12`), so you can see exactly what code was on the screen:
`git checkout v1.4.12`, or compare two versions with `git diff v1.4.11 v1.4.12`.

Each entry says what changed, why, how it was checked, and which machine version it
needs. The machine firmware has its own changelog in the Discreet_v2.0 repository.

---

## V1.5.7 (2026-12-30) - released 2026-12-31

**The bottom line of Settings says how good the Wi-Fi is, in words, for the touchscreen and for the machine** (Skorch): excellent, strong, good, weak or poor. It was one number, the touchscreen's own. The machine's needs V2.4.14; with an older one that word is left out.

- **Tested on the PC:** all 77 pages, with the longest text that line can have. On Skorch's screen since 30 December.

## V1.5.6 (2026-12-30) - released in V1.5.7

**CHANGE on the weight card: WEIGH WITH load cell, Bluetooth scale, predicted or off.** Needs machine V2.4.11.

- One choice (Skorch), sent at once. It replaces the ON/OFF button on the weight card and the "Use predicted weight" switch under ADVANCED.
- PREDICTED needs the 3-way valve relay, and shows what it has to learn first. LEARNING and CALIBRATE stay under ADVANCED.
- CONTINUE WITH PREDICT is gone from the scale problem pop-up: the machine has no backup in the middle of a shot any more.
- **Tested on the PC:** all 77 pages, light and dark.

## V1.5.5 (2026-12-29) - flashed and released 2026-12-29

**It says which temperature and weight are for now, and which are the saved ones.** Any machine version V1.5.4 works with.

- **Controls:** CURRENT BREW TEMP and CURRENT BREW WEIGHT. **Settings:** DEFAULT BREW TEMP, DEFAULT STEAM TEMP and DEFAULT BREW WEIGHT (Skorch: both tabs said the same, and nothing told you that Controls is not saved).
- The headings of the dial tiles, and of the tiles beside them, are one size smaller (14, not 16): the longest one did not fit.
- Only words and that size changed. The machine's web page has the same names (its `app.js`).
- **Tested on the PC:** all 75 scenes, light and dark. On Skorch's screen since 29 December.

## V1.5.4 (2026-12-27) - flashed and released 2026-12-27

The release holds everything from V1.5.1 on.

**New answers to the water tank question.** For machine V2.4.6. With V2.4.0 to V2.4.5 every NOT EMPTY YET button reminds at the next shot.

- **NOT EMPTY YET: NEXT SHOT, IN 3 SHOTS or IN 5 SHOTS** makes the shot and asks again then (Skorch, 2026-12-27). 1/3, 1/2 and 2/3 are gone: nobody can judge that by eye.
- **IT'S EMPTY** calls the shot off and teaches the machine how fast the tank empties. Then a full screen says to fill the tank, with THE TANK IS FULL NOW or LATER.
- **I'VE REFILLED IT** is for a tank that was filled without telling the machine. It asks first, then the shot starts.
- **The card stays when the brew switch goes off**, until it is answered. CANCEL SHOT is CLOSE then.
- CONFIGURE TANK SIZE has IT'S EMPTY NOW, for a tank that ran dry with no warning.
- **Tested on the PC:** 75 scenes (4 new), light and dark, and the whole tank story with the real machine program. It is on the real screen; **not looked at there yet:** the card itself.

## V1.5.3 (2026-12-27) - flashed 2026-12-27

**The steaming screen's graph shows the boiler pressure too.** For machine V2.4.4; with older ones the graph is as it was.

- **PRESSURE, in blue** like on the Brew page (Skorch), with its own scale of 0 to 12 bar on the right and the pressure now above it. It drops when the steam valve is opened and comes back when it is shut, which is what the machine goes by.
- The text asks you to open the steam valve as soon as it beeps, because the machine now heats at full power until its own thermostat steps in.
- In PID only it says to tap CLOSE when you have finished: without a pressure sensor the machine cannot tell.
- **Tested on the PC:** all 71 scenes, light and dark, and the whole story with the real machine program. **On the real screen** (Skorch, 27 December, a photo): a whole jug with the pressure on the graph, and STEAMING FINISHED at the end.

## V1.5.2 (2026-12-27) - flashed 2026-12-27

**A steaming screen, with a graph of its own.** For machine V2.4.2 or V2.4.3, which work out by themselves when steaming is over. V1.5.1 (below) is in here too: it was never on a screen on its own.

- **STEAM opens a card over nearly the whole screen** (Skorch, 2026-12-27: "a mostly full screen message... saying steaming, and have a separate setpoint and current temp graph on that screen that scrolls"). It shows the temperature, the target, and a graph of both over the last two minutes, which goes on scrolling whether the card is up or not. It says what is going on: heating up, ready, or the steam valve is open. It also comes up when steam is switched on from a phone.
- **CLOSE is always there.** It puts the machine back in brew mode, whatever it was doing.
- **When the steam valve is shut again** the machine beeps and goes back to brew by itself, and the card says STEAMING FINISHED: now flush the boiler, to cool it down before another shot or to refill it before steaming again. FLUSH, next to CLOSE, opens the flush screen. Turning the brew switch on for a shot also takes the card away.
- **Nobody steams for 10 minutes:** the machine goes back to brew, and the card says so.
- **The brew switch goes on while steam is on:** the pump stays off, and the card says why.
- **The flush screen shows the boiler's temperature.** After steaming it says until where to flush (15°C over the brew temperature, because it keeps dropping for about half a minute after the pump has stopped), that steam and very hot water come out, and when it is enough.
- The machine's messages at the top ("Steam ready" and the new ones) stay away while the card is up: it says the same.
- **With an older machine** (before V2.4.2) the card comes up too, with its graph and CLOSE. It says to tap CLOSE when you have finished, because that machine can't tell.
- **Tested on the PC:** 8 new scenes, one of them a whole session with the temperatures of Skorch's own steaming of 22 December. All 71 scenes pass, in light and dark mode, and the graphics memory is 37% at most (36% before). The whole story was also played with the real machine program on the virtual machine: STEAM, the brew switch, a purge, a jug, back to brew by itself, the flush, CLOSE, and ten minutes with nobody there.
- **On the real screen** (Skorch, 27 December): a whole session, with STEAMING FINISHED coming up by itself, and FLUSH until it said cool enough: it settled at the brew temperature. Not looked at yet: the brew switch in steam mode, and ten minutes with nobody steaming.

## V1.5.1 (2026-12-27) - never flashed on its own, part of V1.5.2

**After a shot the temperature keeps moving on the graph.** For machine V2.4.0, the same as V1.5.0.

- **What was wrong** (Skorch, 2026-12-27). After a shot the graph has to hold still, so you can look at the pressure and the weight, but the temperature should carry on. V1.4.4 stopped all of it, until the brew switch went on again: no sign on the graph of the machine getting its heat back, or of the climb to steam. The temperature dial always worked, and so did the graph on the phone page.
- **Now** only pressure and weight hold still. As the temperature moves on, the part from during the shot slides off to the left, as it did before V1.4.4.
- **Tested on the PC:** a new scene, `graph_after_shot`, plays a logged shot, then 20 seconds of cooling and heating, then steam, then the next shot. It fails on V1.5.0 and passes now. All 63 scenes pass, in light and dark mode, and the graphics memory is the same as before (36% at most).
- **Not checked yet:** a real shot on the real screen.

## V1.5.0 (2026-12-24) - public release

**Everything since the last public release, V1.3.3 (10 December).** For machine V2.4.0: update both together. The detail is in the entries below.

- **New:** the new install test (Settings, ADVANCED, NEW INSTALL), the pressure and OPV test, predicted weight with its learning and calibration, the "3-way valve relay fitted" switch, the question before a shot in Maintenance, a switch on the weight card that turns all weighing off, and a photo frame for when the machine is off.
- **New: the water tank** (Skorch, 2026-12-23). PROFILES on the Brew page shares its place with TANK REFILLED, which asks on a full screen first. When the machine counts little water left, a shot waits and a card asks for the tank to be checked: CONTINUE WITH SHOT, CANCEL SHOT, and below them 1/3, 1/2 and 2/3 to teach the count what is really left. ADVANCED: the PRESSURE / OPV tile is now OPV, with a smaller TEST OPV and CONFIGURE TANK SIZE under it.
- **A new licence, non-commercial** (Skorch, 2026-12-23): PolyForm Noncommercial 1.0.0. Free for your own machine; selling it or using it in a business needs permission. Versions before V1.5.0 stay under GPL v3. The libraries' own licences are in THIRD_PARTY_LICENSES.md.
- **Skorch's answers of 2026-12-23:** 12 bar at most; TARE says NOT NOW during a shot; the pump, OPV and install tests say to turn the brew switch on within 10 seconds, and show the machine's message when it resets one.
- **Fixed: the screen could freeze** (found 2026-12-23, while drawing its pages on a PC). The graphics library had 128 KB of memory, and opening every page once needs 185 KB. V1.4.16 could freeze after a few pages, until it was unplugged; this version, with the tank's cards, would have crashed on opening the profile editor. The library now has 512 KB, from the board's big memory. If it ever fails again, the screen restarts by itself.
- **Fixed, from the same pictures:** the seconds and bars beside the OPV test's graph now match its lines ("60 s" was drawn in the middle); buttons that can't be used for the moment can still be read (START, SAVE PUMP TEST, WATER, ON during a shot); the titles above the keyboard are no longer mixed up with the page behind; "Machine not found" no longer cuts the address in two. PID only says what it does, and the Brew page says PID only instead of a pump power of 255.
- **The new install test: TURN THE BREW SWITCH OFF fills the screen** after the pressure part, says that the temperature test is next, and goes away by itself (Skorch, 2026-12-23: the line of text "was not obvious enough").
- **Tap the photo frame to go back to the coffee pages** (Skorch, 2026-12-23: he could not reach the Wi-Fi page past it). The photos start again after a minute with no touch, if the machine is still away.
- **The Wi-Fi pages say which Wi-Fi the machine is on**, or is trying to join, next to the screen's own. It needs machine V2.4.0.
- **Fixed: MACHINE WI-FI could stay on "Sending it to the machine..." for ever** (Skorch, 2026-12-23). If the machine dropped out of reach just then, the screen waited with no limit, and sent it by itself whenever the machine came back. Now it says it is looking for the machine, gives up after 15 s, says it was not sent, and forgets it. CLOSE forgets it too.
- **Contact lost during a shot** (Skorch, 2026-12-24: his screen lost the machine, it looked as if the shot had run for ages, and he switched off a good shot just before its weight stop). The bar at the top now says "LOST CONTACT. The shot is still running and will stop by itself at 36 g.", or "Switch it off by hand." when there is no weight stop. No "Machine not found" pop-up and no photos over a running shot. After 90 seconds, the longest a shot can be, the usual message comes back.
- **The new install test lists each pressure** (Skorch, 2026-12-24): 3 to 10 bar one by one, above the valve and the temperatures. Each passes only once it has held for 2 seconds with the pump off, and says what it held. It needs machine V2.4.0. The orange target line now moves as soon as the step does; it could be 10 seconds late while heating.
- **The Brew page** (Skorch, 2026-12-23): the target temperature is a line across the ring, as on the web page (it was a rounded blob, 6 pixels too far out), and the weighing switch is in the middle, under the target weight.
- **Fixed: the green line from the bottom of the graph to the top at the start of a shot** (Skorch, 2026-12-24). Until the scale has been zeroed for the shot it reads the cup, and that was drawn. V1.4.4 had only cured the target line's jump. Now the weight line starts at 0 with the pump, and only goes where coffee can take it: 8 g a second, the machine's own limit, and 4 g for the scale. A knock or a cup that slides off leaves a gap, so a jump is never drawn. A flush draws no weight. The old program draws his line on the simulated machine and this one does not; his logged shots draw as before.
- **Changed:** the Defaults tab is now called Settings, with PID and ADVANCED pages of its own (Skorch, 2026-12-24; it was called Tuning in the test versions). Maintenance is listed first in Profiles. Predicted weight's texts say that up to about 5 g either way is normal, and to check it with scales every few weeks.
- **Fixed:** button taps made while the machine is off are not sent later, machine errors come in front of other cards, the graph holds still after a shot, and FLUSH waits for the machine before it says to switch on.
- **Building it yourself:** copy `lvgl_settings/lv_conf.h` next to your `lvgl` folder, or it will not build.
- **The first automatic tests** (`tests/`): every page and card drawn on a PC in light and dark mode, 62 scenes that press the real buttons, a memory-error checker, and the graphics memory measured as on the ESP32 (36% used at most). GitHub runs them on every push.
- **Upgrading:** a 3-way valve relay fitted? Switch "3-way valve relay fitted" on (Settings, ADVANCED), or shots no longer let the pressure go.
- Otherwise the code is V1.4.16 with the new version number. The build no longer leaves folder names from the PC inside the firmware file (tools/build_screen.sh).
- **Checked on the real screen (Skorch, 2026-12-23):** V1.4.16 froze on leaving ADVANCED and opening Profiles, as the pictures predicted; V1.5.0 went through every page, the profile editor and the keyboard with no freeze. The new install test ran to its end. On 24 December the low water question stopped a shot, as it should.
- **Not checked on the screen yet:** the flush card (V1.4.16), the lost contact message and the graph's new weight line. The last two work on a simulated machine, with this program and the real machine firmware.

## V1.4.16 (2026-12-22) - flashed 2026-12-22

**The flush card waits for the machine.** For machine V2.3.15.

- After FLUSH it says GETTING READY... and to leave the brew switch off, until the machine confirms flush mode; then FLUSH MODE ON as before. It used to ask for the brew switch at once, and the switch could get there before the command: the machine then ran a normal shot (Skorch, 2026-12-22).
- No answer in 8 s: the card closes, with a message.
- Checked: builds with 0 warnings. Flashed over Wi-Fi and answering; the card has not been looked at on the screen yet.

## V1.4.15 (2026-12-22) - flashed 2026-12-22

**The new install card: START shows at once, and shorter steps.** For machine V2.3.14.

- The steps are now: fill the tank, blind basket in, START then the brew switch (Skorch).
- What the machine says is right under START: "Starting..." on the tap, then "Test started. Now turn the brew switch on, and leave it on" in green. Refusals and failures are there too, in red, and larger than before.
- Something to check (a 9 bar OPV) shows above the graph.
- Checked: builds with 0 warnings. Flashed over Wi-Fi and answering; the card has not been looked at on the screen yet.

## V1.4.14 (2026-12-22) - flashed 2026-12-22

**The new install test, the question in Maintenance, and the 3-way valve relay switch.** Needs machine V2.3.13.

- Tuning > ADVANCED: NEW INSTALL (above BACK) opens a full-screen card for the machine's new install test: the steps, START and STOP, each check's result, and the pressure or temperature graph. With the relay switched off, START asks first (IT'S FITTED: TURN ON, NOT FITTED: CONTINUE, CANCEL). A pass offers SWITCH TO CLASSIC. Closing the card stops a running test.
- The scale tile is now 3-WAY VALVE / LOAD CELL: the "3-way valve relay fitted" switch (sent at once), and the calibration in one sentence. What it is doing takes the instructions' place for 16 s.
- A shot in Maintenance: MAINTENANCE MODE, CANCEL SHOT or CONTINUE ANYWAY. The pump waits for the answer.
- TEST OPV and "Use predicted weight" say so when the relay is switched off.
- Profiles: Maintenance, Classic, then the rest. Maintenance can be copied, not edited or deleted. The templates are all at 90 C.
- Checked: builds with 0 warnings (1,631,166 bytes, 51%), text widths worked out from the fonts. Flashed; not yet looked at on the screen.

## V1.4.13 (2026-12-21) - flashed 2026-12-21

**Predicted weight learning.** Needs machine V2.3.12.

- Tuning > ADVANCED > PREDICTED WEIGHT: the "ask the cup weight" switch is now LEARNING (log every shot), switched at once. During the first learning it shows "Learning, 2 of 5 shots" and stays on.
- The warning when predicted weight is switched on explains learning.
- After a learning shot with no scale: "I predicted X g. What was in the cup?", with a note to pull at least 5 shots, aim for within 3 g, and learn again after new beans or a new grind. After a shot weighed by a Bluetooth scale or the load cell: SHOT WEIGHED, the weight against the prediction, OK.
- Once the first 5 shots are done, I'M HAPPY: STOP LEARNING saves the answer and switches learning off.
- The calibration card's TEST SHOTS is now LEARNING; SAVE SHOT FIT is gone (the machine refits after every shot).
- Checked: builds with 0 warnings. Flashed; not yet checked on the screen by Skorch.

## V1.4.12 (2026-12-21) - flashed 2026-12-21

**The "ask the cup weight" switch works with LOG SHOTS.** Needs machine V2.3.11.

- The ask switch on Tuning > ADVANCED > PREDICTED WEIGHT works when predicted weight or LOG SHOTS is on (it was greyed out unless predicted weight was on).
- The calibration card's steps say LOG SHOTS stays on and the last 30 shots are kept through restarts.
- Closing the calibration card reloads the machine's settings, so a switch the machine turned on shows straight away.
- Checked: builds with 0 warnings. Flashed; not yet checked on the screen by Skorch.

## V1.4.11 (2026-12-20) - flashed 2026-12-21

**PREDICTED WEIGHT tile, its warning, and the calibration card.** Needs machine V2.3.9 (V2.3.10 for the E10 fix).

- Tuning > ADVANCED: "Use predicted weight" (off by default; switching it on shows a "use with caution" warning and turns "ask the cup weight" on), "Ask the cup weight", and CALIBRATE.
- CALIBRATE opens a full-screen card: 1 the pump test (START, STOP, SAVE PUMP TEST), 2 test shots (LOG SHOTS, the shots and fit, SAVE SHOT FIT), the numbers in use, BUILT-IN (tap twice).
- The cup question says "I predicted this shot at X g".
- Later the same version (code review): the E10 button says CONTINUE WITH PREDICT only when predicted weight is switched on (before, always).
- Checked: builds with 0 warnings.

## V1.4.10 (2026-12-20) - flashed 2026-12-20

- The PID tile says "Kp, Ki, Kd and PID only mode"; Wi-Fi in slot 6 and dark mode in slot 7; smaller BACK buttons.

## V1.4.9 (2026-12-20) - flashed 2026-12-20

**Tuning, PID and Advanced pages with BACK; OPV RESET and start warning.** Needs machine V2.3.8.

- Tuning: brew temp, steam temp, brew weight, SAVE; PID, ADVANCED, dark mode, Wi-Fi. PID: Kp, Ki, Kd, SAVE; PID only, BACK. Advanced: temp offset, weight offset, graph time, SAVE; scale, OPV, brew by weight, BACK (Skorch's order).
- OPV card: RESET, the warning before START; switching modes clears the last result.

## V1.4.8 (2026-12-20)

- The OPV check as numbered steps, top to bottom, the same as the machine's web page.

## V1.4.7 (2026-12-20)

- Defaults becomes Tuning, with the OPV check (TEST OPV, a full-screen card), brew by weight and the cup-weight pop-up. Needs machine V2.3.7.

## V1.4.6 (2026-12-18) - flashed 2026-12-18

- The photo frame's status line comes off the info bar (the frame works).

## V1.4.5 (2026-12-18) - flashed 2026-12-18

- The machine's memory line comes off the info bar (it ran to three lines). The machine still warns by itself (H7).

## V1.4.4 (2026-12-18) - flashed 2026-12-18

- The graph holds still after a shot until the next one; a 0 g target is no longer plotted (it drew a vertical green line).
- The own-network pop-up says its password is the public default (the machine audit's S2).

## V1.4.3 (2026-12-18) - flashed 2026-12-18

**The photo frame works.** Tested on Skorch's screen.

- Photo frame (first built 2026-12-17): with the machine out of reach for 1 minute and no touches for 1 minute, the photos in the root of the screen's SD card are shown, 10 s each. The decoder's memory moved to PSRAM (it failed with "not enough memory").
- "No Wi-Fi" waits 20 s, and closes when Wi-Fi joins.
- Also in this build: the overnight audit's screen fixes (2026-12-16; REVIEW_REPORT.md): old button taps are not sent hours later, machine error pop-ups come in front, room for the longest alert advice, 0 warnings, less redrawing.

## V1.4.0 (2026-12-11)

**Development start.** Needs machine V2.3.0.

- ON/OFF switch on the weight card; PREDICT and WEIGHT OFF labels; E10 pop-up offers to continue.
- V1.4.1 and V1.4.2: test builds on the way to V1.4.3, no separate record.

## V1.3.3 and earlier

Public releases: see the GitHub Releases page and the tags `v1.3.1`, `v1.1.1`, `v1-compatible`, `v2.0-first-good-shot`. V1.3.3 (2026-12-10) fixed the Wi-Fi scan on a new screen.
