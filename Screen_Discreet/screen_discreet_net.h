// Network layer: polls the Discreet machine and sends commands.
// Runs in its own FreeRTOS task so the display never waits on Wi-Fi.
//
// Uses the machine's standard interface (Discreet V2):
//   GET  /api/status    the live values, every POLL_INTERVAL_MS
//   GET  /api/alerts    errors, heads-ups and good news, once a second
//   POST /api/adjust    {"parameter":"brewTempC","delta":1}
//   POST /api/command   {"command":"tare"}  (steamOn, steamOff, pumpPause, pumpResume, tare)
//   GET  /api/config    the saved settings
//   POST /api/config    save only the settings the screen edits (never the Wi-Fi details)
#pragma once
#include <stdint.h>
#include <stddef.h>

struct MachineData {
  bool     online = false;      // true while polls are succeeding
  uint32_t seq = 0;             // increments on every successful poll
  float    temp = 0, pressure = 0, weight = 0;
  int      setpoint = 0, pressuresetpoint = 0, preinftime = 0, bloomtime = 0;
  int      actime = 0, pumppower = 0;
  float    prepressure = 0, targetweight = 0, weightoffset = 0;
  float    Kp = 0, Ki = 0, Kd = 0, steamSetpoint = 0;
  bool     scaleOn = false;
  int      weightSource = -1;   // -1 unknown, 0 none, 1 BLE scale, 2 load cell
  bool     steaming = false;
  // pressure profile: the selected one ("" = Classic), and during a profile shot the
  // step running (1-based, 0 otherwise), how many steps, and the target pressure now
  char     profileName[41] = "";
  int      profileStep = 0, profileSteps = 0;
  float    profileTargetBar = 0;
};

struct MachineConfig {
  bool     loaded = false;
  uint32_t version = 0;         // increments each time config is (re)loaded
  float    Kp = 0, Ki = 0, Kd = 0;
  float    offset = 0, steamSetpoint = 0, weightOffset = 0;
  float    setpoint = 0, targetWeight = 0;   // saved defaults: brew temp and brew weight
  bool     PIDonly = false;
};

// ---- alerts (/api/alerts) ----
enum { ALERT_ERROR = 0, ALERT_HEADS_UP = 1, ALERT_GOOD_NEWS = 2 };

struct AlertInfo {
  uint32_t id = 0;              // counts up from 1 at every machine power-on
  uint8_t  kind = ALERT_GOOD_NEWS;
  uint8_t  number = 0;
  char     code[4] = "";        // "E3", "H1" or "" for good news
  char     title[48] = "";
  char     advice[224] = "";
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

enum { NET_ONLINE = 0, NET_WIFI_DOWN = 1, NET_NO_MACHINE = 2 };
int net_link_state();                               // why we're offline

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
void net_info(char* buf, size_t n);                 // short text: IPs and signal
