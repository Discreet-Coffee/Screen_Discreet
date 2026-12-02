// Network layer: polls the Discreet machine and sends commands.
// Runs in its own FreeRTOS task so the display never waits on Wi-Fi.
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
};

struct MachineConfig {
  bool     loaded = false;
  uint32_t version = 0;         // increments each time config is (re)loaded
  float    Kp = 0, Ki = 0, Kd = 0;
  float    offset = 0, steamSetpoint = 0, weightOffset = 0;
  float    setpoint = 0, targetWeight = 0;   // saved defaults: brew temp and brew weight
  bool     PIDonly = false;
};

enum { NET_ONLINE = 0, NET_WIFI_DOWN = 1, NET_NO_MACHINE = 2 };
int net_link_state();                               // why we're offline

void net_start();                                   // call once from setup()
void net_pause(bool p);                             // stop polling (used during firmware updates)
bool net_get_data(MachineData& out);                // latest values (thread safe)
void net_send_adjust(const char* var, int val);     // GET /adjust?var=..&val=..
void net_request_config_load();                     // GET /getConfig
bool net_get_config(MachineConfig& out);
void net_save_config(const MachineConfig& cfg);     // POST /saveConfig (full object)
int  net_save_status();                             // 0 idle, 1 saving, 2 ok, 3 failed
void net_clear_save_status();
void net_info(char* buf, size_t n);                 // short text: IPs and signal