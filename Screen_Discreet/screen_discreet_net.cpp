#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"
#include "screen_discreet_version.h"

#define ALERTS_POLL_MS 1000
// A button tapped while the machine was out of reach is not sent later (SC-01, audit 2026-12-16):
// STEAM, WEIGHT OFF, TARE or a +/- tapped at night must not reach the machine the next morning.
#define CMD_MAX_AGE_MS 3000

// ---------------------------------------------------------------- state ----
static SemaphoreHandle_t g_mtx;
static MachineData       g_data;
static MachineAlerts     g_alerts;
static MachineConfig     g_cfg;
static MachineConfig     g_cfgToSave;
static volatile int      g_saveStatus = 0;
static volatile bool     g_cfgLoadRequested = false;
static volatile bool     g_saveRequested = false;
static QueueHandle_t     g_cmdQ;
static IPAddress         g_ip;
static bool              g_haveIp = false;
static volatile bool     g_paused = false;
static volatile int      g_link = NET_WIFI_DOWN;

enum { CMD_ADJUST = 0, CMD_COMMAND = 1 };
struct Cmd {
  uint8_t  kind;
  char     name[28];
  int      delta;
  uint32_t queuedMs;                            // millis() when it was tapped
};

static inline void lock()   { xSemaphoreTake(g_mtx, portMAX_DELAY); }
static inline void unlock() { xSemaphoreGive(g_mtx); }

// Copies text into a fixed-size buffer: cut to fit, always ending in 0 (no text counts as "").
static void copyText(char* to, size_t size, const char* from) {
  strncpy(to, from ? from : "", size - 1);
  to[size - 1] = 0;
}

// ----------------------------------------------------------------- HTTP ----
#define HTTP_SAVE_TIMEOUT_MS 4000   // replies that may wait for the machine's SD card (saves, commands)

// One request to the machine. Returns the HTTP code, or -1 if its address is not known yet.
// readTimeoutMs: how long to wait for the reply. bodyOut (if given) gets the reply: on any code
// (an error carries the machine's reason), or with okBodyOnly only on 200 (the polls).
static int httpRequest(const char* method, const String& path, const String* json, String* bodyOut,
                       uint16_t readTimeoutMs = HTTP_SAVE_TIMEOUT_MS, bool okBodyOnly = false) {
  if (!g_haveIp) return -1;
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(readTimeoutMs);
  http.setReuse(false);
  if (!http.begin("http://" + g_ip.toString() + path)) return -1;
  if (json) http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, json ? *json : String());
  if (bodyOut && (okBodyOnly ? code == 200 : code > 0)) *bodyOut = http.getString();
  http.end();
  return code;
}

// The polls: a GET with the short timeout, true (and the reply) only on 200.
static bool httpGet(const String& path, String& body) {
  return httpRequest("GET", path, nullptr, &body, HTTP_TIMEOUT_MS, true) == 200;
}

// -------------------------------------------------------------- polling ----
static void setOffline() {
  lock();
  g_data.online = false;
  unlock();
}

// GET /api/status, mapped onto the values the pages already use.
static bool pollValues() {
  String body;
  if (!httpGet("/api/status", body)) return false;

  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  JsonObject set  = doc["settings"];
  JsonObject live = doc["live"];

  MachineData d;
  d.temp             = doc["temperatureC"] | 0.0f;
  d.pressure         = doc["pressureBar"] | 0.0f;
  d.weight           = doc["weightG"] | 0.0f;
  d.setpoint         = (int)lroundf(doc["targetTempC"] | 0.0f);   // the heater's target now (brew or steam), rounded (SC-07)
  d.pressuresetpoint = live["extractionPressureBar"] | 0;
  d.preinftime       = live["preinfusionS"] | 0;
  d.bloomtime        = live["bloomS"] | 0;
  d.prepressure      = live["preinfusionPressureBar"] | 0.0f;
  d.actime           = doc["shotSeconds"] | 0;
  d.pumppower        = doc["pumpPower"] | 0;
  d.targetweight     = set["targetWeightG"] | 0.0f;
  d.weightoffset     = set["weightOffsetG"] | 0.0f;
  d.scaleOn          = doc["scaleOn"] | false;
  d.steaming         = doc["steaming"] | false;
  JsonObject steam   = doc["steam"];                      // machine V2.4.2
  const char* ss     = steam["state"] | "";
  d.steamByItself    = ss[0] != 0;
  d.steamHold        = steam["pumpHeld"] | false;
  d.boilerBar        = steam["boilerBar"] | -1.0f;
  if (d.steamByItself) d.steamState = strcmp(ss, "heating") == 0 ? STEAM_HEATING : strcmp(ss, "ready") == 0 ? STEAM_READY : strcmp(ss, "steaming") == 0 ? STEAM_OPEN :
                                      strcmp(ss, "finished") == 0 ? STEAM_FINISHED : strcmp(ss, "timedOut") == 0 ? STEAM_TIMED_OUT : STEAM_OFF;
  else if (d.steaming) d.steamState = d.temp > d.setpoint - 5 ? STEAM_READY : STEAM_HEATING;
  JsonObject ask     = doc["predictAsk"];
  d.predictAsk       = ask["pending"] | false;
  d.predictAskTargetG = ask["predictedG"] | (ask["targetG"] | 0.0f);   // what it predicted (machine V2.3.9; older: the target)
  d.learning         = ask["learning"] | false;          // machine V2.3.12
  d.learnDone        = ask["done"] | true;
  d.learnShots       = ask["shots"] | 0;
  d.learnNeed        = ask["need"] | 5;
  JsonObject rep     = ask["report"];
  d.reportPending    = rep["pending"] | false;
  d.reportCupG       = rep["cupG"] | 0.0f;
  d.reportPredictedG = rep["predictedG"] | 0.0f;
  copyText(d.reportBy, sizeof(d.reportBy), rep["by"] | "scale");
  const auto scaleNo = [](const char* s) { return strcmp(s, "bluetooth") == 0 ? 1 : strcmp(s, "loadCell") == 0 ? 2 : strcmp(s, "predict") == 0 ? 3 : 0; };
  d.weightSource     = scaleNo(doc["scaleSource"] | "");
  d.weighWith        = scaleNo(doc["weighWith"] | "");
  const char* shotSt = doc["shotState"] | "idle";
  const bool brewOn  = doc["brewSwitchOn"] | false;
  d.maintAsk         = doc["maintenanceAsk"] | false;
  d.valveRelay       = set["valveRelay"] | true;
  d.pidOnly          = set["pidOnly"] | false;
  JsonObject tank    = doc["tank"];                       // machine V2.4.0
  d.tankOn           = tank["on"] | false;
  d.tankLeftL        = tank["leftL"] | 0.0f;
  d.tankAsk          = tank["ask"] | false;
  d.tankSizeL        = set["tankLitres"] | 0.0f;
  d.scaleHold        = brewOn && strcmp(shotSt, "hold") == 0 && !d.maintAsk && !d.tankAsk;
  d.scaleWaiting     = doc["scaleWaiting"] | false;
  d.shotRunning      = brewOn && !d.maintAsk && !d.tankAsk && !d.scaleWaiting && strcmp(shotSt, "idle") != 0 &&
                       strcmp(shotSt, "weightReached") != 0 && strcmp(shotSt, "aborted") != 0;
  d.flushMode        = doc["flushMode"] | false;
  d.brewOn           = brewOn;
  d.weightStopOff    = brewOn && !d.scaleHold && d.weightSource > 0 && strcmp(doc["scaleTrust"] | "", "ignored") == 0;

  JsonObject prof    = doc["profile"];
  copyText(d.profileName, sizeof(d.profileName), prof["name"] | "");
  d.profileStep      = prof["step"] | 0;
  d.profileSteps     = prof["steps"] | 0;
  d.profileTargetBar = prof["targetBar"] | 0.0f;
  if (d.profileName[0]) d.targetweight = prof["stopAtWeightG"] | 0.0f;   // a profile's own stop weight
  copyText(d.machineVersion, sizeof(d.machineVersion), doc["firmware"] | "");
  JsonObject wifi    = doc["wifi"];
  const char* wm     = wifi["mode"] | "";
  d.wifiMode         = strcmp(wm, "own") == 0 ? 1 : wm[0] ? 0 : -1;
  copyText(d.wifiReason, sizeof(d.wifiReason), wifi["ownReason"] | "");
  d.wifiHomeBack     = wifi["homeBack"] | false;
  d.wifiDbm          = wifi["signalDbm"] | 0;
  copyText(d.wifiHome, sizeof(d.wifiHome), wifi["homeName"] | "");
  d.wifiTryId        = wifi["tryId"] | 0;
  const char* ts     = wifi["tryState"] | "";
  d.wifiTryState     = strcmp(ts, "trying") == 0 ? 1 : strcmp(ts, "joined") == 0 ? 2 : strcmp(ts, "failed") == 0 ? 3 : 0;
  JsonObject mem     = doc["memory"];
  d.memFree          = mem["freeBytes"] | -1;
  d.memLowest        = mem["lowestFreeBytes"] | -1;
  d.stackLoop        = mem["loopStackSpareBytes"] | -1;
  d.stackScale       = mem["scaleStackSpareBytes"] | -1;
  d.stackLoadCell    = mem["loadCellStackSpareBytes"] | -1;

  d.online = true;
  lock();
  g_data = d;
  unlock();
  return true;
}

static void readAlert(JsonObject o, AlertInfo& a) {
  a.id      = o["id"] | 0;
  const char* kind = o["kind"] | "goodNews";
  a.kind    = strcmp(kind, "error") == 0 ? ALERT_ERROR : strcmp(kind, "headsUp") == 0 ? ALERT_HEADS_UP : ALERT_GOOD_NEWS;
  a.number  = o["number"] | 0;
  copyText(a.code, sizeof(a.code), o["code"] | "");
  copyText(a.title, sizeof(a.title), o["title"] | "");
  copyText(a.advice, sizeof(a.advice), o["advice"] | "");
  a.agoS    = o["agoS"] | 0;
  a.latched = o["latched"] | false;
}

// GET /api/alerts. A machine without it (older firmware) just shows no alerts.
static void pollAlerts() {
  String body;
  if (!httpGet("/api/alerts", body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;

  static MachineAlerts a;                       // large: kept off the task's stack
  a = MachineAlerts();
  a.lastId = doc["lastId"] | 0;
  for (JsonObject o : doc["active"].as<JsonArray>()) {
    if (a.activeCount >= 9) break;
    readAlert(o, a.active[a.activeCount++]);
  }
  for (JsonObject o : doc["events"].as<JsonArray>()) {
    if (a.eventCount >= 8) break;
    readAlert(o, a.events[a.eventCount++]);
  }
  lock();
  a.seq = g_alerts.seq + 1;
  g_alerts = a;
  unlock();
}

// --------------------------------------------------------------- limits ----
static MachineLimits g_limits;
static bool          g_limitsLoaded = false;
static uint32_t      g_limitsTriedAt = 0;

static void readRange(JsonArray arr, const char* key, Range& r) {
  for (JsonObject o : arr) {
    if (strcmp(o["key"] | "", key) != 0) continue;
    if (o["min"].is<float>() && o["max"].is<float>() && (float)o["min"] < (float)o["max"]) {
      r.mn = o["min"]; r.mx = o["max"];
    }
    return;
  }
}

static void loadLimits() {
  String body;
  if (!httpGet("/api/limits", body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  MachineLimits l;                                 // starts as the built-in values
  JsonArray s = doc["settings"], live = doc["live"];
  readRange(s, "pidKp", l.Kp);            readRange(s, "pidKi", l.Ki);
  readRange(s, "pidKd", l.Kd);            readRange(s, "tempOffsetC", l.tempOffset);
  readRange(s, "weightOffsetG", l.weightOffset);
  readRange(s, "brewTempC", l.brewTemp);  readRange(s, "steamTempC", l.steamTemp);
  readRange(s, "targetWeightG", l.brewWeight);
  readRange(live, "extractionPressureBar", l.extraction);
  readRange(live, "preinfusionS", l.preinfusion);
  readRange(live, "preinfusionPressureBar", l.preinfPressure);
  readRange(live, "bloomS", l.bloom);
  JsonObject adj = doc["brewTempAdjust"];
  if (adj["min"].is<float>() && adj["max"].is<float>() && (float)adj["min"] < (float)adj["max"]) {
    l.brewTempAdjust.mn = adj["min"]; l.brewTempAdjust.mx = adj["max"];
  }
  if (doc["profile"]["maxWeightG"].is<float>()) l.profileMaxWeightG = doc["profile"]["maxWeightG"];
  lock();
  l.version = g_limits.version + 1;
  g_limits = l;
  unlock();
  g_limitsLoaded = true;
}

bool net_get_limits(MachineLimits& out, uint32_t lastVersion) {
  lock();
  const bool newer = g_limits.version != lastVersion;
  if (newer) out = g_limits;
  unlock();
  return newer;
}

// --------------------------------------------------------------- config ----
static void loadConfig() {
  String body;
  if (!httpGet("/api/config", body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;

  // If a key is missing, fall back to the machine's live value
  // (never 0, which would otherwise be saved back and stop every shot at once).
  lock();
  float liveSetpoint = (float)g_data.setpoint;
  float liveTarget   = g_data.targetweight;
  unlock();

  MachineConfig c;
  c.Kp            = doc["pidKp"] | 0.0f;
  c.Ki            = doc["pidKi"] | 0.0f;
  c.Kd            = doc["pidKd"] | 0.0f;
  c.offset        = doc["tempOffsetC"] | 0.0f;
  c.steamSetpoint = doc["steamTempC"] | 0.0f;
  c.weightOffset  = doc["weightOffsetG"] | 0.0f;
  c.PIDonly       = doc["pidOnly"] | false;
  c.logShots      = doc["logShots"] | false;
  c.setpoint      = doc["brewTempC"] | liveSetpoint;
  c.targetWeight  = doc["targetWeightG"] | liveTarget;
  c.loaded        = true;

  lock();
  c.version = g_cfg.version + 1;
  g_cfg = c;
  unlock();
}

// POST /api/config with only the settings the screen edits. The machine keeps
// everything else (the Wi-Fi details never pass through the screen).
static void saveConfig() {
  MachineConfig c;
  lock();
  c = g_cfgToSave;
  unlock();

  JsonDocument doc;
  doc["pidKp"]         = c.Kp;
  doc["pidKi"]         = c.Ki;
  doc["pidKd"]         = c.Kd;
  doc["tempOffsetC"]   = c.offset;
  doc["steamTempC"]    = c.steamSetpoint;
  doc["weightOffsetG"] = c.weightOffset;
  doc["pidOnly"]       = c.PIDonly;
  doc["brewTempC"]     = (int)lroundf(c.setpoint);       // default brew temp
  doc["targetWeightG"] = (int)lroundf(c.targetWeight);   // default brew weight

  String out;
  serializeJson(doc, out);
  bool ok = httpRequest("POST", "/api/config", &out, nullptr) == 200;
  g_saveStatus = ok ? 2 : 3;
  if (ok) loadConfig();                         // refresh our copy
}

// ------------------------------------------------------ pressure profiles ----
static volatile bool g_profListReq = false;
static ProfileList   g_profList;
static volatile bool g_profGetReq = false;
static char          g_profGetName[PROFILE_NAME_MAX + 1];
static ProfileData   g_profGot;
static uint32_t      g_profGotVersion = 0;
enum { OP_NONE = 0, OP_SAVE, OP_DELETE, OP_SELECT };
static volatile int  g_profOp = OP_NONE;
static ProfileData   g_profToSave;
static char          g_profOpName[PROFILE_NAME_MAX + 1];
static volatile int  g_profStatus = PROF_IDLE;
static char          g_profMessage[96] = "";

// "Bloom 10 to 7" -> "Bloom%2010%20to%207" (names are letters, digits, space . - _)
static String urlEncode(const char* s) {
  String out;
  for (; *s; s++) {
    if (isalnum((unsigned char)*s) || *s == '.' || *s == '-' || *s == '_') out += *s;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", (unsigned char)*s); out += b; }
  }
  return out;
}

static void finishOp(int code, const String& body, const char* okText) {
  lock();
  if (code == 200) {
    g_profStatus = PROF_OK;
    snprintf(g_profMessage, sizeof(g_profMessage), "%s", okText);
  } else {
    JsonDocument doc;
    const char* why = (deserializeJson(doc, body) == DeserializationError::Ok) ? (doc["error"] | "") : "";
    if (!why[0]) why = code < 0 ? "machine not reachable" : "the machine said no";
    g_profStatus = PROF_FAILED;
    snprintf(g_profMessage, sizeof(g_profMessage), "%s", why);
  }
  unlock();
}

static void loadProfileList() {
  String body;
  if (httpRequest("GET", "/api/profiles", nullptr, &body) != 200) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  static ProfileList l;                        // large: kept off the task's stack
  l = ProfileList();
  copyText(l.selected, sizeof(l.selected), doc["selected"] | "");
  for (JsonVariant v : doc["profiles"].as<JsonArray>()) {
    if (l.count >= PROFILE_LIST_MAX) break;
    copyText(l.names[l.count++], PROFILE_NAME_MAX + 1, v | "");
  }
  l.builtIn = doc["builtIn"].as<JsonArray>().size();       // the machine lists them first
  if (l.builtIn > l.count) l.builtIn = l.count;
  lock();
  l.version = g_profList.version + 1;
  g_profList = l;
  unlock();
}

static bool parseProfile(const String& body, ProfileData& p) {
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  p = ProfileData();
  copyText(p.name, sizeof(p.name), doc["name"] | "");
  p.temperatureC     = doc["temperatureC"] | 93.0f;
  p.stopAtWeightG    = doc["stopAtWeightG"] | 0.0f;
  p.rampDownAtWeight = strcmp(doc["atWeight"] | "dump", "rampDown") == 0;
  for (JsonObject o : doc["steps"].as<JsonArray>()) {
    if (p.stepCount >= PROFILE_MAX_STEPS) break;
    ProfileStep& s = p.steps[p.stepCount++];
    copyText(s.name, sizeof(s.name), o["name"] | "");
    s.pumpOff          = strcmp(o["pump"] | "on", "off") == 0;
    s.pressureBar      = o["pressureBar"] | 9.0f;
    s.ramp             = strcmp(o["transition"] | "jump", "ramp") == 0;
    s.seconds          = o["seconds"] | 10;
    s.untilPressureBar = o["untilPressureBar"] | 0.0f;
    s.untilWeightG     = o["untilWeightG"] | 0.0f;
  }
  return true;
}

static String profileJson(const ProfileData& p) {
  JsonDocument doc;
  doc["name"] = p.name;
  doc["temperatureC"] = p.temperatureC;
  doc["stopAtWeightG"] = p.stopAtWeightG;
  doc["atWeight"] = p.rampDownAtWeight ? "rampDown" : "dump";
  JsonArray steps = doc["steps"].to<JsonArray>();
  for (int i = 0; i < p.stepCount; i++) {
    const ProfileStep& s = p.steps[i];
    JsonObject o = steps.add<JsonObject>();
    if (s.name[0]) o["name"] = s.name;
    if (s.pumpOff) o["pump"] = "off";
    else { o["pressureBar"] = s.pressureBar; o["transition"] = s.ramp ? "ramp" : "jump"; }
    o["seconds"] = s.seconds;
    if (s.untilPressureBar > 0) o["untilPressureBar"] = s.untilPressureBar;
    if (s.untilWeightG > 0) o["untilWeightG"] = s.untilWeightG;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

static void processProfiles() {
  if (g_profGetReq) {
    g_profGetReq = false;
    char name[PROFILE_NAME_MAX + 1];
    lock(); memcpy(name, g_profGetName, sizeof(name)); unlock();
    String body;
    static ProfileData p;
    if (httpRequest("GET", "/api/profile?name=" + urlEncode(name), nullptr, &body) == 200 && parseProfile(body, p)) {
      lock(); g_profGot = p; g_profGotVersion++; unlock();
    }
  }

  const int op = g_profOp;
  if (op != OP_NONE) {
    g_profOp = OP_NONE;
    String body;
    int code;
    if (op == OP_SAVE) {
      static ProfileData p;
      lock(); p = g_profToSave; unlock();
      const String json = profileJson(p);
      code = httpRequest("POST", "/api/profile", &json, &body);
      finishOp(code, body, "Saved");
    } else {
      char name[PROFILE_NAME_MAX + 1];
      lock(); memcpy(name, g_profOpName, sizeof(name)); unlock();
      if (op == OP_DELETE) {
        code = httpRequest("DELETE", "/api/profile?name=" + urlEncode(name), nullptr, &body);
        finishOp(code, body, "Deleted");
      } else {
        JsonDocument doc;
        doc["name"] = name;
        String json;
        serializeJson(doc, json);
        code = httpRequest("POST", "/api/profiles/select", &json, &body);
        finishOp(code, body, "In use");
      }
    }
    if (code == 200) { loadProfileList(); pollValues(); }   // show the change straight away
  }

  if (g_profListReq) { g_profListReq = false; loadProfileList(); }
}

// ------------------------------------------------- load cell calibration ----
static volatile bool g_calStartReq = false;
static float         g_calKnownG = 400;
static volatile int  g_calState = CAL_IDLE;
static char          g_calMessage[96] = "";
static uint32_t      g_calLastPoll = 0, g_calStartedAt = 0;
static volatile uint32_t g_calRequestedAt = 0;   // when CALIBRATE was tapped

static void setCal(int state, const char* message) {
  lock();
  g_calState = state;
  snprintf(g_calMessage, sizeof(g_calMessage), "%s", message);
  unlock();
}

static void processCalibration() {
  if (g_calStartReq) {
    g_calStartReq = false;
    // too late (the machine was out of reach): never calibrate later with whatever is on the scale then
    if (millis() - g_calRequestedAt > 5000) { setCal(CAL_FAILED, "no answer from the machine. Try again"); return; }
    JsonDocument doc;
    doc["knownWeightG"] = g_calKnownG;
    String json, body;
    serializeJson(doc, json);
    const int code = httpRequest("POST", "/api/calibrate", &json, &body);
    if (code == 202) {
      g_calStartedAt = g_calLastPoll = millis();
      return;                                    // running: polled below
    }
    JsonDocument r;
    const char* why = (deserializeJson(r, body) == DeserializationError::Ok) ? (r["error"] | "") : "";
    setCal(CAL_FAILED, why[0] ? why : "the machine did not answer");
    return;
  }
  if (g_calState != CAL_RUNNING || millis() - g_calLastPoll < 300) return;
  g_calLastPoll = millis();
  String body;
  if (httpRequest("GET", "/api/calibration", nullptr, &body) != 200) {
    if (millis() - g_calStartedAt > 10000) setCal(CAL_FAILED, "no answer from the machine");
    return;
  }
  JsonDocument r;
  if (deserializeJson(r, body)) return;
  const char* state = r["state"] | "";
  const char* message = r["message"] | "";
  if (strcmp(state, "done") == 0)        setCal(CAL_DONE, message);
  else if (strcmp(state, "failed") == 0) setCal(CAL_FAILED, message);
  else if (millis() - g_calStartedAt > 10000) setCal(CAL_FAILED, "took too long");
}

// ------------------------------------------------ predicted weight tuning ----
static volatile bool g_predReq = false;
static float         g_predCupG = 0;
static bool          g_predSkip = false;
static volatile int  g_predState = PRED_IDLE;
static int           g_predShots = 0;
static char          g_predMessage[96] = "";

static void processPredict() {
  if (!g_predReq) return;
  g_predReq = false;
  JsonDocument doc;
  if (g_predSkip) doc["skip"] = true;
  else            doc["cupG"] = roundf(g_predCupG * 10.0f) / 10.0f;
  String json, body;
  serializeJson(doc, json);
  const int code = httpRequest("POST", "/api/predict", &json, &body);
  JsonDocument r;
  const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
  lock();
  if (code == 200) {
    g_predState = PRED_OK;
    g_predShots = parsed ? (r["shots"] | 0) : 0;
    g_predMessage[0] = 0;
  } else {
    g_predState = PRED_FAILED;
    copyText(g_predMessage, sizeof(g_predMessage), parsed ? (r["error"] | "the machine did not answer") : "the machine did not answer");
  }
  unlock();
  pollValues();                                  // the question goes away straight away
}

// --------------------------------------------------------- the water tank ----
static volatile bool g_tankReq = false;
static bool          g_tankIsSize = false;       // the size is a setting: /api/config
static char          g_tankJson[64] = "";
static volatile int  g_tankState = PRED_IDLE;
static char          g_tankMessage[96] = "";

static void tankQueue(const char* json, bool isSize) {
  lock();
  copyText(g_tankJson, sizeof(g_tankJson), json);
  g_tankIsSize = isSize;
  g_tankState = PRED_SENDING;
  g_tankMessage[0] = 0;
  unlock();
  g_tankReq = true;
}

static void processTank() {
  if (!g_tankReq) return;
  g_tankReq = false;
  lock();
  String json = g_tankJson, body;
  const bool isSize = g_tankIsSize;
  unlock();
  const int code = httpRequest("POST", isSize ? "/api/config" : "/api/tank", &json, &body);
  JsonDocument r;
  const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
  lock();
  g_tankState = code == 200 ? PRED_OK : PRED_FAILED;
  copyText(g_tankMessage, sizeof(g_tankMessage), code == 200 ? "" : parsed ? (r["error"] | "the machine did not answer") : "the machine did not answer");
  unlock();
  pollValues();                                  // the question goes away, and the new level shows, straight away
}

// ------------------------------------------------- the OPV check ----
#define OPV_POLL_MS 400
static volatile bool g_opvWatch = false;
static uint32_t      g_opvLastPoll = 0;
static OpvState      g_opv;
static int16_t*      g_opvT = nullptr;           // OPV_ROWS_MAX each, in PSRAM when there is some
static int16_t*      g_opvB = nullptr;
static volatile bool g_opvPostReq = false;
static char          g_opvPostJson[96] = "";
static volatile int  g_opvPostState = PRED_IDLE;
static char          g_opvPostMessage[96] = "";

static void pollOpv() {
  if (!g_opvT) {
    g_opvT = (int16_t*)ps_malloc(OPV_ROWS_MAX * sizeof(int16_t));
    g_opvB = (int16_t*)ps_malloc(OPV_ROWS_MAX * sizeof(int16_t));
    if (!g_opvT || !g_opvB) return;
  }
  int have;
  lock(); have = g_opv.rowCount; unlock();
  String body;
  if (!httpGet("/api/opvcheck?from=" + String(have), body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  OpvState s;
  s.valid        = true;
  s.armed        = doc["armed"] | false;
  s.forgotten    = doc["forgotten"] | false;
  s.known        = doc["known"] | true;
  s.predicted    = doc["predicted"] | false;
  s.brewSwitchOn = doc["brewSwitchOn"] | false;
  copyText(s.phase, sizeof(s.phase), doc["phase"] | "");
  copyText(s.result, sizeof(s.result), doc["result"] | "");
  copyText(s.message, sizeof(s.message), doc["message"] | "");
  s.opvBar      = doc["opvBar"] | 12.0f;
  s.aboveBar    = doc["aboveBar"] | 1.0f;
  s.targetBar   = doc["targetBar"] | 13.0f;
  s.stopBar     = doc["stopBar"] | 0.0f;
  s.foundBar    = doc["foundBar"] | 0.0f;
  s.pressureBar = doc["pressureBar"] | 0.0f;
  s.lineSlope   = doc["lineSlope"] | 0.0f;
  s.lineAt0     = doc["lineAt0"] | 0.0f;
  s.climbMs     = doc["climbMs"] | -1;
  s.stopMs      = doc["stopMs"] | -1;
  s.tapMs       = doc["tapMs"] | -1;
  s.answer      = doc["answer"] | 0;
  const int machineRows = doc["rowCount"] | 0;
  lock();
  if (machineRows < have) {
    s.rowCount = 0;                               // a new run: read it again from the start
  } else {
    int n = have;
    for (JsonArray r : doc["rows"].as<JsonArray>()) {
      if (n >= OPV_ROWS_MAX) break;
      g_opvT[n] = (int16_t)lroundf((r[0] | 0.0f) * 10.0f);
      g_opvB[n] = (int16_t)lroundf((r[1] | 0.0f) * 10.0f);
      n++;
    }
    s.rowCount = n;
  }
  g_opv = s;
  unlock();
}

static void processOpv() {
  if (g_opvPostReq) {
    g_opvPostReq = false;
    String json = g_opvPostJson, body;
    const int code = httpRequest("POST", "/api/opvcheck", &json, &body);
    JsonDocument r;
    const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
    lock();
    g_opvPostState = code == 200 ? PRED_OK : PRED_FAILED;
    copyText(g_opvPostMessage, sizeof(g_opvPostMessage), code == 200 ? "" : parsed ? (r["error"] | "the machine did not answer") : "the machine did not answer");
    unlock();
    g_opvLastPoll = 0;                            // show the answer straight away
  }
  if (!g_opvWatch || millis() - g_opvLastPoll < OPV_POLL_MS) return;
  g_opvLastPoll = millis();
  pollOpv();
}

// ------------------------------------------------- the new install test ----
#define INST_POLL_MS 500
static volatile bool g_instWatch = false;
static uint32_t      g_instLastPoll = 0;
static InstState     g_inst;
static int16_t       g_instT[INST_ROWS_MAX], g_instV[INST_ROWS_MAX];
static volatile bool g_instPostReq = false;
static char          g_instPostAction[12] = "";
static volatile int  g_instPostState = PRED_IDLE;
static char          g_instPostMessage[128] = "";

static void pollInst() {
  int have; bool hadHeat;
  lock(); have = g_inst.rowCount; hadHeat = g_inst.heatGraph; unlock();
  String body;
  if (!httpGet("/api/installtest?from=" + String(have), body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  static InstState s;                             // large: kept off the task's stack
  s = InstState();
  s.valid        = true;
  s.running      = doc["running"] | false;
  s.valveRelay   = doc["valveRelay"] | true;
  s.brewSwitchOn = doc["brewSwitchOn"] | false;
  copyText(s.phase, sizeof(s.phase), doc["phase"] | "");
  copyText(s.message, sizeof(s.message), doc["message"] | "");
  copyText(s.warning, sizeof(s.warning), doc["warning"] | "");
  copyText(s.pressure, sizeof(s.pressure), doc["pressure"] | "");
  copyText(s.valve, sizeof(s.valve), doc["valve"] | "");
  copyText(s.heater, sizeof(s.heater), doc["heater"] | "");
  s.step         = doc["step"] | 0;
  s.pressureBar  = doc["pressureBar"] | 0.0f;
  s.temperatureC = doc["temperatureC"] | 0.0f;
  s.pumpPower    = doc["pumpPower"] | 0;
  s.stepBar      = doc["bars"][s.step] | 0.0f;
  JsonArray held = doc["held"];
  for (size_t i = 0; i < held.size() && i < INST_BARS_MAX; i++) {
    s.bars[i].bar = doc["bars"][i] | 0.0f; s.bars[i].held = held[i] | 0.0f;
    s.barCount++;
  }
  for (JsonObject o : doc["temps"].as<JsonArray>()) {
    if (s.tempCount >= INST_TEMPS_MAX) break;
    auto& t = s.temps[s.tempCount++];
    t.c = o["c"] | 0.0f; t.seconds = o["seconds"] | 0; t.skipped = o["skipped"] | false;
  }
  s.heatGraph = strcmp(doc["graph"] | "", "temperature") == 0;
  const int machineRows = doc["rowCount"] | 0;
  lock();
  if (machineRows < have || s.heatGraph != hadHeat) {
    s.rowCount = 0;                               // the other graph, or a new run: read it from the start
  } else {
    int n = have;
    for (JsonArray r : doc["rows"].as<JsonArray>()) {
      if (n >= INST_ROWS_MAX) break;
      g_instT[n] = (int16_t)lroundf((r[0] | 0.0f) * (s.heatGraph ? 1.0f : 10.0f));
      g_instV[n] = (int16_t)lroundf((r[1] | 0.0f) * 10.0f);
      n++;
    }
    s.rowCount = n;
  }
  g_inst = s;
  unlock();
}

static void processInst() {
  if (g_instPostReq) {
    g_instPostReq = false;
    String json = String("{\"action\":\"") + g_instPostAction + "\"}", body;
    const int code = httpRequest("POST", "/api/installtest", &json, &body);
    JsonDocument r;
    const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
    lock();
    g_instPostState = code == 200 ? PRED_OK : PRED_FAILED;
    copyText(g_instPostMessage, sizeof(g_instPostMessage), code == 200 ? "" : parsed ? (r["error"] | "the machine did not answer") : "the machine did not answer");
    unlock();
    g_instLastPoll = 0;                           // show the answer straight away
  }
  if (!g_instWatch || millis() - g_instLastPoll < INST_POLL_MS) return;
  g_instLastPoll = millis();
  pollInst();
}

// ------------------------------------- calibrating predicted weight ----
#define CAL_POLL_MS 700
static volatile bool g_pcalWatch = false;
static uint32_t      g_pcalLastPoll = 0;
static CalState      g_pcal;
static volatile bool g_pcalPostReq = false;
static char          g_pcalPostJson[64] = "";
static volatile int  g_pcalPostState = PRED_IDLE;
static char          g_pcalPostMessage[96] = "";

static void pollPcal() {
  String body;
  if (!httpGet("/api/flowtest", body)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  CalState s;
  s.valid = true;
  JsonObject fl = doc["flow"];
  s.armed = fl["armed"] | false;
  s.forgotten = fl["forgotten"] | false;
  s.scale = fl["scale"] | false;
  s.liveG = fl["liveG"] | 0.0f;
  copyText(s.phase, sizeof(s.phase), fl["phase"] | "");
  copyText(s.message, sizeof(s.message), fl["message"] | "");
  s.brewSwitchOn = doc["live"]["brewSwitchOn"] | false;
  s.flowOk = doc["flowFit"]["ok"] | false;
  s.measured = s.flowOk ? (int)doc["flowFit"]["table"].size() : 0;
  JsonObject lg = doc["log"];
  s.logOn = lg["on"] | false;
  s.logging = lg["logging"] | false;
  JsonArray shots = lg["shots"];
  s.shots = shots.size();
  if (s.shots > 0) {
    JsonObject last = shots[s.shots - 1];
    s.lastPredictedG = last["predictedG"] | -1.0f;
    const float cup = last["cupG"] | -1.0f, sc = last["scaleG"] | -1.0f;
    s.lastCupG = cup >= 0 ? cup : sc;
  }
  JsonObject sf = doc["shotFit"];
  s.fitOk = sf["ok"] | false;
  s.withCup = sf["shots"] | 0;
  s.needShots = sf["needShots"] | 4;
  s.fitRetainG = sf["retainG"] | 0.0f;
  s.fitLossGPerS = sf["highLossGPerS"] | 0.0f;
  s.rmsNowG = sf["rmsNowG"] | 0.0f;
  s.rmsFitG = sf["rmsFitG"] | 0.0f;
  JsonObject m = doc["model"];
  s.on = m["ready"] | false;
  s.learning = m["learning"] | false;
  s.builtIn = m["builtIn"] | true;
  s.retainG = m["retainG"] | 0.0f;
  s.highLossGPerS = m["highLossGPerS"] | 0.0f;
  JsonObject ln = doc["learn"];
  s.learnShots = ln["shots"] | 0;
  s.learnNeed = ln["need"] | 5;
  s.learnDone = ln["done"] | true;
  lock();
  g_pcal = s;
  unlock();
}

static void processPcal() {
  if (g_pcalPostReq) {
    g_pcalPostReq = false;
    String json = g_pcalPostJson, body;
    const int code = httpRequest("POST", "/api/flowtest", &json, &body);
    JsonDocument r;
    const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
    lock();
    g_pcalPostState = code == 200 ? PRED_OK : PRED_FAILED;
    copyText(g_pcalPostMessage, sizeof(g_pcalPostMessage), code == 200 ? "" : parsed ? (r["error"] | "the machine did not answer") : "the machine did not answer");
    unlock();
    g_pcalLastPoll = 0;
  }
  if (!g_pcalWatch || millis() - g_pcalLastPoll < CAL_POLL_MS) return;
  g_pcalLastPoll = millis();
  pollPcal();
}

// ----------------------------------------------------------- connection ----
// ---- Wi-Fi details (typed in on the screen, kept in its own memory) ----
static char          g_ssid[33] = "", g_pass[65] = "";
static bool          g_wifiLoaded = false;
static volatile bool g_wifiChanged = false;     // new details: drop the old network and join the new one
static volatile bool g_setupMode = false;       // setup screen open: don't keep retrying
static volatile bool g_scanRequested = false;
static bool          g_wifiPending = false;     // new details not yet saved: saved once they join
static char          g_oldSsid[33] = "", g_oldPass[65] = "";
static volatile int  g_scanCount = 0;           // -1 while looking
static WifiNetwork   g_scan[WIFI_SCAN_MAX];

// Called from the network task only. Reads the saved details once. A screen updated
// from an older version (Wi-Fi built in) still has its network in the Wi-Fi chip's own
// memory, so that is used, and saved, if nothing is saved yet.
static void wifiLoad() {
  if (g_wifiLoaded) return;
  g_wifiLoaded = true;
  Preferences p;
  if (p.begin("discreet", true)) {
    String s = p.getString("wifiSsid", ""), w = p.getString("wifiPass", "");
    p.end();
    lock();
    snprintf(g_ssid, sizeof(g_ssid), "%s", s.c_str());
    snprintf(g_pass, sizeof(g_pass), "%s", w.c_str());
    unlock();
  }
  if (g_ssid[0]) return;
  WiFi.mode(WIFI_STA);
  wifi_config_t c;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK && c.sta.ssid[0]) {
    char s[33], w[65];
    memcpy(s, c.sta.ssid, 32);     s[32] = 0;
    memcpy(w, c.sta.password, 64); w[64] = 0;
    net_wifi_set(s, w);
    g_wifiChanged = false;                      // nothing to drop: not joined yet
  }
}

// Stop a join that hasn't worked. The Wi-Fi library otherwise keeps retrying it in the
// background for ever (it treats "network not found" as a passing fault), which keeps the
// Wi-Fi chip busy and makes every scan fail: a new screen with no Wi-Fi saved, near a
// machine that is on your Wi-Fi, could never list any networks (fixed in V1.3.3).
static void stopJoining() {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
}

static void wifiScan() {
  WiFi.mode(WIFI_STA);
  int n = WIFI_SCAN_FAILED;
  for (int attempt = 1; attempt <= 3 && n < 0; attempt++) {
    if (WiFi.status() != WL_CONNECTED) {        // a join in progress makes the scan fail
      stopJoining();
      vTaskDelay(pdMS_TO_TICKS(attempt * 300)); // give the chip time to stop
    }
    n = WiFi.scanNetworks(false, false);
    Serial.printf("[net] Wi-Fi scan (try %d): %d networks\n", attempt, n);
  }
  WifiNetwork found[WIFI_SCAN_MAX];
  int k = 0;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0 || s.length() > 32) continue;   // hidden networks
    int rssi = WiFi.RSSI(i);
    int j = 0;
    while (j < k && strcmp(found[j].ssid, s.c_str()) != 0) j++;
    if (j < k) { if (rssi > found[j].rssi) found[j].rssi = rssi; continue; }   // same name, several routers
    if (k == WIFI_SCAN_MAX) continue;
    snprintf(found[k].ssid, sizeof(found[k].ssid), "%s", s.c_str());
    found[k].rssi = rssi;
    found[k].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    k++;
  }
  WiFi.scanDelete();
  for (int a = 1; a < k; a++)                   // strongest first
    for (int b = a; b > 0 && found[b].rssi > found[b - 1].rssi; b--) { WifiNetwork t = found[b]; found[b] = found[b - 1]; found[b - 1] = t; }
  lock();
  memcpy(g_scan, found, sizeof(found));
  g_scanCount = k;
  unlock();
}

// The new details have joined: keep them.
static void wifiSaveIfNew() {
  char s[33], w[65];
  String joined = WiFi.SSID();
  lock();
  bool pending = g_wifiPending && !g_wifiChanged && joined == String(g_ssid);   // on the new network, not still the old one
  if (pending) g_wifiPending = false;
  memcpy(s, g_ssid, sizeof(s));
  memcpy(w, g_pass, sizeof(w));
  unlock();
  if (!pending) return;
  Preferences p;
  if (p.begin("discreet", false)) { p.putString("wifiSsid", s); p.putString("wifiPass", w); p.end(); }
}

static volatile bool g_onOwn = false;           // joined the machine's own network, not yours
static char          g_nextSsid[33] = "", g_nextPass[65] = "";   // sent to the machine, not the screen's yet
static volatile bool g_mwRequested = false;
static volatile int  g_mwState = MW_IDLE;
static uint32_t      g_mwTryId = 0;
static char          g_mwMessage[96] = "";

static bool joinWait(const char* ssid, const char* pass) {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                         // lower latency
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000 && !g_wifiChanged && !g_scanRequested) {
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  if (WiFi.status() == WL_CONNECTED) return true;   // stays on auto-reconnect, for drop-outs
  stopJoining();                                    // not joined: don't leave it retrying in the background
  return false;
}

static void wifiEnsure() {
  if (g_wifiChanged) {
    g_wifiChanged = false;
    WiFi.disconnect(false, false);
    g_haveIp = false;
    g_onOwn = false;
  }
  if (WiFi.status() == WL_CONNECTED) { if (!g_onOwn) wifiSaveIfNew(); return; }
  g_haveIp = false;
  g_onOwn = false;
  char s[33], w[65];
  bool pending;
  lock();
  memcpy(s, g_ssid, sizeof(s));
  memcpy(w, g_pass, sizeof(w));
  pending = g_wifiPending;
  unlock();
  // your Wi-Fi first; then the machine's own network (not while new details are being tried)
  if (s[0] && joinWait(s, w)) return;
  char ns[33], nw[65];                          // the network just sent to the machine
  lock(); memcpy(ns, g_nextSsid, sizeof(ns)); memcpy(nw, g_nextPass, sizeof(nw)); unlock();
  if (ns[0] && strcmp(ns, s) != 0 && joinWait(ns, nw)) return;
  if (pending || g_wifiChanged || g_scanRequested) return;
  if (joinWait(OWN_WIFI_NAME, OWN_WIFI_PASSWORD)) { g_onOwn = true; Serial.println("[net] on the machine's own network"); }
}

// On your Wi-Fi, but the machine has not been found there for a while: it may be on its
// own network (it couldn't join your Wi-Fi), so try that now and then.
static uint32_t g_noMachineSince = 0, g_lastOwnTry = 0;
static void tryOwnIfMachineMissing() {
  if (g_onOwn || g_setupMode || g_noMachineSince == 0) return;
  const uint32_t now = millis();
  if (now - g_noMachineSince < OWN_WIFI_TRY_AFTER_MS) return;
  if (g_lastOwnTry != 0 && now - g_lastOwnTry < OWN_WIFI_RETRY_MS) return;
  g_lastOwnTry = now;
  if (joinWait(OWN_WIFI_NAME, OWN_WIFI_PASSWORD)) {
    g_onOwn = true;
    g_haveIp = false;
    g_noMachineSince = 0;
    Serial.println("[net] machine not on your Wi-Fi: joined its own network");
  } else {
    WiFi.disconnect(false, false);              // back to your Wi-Fi on the next pass
  }
}

static void resolveMachine() {
  IPAddress ip;
  bool ok;
  if (g_onOwn) {                                // its own network: the machine is the gateway (192.168.4.1)
    ip = WiFi.gatewayIP();
    ok = ip != IPAddress(0, 0, 0, 0);
  } else {
    // Same lookup your working sketch relied on (discreet.local), done once and cached
    ok = (WiFi.hostByName(MACHINE_HOST, ip) == 1);
    if (!ok && strlen(MACHINE_FALLBACK_IP) > 0) ok = ip.fromString(MACHINE_FALLBACK_IP);
  }
  lock();                                       // net_info reads them from the display task (SC-13)
  g_ip = ip;
  g_haveIp = ok;
  unlock();
}

// POST /api/wifi with the details from net_machine_wifi.
static void processMachineWifi() {
  JsonDocument doc;
  lock();
  const bool go = g_mwRequested;                // under the lock, as net_machine_wifi_cancel() can take it back
  g_mwRequested = false;
  if (go) { doc["ssid"] = g_nextSsid; doc["password"] = g_nextPass; }
  unlock();
  if (!go) return;
  String json, body;
  serializeJson(doc, json);
  const int code = httpRequest("POST", "/api/wifi", &json, &body);
  JsonDocument r;
  const bool parsed = deserializeJson(r, body) == DeserializationError::Ok;
  lock();
  if (code == 200 && parsed) {
    g_mwTryId = r["tryId"] | 0;
    g_mwState = MW_SENT;
  } else {
    const char* why = parsed ? (r["error"] | "") : "";
    if (code == 404) why = "the machine's firmware is too old (it needs V2.2.1 or later)";
    if (!why[0]) why = code < 0 ? "the machine did not answer" : "the machine said no";
    snprintf(g_mwMessage, sizeof(g_mwMessage), "%s", why);
    g_mwState = MW_FAILED;
  }
  unlock();
}

static void processCommands() {
  Cmd c;
  bool any = false;
  while (xQueueReceive(g_cmdQ, &c, 0) == pdTRUE) {
    const uint32_t ageMs = millis() - c.queuedMs;
    if (ageMs > CMD_MAX_AGE_MS) {               // tapped while the machine was out of reach: drop it
      Serial.printf("[net] not sent (tapped %lu s ago): %s\n", (unsigned long)(ageMs / 1000), c.name);
      continue;
    }
    JsonDocument doc;
    if (c.kind == CMD_ADJUST) { doc["parameter"] = c.name; doc["delta"] = c.delta; }
    else                      { doc["command"] = c.name; }
    String json;
    serializeJson(doc, json);
    httpRequest("POST", c.kind == CMD_ADJUST ? "/api/adjust" : "/api/command", &json, nullptr);
    any = true;
  }
  if (any) pollValues();                        // show the result straight away
}

static void netTask(void*) {
  uint32_t lastPoll = 0, lastAlerts = 0;
  int fails = 0;
  for (;;) {
    if (g_paused) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    wifiLoad();
    if (g_scanRequested) { g_scanRequested = false; wifiScan(); }
    bool haveSsid;
    lock(); haveSsid = g_ssid[0] != 0; unlock();
    if (g_setupMode && !g_wifiChanged && WiFi.status() != WL_CONNECTED) {
      g_link = haveSsid ? NET_WIFI_DOWN : NET_NO_WIFI_SET;
      setOffline();
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    wifiEnsure();                               // your Wi-Fi, else the machine's own network
    if (WiFi.status() != WL_CONNECTED) {
      g_link = haveSsid ? NET_WIFI_DOWN : NET_NO_WIFI_SET;
      setOffline();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (!g_haveIp) {
      resolveMachine();
      if (!g_haveIp) {
        g_link = NET_NO_MACHINE;
        if (g_noMachineSince == 0) g_noMachineSince = millis();
        setOffline();
        tryOwnIfMachineMissing();
        vTaskDelay(pdMS_TO_TICKS(2000));
        continue;
      }
    }

    processCommands();
    processMachineWifi();
    processProfiles();
    processCalibration();
    processPredict();
    processTank();
    processOpv();
    processInst();
    processPcal();

    if (!g_limitsLoaded && millis() - g_limitsTriedAt > 5000) { g_limitsTriedAt = millis(); loadLimits(); }
    if (g_cfgLoadRequested) { g_cfgLoadRequested = false; loadConfig(); }
    if (g_saveRequested)    { g_saveRequested = false; saveConfig(); }

    if (millis() - lastPoll >= POLL_INTERVAL_MS) {
      lastPoll = millis();
      if (pollValues()) {
        fails = 0;
        g_link = NET_ONLINE;
        g_noMachineSince = 0;
      } else {
        fails++;
        if (fails >= OFFLINE_AFTER_FAILS) {
          g_link = NET_NO_MACHINE;
          if (g_noMachineSince == 0) g_noMachineSince = millis();
          setOffline();
          if (fails % 8 == 0) g_haveIp = false;  // try to find the machine again
          tryOwnIfMachineMissing();
        }
      }
    }

    if (g_link == NET_ONLINE && millis() - lastAlerts >= ALERTS_POLL_MS) {
      lastAlerts = millis();
      pollAlerts();
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ----------------------------------------------------------- public API ----

bool net_wifi_saved(char* ssid, size_t n) {
  lock();
  bool have = g_ssid[0] != 0;
  if (ssid && n) snprintf(ssid, n, "%s", g_ssid);
  unlock();
  return have;
}

void net_wifi_setup_mode(bool on) { g_setupMode = on; }

void net_wifi_scan() {
  g_scanCount = -1;
  g_scanRequested = true;
}

int net_wifi_scan_results(WifiNetwork* out, int max) {
  lock();
  int n = g_scanCount;
  if (n > max) n = max;
  for (int i = 0; i < n; i++) out[i] = g_scan[i];
  unlock();
  return n;
}

void net_wifi_set(const char* ssid, const char* pass) {
  lock();
  if (!g_wifiPending) {                         // keep the working details until the new ones join
    memcpy(g_oldSsid, g_ssid, sizeof(g_ssid));
    memcpy(g_oldPass, g_pass, sizeof(g_pass));
  }
  g_wifiPending = true;
  snprintf(g_ssid, sizeof(g_ssid), "%s", ssid);
  snprintf(g_pass, sizeof(g_pass), "%s", pass);
  g_wifiChanged = true;
  unlock();
}

void net_wifi_cancel() {
  lock();
  if (g_wifiPending) {
    memcpy(g_ssid, g_oldSsid, sizeof(g_ssid));
    memcpy(g_pass, g_oldPass, sizeof(g_pass));
    g_wifiPending = false;
    g_wifiChanged = true;
  }
  unlock();
}

void net_machine_wifi(const char* ssid, const char* pass) {
  lock();
  snprintf(g_nextSsid, sizeof(g_nextSsid), "%s", ssid);
  snprintf(g_nextPass, sizeof(g_nextPass), "%s", pass);
  g_mwState = MW_SENDING;
  g_mwMessage[0] = 0;
  g_mwRequested = true;
  unlock();
}

bool net_machine_wifi_cancel() {
  lock();
  const bool waiting = g_mwRequested;
  if (waiting) { g_mwRequested = false; g_mwState = MW_IDLE; g_nextSsid[0] = 0; g_nextPass[0] = 0; }
  unlock();
  return waiting;
}

int net_machine_wifi_status(uint32_t* tryId, char* message, size_t n) {
  lock();
  const int s = g_mwState;
  if (tryId) *tryId = g_mwTryId;
  if (message && n) snprintf(message, n, "%s", g_mwMessage);
  unlock();
  return s;
}

void net_wifi_use_next() {
  char s[33], w[65];
  lock(); memcpy(s, g_nextSsid, sizeof(s)); memcpy(w, g_nextPass, sizeof(w)); g_nextSsid[0] = 0; g_nextPass[0] = 0; unlock();
  if (s[0]) net_wifi_set(s, w);                 // saved once the screen has joined it
}

void net_wifi_next_clear() {
  lock(); g_nextSsid[0] = 0; g_nextPass[0] = 0; unlock();
}

bool net_on_own() { return g_onOwn && WiFi.status() == WL_CONNECTED; }

bool net_wifi_connected() {
  if (WiFi.status() != WL_CONNECTED || g_wifiChanged) return false;
  lock();
  bool same = WiFi.SSID() == String(g_ssid);
  unlock();
  return same;
}

void net_start() {
  g_mtx  = xSemaphoreCreateMutex();
  g_cmdQ = xQueueCreate(16, sizeof(Cmd));
  xTaskCreatePinnedToCore(netTask, "net", 10240, NULL, 1, NULL, 0);
}

bool net_get_data(MachineData& out) {
  lock();
  out = g_data;
  unlock();
  return out.online;
}

static void queueCmd(uint8_t kind, const char* name, int delta) {
  Cmd c;
  c.kind = kind;
  copyText(c.name, sizeof(c.name), name);
  c.delta = delta;
  c.queuedMs = millis();
  xQueueSend(g_cmdQ, &c, 0);                    // drops if the queue is full
}

void net_send_adjust(const char* parameter, int delta) { queueCmd(CMD_ADJUST, parameter, delta); }
void net_send_command(const char* command)             { queueCmd(CMD_COMMAND, command, 0); }

bool net_get_alerts(MachineAlerts& out, uint32_t lastSeq) {
  lock();
  bool newer = g_alerts.seq != lastSeq;
  if (newer) out = g_alerts;
  unlock();
  return newer;
}

void net_request_config_load() { g_cfgLoadRequested = true; }

bool net_get_config(MachineConfig& out) {
  lock();
  out = g_cfg;
  unlock();
  return out.loaded;
}

void net_save_config(const MachineConfig& cfg) {
  lock();
  g_cfgToSave = cfg;
  unlock();
  g_saveStatus = 1;
  g_saveRequested = true;
}

int  net_save_status()       { return g_saveStatus; }
void net_clear_save_status() { g_saveStatus = 0; }
int  net_link_state()        { return g_link; }

static const char* signalWord(int dbm) {
  return dbm == 0 ? "" : dbm >= -50 ? "  Wi-Fi excellent" : dbm >= -60 ? "  Wi-Fi strong" : dbm >= -70 ? "  Wi-Fi good" : dbm >= -80 ? "  Wi-Fi weak" : "  Wi-Fi poor";
}

// one line: the versions, addresses and signals (the whole info bar since V1.4.6)
void net_info(char* buf, size_t n) {
  String me = WiFi.localIP().toString();
  lock();
  MachineData d = g_data;
  const bool haveIp = g_haveIp;
  const IPAddress ip = g_ip;
  unlock();
  String mc = haveIp ? ip.toString() : String("not found");
  // The machine's memory line was taken off (Skorch, 2026-12-18): the machine warns by itself (H7),
  // and its web page still shows the numbers.
  snprintf(buf, n, "Screen %s (%s)%s     Machine %s (%s)%s", SCREEN_VERSION, me.c_str(), signalWord(WiFi.RSSI()),
           d.machineVersion[0] ? d.machineVersion : "?", mc.c_str(), signalWord(d.wifiDbm));
}

void net_pause(bool p) { g_paused = p; }

// ---- pressure profiles ----
void net_request_profile_list() { g_profListReq = true; }

bool net_get_profile_list(ProfileList& out, uint32_t lastVersion) {
  lock();
  bool newer = g_profList.version != lastVersion;
  if (newer) out = g_profList;
  unlock();
  return newer;
}

void net_request_profile(const char* name) {
  lock();
  copyText(g_profGetName, sizeof(g_profGetName), name);
  unlock();
  g_profGetReq = true;
}

bool net_get_profile(ProfileData& out, uint32_t& version) {
  lock();
  bool newer = g_profGotVersion != version;
  if (newer) { out = g_profGot; version = g_profGotVersion; }
  unlock();
  return newer;
}

static void startOp(int op, const char* name) {
  lock();
  if (name) copyText(g_profOpName, sizeof(g_profOpName), name);
  g_profStatus = PROF_BUSY;
  g_profMessage[0] = 0;
  unlock();
  g_profOp = op;
}

void net_save_profile(const ProfileData& p) {
  lock(); g_profToSave = p; unlock();
  startOp(OP_SAVE, nullptr);
}
void net_delete_profile(const char* name) { startOp(OP_DELETE, name); }
void net_select_profile(const char* name) { startOp(OP_SELECT, name); }

int net_profile_status(char* message, size_t n) {
  lock();
  int s = g_profStatus;
  if (message && n) copyText(message, n, g_profMessage);
  unlock();
  return s;
}

void net_clear_profile_status() { lock(); g_profStatus = PROF_IDLE; g_profMessage[0] = 0; unlock(); }

// ---- load cell calibration ----
void net_start_calibration(float knownWeightG) {
  g_calKnownG = knownWeightG;
  setCal(CAL_RUNNING, "Calibrating... keep the scale still");
  g_calRequestedAt = millis();
  g_calStartReq = true;
}

int net_calibration_status(char* message, size_t n) {
  lock();
  int s = g_calState;
  if (message && n) copyText(message, n, g_calMessage);
  unlock();
  return s;
}

// ---- predicted weight tuning ----
void net_predict_answer(float cupG, bool skip) {
  lock();
  g_predCupG = cupG;
  g_predSkip = skip;
  g_predState = PRED_SENDING;
  unlock();
  g_predReq = true;
}

int net_predict_status(int* shots, char* message, size_t n) {
  lock();
  const int s = g_predState;
  if (shots) *shots = g_predShots;
  if (message && n) copyText(message, n, g_predMessage);
  unlock();
  return s;
}

void net_predict_clear() { lock(); g_predState = PRED_IDLE; unlock(); }

// ---- the OPV check ----
void net_inst_watch(bool on) {
  if (on && !g_instWatch) { lock(); g_inst = InstState(); unlock(); g_instLastPoll = 0; }
  g_instWatch = on;
}

bool net_inst_get(InstState& out) {
  lock();
  out = g_inst;
  unlock();
  return out.valid;
}

int net_inst_rows(int from, int16_t* t, int16_t* v10, int max) {
  lock();
  int n = 0;
  for (int i = from; i < g_inst.rowCount && n < max; i++, n++) { t[n] = g_instT[i]; v10[n] = g_instV[i]; }
  unlock();
  return n;
}

void net_inst_post(const char* action) {
  lock();
  copyText(g_instPostAction, sizeof(g_instPostAction), action);
  g_instPostState = PRED_SENDING;
  g_instPostMessage[0] = 0;
  unlock();
  g_instPostReq = true;
}

int net_inst_post_status(char* message, size_t n) {
  lock();
  snprintf(message, n, "%s", g_instPostMessage);
  unlock();
  return g_instPostState;
}

void net_opv_watch(bool on) {
  if (on && !g_opvWatch) { lock(); g_opv = OpvState(); unlock(); g_opvLastPoll = 0; }
  g_opvWatch = on;
}

bool net_opv_get(OpvState& out) {
  lock();
  out = g_opv;
  unlock();
  return out.valid;
}

int net_opv_rows(int from, int16_t* tDs, int16_t* bar10, int max) {
  lock();
  int n = 0;
  if (g_opvT) for (int i = from; i < g_opv.rowCount && n < max; i++, n++) { tDs[n] = g_opvT[i]; bar10[n] = g_opvB[i]; }
  unlock();
  return n;
}

void net_opv_post(const char* json) {
  lock();
  copyText(g_opvPostJson, sizeof(g_opvPostJson), json);
  g_opvPostState = PRED_SENDING;
  g_opvPostMessage[0] = 0;
  unlock();
  g_opvPostReq = true;
}

int net_opv_post_status(char* message, size_t n) {
  lock();
  const int s = g_opvPostState;
  if (message && n) copyText(message, n, g_opvPostMessage);
  unlock();
  return s;
}

// ---- calibrating predicted weight ----
void net_tank_post(const char* json) { tankQueue(json, false); }
void net_tank_size(float litres) {
  char json[40];
  snprintf(json, sizeof(json), "{\"tankLitres\":%.1f}", (double)litres);
  tankQueue(json, true);
}
int net_tank_status(char* message, size_t n) {
  lock();
  const int s = g_tankState;
  if (message && n) copyText(message, n, g_tankMessage);
  unlock();
  return s;
}

void net_pcal_watch(bool on) {
  if (on && !g_pcalWatch) { lock(); g_pcal = CalState(); unlock(); g_pcalLastPoll = 0; }
  g_pcalWatch = on;
}

bool net_pcal_get(CalState& out) {
  lock();
  out = g_pcal;
  unlock();
  return out.valid;
}

void net_pcal_post(const char* json) {
  lock();
  copyText(g_pcalPostJson, sizeof(g_pcalPostJson), json);
  g_pcalPostState = PRED_SENDING;
  g_pcalPostMessage[0] = 0;
  unlock();
  g_pcalPostReq = true;
}

int net_pcal_post_status(char* message, size_t n) {
  lock();
  const int s = g_pcalPostState;
  if (message && n) copyText(message, n, g_pcalPostMessage);
  unlock();
  return s;
}
