// ============================================================================
//  Discreet Screen - user settings
//  Edit this file, nothing else needs touching for a first run.
// ============================================================================
#pragma once

// ---- Wi-Fi (must be the same network as the coffee machine) ----
// The name and password live in screen_discreet_wifi_secrets.h, which is never uploaded to GitHub.
// First time: copy screen_discreet_wifi_secrets_example.h to screen_discreet_wifi_secrets.h and fill it in.
#include "screen_discreet_wifi_secrets.h"

// ---- Finding the machine ----
// The screen looks up MACHINE_HOST once (as your working sketch did) and keeps the
// IP. If that fails it uses the fallback IP. Set the fallback to "" to disable it.
#define MACHINE_HOST         "discreet.local"
#define MACHINE_FALLBACK_IP  ""            // e.g. "192.168.1.50"

// ---- Polling ----
#define POLL_INTERVAL_MS     250           // same rate as the web page
#define HTTP_TIMEOUT_MS      600
#define OFFLINE_AFTER_FAILS  3             // failed polls before OFFLINE banner

// ---- Look ----
#define UI_DARK              0             // the colours until a choice is saved: 0 = light, 1 = dark
                                           // (the Dark mode switch on the Defaults page saves a choice)

// ---- Behaviour ----
#define STEAM_THRESHOLD_C    100           // setpoint >= this => treated as steam mode
#define CHART_SAMPLE_MS      500           // graph takes one reading every 0.5 s (2 per second)
#define GRAPH_SECS_DEFAULT   45            // seconds of history on the graph at first start
#define GRAPH_SECS_MIN       15
#define GRAPH_SECS_MAX       120
#define GRAPH_SECS_STEP      5

// ---- Backlight dimming (uses the board's IO extension PWM) ----
#ifndef ENABLE_IDLE_DIM
#define ENABLE_IDLE_DIM      0          // set to 1 to dim the backlight when idle
#endif
#define IDLE_DIM_MS          120000        // dim after 2 minutes without touch or shot
#define DIM_LEVEL            12            // 0-97
#define FULL_LEVEL           90            // 0-97

// ---- Over-the-air updates ----
#define OTA_HOSTNAME         "discreet-screen"   // name shown in the Arduino IDE port list
#define OTA_PASSWORD         "screen"         // IDE asks for this when you upload