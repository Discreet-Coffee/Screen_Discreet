// ============================================================================
//  Discreet Screen - photo frame (2026-12-17, Skorch's design)
//
//  When the coffee machine has been out of reach for PHOTO_START_MS (it is switched
//  off) and the screen hasn't been touched for as long, the screen shows the JPEG
//  photos in the root of its SD card: shuffled, PHOTO_SHOW_MS each, the whole photo
//  with black bars, fading through black. The machine coming back stops it, and
//  so does a tap (since 2026-12-23; they start again after a minute with no touch). No card, or no photos on it: nothing changes.
//  The card must be FAT32: exFAT is switched off in this board package.
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

void photos_tick(bool online);   // from the UI timer (LVGL lock held): starts and runs the frame
void photos_status(char *out, size_t n);  // for finding a fault, not shown anywhere: what the frame is doing
int  photos_starts_in_s();       // for the "Machine not found" pop-up: seconds to go, -1 if they won't start
void photos_hold(bool hold);     // true while a firmware update shows: the frame stops and waits
