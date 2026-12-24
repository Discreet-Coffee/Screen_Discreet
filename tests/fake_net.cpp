#include "fake_net.h"

#include <stdio.h>
#include <string.h>

#include "screen_discreet_photos.h"

namespace fake {
MachineData data; MachineConfig config; MachineAlerts alerts; MachineLimits limits;
ProfileList list; ProfileData profile; OpvState opv; InstState inst; CalState cal;
std::vector<std::pair<int16_t, int16_t>> opvRows, instRows;
int link = NET_ONLINE;
bool onOwn = false;
int profileVersion = 1, profileStatus = PROF_IDLE, saveStatus = 0, calibration = CAL_IDLE, tankStatus = PRED_IDLE,
    predictStatus = PRED_IDLE, postStatus = PRED_IDLE, mwStatus = MW_IDLE;
std::string message, nextFails;
std::vector<WifiNetwork> networks;
bool wifiConnected = true, wifiSaved = true;
std::vector<std::string> sent;

bool sentHas(const char* part) {
  for (const auto& s : sent) if (s.find(part) != std::string::npos) return true;
  return false;
}

static ProfileStep step(const char* name, float bar, bool ramp, int seconds, float untilBar = 0) {
  ProfileStep s;
  snprintf(s.name, sizeof(s.name), "%s", name);
  s.pressureBar = bar; s.ramp = ramp; s.seconds = seconds; s.untilPressureBar = untilBar;
  s.pumpOff = bar <= 0;
  return s;
}

void reset() {
  MachineData d;
  d.online = true; d.temp = 89.8f; d.setpoint = 90; d.pressuresetpoint = 9; d.preinftime = 8; d.bloomtime = 0; d.prepressure = 3;
  d.targetweight = 36; d.weightoffset = 1; d.scaleOn = true; d.weightSource = 1;
#ifndef OLD_SCREEN
  d.tankOn = true; d.tankLeftL = 1.4f; d.tankSizeL = 2.1f;
#endif
  d.predictOnNow = true; d.learning = true; d.learnDone = true; d.learnShots = 13;
  snprintf(d.machineVersion, sizeof(d.machineVersion), "V2.4.0");
  d.wifiMode = 0;
  d.memFree = 112000; d.memLowest = 86000; d.stackLoop = 3400; d.stackScale = 2600; d.stackLoadCell = 1500;
  data = d;

  MachineConfig c;
  c.loaded = true; c.version = 1; c.Kp = 75; c.Ki = 3; c.Kd = 40; c.offset = 8; c.steamSetpoint = 135; c.weightOffset = 1;   // a new machine's own values: the pictures are in the guides
  c.setpoint = 90; c.targetWeight = 36; c.predictOn = true; c.logShots = true;
  config = c;

  alerts = MachineAlerts(); alerts.seq = 1;
  limits = MachineLimits(); limits.version = 1;

  list = ProfileList();
  list.version = 1; list.builtIn = 1;
  const char* names[] = {"Maintenance", "Classic 9 bar", "Lever 9 to 6", "Turbo shot", "Bloom and flat 6"};
  for (const char* n : names) snprintf(list.names[list.count++], sizeof(list.names[0]), "%s", n);
  profile = ProfileData();
  snprintf(profile.name, sizeof(profile.name), "Lever 9 to 6");
  profile.steps[0] = step("Fill", 3, false, 8, 2.5f);
  profile.steps[1] = step("Rest", 0, false, 5);
  profile.steps[2] = step("Rise", 9, true, 4);
  profile.steps[3] = step("Fall", 6, true, 25);
  profile.stepCount = 4;

  opv = OpvState(); opv.valid = true; snprintf(opv.phase, sizeof(opv.phase), "idle");
  inst = InstState(); inst.valid = true; inst.temperatureC = 24.5f; snprintf(inst.phase, sizeof(inst.phase), "idle");
  cal = CalState(); cal.valid = true; cal.scale = true; cal.on = true; cal.learning = true; cal.builtIn = false; cal.learnShots = 13; cal.shots = 13; cal.withCup = 13;
  cal.logOn = true; cal.fitOk = true; cal.retainG = 17.9f; cal.highLossGPerS = 1.86f; cal.fitRetainG = 17.9f; cal.fitLossGPerS = 1.86f; cal.rmsNowG = 2.8f; cal.rmsFitG = 2.8f;
  cal.lastPredictedG = 37.5f; cal.lastCupG = 36.7f; snprintf(cal.phase, sizeof(cal.phase), "idle");
  opvRows.clear(); instRows.clear();
  link = NET_ONLINE; onOwn = false;
  profileVersion++; profileStatus = PROF_IDLE; saveStatus = 0; calibration = CAL_IDLE; tankStatus = predictStatus = postStatus = PRED_IDLE; mwStatus = MW_IDLE;
  message.clear(); networks.clear(); wifiConnected = wifiSaved = true; sent.clear();
}
}  // namespace fake

using namespace fake;
static void put(char* out, size_t n, const char* s) { if (out && n) snprintf(out, n, "%s", s); }
static void log(const std::string& s) { sent.push_back(s); }
static int answer() {                   // PRED_OK, or refused if a scene asked for that
  if (nextFails.empty()) return PRED_OK;
  message = nextFails; nextFails.clear();
  return PRED_FAILED;
}

// ---- what the screen calls (screen_discreet_net.h) ----
void net_request_profile_list() {}
bool net_get_profile_list(ProfileList& out, uint32_t last) { if (list.version == last) return false; out = list; return true; }
void net_request_profile(const char* name) { log(std::string("GET profile ") + name); profileVersion++; }
bool net_get_profile(ProfileData& out, uint32_t& version) {
  if ((uint32_t)profileVersion == version) return false;
  out = profile; version = profileVersion; return true;
}
void net_save_profile(const ProfileData& p) { log(std::string("save profile ") + p.name); profileStatus = PROF_OK; }
void net_delete_profile(const char* name) { log(std::string("delete profile ") + name); profileStatus = PROF_OK; }
void net_select_profile(const char* name) { log(std::string("select profile ") + name); profileStatus = PROF_OK; }
int  net_profile_status(char* m, size_t n) { put(m, n, message.c_str()); return profileStatus; }
void net_clear_profile_status() { profileStatus = PROF_IDLE; }

int  net_link_state() { return link; }
bool net_wifi_saved(char* ssid, size_t n) { put(ssid, n, wifiSaved ? "Home Wi-Fi" : ""); return wifiSaved; }
void net_wifi_setup_mode(bool) {}
void net_wifi_scan() {}
int  net_wifi_scan_results(WifiNetwork* out, int max) {
  int k = 0;
  for (const auto& w : networks) if (k < max) out[k++] = w;
  return networks.empty() ? -1 : k;
}
void net_wifi_set(const char* ssid, const char*) { log(std::string("wifi ") + ssid); }
void net_wifi_cancel() {}
bool net_wifi_connected() { return wifiConnected; }
bool net_on_own() { return onOwn; }
void net_machine_wifi(const char* ssid, const char*) { log(std::string("machine wifi ") + ssid); }
int  net_machine_wifi_status(uint32_t* tryId, char* m, size_t n) { if (tryId) *tryId = 1; put(m, n, message.c_str()); return mwStatus; }
bool net_machine_wifi_cancel() { log("machine wifi cancelled"); mwStatus = MW_IDLE; return true; }
void net_wifi_use_next() {}
void net_wifi_next_clear() {}

void net_start() {}
void net_pause(bool) {}
bool net_get_data(MachineData& out) { out = data; return data.online; }
void net_send_adjust(const char* p, int d) { char b[64]; snprintf(b, sizeof(b), "adjust %s %d", p, d); log(b); }
void net_send_command(const char* c) { log(std::string("command ") + c); }
bool net_get_alerts(MachineAlerts& out, uint32_t last) { if (alerts.seq == last) return false; out = alerts; return true; }
void net_request_config_load() {}
bool net_get_config(MachineConfig& out) { out = config; return config.loaded; }
void net_save_config(const MachineConfig& c) { config = c; config.version++; log("save config"); saveStatus = 2; }
int  net_save_status() { return saveStatus; }
void net_clear_save_status() { saveStatus = 0; }
void net_info(char* buf, size_t n) { put(buf, n, "Screen V1.5.0 (192.168.1.21)   Machine V2.4.0 (192.168.1.22)   Wi-Fi -52 dBm"); }

void net_start_calibration(float g) { char b[40]; snprintf(b, sizeof(b), "calibrate %.0f", (double)g); log(b); calibration = CAL_RUNNING; }
int  net_calibration_status(char* m, size_t n) { put(m, n, message.c_str()); return calibration; }

#ifndef OLD_SCREEN   // (V1.4.16 and older: no water tank)
void net_tank_post(const char* json) { log(std::string("tank ") + json); tankStatus = answer(); }
void net_tank_size(float l) { char b[40]; snprintf(b, sizeof(b), "tank size %.1f", (double)l); log(b); data.tankSizeL = l; data.tankOn = l > 0; tankStatus = answer(); }
int  net_tank_status(char* m, size_t n) { put(m, n, message.c_str()); return tankStatus; }
#endif

bool net_get_limits(MachineLimits& out, uint32_t last) { if (limits.version == last) return false; out = limits; return true; }

void net_predict_answer(float g, bool skip) { char b[40]; snprintf(b, sizeof(b), skip ? "cup skip" : "cup %.1f", (double)g); log(b); data.predictAsk = data.reportPending = false; predictStatus = answer(); }
int  net_predict_status(int* shots, char* m, size_t n) { if (shots) *shots = data.learnShots; put(m, n, message.c_str()); return predictStatus; }
void net_predict_clear() { predictStatus = PRED_IDLE; }

static int copyRows(const std::vector<std::pair<int16_t, int16_t>>& r, int from, int16_t* t, int16_t* v, int max) {
  int k = 0;
  for (int i = from; i < (int)r.size() && k < max; i++, k++) { t[k] = r[i].first; v[k] = r[i].second; }
  return k;
}
void net_opv_watch(bool) {}
bool net_opv_get(OpvState& out) { opv.rowCount = (int)opvRows.size(); out = opv; return opv.valid; }
int  net_opv_rows(int from, int16_t* t, int16_t* b, int max) { return copyRows(opvRows, from, t, b, max); }
void net_opv_post(const char* json) { log(std::string("opv ") + json); postStatus = answer(); }
int  net_opv_post_status(char* m, size_t n) { put(m, n, message.c_str()); return postStatus; }

void net_inst_watch(bool) {}
bool net_inst_get(InstState& out) { inst.rowCount = (int)instRows.size(); out = inst; return inst.valid; }
int  net_inst_rows(int from, int16_t* t, int16_t* v, int max) { return copyRows(instRows, from, t, v, max); }
void net_inst_post(const char* a) { log(std::string("install ") + a); postStatus = answer(); }
int  net_inst_post_status(char* m, size_t n) { put(m, n, message.c_str()); return postStatus; }

void net_pcal_watch(bool) {}
bool net_pcal_get(CalState& out) { out = cal; return cal.valid; }
void net_pcal_post(const char* json) { log(std::string("pcal ") + json); postStatus = answer(); }
int  net_pcal_post_status(char* m, size_t n) { put(m, n, message.c_str()); return postStatus; }

// ---- the photo frame: never starts here ----
void photos_tick(bool) {}
void photos_status(char* out, size_t n) { put(out, n, ""); }
int  photos_starts_in_s() { return 42; }
void photos_hold(bool) {}
