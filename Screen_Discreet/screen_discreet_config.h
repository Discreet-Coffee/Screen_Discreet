// ============================================================================
//  Discreet Screen - user settings
//  Edit this file, nothing else needs touching for a first run.
// ============================================================================
#pragma once

// ---- Wi-Fi (must be the same network as the coffee machine) ----
// Chosen on the touchscreen: it asks on first start, and Defaults > WI-FI changes it.
// Kept in the screen's own memory, so this code and the firmware file hold no Wi-Fi details.

// ---- Finding the machine ----
// The screen looks up MACHINE_HOST once (as your working sketch did) and keeps the
// IP. If that fails it uses the fallback IP. Set the fallback to "" to disable it.
#define MACHINE_HOST         "discreet.local"
#define MACHINE_FALLBACK_IP  ""            // e.g. "192.168.1.50"

// ---- The machine's own network (machine V2.2.0) ----
// With no Wi-Fi, or when it can't join yours, the machine runs its own network. The screen
// joins it when your Wi-Fi isn't there or the machine isn't on it. Must match the machine's
// config.h (kOwnWifiName, kOwnWifiPassword). The machine is then at its gateway address.
#define OWN_WIFI_NAME        "Discreet Coffee"
#define OWN_WIFI_PASSWORD    "discreetcoffee"
#define OWN_WIFI_TRY_AFTER_MS 15000        // on your Wi-Fi but no machine this long: try its own network
#define OWN_WIFI_RETRY_MS    60000         // and not more often than this

// ---- Polling ----
#define POLL_INTERVAL_MS     250           // same rate as the web page
#define HTTP_TIMEOUT_MS      600
#define OFFLINE_AFTER_FAILS  3             // failed polls before OFFLINE banner

// ---- Look ----
#define UI_DARK              0             // the colours until a choice is saved: 0 = light, 1 = dark
                                           // (the Dark mode switch on the Settings page saves a choice)

// ---- Behaviour ----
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

// ---- Photo frame (JPEG photos in the root of the screen's SD card, FAT32) ----
#define PHOTO_START_MS       60000         // machine out of reach (and no touch) this long: photos start
#define PHOTO_SHOW_MS        10000         // each photo stays this long
#define PHOTO_FADE_MS        250           // fade out, then the same again fading in
#define PHOTO_RETRY_MS       60000         // no card or no photos: look again after this
#define PHOTO_MAX_FILES      1000          // photos beyond this are left out

// ---- Over-the-air updates ----
#define OTA_HOSTNAME         "discreet-screen"   // name shown in the Arduino IDE port list
#define OTA_PASSWORD         "screen"         // IDE asks for this when you upload