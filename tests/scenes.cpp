// The scenes: every page and card of the touchscreen, with the real buttons pressed. See tests/README.md.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>

#include <algorithm>

#include "Arduino.h"
#include "fake_net.h"
#include "lvgl.h"
#include "preview.h"
#include "screen_discreet_ui.h"

using namespace fake;

template <size_t N> static void put(char (&out)[N], const char* s) { snprintf(out, N, "%s", s); }

static AlertInfo alert(uint32_t id, int kind, int number, const char* code, const char* title, const char* advice) {
  AlertInfo a;
  a.id = id; a.kind = kind; a.number = number;
  put(a.code, code); put(a.title, title); put(a.advice, advice);
  return a;
}
static void raise(const AlertInfo& a) {
  if (a.kind == ALERT_ERROR) alerts.active[alerts.activeCount++] = a;
  alerts.events[alerts.eventCount++] = a;
  alerts.lastId = a.id;
  alerts.seq++;
}

// a real logged shot, as the machine would report it
static bool playShot(const char* csv, float untilS, float startTempC = 90.0f) {
  std::ifstream in(csv);
  std::string line;
  const uint32_t t0 = millis();
  bool any = false;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#' || line[0] == 's') continue;
    std::stringstream ss(line); std::string v; std::vector<float> n;
    while (std::getline(ss, v, ',')) n.push_back(strtof(v.c_str(), nullptr));
    if (n.size() < 6 || n[0] > untilS) break;
    if (!any) { data.brewOn = data.shotRunning = true; any = true; }
    data.actime = (int)n[0];
    data.pumppower = (int)n[1];
    data.pressure = n[2];
    data.weight = data.weightSource == 3 ? n[5] : n[3];
    data.temp = startTempC - 1.6f * sinf(std::min(n[0], 26.0f) / 26.0f * 3.1416f);   // the logs have no temperature: a typical dip
    const uint32_t due = t0 + (uint32_t)(n[0] * 1000);
    if (due > millis()) run(due - millis());
  }
  if (!any) check(false, "the logged shot has readings");
  return any;
}

void sceneSetup() { reset(); }

static void openAdvanced() { tap("Settings"); tap("ADVANCED"); }

// a shot on the scale, 20 s in, as the machine last reported it
static void midShot() {
  data.brewOn = data.shotRunning = true; data.actime = 20; data.pressure = 8.9f; data.pumppower = 178; data.weight = 21.4f; data.scaleOn = true; data.weightSource = 2; data.targetweight = 36; data.weightoffset = 1;
  run(1500);
}
// a line on the Brew page's graph, by its colour, left to right: tenths of a bar or a gram, or the temperature's height (60 = the set one); -1 = no point
static const uint32_t PRESSURE = 0x3AA7F5, WEIGHT = 0x43A047, TEMPERATURE = 0xE8462F;
static std::vector<int> graphLine(uint32_t colour, lv_obj_t* where = lv_scr_act()) {
  std::vector<int> out;
  std::function<void(lv_obj_t*)> look = [&](lv_obj_t* o) {
    if (lv_obj_check_type(o, &lv_chart_class))
      for (lv_chart_series_t* s = lv_chart_get_series_next(o, nullptr); s; s = lv_chart_get_series_next(o, s)) {
        if (s->color.full != lv_color_hex(colour).full) continue;
        const int n = lv_chart_get_point_count(o), start = lv_chart_get_x_start_point(o, s); const lv_coord_t* y = lv_chart_get_y_array(o, s);
        for (int i = 0; i < n; i++) out.push_back(y[(start + i) % n] == LV_CHART_POINT_NONE ? -1 : y[(start + i) % n]);
      }
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) look(lv_obj_get_child(o, i));
  };
  look(where);
  return out;
}
// the steaming card's own graph: tenths of a degree
static std::vector<int> steamLine(uint32_t colour) {
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(lv_layer_top()); i++) { lv_obj_t* o = lv_obj_get_child(lv_layer_top(), i); if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) continue; const auto l = graphLine(colour, o); if (!l.empty()) return l; }
  return {};
}
// some visible text anywhere over the pages, the small message at the top included
static bool anywhere(const char* part) {
  bool yes = false;
  std::function<void(lv_obj_t*)> look = [&](lv_obj_t* o) { if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return; if (lv_obj_check_type(o, &lv_label_class) && strstr(lv_label_get_text(o), part)) yes = true; for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) look(lv_obj_get_child(o, i)); };
  look(lv_layer_top());
  return yes;
}
// Skorch steaming on 22 December 2026, a reading about every 2.2 s from STEAM on: ready at 14, the valve open from about 21 to 41
static const float kSteaming[] = {90.75, 93.75, 97, 102, 106.5, 109.75, 112.5, 116.25, 118.5, 121, 122.5, 124.75, 126, 128.25, 130.25, 132, 133.5, 135.25, 136.25, 137, 137, 135, 133, 131.75, 132.25, 133.5, 134.5,
                                  134.75, 136, 135.75, 135.75, 134.75, 134.25, 133.5, 133.5, 133.75, 134.75, 135.25, 135.75, 136, 136.5, 137.25, 136.75, 136.5, 134.5, 132.5, 130.5, 128.5, 127.5, 126.75, 125};
static void steamTemps(int from, int to) { for (int i = from; i < to; i++) { data.temp = kSteaming[i]; if (data.boilerBar >= 0) data.boilerBar = i < 21 ? std::min(12.0f, 3 + 0.6f * i) : i < 41 ? 0.95f : std::min(3.3f, 1.9f + 0.2f * (i - 41)); run(2200); } }
static void steamMode(int state) { data.steamByItself = true; data.steamState = state; data.steaming = state == STEAM_HEATING || state == STEAM_READY || state == STEAM_OPEN; data.setpoint = data.steaming ? 135 : 93; }
static std::vector<int> weightLine() { auto w = graphLine(WEIGHT); w.erase(std::remove(w.begin(), w.end(), -1), w.end()); return w; }   // only its points
static bool noJumps(const std::vector<int>& w, int most) { for (size_t i = 1; i < w.size(); i++) if (abs(w[i] - w[i - 1]) > most) return false; return !w.empty() && w[0] <= 30; }
// the install test's steps: the first `passed` pressures have held, and the temperatures are waiting
static void instSteps(int passed) {
  const float held[] = {3.1f, 4.1f, 5.2f, 6.0f, 7.1f, 8.0f, 9.0f, 10.1f}, c[] = {40, 60, 80, 90};
  inst.barCount = 8; for (int i = 0; i < 8; i++) { inst.bars[i].bar = 3.0f + i; inst.bars[i].held = i < passed ? held[i] : 0; }
  inst.tempCount = 4; for (int i = 0; i < 4; i++) inst.temps[i].c = c[i];
}

static void opvLog(const char* csv) {
  std::ifstream in(csv);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#' || line[0] == 's') continue;
    float t = 0, p = 0, b = 0;
    if (sscanf(line.c_str(), "%f,%f,%f", &t, &p, &b) == 3) opvRows.push_back({(int16_t)lroundf(t * 10), (int16_t)lroundf(b * 10)});
  }
}

static const char* kForgotten = "Brew switch not turned on: the test has been reset. Tap START again";

const std::vector<Scene> kScenes = {
  // ---- the Brew page ----
  {"brew_idle", [] { data.temp = 90; data.weight = -0.04f; picture("brew_idle"); check(shows("0.0 g") && !shows("-0.0"), "an empty scale reads 0.0, not -0.0"); }},
#ifndef OLD_SCREEN
  {"brew_idle_no_tank", [] { data.tankOn = false; data.tankSizeL = 0; picture("brew_idle_no_tank"); }},
#endif
  {"brew_shot", [] { playShot(SHOT_LOGS "/shotlog_12.csv", 24); picture("brew_shot"); check(weightLine().size() > 30 && noJumps(weightLine(), 40), "a real shot: the weight line is drawn"); }},
  {"readme_brew", [] { playShot(SHOT_LOGS "/shotlog_12.csv", 31); picture("readme_brew"); }},   // the README's picture
  {"brew_shot_end", [] { playShot(SHOT_LOGS "/shotlog_12.csv", 60); data.brewOn = data.shotRunning = false; data.pressure = 0; picture("brew_shot_end"); }},
  // after a shot pressure and weight hold still, so it can be looked at, and the temperature keeps moving (Skorch, 2026-12-27). V1.4.4 to V1.5.0 stopped it too.
  {"graph_after_shot", [] {
     data.temp = 90; playShot(SHOT_LOGS "/shotlog_12.csv", 60); data.shotRunning = false; data.pressure = 0; run(1500); data.brewOn = false; run(700);
     const auto p = graphLine(PRESSURE), w = graphLine(WEIGHT), t = graphLine(TEMPERATURE); check(p.size() == 90 && w.size() == 90 && t.size() == 90, "the graph has its three lines");
     for (int i = 0; i <= 40; i++) { data.temp = 90 - 0.2f * (i < 20 ? i : 40 - i); run(500); } picture("graph_after_shot");       // 20 s: it cools by 4 C and comes back
     check(graphLine(PRESSURE) == p && graphLine(WEIGHT) == w, "after a shot pressure and weight hold still");
     const auto t2 = graphLine(TEMPERATURE); check(t2 != t && *std::min_element(t2.end() - 40, t2.end()) == 36, "and the temperature keeps moving: 4 C under the set one is drawn");
     data.steaming = true; data.setpoint = 135; for (int i = 0; i < 20; i++) { data.temp = 126 + 0.4f * i; run(500); } const auto t3 = graphLine(TEMPERATURE);
     check(*std::min_element(t3.end() - 19, t3.end()) < 12 && t3.back() > 45 && graphLine(PRESSURE) == p, "steaming after a shot: the graph follows the heat up, from 9 C under to nearly there");
     data.steaming = false; data.setpoint = 90; data.temp = 90; data.weight = 0; data.actime = 0; data.brewOn = data.shotRunning = true; run(3000);
     const auto p3 = graphLine(PRESSURE); check(std::count_if(p3.begin(), p3.end(), [](int v) { return v >= 0; }) <= 8, "the next shot starts with an empty pressure line"); }},
  {"brew_profile_shot", [] {
     put(data.profileName, "Lever 9 to 6"); data.profileSteps = 4;
     playShot(SHOT_LOGS "/shotlog_9.csv", 20);
     data.profileStep = 3; data.profileTargetBar = 8.4f; picture("brew_profile_shot"); }},
  {"brew_predicted", [] { data.weightSource = 3; playShot(SHOT_LOGS "/shotlog_13.csv", 18); picture("brew_predicted"); check(weightLine().size() > 20 && noJumps(weightLine(), 40), "predicted weight: the weight line is drawn"); }},
#ifndef OLD_SCREEN
  {"brew_pid_only", [] { data.pidOnly = true; data.tankOn = false; data.pumppower = 255; picture("brew_pid_only"); }},
#endif
  {"brew_steaming", [] { data.steaming = true; data.temp = 134.6f; data.setpoint = 135; picture("brew_steaming"); }},
  {"brew_tare", [] {
     tap("TARE"); check(sentHas("command tare"), "TARE is sent"); check(shows("TARED"), "and says TARED");
     sent.clear(); run(1500); data.brewOn = true; run(300); tap("TARE");
     check(!sentHas("tare"), "during a shot TARE is not sent"); check(shows("NOT NOW"), "and says NOT NOW"); picture("brew_tare_not_now"); }},
  {"flush", [] { tap("FLUSH"); check(sentHas("command flushOn"), "FLUSH is sent"); data.flushMode = true; picture("flush_waiting_or_on"); data.brewOn = true; data.actime = 4; data.pressure = 2.1f; picture("flush_running"); }},

#ifndef OLD_SCREEN
  // ---- steaming (Skorch, 2026-12-27): a card over nearly the whole screen, with a graph of its own ----
  {"steam", [] {
     data.temp = 93; data.setpoint = 93; data.boilerBar = 3; run(60000); tap("STEAM"); check(sentHas("command steamOn"), "STEAM is sent");
     steamMode(STEAM_HEATING); steamTemps(0, 13); picture("steam_heating"); check(shows("STEAMING") && shows("Heating up") && shows("CLOSE") && !shows("FLUSH"), "on the way up: the card, CLOSE, and no FLUSH yet"); check(shows("126.0") && shows("target 135"), "the temperature and the target");
     const auto t = steamLine(TEMPERATURE); check(t.size() == 240 && t[239] == 1260 && t[239 - 90] == 930, "its graph: the last two minutes, from before STEAM was tapped, and now");
     steamTemps(13, 15); steamMode(STEAM_READY); raise(alert(1, ALERT_GOOD_NEWS, 4, "", "Steam ready", "")); steamTemps(15, 21); check(shows("Ready. Open the steam valve now."), "ready"); check(shows("PRESSURE  12.0 bar"), "the pressure in the boiler"); check(!anywhere("Steam ready"), "the message at the top stays away: the card says it");
     const auto t2 = steamLine(TEMPERATURE); check(t2 != t && t2.size() == 240 && t2[239] == 1370 && t2[239 - 60] < 1250, "the graph scrolls");
     steamMode(STEAM_OPEN); steamTemps(21, 41); picture("steam_open"); check(shows("The steam valve is open") && shows("CLOSE") && !shows("FLUSH"), "steaming"); const auto p = steamLine(PRESSURE); check(p.size() == 240 && p[239] == 95 && p[239 - 95] == 1200 && shows("PRESSURE  0.9"), "the pressure on the graph: down when the valve was opened");
     steamMode(STEAM_FINISHED); raise(alert(2, ALERT_GOOD_NEWS, 7, "", "Steaming finished: now flush the boiler", "")); steamTemps(41, 48); picture("steam_finished"); check(shows("STEAMING FINISHED") && shows("Now flush the boiler") && shows("FLUSH") && shows("CLOSE") && shows("target 93"), "over: FLUSH and CLOSE"); check(steamLine(PRESSURE)[239] > 290, "and the pressure back up");
     check(!anywhere("Steaming finished: now"), "and no second message on top");
     tap("FLUSH"); check(sentHas("command flushOn") && !sentHas("command steamOff"), "FLUSH is sent"); check(shows("GETTING READY"), "and the flush screen comes at once"); data.steamState = STEAM_OFF; data.flushMode = true; steamTemps(48, 50);
     picture("steam_flush_hot"); check(shows("FLUSH MODE ON") && shows("Boiler 127") && shows("until this is under 108"), "it shows how hot the boiler still is"); data.brewOn = true; const float cool[] = {116, 112, 108, 105, 102}; for (int i = 0; i < 5; i++) { data.temp = cool[i]; data.actime = 2 * i; data.pressure = 0.9f; data.pumppower = 255; run(2000); }
     picture("steam_flush_enough"); check(shows("Cool enough") && shows("Boiler 102"), "and says when it is enough"); data.brewOn = false; run(300); tap("STOP FLUSH MODE"); data.flushMode = false; run(500); check(!shows("Boiler"), "back on the Brew page");
     data.temp = 92; tap("FLUSH"); data.flushMode = true; run(500); check(shows("Boiler 92") && !shows("Cool enough") && !shows("under 108"), "an ordinary flush: the temperature, and no advice"); }},
  {"steam_close", [] {
     steamMode(STEAM_READY); data.temp = 134; run(500); check(shows("STEAMING"), "steam switched on from the phone: the card comes too"); tap("CLOSE"); check(sentHas("command steamOff"), "CLOSE sends BREW"); check(!shows("STEAMING"), "and the card goes at once");
     run(3000); check(shows("STEAMING"), "the machine did not hear it: the card is back"); tap("CLOSE"); steamMode(STEAM_OFF); run(3000); check(!shows("STEAMING"), "it did: gone");
     sent.clear(); steamMode(STEAM_FINISHED); run(500); tap("CLOSE"); check(sentHas("command steamOff") && !shows("FINISHED"), "CLOSE when it is over"); }},
  {"steam_timed_out", [] { steamMode(STEAM_TIMED_OUT); data.temp = 135; picture("steam_timed_out"); check(shows("STEAM SWITCHED OFF") && shows("Nobody steamed for 10 minutes") && shows("FLUSH"), "nobody came"); }},
  {"steam_brew_switch", [] {
     steamMode(STEAM_READY); data.temp = 134; run(500); data.brewOn = data.steamHold = true; raise(alert(1, ALERT_GOOD_NEWS, 8, "", "Steam is on, so the pump stays off", "")); picture("steam_brew_switch"); check(shows("THE PUMP STAYS OFF") && shows("Turn the switch off") && shows("CLOSE"), "the brew switch goes on: why nothing happens");
     steamMode(STEAM_FINISHED); run(300); check(shows("still on") && shows("FLUSH"), "still on when steaming is over"); data.brewOn = data.steamHold = false; run(300); check(shows("STEAMING FINISHED"), "off: the usual text"); }},
  {"steam_from_cold", [] { data.setpoint = 90; for (int i = 0; i < 40; i++) { data.temp = 24 + i * 0.1f; run(500); } steamMode(STEAM_HEATING); for (int i = 0; i < 100; i++) { data.temp = 28 + i * 0.8f; run(500); } picture("steam_from_cold"); check(!shows("100") && steamLine(TEMPERATURE)[239] > 1060, "from cold: the graph goes from 0 to 160");
     for (int i = 0; i < 280; i++) { data.temp = 134; run(500); } check(shows("100") && shows("140"), "and from 80 once everything on it is hot"); }},
  {"steam_during_shot", [] { midShot(); steamMode(STEAM_HEATING); run(1000); check(!shows("STEAMING"), "STEAM tapped before the shot is over: the shot stays on the screen"); data.shotRunning = false; run(300); check(shows("STEAMING"), "then the card comes"); }},
  {"steam_older_machine", [] { data.steaming = true; data.steamState = STEAM_READY; data.setpoint = 135; data.temp = 134; run(500); check(shows("Tap CLOSE when you have finished"), "a machine that cannot tell by itself (before V2.4.2): the text says what to do"); check(!shows("PRESSURE") && steamLine(PRESSURE)[239] == -1, "and no pressure, before V2.4.4"); data.steamByItself = data.pidOnly = true; run(500); check(shows("Tap CLOSE when you have finished"), "PID only: it cannot tell either"); }},
  {"steam_error_on_top", [] { steamMode(STEAM_OPEN); data.temp = 162; run(300); raise(alert(1, ALERT_ERROR, 6, "E6", "Over-temperature", "Above 170 C: the heater is locked off. Switch the machine off and let it cool. Check the heater relay (SSR) and thermocouple before using it again.")); run(300); check(shows("Over-temperature"), "an error is on top of the card"); }},

  // ---- the water tank ----
  {"tank_question", [] {
     data.brewOn = true; data.tankAsk = true; data.tankLeftL = 0.2f; picture("tank_question");
     check(shows("so the pump is waiting") && shows("CANCEL SHOT") && !shows("1/3"), "a shot is waiting"); tap("IN 3 SHOTS"); check(sentHas("tank {\"action\":\"continue\",\"shots\":3}"), "not empty yet, remind me in 3 shots"); check(!shows("CHECK THE WATER TANK"), "the card goes at once");
     data.tankAsk = false; picture("tank_question_answered"); }},
  {"tank_question_reminders", [] { data.brewOn = true; data.tankAsk = true; run(300); tap("NEXT SHOT"); check(sentHas("tank {\"action\":\"continue\",\"shots\":1}"), "remind me next shot"); run(3000); check(shows("CHECK THE WATER TANK"), "the machine did not hear it: the card is back"); tap("IN 5 SHOTS"); check(sentHas("tank {\"action\":\"continue\",\"shots\":5}"), "remind me in 5 shots"); }},
  {"tank_question_cancel", [] { data.brewOn = true; data.tankAsk = true; run(300); tap("CANCEL SHOT"); check(sentHas("tank {\"action\":\"cancel\"}"), "CANCEL is sent"); data.tankAsk = false; picture("tank_cancelled"); }},
  {"tank_question_switch_off", [] {   // Skorch, 27 December 2026: he turned the brew switch off, and the card was gone before he could answer
     data.brewOn = true; data.tankAsk = true; run(300); data.brewOn = false; run(5000); picture("tank_question_switch_off"); check(shows("CHECK THE WATER TANK") && !shows("pump is waiting") && shows("CLOSE") && !shows("CANCEL SHOT"), "the brew switch goes off: the card stays, and no shot is waiting");
     tap("CLOSE"); check(sentHas("tank {\"action\":\"cancel\"}") && !shows("SHOT CANCELLED"), "CLOSE just closes it"); }},
  {"tank_question_empty", [] {
     data.brewOn = true; data.tankAsk = true; run(300); tap("IT'S EMPTY"); check(sentHas("tank {\"action\":\"left\",\"part\":0}"), "it's empty: the machine is told"); data.tankAsk = false; picture("tank_fill"); check(shows("FILL THE TANK") && shows("LATER") && !shows("CHECK THE WATER TANK"), "then it says what to do");
     run(60000); check(shows("FILL THE TANK"), "and waits for the filling"); check(!sentHas("refilled"), "nothing is counted before it is full"); data.brewOn = false; tap("THE TANK IS FULL NOW"); check(sentHas("tank {\"action\":\"refilled\"}") && !shows("FILL THE TANK"), "full: counting from there"); }},
  {"tank_question_refilled", [] {
     data.brewOn = true; data.tankAsk = true; run(300); tap("I'VE REFILLED IT"); picture("tank_refilled_with_shot"); check(shows("TANK REFILLED?") && shows("and the shot starts") && !shows("CHECK THE WATER TANK") && !sentHas("refilled"), "filled already: it asks first, and says that the shot starts");
     tap("CANCEL"); run(300); check(shows("CHECK THE WATER TANK"), "CANCEL: back to the question"); tap("I'VE REFILLED IT"); run(4000); check(shows("TANK REFILLED?"), "it stays while the question is open"); tap("YES, THE TANK IS FULL"); check(sentHas("tank {\"action\":\"refilled\"}"), "YES is sent"); }},
  {"tank_question_over_size", [] {   // the question must never open behind another tank card
     openAdvanced(); tap("CONFIGURE TANK SIZE"); check(shows("WATER TANK SIZE"), "the size card is open");
     data.brewOn = true; data.tankAsk = true; run(300); check(shows("CHECK THE WATER TANK"), "the question comes to the front"); }},
  {"tank_refilled", [] {
     tap("TANK\nREFILLED"); picture("tank_refilled"); check(!sentHas("refilled"), "nothing is sent before the YES");
     check(!shows("and the shot starts"), "no shot is waiting"); tap("CANCEL"); check(!sentHas("refilled") && !shows("TANK REFILLED?"), "CANCEL changes nothing");
     tap("TANK\nREFILLED"); tap("YES, THE TANK IS FULL"); check(sentHas("tank {\"action\":\"refilled\"}"), "YES is sent"); }},
  {"tank_size", [] {
     openAdvanced(); tap("CONFIGURE TANK SIZE"); picture("tank_size");
     tap(LV_SYMBOL_PLUS); tap(LV_SYMBOL_PLUS); check(shows("2.3 l"), "+ twice: 2.3 l"); tap("SAVE"); check(sentHas("tank size 2.3"), "SAVE sends 2.3");
     run(300); picture("tank_size_saved"); hold(LV_SYMBOL_MINUS, 6000); check(shows("0.0 l"), "held down it goes to 0"); tap("SAVE"); run(300); picture("tank_size_zero"); }},
  {"tank_size_empty", [] { openAdvanced(); tap("CONFIGURE TANK SIZE"); tap("IT'S EMPTY NOW"); check(sentHas("tank {\"action\":\"left\",\"part\":0}") && shows("FILL THE TANK") && !shows("WATER TANK SIZE"), "it ran dry with no warning: told, and then what to do"); tap("LATER"); check(!shows("FILL THE TANK") && !sentHas("refilled"), "LATER"); }},
  {"tank_failed", [] { data.brewOn = true; data.tankAsk = true; run(300); nextFails = "Could not save it on the card"; tap("NEXT SHOT"); data.tankAsk = false; run(300); picture("tank_failed"); }},

#endif
  // ---- the other questions before and after a shot ----
  {"maintenance_question", [] { data.brewOn = true; data.maintAsk = true; put(data.profileName, "Maintenance"); picture("maintenance_question"); }},
  {"cup_question", [] { run(1500); data.scaleOn = false; data.weightSource = 0; data.predictAsk = true; data.predictAskTargetG = 37.5f; picture("cup_question"); tap(LV_SYMBOL_PLUS); tap("SAVE"); check(sentHas("cup 37.6") || sentHas("cup 38"), "the weight is sent"); }},
  {"cup_question_first", [] { run(1500); data.scaleOn = false; data.weightSource = 0; data.predictAsk = true; data.predictAskTargetG = 37.5f; data.learnDone = false; data.learnShots = 3; picture("cup_question_first"); }},
  {"shot_weighed", [] { run(1500); data.reportPending = true; data.reportCupG = 36.7f; data.reportPredictedG = 37.5f; put(data.reportBy, "Bluetooth scale"); picture("shot_weighed"); }},
  {"scale_problem", [] { data.brewOn = true; data.scaleWaiting = true;
     raise(alert(1, ALERT_ERROR, 10, "E10", "Problem with the scale", "The scale would not settle at zero, or stopped answering, so the pump is waiting. Turn off the brew switch and check the scale, or continue the shot (with predicted weight if it is switched on, otherwise no weight stop)."));
     run(200); picture("scale_problem"); }},

  // ---- errors ----
  {"error_e2", [] { data.brewOn = true;
     raise(alert(1, ALERT_ERROR, 2, "E2", "Too much pressure at the start", "The pressure went to about 12 bar in the first seconds of the shot, so it was stopped. Is a blind basket still in? If not, the brew solenoid did not open, or the pressure sensor is faulty. Check the solenoid, and the sensor plug and wiring."));
     run(200); picture("error_e2"); }},
  {"heads_up_h9", [] { raise(alert(1, ALERT_HEADS_UP, 9, "H9", "Brew switch was on at start-up", "The pump is waiting, so it can't start by itself. Turn the brew switch off, then on when you are ready.")); run(200); picture("heads_up_h9"); }},
  {"good_news", [] { raise(alert(1, ALERT_GOOD_NEWS, 4, "", "Steam ready", "")); run(200); picture("good_news"); }},
  {"offline", [] { data.online = false; link = NET_NO_MACHINE; run(6000); picture("offline"); }},
  // the weight line (Skorch, 2026-12-24): real readings, where the cup weighs 257.6 g until the scale is zeroed. It drew a line to the top.
  {"weight_line", [] {
     data.weightSource = 2; data.targetweight = 36; data.weight = 257.6f; data.pressure = 0; run(2000);
     data.brewOn = data.shotRunning = data.scaleHold = true; run(900); data.weight = 0.02f; run(900); data.scaleHold = false;
     const float g[] = {0.05f, 0.02f, 0.06f, 0.33f, 2.55f, 5.13f, 8.12f, 11.8f, 15.7f, 21.3f, 25.3f, 30.8f, 35.6f};
     for (int s = 0; s <= 12; s++) { data.actime = s; data.weight = g[s]; data.pressure = s < 8 ? 3 : 8.8f; run(1000); }
     data.shotRunning = false; data.pressure = 0; for (float w : {39.1f, 42.5f, 44.0f}) { data.weight = w; run(700); } picture("weight_line");
     std::vector<int> w = weightLine(); check(noJumps(w, 70) && w.size() > 20 && w.back() == 440, "the weight line starts at 0 and follows the coffee, with no line from the cup's weight");
     data.brewOn = false; run(500); data.weight = 257.6f; data.actime = 0; data.brewOn = data.shotRunning = data.flushMode = true; data.weightStopOff = true; run(3000); data.actime = 40; run(1500);
     check(weightLine().empty(), "a flush with the cup on: no weight line"); }},
  {"weight_line_cup_slides", [] {
     data.weightSource = 2; data.brewOn = data.shotRunning = data.scaleHold = true; data.weight = 120; run(700); data.weight = 0; run(600); data.scaleHold = false;
     for (int s = 0; s <= 15; s++) { data.actime = s; data.weight = s < 8 ? 0 : (s - 7) * 1.6f; run(600); }
     data.actime = 16; data.weight = -15.6f; data.weightStopOff = true; run(1500); data.weight = 300; run(600); data.actime = 18; data.weight = 18.1f; run(1500);
     data.weight = 70; run(1000); data.weight = 21; run(1500); picture("weight_line_cup_slides");
     check(noJumps(weightLine(), 60) && weightLine().back() == 210, "the cup slides off, comes back and is knocked: gaps, not lines to the bottom or the top"); }},
  // contact lost during a shot (Skorch, 2026-12-24): it says the shot carries on, and whether it stops by itself
  {"lost_shot", [] { midShot(); data.online = false; link = NET_NO_MACHINE; run(8000); picture("lost_shot");
     check(shows("LOST CONTACT.  The shot is still running and will stop by itself at 36 g."), "with a weight stop: it stops by itself");
     check(!shows("Machine not found"), "no pop-up over a running shot");
     link = NET_WIFI_DOWN; run(20000); check(shows("will stop by itself at 36 g.") && !shows("NO WI-FI") && !shows("CHANGE WI-FI"), "the same while the screen looks for the machine on another Wi-Fi");
     run(65000); check(!shows("LOST CONTACT") && shows("NO WI-FI"), "90 s on, no shot can still be running: the usual message");
     data.online = true; link = NET_ONLINE; data.brewOn = data.shotRunning = false; run(1000); check(!shows("LOST CONTACT") && !shows("NO WI-FI"), "gone when the machine answers"); }},
  {"lost_shot_by_hand", [] { midShot(); data.weightStopOff = true; run(500); data.online = false; link = NET_NO_MACHINE; run(1000); picture("lost_shot_by_hand");
     check(shows("LOST CONTACT.  The shot is still running. Switch it off by hand."), "no weight stop: it says to switch it off");
     data.weightStopOff = false; data.flushMode = true; run(300); check(shows("The flush is still running. Switch it off by hand."), "a flush never stops by itself"); }},
  {"lost_after_shot", [] { midShot(); data.shotRunning = false; run(500); data.online = false; link = NET_NO_MACHINE; run(6000);
     check(!shows("LOST CONTACT") && shows("can't reach the coffee machine") && shows("Machine not found"), "a finished shot, the brew switch still on: the usual message"); }},
  {"no_wifi", [] { data.online = false; link = NET_NO_WIFI_SET; wifiSaved = false; run(1500); networks = {{"Home Wi-Fi", -48, false}, {"Discreet Coffee", -55, false}, {"Next door", -78, false}, {"Cafe guest", -83, true}}; run(1500); picture("no_wifi"); }},

  // ---- Controls, Settings and the pages behind it ----
  {"controls", [] { tap("Controls"); picture("controls"); }},
  {"controls_profile", [] { put(data.profileName, "Lever 9 to 6"); tap("Controls"); picture("controls_profile"); }},
  {"settings", [] { tap("Settings"); picture("settings"); }},
  {"pid", [] { tap("Settings"); tap("PID"); picture("pid"); }},
  {"weigh_with", [] { tap("CHANGE"); check(shows("WEIGH WITH"), "the choices are open"); picture("weigh_with"); tap("LOAD CELL"); check(sentHas("weighLoadCell") && !shows("WEIGH WITH"), "the load cell is sent, and the card closes");
     sent.clear(); tap("CHANGE"); tap("BLUETOOTH SCALE"); check(sent.empty(), "the one in use already: nothing to send"); tap("CHANGE"); tap("CLOSE"); check(!shows("WEIGH WITH") && sent.empty(), "CLOSE");
     data.brewOn = true; run(300); tap("CHANGE"); run(100); check(!shows("WEIGH WITH"), "not while the brew switch is on"); }},
  {"weigh_off", [] { data.weighWith = data.weightSource = 0; run(500); check(shows("WEIGHT OFF") && shows("no weight stop"), "off"); picture("weigh_off"); }},
  {"advanced", [] { data.learning = data.learnDone = false; data.learnShots = 0; config.logShots = false; config.version++; run(100); openAdvanced(); run(300); picture("advanced"); }},   // as on a new machine
  {"advanced_learning", [] { data.weighWith = 3; data.learnDone = false; data.learnShots = 3; openAdvanced(); picture("advanced_learning"); }},

#ifndef OLD_SCREEN
  // ---- the OPV test ----
  {"opv", [] {
     openAdvanced(); tap("TEST OPV"); run(300); picture("opv_known");
     tap("START"); check(sentHas("opv {\"action\":\"start\""), "START is sent"); opv.armed = true; run(4500); picture("opv_armed");
     opv.armed = false; opv.forgotten = true; put(opv.message, kForgotten); run(300); check(shows("the test has been reset"), "reset after 10 s: it says so"); picture("opv_forgotten"); }},
#endif
  {"opv_not_sure", [] {
     openAdvanced(); tap("TEST OPV"); run(300); tap("NOT SURE"); picture("opv_not_sure");
     sent.clear(); tap("WATER"); check(sent.empty(), "WATER does nothing before the pump climbs");
     opv.known = false; opv.brewSwitchOn = true; put(opv.phase, "climb"); put(opv.message, "Climbing: tap WATER the moment water comes from the OPV's pipe"); opv.pressureBar = 9.2f; run(300); picture("opv_not_sure_climbing");
     tap("WATER"); check(sentHas("\"action\":\"water\""), "WATER is sent once it climbs"); }},
  {"opv_climbing", [] {
     openAdvanced(); tap("TEST OPV"); run(300); opv.brewSwitchOn = true; put(opv.phase, "climb"); put(opv.message, "Climbing: watch the OPV's pipe"); opv.climbMs = 8031; opv.lineSlope = 2.34f; opv.lineAt0 = -16.41f; opv.targetBar = 13;
     opvLog(SHOT_LOGS "/opvtest_18.csv"); while (!opvRows.empty() && opvRows.back().first > 120) opvRows.pop_back(); opv.pressureBar = 10.9f; run(300); picture("opv_climbing"); }},
  {"opv_done", [] {
     openAdvanced(); tap("TEST OPV"); run(300); put(opv.phase, "done"); put(opv.result, "target"); put(opv.message, "Pump stopped at 13.0 bar. Did you see water come out of the OPV's pipe?"); opv.climbMs = 8031; opv.stopMs = 12600; opv.lineSlope = 2.34f; opv.lineAt0 = -16.41f; opv.stopBar = 13;
     opvLog(SHOT_LOGS "/opvtest_18.csv"); run(300); picture("opv_ask"); opv.answer = 1; run(300); picture("opv_result_yes"); }},

#ifndef OLD_SCREEN
  // ---- the pump test and learning ----
  {"calibrate", [] {
     openAdvanced(); tap("CALIBRATE", 0); run(300); picture("calibrate");
     tap("START"); check(sentHas("pcal {\"action\":\"arm\"}"), "START is sent"); cal.armed = true; run(300); picture("calibrate_note"); run(5200); picture("calibrate_armed");
     cal.armed = false; cal.forgotten = true; put(cal.message, kForgotten); run(300); check(shows("the test has been reset"), "reset after 10 s: it says so"); picture("calibrate_forgotten"); }},

#endif
  {"calibrate_save", [] {
     openAdvanced(); tap("CALIBRATE", 0); run(300); sent.clear(); tap("SAVE PUMP TEST"); check(sent.empty(), "SAVE PUMP TEST does nothing with nothing measured");
     cal.measured = 12; cal.flowOk = true; put(cal.phase, "done"); put(cal.message, "All done: brew switch off, and empty the jug"); run(300); picture("calibrate_measured");
     tap("SAVE PUMP TEST"); check(sentHas("saveFlow"), "and is sent once the test is done"); }},
  {"calibrate_new_numbers", [] { cal.retainG = 38; cal.highLossGPerS = 0; openAdvanced(); tap("CALIBRATE", 0); run(300); check(shows("38.0 g never reaches the cup."), "the one number it learns, in words"); picture("calibrate_new_numbers"); }},
  // ---- the new install test ----
  {"install", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); picture("install");
     tap("START"); check(sentHas("install start"), "START is sent"); inst.running = true; put(inst.phase, "armed"); put(inst.message, "Test started. Now turn the brew switch on within 10 seconds, and leave it on"); run(300); picture("install_armed");
     inst.running = false; put(inst.phase, "stopped"); put(inst.message, kForgotten); run(300); picture("install_forgotten"); }},
  {"install_climbing", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); inst.running = true; inst.brewSwitchOn = true; put(inst.phase, "climb"); put(inst.message, "Pump on, climbing to 7 bar"); inst.stepBar = 7; inst.pressureBar = 6.4f; inst.pumpPower = 162;
     for (int i = 0; i < 90; i++) instRows.push_back({(int16_t)(i * 2), (int16_t)(i * 0.72f)});
     instSteps(4); run(300); picture("install_climbing"); check(shows("OK, held 6.0") && shows("CLIMBING...") && !shows("OK, held 7"), "each pressure on its own: passed once it has held (Skorch, 2026-12-24)");
     put(inst.phase, "hold"); run(300); check(shows("HOLDING...") && !shows("OK, held 7"), "reaching it is not enough"); instSteps(5); put(inst.phase, "climb"); run(300); check(shows("OK, held 7.1"), "after the hold it passes"); }},
  {"install_pressure_failed", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); put(inst.phase, "failed"); put(inst.pressure, "failed"); instSteps(0);
     put(inst.message, "The pressure kept climbing after the pump was stopped, from 3.1 to 4.2 bar. Turn the brew switch off now, then check the dimmer and its wiring."); run(300); picture("install_pressure_failed"); }},
  {"install_opv", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); inst.running = true; put(inst.phase, "heat"); put(inst.pressure, "warning"); put(inst.valve, "ok"); put(inst.message, "Heating to 60 C"); instSteps(6); inst.temps[0].seconds = 14; inst.step = 1; inst.heatGraph = true; inst.temperatureC = 51;
     put(inst.warning, "The pressure stops at 8.6 bar, so you probably have a 9 bar OPV. Please check it: Discreet works best with a 12 bar OPV."); for (int i = 0; i < 30; i++) instRows.push_back({(int16_t)i, (int16_t)(245 + i * 9)});
     run(300); picture("install_opv"); check(shows("NOT REACHED") && shows("OK, held 8.0"), "a 9 bar OPV: the first pressure it could not reach"); }},
  {"install_switch_off", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); inst.running = true; inst.brewSwitchOn = true; put(inst.phase, "switchOff"); put(inst.pressure, "ok"); put(inst.valve, "ok"); put(inst.message, "Pressure done. Now turn the brew switch off");
     run(300); picture("install_switch_off"); tap("STOP THE TEST"); check(sentHas("install stop"), "the full-screen card can stop the test"); run(300);
     inst.brewSwitchOn = false; put(inst.phase, "heat"); inst.heatGraph = true; run(300); picture("install_switch_off_gone"); }},
  {"install_heating", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); inst.running = true; put(inst.phase, "heat"); put(inst.pressure, "ok"); put(inst.valve, "ok"); put(inst.message, "Heating to 90 C"); inst.heatGraph = true; inst.temperatureC = 84.2f;
     instSteps(8); const int s[] = {24, 41, 58, 0}; for (int i = 0; i < 4; i++) inst.temps[i].seconds = s[i];
     inst.step = 3; for (int i = 0; i < 140; i++) instRows.push_back({(int16_t)i, (int16_t)(245 + i * 4.2f)});
     run(300); picture("install_heating"); inst.step = 2; inst.temps[2].seconds = 0; run(300); picture("install_target_line"); }},   // the line is at 80 at once, with no new reading
  {"install_passed", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); inst.running = true; put(inst.phase, "heat"); run(300); inst.running = false; put(inst.phase, "passed"); put(inst.pressure, "ok"); put(inst.valve, "ok"); put(inst.heater, "ok"); put(inst.message, "All tests passed"); run(300); picture("install_passed"); }},
  {"install_longest_message", [] {
     openAdvanced(); tap("NEW INSTALL"); run(300); put(inst.phase, "failed"); put(inst.pressure, "ok"); put(inst.valve, "failed"); instSteps(0);
     put(inst.message, "The machine restarted when the 3-way valve clicked, because its power dipped. Check the power supply and its wiring, and that the valve relay has its own supply."); run(300); picture("install_longest_message"); }},

  // ---- profiles ----
  {"profiles", [] { put(list.selected, "Lever 9 to 6"); tap("Profiles"); run(300); picture("profiles"); }},
  {"profile_editor", [] { tap("Profiles"); run(300); tap("Lever 9 to 6"); run(300); picture("profile_chosen"); tap("EDIT"); run(400); picture("profile_editor"); }},

  // ---- everything in one go, as in a long day: every page and card opened once (the graphics memory) ----
  {"everything", [] {
     tap("Controls"); run(200); tap("Settings"); run(200); tap("PID"); run(200); openAdvanced(); run(200);
#ifndef OLD_SCREEN
     tap("CONFIGURE TANK SIZE"); run(200); tap("CLOSE");
#endif
     tap("TEST OPV"); run(300); opvLog(SHOT_LOGS "/opvtest_18.csv"); run(500); tap("CLOSE");
     tap("CALIBRATE", 0); run(300); tap("CLOSE"); tap("NEW INSTALL"); run(300); for (int i = 0; i < 300; i++) instRows.push_back({(int16_t)(i * 2), (int16_t)(i / 4)}); run(500); tap("CLOSE");
     tap("Profiles"); run(400); tap("Lever 9 to 6"); run(300); tap("EDIT"); run(400); tap("3 bar"); run(300); picture("everything_step_panel"); tap("DONE"); run(200);
     tapAt(100, 125 + 0); run(300); picture("everything_keyboard"); }},
  // ---- Wi-Fi ----
  // MACHINE WI-FI: which Wi-Fi the machine has, and never waiting for ever (Skorch, 2026-12-23)
  {"wifi_machine", [] {
     networks = {{"Home Wi-Fi", -48, false}, {"Upstairs", -61, false}, {"Discreet Coffee", -55, false}, {"Cafe guest", -83, true}}; data.wifiMode = 0; put(data.wifiHome, "Home Wi-Fi");
     tap("Settings"); tap(LV_SYMBOL_WIFI "  WI-FI"); run(1500); check(shows("The machine is on Home Wi-Fi"), "SCREEN WI-FI says which Wi-Fi the machine is on"); picture("wifi_both_named");
     tap("MACHINE WI-FI"); run(1500); check(shows("The machine is on Home Wi-Fi") && shows("The screen uses Home Wi-Fi"), "so does MACHINE WI-FI"); picture("wifi_machine");
     mwStatus = MW_SENDING; tap("Cafe guest"); run(300); check(sentHas("machine wifi Cafe guest"), "the details are sent"); check(shows("Sending it to the machine"), "it says so");
     data.online = false; run(5000); check(shows("Looking for the machine"), "after a few seconds it says it is looking for the machine"); check(shows("can't see the machine"), "and that it can't see it");
     run(11000); check(sentHas("machine wifi cancelled") && shows("Not sent"), "after 15 s it gives up, says it was not sent, and takes it back"); picture("wifi_machine_not_sent");
     data.online = true; mwStatus = MW_SENDING; tap("Cafe guest"); run(300); mwStatus = MW_SENT; data.wifiTryId = 1; data.wifiTryState = 1; put(data.wifiHome, "Cafe guest"); run(400); check(shows("The machine is joining Cafe guest"), "and it can be tried again"); picture("wifi_machine_joining"); }},
  {"wifi_machine_own", [] {
     networks = {{"Home Wi-Fi", -48, false}, {"Discreet Coffee", -55, false}}; data.wifiMode = 1; put(data.wifiReason, "cantJoin"); put(data.wifiHome, "Old router"); run(300); tap("OK");
     tap("Settings"); tap(LV_SYMBOL_WIFI "  WI-FI"); run(800); check(shows("The machine can't join Old router"), "on its own Wi-Fi: which one it is looking for"); picture("wifi_machine_own"); }},
  {"wifi_long_names", [] {
     networks = {{"Home Wi-Fi", -48, false}}; data.wifiMode = 1; put(data.wifiReason, "cantJoin"); put(data.wifiHome, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"); run(300); tap("OK");
     tap("Settings"); tap(LV_SYMBOL_WIFI "  WI-FI"); run(800); picture("wifi_long_names"); }},
  {"wifi", [] { networks = {{"Home Wi-Fi", -48, false}, {"Discreet Coffee", -55, false}, {"Next door", -78, false}, {"Cafe guest", -83, true}}; tap("Settings"); tap(LV_SYMBOL_WIFI "  WI-FI"); run(1500); picture("wifi"); tap("Next door"); run(400); picture("wifi_password"); }},
  // ---- updating the screen ----
  {"update", [] { ui_ota_show(64, "Receiving update - do not power off"); picture("update"); }},
};
