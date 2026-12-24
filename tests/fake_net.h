// The pretend machine behind the preview: what the screen reads (set by the scenes) and what it sent.
#pragma once
#include <string>
#include <vector>
#include "screen_discreet_net.h"

namespace fake {
extern MachineData   data;
extern MachineConfig config;
extern MachineAlerts alerts;
extern MachineLimits limits;
extern ProfileList   list;
extern ProfileData   profile;
extern OpvState      opv;
extern InstState     inst;
extern CalState      cal;
extern std::vector<std::pair<int16_t, int16_t>> opvRows, instRows;   // tenths of a second (or seconds), tenths of a bar (or C)
extern int  link;                       // NET_ONLINE...
extern bool onOwn;
extern int  profileVersion, profileStatus, saveStatus, calibration, tankStatus, predictStatus, postStatus, mwStatus;
extern std::string message;             // the machine's reason, for whatever failed
extern std::string nextFails;           // set: the next thing sent is refused, with this reason
extern std::vector<WifiNetwork> networks;
extern bool wifiConnected, wifiSaved;
extern std::vector<std::string> sent;   // everything the screen sent, newest last
bool sentHas(const char* part);
void reset();                           // back to a quiet, healthy machine
}  // namespace fake
