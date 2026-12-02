#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"

// ---------------------------------------------------------------- state ----
static SemaphoreHandle_t g_mtx;
static MachineData       g_data;
static MachineConfig     g_cfg;
static String            g_cfgRaw;            // last config.json from the machine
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

struct Cmd {
  char var[24];
  int  val;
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

static bool pollValues() {
  String body;
  if (!httpGet("/getValues", body)) return false;

  DynamicJsonDocument doc(1536);
  if (deserializeJson(doc, body)) return false;

  MachineData d;
  d.temp             = doc["temp"] | 0.0f;
  d.pressure         = doc["pressure"] | 0.0f;
  d.weight           = doc["weight"] | 0.0f;
  d.setpoint         = doc["setpoint"] | 0;
  d.pressuresetpoint = doc["pressuresetpoint"] | 0;
  d.preinftime       = doc["preinftime"] | 0;
  d.bloomtime        = doc["bloomtime"] | 0;
  d.actime           = doc["actime"] | 0;
  d.pumppower        = doc["pumppower"] | 0;
  d.prepressure      = doc["prepressure"] | (doc["preinfpress"] | 0.0f);
  d.targetweight     = doc["targetweight"] | 0.0f;
  d.weightoffset     = doc["weightoffset"] | 0.0f;
  d.Kp               = doc["Kp"] | (doc["kp"] | 0.0f);
  d.Ki               = doc["Ki"] | (doc["ki"] | 0.0f);
  d.Kd               = doc["Kd"] | (doc["kd"] | 0.0f);
  d.steamSetpoint    = doc["steamSetpoint"] | 0.0f;
  d.scaleOn          = doc["scaleOn"] | false;

  // Optional fields: used if the machine sends them, otherwise inferred.
  d.weightSource = doc["weightSource"] | -1;
  if (!doc["steaming"].isNull()) d.steaming = doc["steaming"].as<bool>();
  else if (doc["brewTemp"].is<const char*>() && strcmp(doc["brewTemp"] | "", "Steam") == 0) d.steaming = true;
  else                           d.steaming = (d.setpoint >= STEAM_THRESHOLD_C);

  d.online = true;
  lock();
  d.seq = ++g_seq;
  g_data = d;
  unlock();
  return true;
}

// --------------------------------------------------------------- config ----
static void loadConfig() {
  String body;
  if (!httpGet("/getConfig", body)) return;
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, body)) return;

  // If a key is missing from the file, fall back to the machine's live value
  // (never 0, which would otherwise be saved back and stop every shot at once).
  lock();
  float liveSetpoint = (float)g_data.setpoint;
  float liveTarget   = g_data.targetweight;
  unlock();

  MachineConfig c;
  c.Kp            = doc["Kp"] | 0.0f;
  c.Ki            = doc["Ki"] | 0.0f;
  c.Kd            = doc["Kd"] | 0.0f;
  c.offset        = doc["offset"] | 0.0f;
  c.steamSetpoint = doc["steamSetpoint"] | 0.0f;
  c.weightOffset  = doc["weightOffset"] | 0.0f;
  c.PIDonly       = doc["PIDonly"] | false;
  c.setpoint      = doc["setpoint"] | liveSetpoint;
  c.targetWeight  = doc["targetWeight"] | liveTarget;
  c.loaded        = true;

  lock();
  c.version = g_cfg.version + 1;
  g_cfg = c;
  g_cfgRaw = body;
  unlock();
}

static void saveConfig() {
  String raw;
  MachineConfig c;
  lock();
  raw = g_cfgRaw;
  c = g_cfgToSave;
  unlock();

  if (raw.length() == 0) { g_saveStatus = 3; return; }

  // The machine replaces the whole file, so start from what it gave us
  // (keeps ssid / password / anything we don't edit) and change our fields.
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, raw)) { g_saveStatus = 3; return; }

  doc["Kp"]            = c.Kp;
  doc["Ki"]            = c.Ki;
  doc["Kd"]            = c.Kd;
  doc["offset"]        = c.offset;
  doc["steamSetpoint"] = c.steamSetpoint;
  doc["weightOffset"]  = c.weightOffset;
  doc["PIDonly"]       = c.PIDonly;
  doc["setpoint"]      = (int)lroundf(c.setpoint);       // default brew temp
  doc["targetWeight"]  = (int)lroundf(c.targetWeight);   // default brew weight

  String out;
  serializeJson(doc, out);
  bool ok = httpPostJson("/saveConfig", out);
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
    char path[64];
    snprintf(path, sizeof(path), "/adjust?var=%s&val=%d", c.var, c.val);
    String body;
    httpGet(String(path), body);
    any = true;
  }
  if (any) pollValues();                        // show the result straight away
}

static void netTask(void*) {
  uint32_t lastPoll = 0;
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

void net_send_adjust(const char* var, int val) {
  Cmd c;
  strncpy(c.var, var, sizeof(c.var) - 1);
  c.var[sizeof(c.var) - 1] = 0;
  c.val = val;
  xQueueSend(g_cmdQ, &c, 0);                    // drops if the queue is full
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
  snprintf(buf, n, "Screen %s   Machine %s   Signal %d dBm",
           me.c_str(), mc.c_str(), (int)WiFi.RSSI());
}

void net_pause(bool p) { g_paused = p; }