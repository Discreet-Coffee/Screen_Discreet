#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"
#include "screen_discreet_version.h"

#define ALERTS_POLL_MS 1000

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
static uint32_t          g_seq = 0;
static volatile bool     g_paused = false;
static volatile int      g_link = NET_WIFI_DOWN;

enum { CMD_ADJUST = 0, CMD_COMMAND = 1 };
struct Cmd {
  uint8_t kind;
  char    name[28];
  int     delta;
};

static inline void lock()   { xSemaphoreTake(g_mtx, portMAX_DELAY); }
static inline void unlock() { xSemaphoreGive(g_mtx); }

// ----------------------------------------------------------------- HTTP ----
static bool httpGet(const String& path, String& body) {
  if (!g_haveIp) return false;
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setReuse(false);
  String url = "http://" + g_ip.toString() + path;
  if (!http.begin(url)) return false;
  int code = http.GET();
  bool ok = (code == 200);
  if (ok) body = http.getString();
  http.end();
  return ok;
}

static bool httpPostJson(const String& path, const String& json) {
  if (!g_haveIp) return false;
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(4000);                       // SD write on the machine can be slow
  http.setReuse(false);
  String url = "http://" + g_ip.toString() + path;
  if (!http.begin(url)) return false;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(json);
  http.end();
  return code == 200;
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

  DynamicJsonDocument doc(2048);
  if (deserializeJson(doc, body)) return false;
  JsonObject set  = doc["settings"];
  JsonObject live = doc["live"];

  MachineData d;
  d.temp             = doc["temperatureC"] | 0.0f;
  d.pressure         = doc["pressureBar"] | 0.0f;
  d.weight           = doc["weightG"] | 0.0f;
  d.setpoint         = (int)(doc["targetTempC"] | 0.0f);      // the heater's target now (brew or steam)
  d.pressuresetpoint = live["extractionPressureBar"] | 0;
  d.preinftime       = live["preinfusionS"] | 0;
  d.bloomtime        = live["bloomS"] | 0;
  d.prepressure      = live["preinfusionPressureBar"] | 0.0f;
  d.actime           = doc["shotSeconds"] | 0;
  d.pumppower        = doc["pumpPower"] | 0;
  d.targetweight     = set["targetWeightG"] | 0.0f;
  d.weightoffset     = set["weightOffsetG"] | 0.0f;
  d.Kp               = set["pidKp"] | 0.0f;
  d.Ki               = set["pidKi"] | 0.0f;
  d.Kd               = set["pidKd"] | 0.0f;
  d.steamSetpoint    = set["steamTempC"] | 0.0f;
  d.scaleOn          = doc["scaleOn"] | false;
  d.steaming         = doc["steaming"] | false;
  const char* src    = doc["scaleSource"] | "";
  d.weightSource     = strcmp(src, "bluetooth") == 0 ? 1 : strcmp(src, "loadCell") == 0 ? 2 : 0;
  const char* shotSt = doc["shotState"] | "idle";
  const bool brewOn  = doc["brewSwitchOn"] | false;
  d.scaleHold        = brewOn && strcmp(shotSt, "hold") == 0;
  d.scaleWaiting     = doc["scaleWaiting"] | false;
  d.flushMode        = doc["flushMode"] | false;
  d.brewOn           = brewOn;
  d.weightStopOff    = brewOn && !d.scaleHold && d.weightSource > 0 && strcmp(doc["scaleTrust"] | "", "ignored") == 0;

  JsonObject prof    = doc["profile"];
  strncpy(d.profileName, prof["name"] | "", sizeof(d.profileName) - 1);
  d.profileName[sizeof(d.profileName) - 1] = 0;
  d.profileStep      = prof["step"] | 0;
  d.profileSteps     = prof["steps"] | 0;
  d.profileTargetBar = prof["targetBar"] | 0.0f;
  if (d.profileName[0]) d.targetweight = prof["stopAtWeightG"] | 0.0f;   // a profile's own stop weight
  strncpy(d.machineVersion, doc["firmware"] | "", sizeof(d.machineVersion) - 1);
  d.machineVersion[sizeof(d.machineVersion) - 1] = 0;
  JsonObject mem     = doc["memory"];
  d.memFree          = mem["freeBytes"] | -1;
  d.memLowest        = mem["lowestFreeBytes"] | -1;
  d.stackLoop        = mem["loopStackSpareBytes"] | -1;
  d.stackScale       = mem["scaleStackSpareBytes"] | -1;
  d.stackLoadCell    = mem["loadCellStackSpareBytes"] | -1;

  d.online = true;
  lock();
  d.seq = ++g_seq;
  g_data = d;
  unlock();
  return true;
}

static void copyText(char* to, size_t size, const char* from) {
  strncpy(to, from ? from : "", size - 1);
  to[size - 1] = 0;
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
  DynamicJsonDocument doc(8192);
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
  DynamicJsonDocument doc(4096);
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
  DynamicJsonDocument doc(1536);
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

  DynamicJsonDocument doc(512);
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
  bool ok = httpPostJson("/api/config", out);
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

// Any request, keeping the machine's answer (for its error message). Returns the HTTP code.
static int httpRequest(const char* method, const String& path, const String* json, String* bodyOut) {
  if (!g_haveIp) return -1;
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(4000);                       // a save writes to the machine's SD card
  http.setReuse(false);
  if (!http.begin("http://" + g_ip.toString() + path)) return -1;
  if (json) http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, json ? *json : String());
  if (bodyOut && code > 0) *bodyOut = http.getString();
  http.end();
  return code;
}

static void finishOp(int code, const String& body, const char* okText) {
  lock();
  if (code == 200) {
    g_profStatus = PROF_OK;
    snprintf(g_profMessage, sizeof(g_profMessage), "%s", okText);
  } else {
    DynamicJsonDocument doc(256);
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
  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, body)) return;
  static ProfileList l;                        // large: kept off the task's stack
  l = ProfileList();
  copyText(l.selected, sizeof(l.selected), doc["selected"] | "");
  for (JsonVariant v : doc["profiles"].as<JsonArray>()) {
    if (l.count >= PROFILE_LIST_MAX) break;
    copyText(l.names[l.count++], PROFILE_NAME_MAX + 1, v | "");
  }
  lock();
  l.version = g_profList.version + 1;
  g_profList = l;
  unlock();
}

static bool parseProfile(const String& body, ProfileData& p) {
  DynamicJsonDocument doc(8192);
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
  DynamicJsonDocument doc(8192);
  doc["name"] = p.name;
  doc["temperatureC"] = p.temperatureC;
  doc["stopAtWeightG"] = p.stopAtWeightG;
  doc["atWeight"] = p.rampDownAtWeight ? "rampDown" : "dump";
  JsonArray steps = doc.createNestedArray("steps");
  for (int i = 0; i < p.stepCount; i++) {
    const ProfileStep& s = p.steps[i];
    JsonObject o = steps.createNestedObject();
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
        DynamicJsonDocument doc(128);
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
    DynamicJsonDocument doc(64);
    doc["knownWeightG"] = g_calKnownG;
    String json, body;
    serializeJson(doc, json);
    const int code = httpRequest("POST", "/api/calibrate", &json, &body);
    if (code == 202) {
      g_calStartedAt = g_calLastPoll = millis();
      return;                                    // running: polled below
    }
    DynamicJsonDocument r(256);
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
  DynamicJsonDocument r(256);
  if (deserializeJson(r, body)) return;
  const char* state = r["state"] | "";
  const char* message = r["message"] | "";
  if (strcmp(state, "done") == 0)        setCal(CAL_DONE, message);
  else if (strcmp(state, "failed") == 0) setCal(CAL_FAILED, message);
  else if (millis() - g_calStartedAt > 10000) setCal(CAL_FAILED, "took too long");
}

// ----------------------------------------------------------- connection ----
static void wifiEnsure() {
  if (WiFi.status() == WL_CONNECTED) return;
  g_haveIp = false;
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                         // lower latency
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

static void resolveMachine() {
  IPAddress ip;
  // Same lookup your working sketch relied on (discreet.local), done once and cached
  bool ok = (WiFi.hostByName(MACHINE_HOST, ip) == 1);
  if (!ok && strlen(MACHINE_FALLBACK_IP) > 0) ok = ip.fromString(MACHINE_FALLBACK_IP);
  g_ip = ip;
  g_haveIp = ok;
}

static void processCommands() {
  Cmd c;
  bool any = false;
  while (xQueueReceive(g_cmdQ, &c, 0) == pdTRUE) {
    DynamicJsonDocument doc(128);
    if (c.kind == CMD_ADJUST) { doc["parameter"] = c.name; doc["delta"] = c.delta; }
    else                      { doc["command"] = c.name; }
    String json;
    serializeJson(doc, json);
    httpPostJson(c.kind == CMD_ADJUST ? "/api/adjust" : "/api/command", json);
    any = true;
  }
  if (any) pollValues();                        // show the result straight away
}

static void netTask(void*) {
  uint32_t lastPoll = 0, lastAlerts = 0;
  int fails = 0;
  for (;;) {
    if (g_paused) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    wifiEnsure();
    if (WiFi.status() != WL_CONNECTED) {
      g_link = NET_WIFI_DOWN;
      setOffline();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (!g_haveIp) {
      resolveMachine();
      if (!g_haveIp) {
        g_link = NET_NO_MACHINE;
        setOffline();
        vTaskDelay(pdMS_TO_TICKS(2000));
        continue;
      }
    }

    processCommands();
    processProfiles();
    processCalibration();

    if (!g_limitsLoaded && millis() - g_limitsTriedAt > 5000) { g_limitsTriedAt = millis(); loadLimits(); }
    if (g_cfgLoadRequested) { g_cfgLoadRequested = false; loadConfig(); }
    if (g_saveRequested)    { g_saveRequested = false; saveConfig(); }

    if (millis() - lastPoll >= POLL_INTERVAL_MS) {
      lastPoll = millis();
      if (pollValues()) {
        fails = 0;
        g_link = NET_ONLINE;
      } else {
        fails++;
        if (fails >= OFFLINE_AFTER_FAILS) {
          g_link = NET_NO_MACHINE;
          setOffline();
          if (fails % 8 == 0) g_haveIp = false;  // try to find the machine again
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
  strncpy(c.name, name, sizeof(c.name) - 1);
  c.name[sizeof(c.name) - 1] = 0;
  c.delta = delta;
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

// bytes as "4.8 KB", or "off" when that job is not running
static void kb1(int32_t b, char* out, size_t n) {
  if (b < 0) snprintf(out, n, "off");
  else snprintf(out, n, "%.1f KB", b / 1024.0f);
}

// two lines: the versions, addresses and signal, then the machine's memory readings
void net_info(char* buf, size_t n) {
  String me = WiFi.localIP().toString();
  String mc = g_haveIp ? g_ip.toString() : String("not found");
  lock();
  MachineData d = g_data;
  unlock();
  int k = snprintf(buf, n, "Screen %s (%s)   Machine %s (%s)   Wi-Fi %d dBm",
                   SCREEN_VERSION, me.c_str(), d.machineVersion[0] ? d.machineVersion : "?", mc.c_str(),
                   (int)WiFi.RSSI());
  if (d.memFree >= 0 && k > 0 && (size_t)k < n) {
    char sl[16], ss[16], sc[16];
    kb1(d.stackLoop, sl, sizeof(sl));
    kb1(d.stackScale, ss, sizeof(ss));
    kb1(d.stackLoadCell, sc, sizeof(sc));
    snprintf(buf + k, n - k, "\nMachine memory %ld KB free, lowest %ld KB   Spare stack: loop %s, scale %s, load cell %s",
             (long)(d.memFree / 1024), (long)(d.memLowest / 1024), sl, ss, sc);
  }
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
  strncpy(g_profGetName, name, PROFILE_NAME_MAX);
  g_profGetName[PROFILE_NAME_MAX] = 0;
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
  if (name) { strncpy(g_profOpName, name, PROFILE_NAME_MAX); g_profOpName[PROFILE_NAME_MAX] = 0; }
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
  if (message && n) { strncpy(message, g_profMessage, n - 1); message[n - 1] = 0; }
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
  if (message && n) { strncpy(message, g_calMessage, n - 1); message[n - 1] = 0; }
  unlock();
  return s;
}
