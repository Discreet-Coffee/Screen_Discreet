#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"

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

void net_info(char* buf, size_t n) {
  String me = WiFi.localIP().toString();
  String mc = g_haveIp ? g_ip.toString() : String("not found");
  // the build stamp shows which screen firmware is running
  snprintf(buf, n, "Screen %s   Machine %s   Signal %d dBm   Built %s %s",
           me.c_str(), mc.c_str(), (int)WiFi.RSSI(), __DATE__, __TIME__);
}

void net_pause(bool p) { g_paused = p; }
