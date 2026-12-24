// Stand-in for the ESP32's Preferences: kept in memory.
#pragma once
#include "Arduino.h"
#include <map>
#include <string>
struct Preferences {
  static std::map<std::string, int>& all() { static std::map<std::string, int> m; return m; }
  bool begin(const char*, bool) { return true; }
  void end() {}
  int  getInt(const char* k, int d) { auto i = all().find(k); return i == all().end() ? d : i->second; }
  bool getBool(const char* k, bool d) { return getInt(k, d) != 0; }
  void putInt(const char* k, int v) { all()[k] = v; }
  void putBool(const char* k, bool v) { all()[k] = v; }
};
