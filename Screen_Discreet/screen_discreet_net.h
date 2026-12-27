// Network layer: polls the Discreet machine and sends commands.
// Runs in its own FreeRTOS task so the display never waits on Wi-Fi.
//
// Uses the machine's standard interface (Discreet V2):
//   GET  /api/status    the live values, every POLL_INTERVAL_MS
//   GET  /api/alerts    errors, heads-ups and good news, once a second
//   POST /api/adjust    {"parameter":"brewTempC","delta":1}
//   POST /api/command   {"command":"tare"}  (steamOn, steamOff, tare, continueShot, flushOn,
//                       flushOff, weightOn, weightOff, wifiUseHome, wifiStayOwn, and from machine
//                       V2.3.13 valveRelayOn, valveRelayOff, maintenanceContinue, maintenanceCancel)
//   GET  /api/config    the saved settings
//   POST /api/config    save only the settings the screen edits (never the Wi-Fi details)
//   GET  /api/limits    the machine's limits for those settings (read once it is found)
//   /api/profiles, /api/profile, /api/profiles/select     pressure profiles
//   POST /api/calibrate, GET /api/calibration            load cell calibration
//   POST /api/wifi      new Wi-Fi details for the machine (MACHINE WI-FI)
//   GET/POST /api/opvcheck   the pressure sensor / OPV check (Settings > OPV, machine V2.3.7)
//   GET/POST /api/installtest   the new install test (Advanced > NEW INSTALL, machine V2.3.13)
//   POST /api/predict   what the cup weighed after a predicted shot (machine V2.3.0)
//   POST /api/tank      the water tank: refilled, how much is really left, continue or cancel a waiting shot (machine V2.4.0)
#pragma once
#include <stdint.h>
#include <stddef.h>

// Steaming (machine V2.4.2). An older machine only says that steam mode is on: there it goes no further than STEAM_READY.
enum { STEAM_OFF, STEAM_HEATING, STEAM_READY,   // steam mode: on the way up; at steam heat with the steam valve shut
       STEAM_OPEN,                              // the steam valve is open
       STEAM_FINISHED, STEAM_TIMED_OUT };       // back in brew mode by itself: the valve was shut again; nobody steamed for 10 minutes

struct MachineData {
  bool     online = false;      // true while polls are succeeding
  float    temp = 0, pressure = 0, weight = 0;
  int      setpoint = 0, pressuresetpoint = 0, preinftime = 0, bloomtime = 0;
  int      actime = 0, pumppower = 0;
  float    prepressure = 0, targetweight = 0, weightoffset = 0;
  bool     scaleOn = false;
  int      weightSource = -1;   // -1 unknown, 0 none, 1 BLE scale, 2 load cell, 3 predicted weight (machine V2.3.0)
  bool     weightOn = true;     // weighing on (the weight tile switch, machine V2.3.0; older machines: always on)
  bool     scaleHold = false;     // a shot is waiting for the scale to zero (pump off)
  bool     scaleWaiting = false;  // error E10: the pump waits for "continueShot"
  bool     weightStopOff = false; // this shot runs with no weight stop (scale ignored)
  bool     flushMode = false;     // flush mode: the brew switch just runs the pump
  bool     brewOn = false;        // the brew switch is on
  bool     shotRunning = false;   // a shot is being made: the brew switch on, not finished, and not waiting for an answer
  bool     valveRelay = true;     // the 3-way valve relay is fitted (a setting, machine V2.3.13; older machines: counted as fitted)
  bool     pidOnly = false;       // PID only: the machine heats, and the brew switch works the pump
  bool     maintAsk = false;      // a shot in Maintenance: the pump waits for maintenanceContinue or maintenanceCancel
  // the water tank (machine V2.4.0; older machines: not watched). Litres left by the machine's count, the tank's
  // size (a setting, 0 = not watched), and the question before a shot because little is left (net_tank_post). It stays open
  // when the brew switch goes off, until it is answered (machine V2.4.6)
  bool     tankOn = false, tankAsk = false;
  float    tankLeftL = 0, tankSizeL = 0;
  bool     steaming = false;
  int      steamState = STEAM_OFF;
  bool     steamByItself = false; // the machine notices by itself when steaming is over (V2.4.2)
  float    boilerBar = -1;        // the pressure in the boiler, shot or no shot (V2.4.4); -1 = the machine does not say
  bool     steamHold = false;     // the brew switch went on while steam was on: the pump stays off until it is off again
  // predicted weight learning (machine V2.3.12, Skorch 2026-12-21): after a logged shot with no
  // scale the machine waits for what was in the cup (net_predict_answer); after one weighed by a
  // Bluetooth scale or the load cell it reports the weight against the prediction (OK = skip).
  bool     predictAsk = false;
  float    predictAskTargetG = 0;
  bool     predictOnNow = false;  // predicted weight switched on (status settings)
  bool     learning = false, learnDone = true;   // learning on; the first 5 shots done
  int      learnShots = 0, learnNeed = 5;
  bool     reportPending = false;
  float    reportCupG = 0, reportPredictedG = 0;
  char     reportBy[20] = "";
  // pressure profile: the selected one ("" = Classic), and during a profile shot the
  // step running (1-based, 0 otherwise), how many steps, and the target pressure now
  char     profileName[41] = "";
  int      profileStep = 0, profileSteps = 0;
  float    profileTargetBar = 0;
  char     machineVersion[16] = "";  // the machine firmware version ("V2.1.1"; "" = an older machine)
  // the machine's Wi-Fi (V2.2.0): 0 your Wi-Fi, 1 its own network "Discreet Coffee", -1 unknown
  // (an older machine). ownReason: "notSet", "cantJoin" or "dropped". homeBack: your Wi-Fi is
  // back, so ask whether to switch (commands wifiUseHome, wifiStayOwn)
  int      wifiMode = -1;
  char     wifiReason[12] = "";
  bool     wifiHomeBack = false;
  char     wifiHome[33] = "";        // your Wi-Fi, as the machine has it: joined, or being tried (V2.4.0; "" = none, or an older machine)
  // new Wi-Fi details sent with net_machine_wifi (machine V2.2.1): which try, and
  // 0 none, 1 trying, 2 joined, 3 failed
  uint32_t wifiTryId = 0;
  int      wifiTryState = 0;
  // the machine's memory, in bytes ("lowest" and "spare" are the worst since it started;
  // -1 = not reported, or that job is not running)
  int32_t  memFree = -1, memLowest = -1, stackLoop = -1, stackScale = -1, stackLoadCell = -1;
};

struct MachineConfig {
  bool     loaded = false;
  uint32_t version = 0;         // increments each time config is (re)loaded
  float    Kp = 0, Ki = 0, Kd = 0;
  float    offset = 0, steamSetpoint = 0, weightOffset = 0;
  float    setpoint = 0, targetWeight = 0;   // saved defaults: brew temp and brew weight
  bool     PIDonly = false;
  bool     predictOn = false;    // predicted weight may stop a shot (machine V2.3.9; off by default)
  bool     logShots = false;     // learning (LOG SHOTS, machine V2.3.11). Read only: switched with net_pcal_post
};

// ---- alerts (/api/alerts) ----
enum { ALERT_ERROR = 0, ALERT_HEADS_UP = 1, ALERT_GOOD_NEWS = 2 };

struct AlertInfo {
  uint32_t id = 0;              // counts up from 1 at every machine power-on
  uint8_t  kind = ALERT_GOOD_NEWS;
  uint8_t  number = 0;
  char     code[4] = "";        // "E3", "H1" or "" for good news
  char     title[48] = "";
  char     advice[256] = "";        // the machine's longest (E2) is 225 characters
  uint32_t agoS = 0;            // events: seconds since it happened
  bool     latched = false;     // active errors: stays until the machine is switched off
};

struct MachineAlerts {
  uint32_t  seq = 0;            // increments on every successful read
  uint32_t  lastId = 0;
  uint8_t   activeCount = 0;
  AlertInfo active[9];          // errors active now
  uint8_t   eventCount = 0;
  AlertInfo events[8];          // the latest events, oldest first
};

// ---- pressure profiles (/api/profiles, /api/profile) ----
// The same layout the machine keeps (its profile.h): up to 20 steps, each a pressure
// (jump or ramp to it) or pump off, for a time, with an optional early end.
#define PROFILE_MAX_STEPS  20
#define PROFILE_NAME_MAX   40
#define PROFILE_LIST_MAX   30

struct ProfileStep {
  char  name[24] = "";
  bool  pumpOff = false;
  float pressureBar = 9;
  bool  ramp = false;
  int   seconds = 10;
  float untilPressureBar = 0;   // 0 = off
  float untilWeightG = 0;       // 0 = off
};

struct ProfileData {
  char  name[PROFILE_NAME_MAX + 1] = "";
  float temperatureC = 93;
  float stopAtWeightG = 36;     // 0 = no weight stop
  bool  rampDownAtWeight = false;
  int   stepCount = 0;
  ProfileStep steps[PROFILE_MAX_STEPS];
};

struct ProfileList {
  uint32_t version = 0;         // increments on every successful read
  char     selected[PROFILE_NAME_MAX + 1] = "";   // "" = Classic
  int      count = 0;
  int      builtIn = 0;         // the first this many are built into the machine (Maintenance, V2.3.13): not to edit or delete
  char     names[PROFILE_LIST_MAX][PROFILE_NAME_MAX + 1];
};

enum { PROF_IDLE = 0, PROF_BUSY = 1, PROF_OK = 2, PROF_FAILED = 3 };

void net_request_profile_list();                     // GET /api/profiles (also after every save, delete or select)
bool net_get_profile_list(ProfileList& out, uint32_t lastVersion);   // true (and filled) if newer
void net_request_profile(const char* name);          // GET /api/profile?name=
bool net_get_profile(ProfileData& out, uint32_t& version);  // true (and filled) if newer than version
void net_save_profile(const ProfileData& p);         // POST /api/profile
void net_delete_profile(const char* name);           // DELETE /api/profile?name=
void net_select_profile(const char* name);           // POST /api/profiles/select ("" = Classic)
int  net_profile_status(char* message, size_t n);    // the last save/delete/select: PROF_..., and the machine's reason
void net_clear_profile_status();

enum { NET_ONLINE = 0, NET_WIFI_DOWN = 1, NET_NO_MACHINE = 2, NET_NO_WIFI_SET = 3 };
int net_link_state();                               // why we're offline

// ---- Wi-Fi setup (on the touchscreen) ----
// The Wi-Fi name and password are typed in on the screen and kept in its own memory
// (Preferences "discreet": wifiSsid, wifiPass), so the firmware file holds no Wi-Fi details.
#define WIFI_SCAN_MAX 20
struct WifiNetwork { char ssid[33]; int rssi; bool open; };
bool net_wifi_saved(char* ssid, size_t n);          // the saved network name; false if none yet
void net_wifi_setup_mode(bool on);                  // setup screen open: stop retrying the old network
void net_wifi_scan();                               // look for networks (takes a few seconds)
int  net_wifi_scan_results(WifiNetwork* out, int max);   // -1 while looking, else how many (strongest first)
void net_wifi_set(const char* ssid, const char* pass);   // connect to it (saved once it joins)
void net_wifi_cancel();                             // the new details did not join: go back to the old ones
bool net_wifi_connected();                          // joined the network chosen last
bool net_on_own();                                  // on the machine's own network ("Discreet Coffee")
// ---- the machine's Wi-Fi, set from the screen (machine V2.2.1, POST /api/wifi) ----
// Sends the details; the machine saves them and joins at once. They are also kept as the
// screen's "next" network: tried if the machine's network disappears, and made the screen's
// own with net_wifi_use_next() once the machine has joined (both end up on it).
enum { MW_IDLE = 0, MW_SENDING = 1, MW_SENT = 2, MW_FAILED = 3 };
void net_machine_wifi(const char* ssid, const char* pass);
int  net_machine_wifi_status(uint32_t* tryId, char* message, size_t n);   // MW_..., and the machine's reason
bool net_machine_wifi_cancel();                     // not sent yet: forget it (true). false: it is on its way, or nothing to send
void net_wifi_use_next();                           // the machine joined: the screen moves to it too
void net_wifi_next_clear();                         // it didn't: forget it

void net_start();                                   // call once from setup()
void net_pause(bool p);                             // stop polling (used during firmware updates)
bool net_get_data(MachineData& out);                // latest values (thread safe)
void net_send_adjust(const char* parameter, int delta);  // POST /api/adjust
void net_send_command(const char* command);              // POST /api/command
bool net_get_alerts(MachineAlerts& out, uint32_t lastSeq);  // true (and filled) if newer than lastSeq
void net_request_config_load();                     // GET /api/config
bool net_get_config(MachineConfig& out);
void net_save_config(const MachineConfig& cfg);     // POST /api/config (the screen's settings only)
int  net_save_status();                             // 0 idle, 1 saving, 2 ok, 3 failed
void net_clear_save_status();
void net_info(char* buf, size_t n);                 // two lines: versions, IPs and signal; machine memory

// ---- load cell calibration (/api/calibrate, /api/calibration) ----
// Tare the empty scale first (net_send_command("tare")), put the known weight on,
// then start. The machine averages its readings, checks they are steady, and saves.
enum { CAL_IDLE = 0, CAL_RUNNING = 1, CAL_DONE = 2, CAL_FAILED = 3 };
void net_start_calibration(float knownWeightG);
int  net_calibration_status(char* message, size_t n);   // CAL_..., and the machine's message

// ---- the water tank (machine V2.4.0) ----
// {"action":"continue","shots":3} (not empty yet, ask again in 3), {"action":"left","part":0} (it's empty),
// {"action":"refilled"} or {"action":"cancel"} go to /api/tank;
// its size is saved with the machine's settings.
void net_tank_post(const char* json);
void net_tank_size(float litres);
int  net_tank_status(char* message, size_t n);          // PRED_... codes, for the last of either

// ---- limits (/api/limits) ----
// The machine's own limits, so the screen never offers a value it would refuse.
// Read once when the machine is found; until then (or if it never answers) the
// values below, which are the machine's as of 2026-12-03, are used.
struct Range { float mn, mx; };
struct MachineLimits {
  uint32_t version = 0;                 // 0 = still the built-in values
  Range Kp{0, 500}, Ki{0, 200}, Kd{0, 200};
  Range tempOffset{0, 15}, weightOffset{0, 10};
  Range brewTemp{0, 100}, steamTemp{120, 150}, brewWeight{0, 100};
  Range brewTempAdjust{10, 96};         // the +/- buttons
  Range extraction{3, 12}, preinfusion{0, 20}, preinfPressure{1, 9}, bloom{0, 20};
  float profileMaxWeightG = 100;        // stop weight and "until weight"
};
bool net_get_limits(MachineLimits& out, uint32_t lastVersion);   // true (and filled) if newer

// ---- predicted weight tuning (/api/predict, machine V2.3.0) ----
// The answer to "what did the cup weigh?" (MachineData.predictAsk), or skip this shot.
enum { PRED_IDLE = 0, PRED_SENDING = 1, PRED_OK = 2, PRED_FAILED = 3 };
void net_predict_answer(float cupG, bool skip);
int  net_predict_status(int* shots, char* message, size_t n);   // PRED_..., learning shots with a cup weight so far, the machine's reason
void net_predict_clear();

// ---- the pressure sensor / OPV check (/api/opvcheck, machine V2.3.7) ----
// Read only while the check's screen is open (net_opv_watch). Readings: tenths of a second
// since the brew switch went on, and the pressure in tenths of a bar.
#define OPV_ROWS_MAX 900
struct OpvState {
  bool     valid = false;       // read at least once since net_opv_watch(true)
  bool     armed = false, known = true, predicted = false, brewSwitchOn = false;
  bool     forgotten = false;   // START, and no brew switch within 10 s: the machine reset the test (message says so)
  char     phase[8] = "";       // idle, flush, dump, settle, climb, hold, done
  char     result[12] = "";     // "", target, notReached, noDrop, stopped, water
  char     message[120] = "";
  float    opvBar = 12, aboveBar = 1, targetBar = 13, stopBar = 0, foundBar = 0, pressureBar = 0;
  float    lineSlope = 0, lineAt0 = 0;   // the rise at 150: bar = slope x seconds + at0 (slope 0 = none)
  int32_t  climbMs = -1, stopMs = -1, tapMs = -1;
  int      answer = 0;          // "did you see water?": 0 not said, 1 yes, 2 no
  int      rowCount = 0;        // readings the screen holds
};
void net_opv_watch(bool on);
bool net_opv_get(OpvState& out);
int  net_opv_rows(int from, int16_t* tDs, int16_t* bar10, int max);   // copies readings from `from` on
void net_opv_post(const char* json);                // {"action":...}: start, stop, answer, water
int  net_opv_post_status(char* message, size_t n);  // PRED_... codes; the machine's reason when it refused

// ---- the new install test (/api/installtest, machine V2.3.13) ----
// The machine runs it; the screen starts and stops it and shows where it is. Read only while its
// card is open (net_inst_watch): the machine stops heating if nobody asks for 5 minutes.
#define INST_ROWS_MAX  400
#define INST_TEMPS_MAX 6
#define INST_BARS_MAX  8
struct InstState {
  bool  valid = false;          // read at least once since net_inst_watch(true)
  bool  running = false, valveRelay = true, brewSwitchOn = false;
  char  phase[12] = "";         // idle, armed, climb, hold, release, reopen, switchOff, heat, passed, failed, stopped
  char  message[200] = "", warning[200] = "";
  char  pressure[10] = "", valve[10] = "", heater[10] = "";   // "", ok, warning, skipped, failed
  int   step = 0;
  float pressureBar = 0, temperatureC = 0, stepBar = 0;       // stepBar: the pressure it is climbing to
  int   pumpPower = 0;
  int   barCount = 0;           // the pressure steps, and what each one held (0 = it has not passed)
  struct { float bar, held; } bars[INST_BARS_MAX] = {};
  int   tempCount = 0;
  struct { float c; int seconds; bool skipped; } temps[INST_TEMPS_MAX] = {};
  bool  heatGraph = false;      // the readings are temperatures (else pressures)
  int   rowCount = 0;           // readings the screen holds
};
void net_inst_watch(bool on);
bool net_inst_get(InstState& out);
int  net_inst_rows(int from, int16_t* t, int16_t* v10, int max);   // t: tenths of a second (pressure) or seconds (temperature)
void net_inst_post(const char* action);              // start, stop, reset
int  net_inst_post_status(char* message, size_t n);  // PRED_... codes; the machine's reason when it refused

// ---- calibrating predicted weight (/api/flowtest, machine V2.3.9) ----
// A summary of what the machine's calibration page shows; the fits are worked out on the machine.
struct CalState {
  bool  valid = false;          // read at least once since net_pcal_watch(true)
  bool  armed = false, scale = false, brewSwitchOn = false;
  bool  forgotten = false;      // START, and no brew switch within 10 s: the machine reset the test (message says so)
  char  phase[8] = "";          // idle, settle, zero, pump, drain, done
  char  message[96] = "";
  float liveG = 0;
  int   measured = 0;           // powers the pump test has measured (flowFit rows)
  bool  flowOk = false;         // SAVE PUMP TEST possible
  bool  logOn = false, logging = false;
  int   shots = 0;              // logged shots in the list
  int   withCup = 0, needShots = 4;
  bool  fitOk = false;
  float fitRetainG = 0, fitLossGPerS = 0, rmsNowG = 0, rmsFitG = 0;
  float lastPredictedG = -1, lastCupG = -1;   // the newest logged shot
  bool  on = false, learning = false, builtIn = true;
  float retainG = 0, highLossGPerS = 0;
  int   learnShots = 0, learnNeed = 5;
  bool  learnDone = true;
};
void net_pcal_watch(bool on);
bool net_pcal_get(CalState& out);
void net_pcal_post(const char* json);                 // {"action":...}: arm, stop, log (learning), saveFlow, builtIn
int  net_pcal_post_status(char* message, size_t n);   // PRED_... codes
