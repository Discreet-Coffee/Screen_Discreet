#pragma once
// Builds the whole Discreet touchscreen UI. Call once with the LVGL lock held.
void ui_init();
void ui_ota_show(int pct, const char *msg);   // full-screen update progress
void ui_ota_hide();