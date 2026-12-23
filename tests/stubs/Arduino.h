// Stand-in for the ESP32's Arduino.h: the clock (lv_conf.h uses millis()), constrain() and ESP.restart(). C and C++.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t millis(void);
#ifdef __cplusplus
}
#define constrain(v, low, high) ((v) < (low) ? (low) : ((v) > (high) ? (high) : (v)))
struct EspClass { void restart(); };
extern EspClass ESP;
#endif
