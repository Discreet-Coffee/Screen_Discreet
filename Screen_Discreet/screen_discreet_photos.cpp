// ============================================================================
//  Discreet Screen - photo frame (see screen_discreet_photos.h)
//
//  Two halves:
//  - a background task ("photos", core 0) that mounts the SD card, lists the photos and
//    decodes the next one into a spare screen-sized picture (JPEG decoder in the chip's ROM);
//  - photos_tick(), on the UI timer, which decides when the frame runs, shows the
//    pictures on top of everything and fades between them.
//  They swap two pictures: one is shown while the task fills the other.
//  Memory (about 2.5 MB of PSRAM, the SD card) is taken only while the frame runs.
//
//  The board's SD slot: MOSI GPIO11, SCK GPIO12, MISO GPIO13, and its card select on the
//  IO extension chip (EXIO4, active low), which is held low: the card is the only thing
//  on that SPI bus, so the driver runs it with no card select pin of its own.
// ============================================================================
#include "screen_discreet_photos.h"
#include "screen_discreet_photo_fit.h"
#include "screen_discreet_config.h"
#include "lvgl.h"
#include "io_extension.h"
#include <Arduino.h>
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp32s3/rom/tjpgd.h"

#define PH_W          1024              // the screen
#define PH_H          600
#define PH_MOUNT      "/photos"
#define PH_SPI_HOST   SPI2_HOST
#define PH_PIN_MOSI   GPIO_NUM_11
#define PH_PIN_SCK    GPIO_NUM_12
#define PH_PIN_MISO   GPIO_NUM_13
#define PH_POOL_BYTES 4096              // the decoder's work area (it needs about 3.1 KB)
#define PH_READ_BYTES 8192              // read from the card this much at a time
#define PH_NAME_BYTES (64 * 1024)       // all the file names together
#define PH_YIELD_MS   20                // decoding: let other tasks run this often

// ---- shared between the two halves ----
enum { DONE_NONE = 2 };                         // s_done code: no photo could be decoded
static std::atomic<bool> s_run{false};          // UI: the frame is wanted
static std::atomic<int>  s_gen{0};              // UI: one number per start, so old answers are ignored
static std::atomic<int>  s_readyGen{-1};        // task: card mounted, photos listed, pictures made
static std::atomic<int>  s_failGen{-1};         // task: no card, no photos or no memory
static std::atomic<int>  s_req{-1};             // UI: decode the next photo into picture 0 or 1
static std::atomic<int>  s_done{-1};            // task: gen * 4 + picture (or DONE_NONE)
static std::atomic<int>  s_count{0};            // how many photos were found
static uint16_t *s_buf[2] = {NULL, NULL};       // the two screen-sized pictures (RGB565, PSRAM)
static std::atomic<const char *> s_why{""};      // task: why the last start failed (shown on Defaults)
static char s_lastBad[48] = "";                 // task: the last photo that couldn't be shown

static int ph_done_code(int gen, int code) { return gen * 4 + code; }

// ============================================================ the task =====
static sdmmc_card_t *s_card = NULL;
static bool      s_busOn = false;
static uint8_t  *s_pool = NULL;                 // decoder work area
static uint8_t  *s_rbuf = NULL;                 // card read buffer
static char     *s_names = NULL;                // "a.jpg\0b.jpeg\0..."
static uint32_t *s_nameAt = NULL;               // where each name starts
static uint16_t *s_order = NULL;                // shuffled order
static int       s_pos = 0, s_last = -1;

static void ph_teardown() {
  if (s_card) { esp_vfs_fat_sdcard_unmount(PH_MOUNT, s_card); s_card = NULL; }
  if (s_busOn) { spi_bus_free(PH_SPI_HOST); s_busOn = false; }
  for (int i = 0; i < 2; i++) { heap_caps_free(s_buf[i]); s_buf[i] = NULL; }
  heap_caps_free(s_pool);   s_pool = NULL;
  heap_caps_free(s_rbuf);   s_rbuf = NULL;
  heap_caps_free(s_names);  s_names = NULL;
  heap_caps_free(s_nameAt); s_nameAt = NULL;
  heap_caps_free(s_order);  s_order = NULL;
  s_count = 0;
}

static bool ph_is_jpeg(const char *n) {
  const char *dot = strrchr(n, '.');
  return dot && (strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0);
}

static void ph_shuffle() {
  const int n = s_count;
  for (int i = n - 1; i > 0; i--) {
    const int j = esp_random() % (uint32_t)(i + 1);
    const uint16_t t = s_order[i]; s_order[i] = s_order[j]; s_order[j] = t;
  }
  if (n > 1 && s_order[0] == s_last) {           // not the same photo twice in a row
    const uint16_t t = s_order[0]; s_order[0] = s_order[n - 1]; s_order[n - 1] = t;
  }
  s_pos = 0;
}

static bool ph_setup() {
  const size_t pic = (size_t)PH_W * PH_H * 2;
  for (int i = 0; i < 2; i++) s_buf[i] = (uint16_t *)heap_caps_malloc(pic, MALLOC_CAP_SPIRAM);
  // The chip's own RAM is nearly full (about 20 KB free), and the SD card driver needs some of it:
  // so these two go in PSRAM (the decoder is a little slower there; the card driver copies as needed).
  s_pool   = (uint8_t *)heap_caps_malloc(PH_POOL_BYTES, MALLOC_CAP_SPIRAM);
  s_rbuf   = (uint8_t *)heap_caps_malloc(PH_READ_BYTES, MALLOC_CAP_SPIRAM);
  s_names  = (char *)heap_caps_malloc(PH_NAME_BYTES, MALLOC_CAP_SPIRAM);
  s_nameAt = (uint32_t *)heap_caps_malloc(PHOTO_MAX_FILES * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
  s_order  = (uint16_t *)heap_caps_malloc(PHOTO_MAX_FILES * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (!s_buf[0] || !s_buf[1] || !s_pool || !s_rbuf || !s_names || !s_nameAt || !s_order) {
    static char why[160];                       // which one, and what was free (PSRAM, then internal)
    snprintf(why, sizeof(why), "not enough memory [%d%d%d%d%d%d%d] PSRAM free %u KB, biggest %u KB; RAM free %u KB, biggest %u KB",
             !!s_buf[0], !!s_buf[1], !!s_pool, !!s_rbuf, !!s_names, !!s_nameAt, !!s_order,
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
    Serial.printf("[photos] %s\n", why);
    s_why = why;
    return false;
  }

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PH_PIN_MOSI;
  bus.miso_io_num = PH_PIN_MISO;
  bus.sclk_io_num = PH_PIN_SCK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 4096;
  if (spi_bus_initialize(PH_SPI_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) {
    Serial.println("[photos] SD bus failed");
    s_why = "SD bus failed";
    return false;
  }
  s_busOn = true;
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = PH_SPI_HOST;
  sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
  dev.host_id = PH_SPI_HOST;
  dev.gpio_cs = SDSPI_SLOT_NO_CS;
  esp_vfs_fat_mount_config_t mc = {};
  mc.format_if_mount_failed = false;               // never format the user's card
  mc.max_files = 2;
  mc.allocation_unit_size = 0;
  const esp_err_t err = esp_vfs_fat_sdspi_mount(PH_MOUNT, &host, &dev, &mc, &s_card);
  if (err != ESP_OK) {
    s_card = NULL;
    static char why[64];
    snprintf(why, sizeof(why), "no SD card, or not FAT32 (%s)", esp_err_to_name(err));
    s_why = why;
    Serial.printf("[photos] %s\n", why);
    return false;
  }

  // The photos: .jpg / .jpeg files in the root (hidden files, e.g. a Mac's "._" copies, left out)
  DIR *d = opendir(PH_MOUNT);
  int n = 0;
  size_t used = 0;
  if (d) {
    struct dirent *e;
    while ((e = readdir(d)) != NULL && n < PHOTO_MAX_FILES) {
      if (e->d_type != DT_REG || e->d_name[0] == '.' || !ph_is_jpeg(e->d_name)) continue;
      const size_t len = strlen(e->d_name) + 1;
      if (used + len > PH_NAME_BYTES) break;
      memcpy(s_names + used, e->d_name, len);
      s_nameAt[n] = used;
      s_order[n] = n;
      used += len;
      n++;
    }
    closedir(d);
  }
  s_count = n;
  Serial.printf("[photos] %d photo(s) on the SD card\n", n);
  if (n == 0) { s_why = "no .jpg photos in the card's root"; return false; }
  s_last = -1;
  ph_shuffle();
  return true;
}

// ---- decoding one file ----
struct PhDecode {
  FILE     *f;
  size_t    have, at;          // bytes in s_rbuf, and how far they have been used
  PhotoPlan plan;
  uint16_t *dst;
  int       gen;
  uint32_t  lastYieldMs;
};

static UINT ph_in(JDEC *jd, BYTE *buff, UINT nbyte) {        // the decoder asks for bytes (buff NULL: skip them)
  PhDecode *c = (PhDecode *)jd->device;
  UINT done = 0;
  while (done < nbyte) {
    if (c->at >= c->have) {
      c->have = fread(s_rbuf, 1, PH_READ_BYTES, c->f);
      c->at = 0;
      if (c->have == 0) break;
    }
    size_t n = c->have - c->at;
    if (n > nbyte - done) n = nbyte - done;
    if (buff) memcpy(buff + done, s_rbuf + c->at, n);
    c->at += n;
    done += n;
  }
  return done;
}

static UINT ph_out(JDEC *jd, void *bitmap, JRECT *rect) {     // a decoded block: draw it
  PhDecode *c = (PhDecode *)jd->device;
  if (!s_run || s_gen != c->gen) return 0;                    // the frame stopped: give up
  photo_draw_block(c->plan, (const uint8_t *)bitmap, rect->left, rect->top, rect->right, rect->bottom, c->dst, PH_W);
  if (millis() - c->lastYieldMs >= PH_YIELD_MS) {              // don't hog the core for seconds
    vTaskDelay(1);
    c->lastYieldMs = millis();
  }
  return 1;
}

static bool ph_decode_file(const char *name, uint16_t *dst, int gen) {
  char path[300];
  snprintf(path, sizeof(path), PH_MOUNT "/%s", name);
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  PhDecode c = {};
  c.f = f;
  c.dst = dst;
  c.gen = gen;
  c.lastYieldMs = millis();

  // Which way up: from the EXIF tag near the start of the file
  const size_t head = fread(s_rbuf, 1, PH_READ_BYTES, f);
  const int orient = exif_orientation(s_rbuf, head);
  fseek(f, 0, SEEK_SET);

  JDEC jd;
  bool ok = false;
  JRESULT r = jd_prepare(&jd, ph_in, s_pool, PH_POOL_BYTES, &c);
  if (r == JDR_OK && photo_plan(jd.width, jd.height, orient, PH_W, PH_H, c.plan)) {
    memset(dst, 0, (size_t)PH_W * PH_H * 2);                  // black bars
    r = jd_decomp(&jd, ph_out, c.plan.scale);
    ok = (r == JDR_OK);
  }
  fclose(f);
  if (!ok && r != JDR_INTR) {                                  // e.g. a progressive JPEG
    Serial.printf("[photos] can't show %s (code %d)\n", name, (int)r);
    snprintf(s_lastBad, sizeof(s_lastBad), "%.36s (%d)", name, (int)r);
  }
  return ok;
}

static bool ph_decode_next(uint16_t *dst, int gen) {
  const int n = s_count;
  for (int tries = 0; tries < n; tries++) {
    if (!s_run || s_gen != gen) return false;
    if (s_pos >= n) ph_shuffle();
    const int i = s_order[s_pos++];
    if (ph_decode_file(s_names + s_nameAt[i], dst, gen)) { s_last = i; return true; }
  }
  return false;
}

static void ph_task(void *) {
  bool up = false;
  int gen = -1;
  for (;;) {
    if (!s_run) {
      if (up) { ph_teardown(); up = false; }
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    const int g = s_gen;
    if (up && g != gen) { ph_teardown(); up = false; }
    if (!up) {
      if (g == gen) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }   // this start already failed
      gen = g;
      up = ph_setup();
      if (up) s_readyGen = gen;
      else { ph_teardown(); s_failGen = gen; }
      continue;
    }
    const int req = s_req.exchange(-1);
    if (req == 0 || req == 1) {
      const bool ok = ph_decode_next(s_buf[req], gen);
      if (!ok) s_why = "none of the photos could be shown";
      if (s_run && s_gen == gen) s_done = ph_done_code(gen, ok ? req : DONE_NONE);
    } else {
      vTaskDelay(pdMS_TO_TICKS(50));
    }
  }
}

// ============================================================ the screen ===
enum { P_OFF, P_STARTING, P_FIRST, P_FADE_IN, P_SHOW, P_FADE_OUT };
static int      s_ui = P_OFF;
static bool     s_hold = false;
static bool     s_tapped = false;            // the frame was tapped: back to the coffee pages
static int      s_myGen = 0;
static int      s_cur = 0;                   // the picture on show
static uint32_t s_offlineSince = 0, s_retryAt = 0, s_stateMs = 0;
static bool     s_retryWait = false;
static TaskHandle_t s_task = NULL;
static lv_obj_t *s_ov = NULL, *s_img = NULL;
static lv_img_dsc_t s_dsc[2];

static void ph_ui_stop() {
  s_tapped = false;
  if (s_ov) { lv_obj_del(s_ov); s_ov = NULL; s_img = NULL; }   // nothing on screen uses the pictures now
  s_run = false;                                               // so the task may free them
  s_ui = P_OFF;
}

static void ph_ui_fail() {
  ph_ui_stop();
  s_retryWait = true;
  s_retryAt = millis() + PHOTO_RETRY_MS;
}

static void ph_ui_start() {
  if (!s_task) xTaskCreatePinnedToCore(ph_task, "photos", 8192, NULL, 1, &s_task, 0);
  if (!s_task) { ph_ui_fail(); return; }
  IO_EXTENSION_Output(IO_EXTENSION_IO_4, 0);                   // select the SD card (EXIO4, active low)
  s_req = -1;
  s_done = -1;
  s_myGen = s_gen.load() + 1;
  s_gen = s_myGen;
  s_run = true;
  s_ui = P_STARTING;
}

// A tap leaves the photos (Skorch, 2026-12-23: "it was on the picture frame, and I was trying to get back to the coffee
// display so I could change the Wi-Fi"). On letting go, and closed later by photos_tick(), so the same tap can't
// press a button behind it. They start again after PHOTO_START_MS with no touch, if the machine is still away.
static void ph_tap_cb(lv_event_t *e) { (void)e; s_tapped = true; }

static void ph_ui_show_first() {
  for (int i = 0; i < 2; i++) {
    memset(&s_dsc[i], 0, sizeof(s_dsc[i]));
    s_dsc[i].header.cf = LV_IMG_CF_TRUE_COLOR;
    s_dsc[i].header.w = PH_W;
    s_dsc[i].header.h = PH_H;
    s_dsc[i].data_size = (uint32_t)PH_W * PH_H * 2;
    s_dsc[i].data = (const uint8_t *)s_buf[i];
  }
  s_ov = lv_obj_create(lv_layer_sys());                        // above every page and pop-up
  lv_obj_set_pos(s_ov, 0, 0);
  lv_obj_set_size(s_ov, PH_W, PH_H);
  lv_obj_set_style_bg_color(s_ov, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(s_ov, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(s_ov, 0, 0);
  lv_obj_set_style_radius(s_ov, 0, 0);
  lv_obj_set_style_pad_all(s_ov, 0, 0);
  lv_obj_clear_flag(s_ov, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(s_ov, LV_OBJ_FLAG_CLICKABLE);                // taps land here, never on the page behind
  lv_obj_add_event_cb(s_ov, ph_tap_cb, LV_EVENT_RELEASED, NULL);
  lv_obj_add_event_cb(s_ov, ph_tap_cb, LV_EVENT_PRESS_LOST, NULL);
  s_img = lv_img_create(s_ov);
  lv_obj_set_pos(s_img, 0, 0);
  s_cur = 0;
  lv_img_set_src(s_img, &s_dsc[s_cur]);
  lv_obj_set_style_opa(s_img, LV_OPA_TRANSP, 0);
}

void photos_hold(bool hold) {
  s_hold = hold;
  if (hold && s_ui != P_OFF) ph_ui_stop();
}

void photos_tick(bool online) {
  const uint32_t now = millis();
  if (online) s_offlineSince = now;
  if (s_ui == P_OFF) {
    if (online || s_hold) return;
    if (now - s_offlineSince < PHOTO_START_MS) return;
    if (lv_disp_get_inactive_time(NULL) < PHOTO_START_MS) return;     // someone is using the screen
    if (s_retryWait && (int32_t)(now - s_retryAt) < 0) return;
    s_retryWait = false;
    ph_ui_start();
    return;
  }
  const bool loading = s_ui == P_STARTING || s_ui == P_FIRST;         // no photo yet: the coffee pages still show
  if (online || s_hold || s_tapped || (loading && lv_disp_get_inactive_time(NULL) < 1000)) { ph_ui_stop(); return; }   // the machine is back, or a tap

  const int done = s_done;
  switch (s_ui) {
    case P_STARTING:
      if (s_failGen == s_myGen) ph_ui_fail();
      else if (s_readyGen == s_myGen) { s_req = 0; s_ui = P_FIRST; }
      break;
    case P_FIRST:
      if (done == ph_done_code(s_myGen, 0)) {
        ph_ui_show_first();
        s_stateMs = now;
        s_ui = P_FADE_IN;
      } else if (done == ph_done_code(s_myGen, DONE_NONE)) {
        ph_ui_fail();
      }
      break;
    case P_FADE_IN: {
      const uint32_t t = now - s_stateMs;
      if (t >= PHOTO_FADE_MS) {
        lv_obj_set_style_opa(s_img, LV_OPA_COVER, 0);
        s_stateMs = now;
        s_ui = P_SHOW;
        if (s_count > 1) { s_done = -1; s_req = 1 - s_cur; }          // get the next one ready
      } else {
        lv_obj_set_style_opa(s_img, (lv_opa_t)(t * 255 / PHOTO_FADE_MS), 0);
      }
      break;
    }
    case P_SHOW:
      if (now - s_stateMs >= PHOTO_SHOW_MS && done == ph_done_code(s_myGen, 1 - s_cur)) {
        s_stateMs = now;
        s_ui = P_FADE_OUT;
      }
      break;                                                          // (no other photo: this one stays)
    case P_FADE_OUT: {
      const uint32_t t = now - s_stateMs;
      if (t >= PHOTO_FADE_MS) {
        s_cur = 1 - s_cur;
        lv_img_set_src(s_img, &s_dsc[s_cur]);
        lv_obj_set_style_opa(s_img, LV_OPA_TRANSP, 0);
        s_stateMs = now;
        s_ui = P_FADE_IN;
      } else {
        lv_obj_set_style_opa(s_img, (lv_opa_t)(255 - t * 255 / PHOTO_FADE_MS), 0);
      }
      break;
    }
  }
}

// For finding a fault, not shown anywhere (V1.4.6): what the photo frame is doing, and why not
void photos_status(char *out, size_t n) {
  const uint32_t now = millis();
  const unsigned long idleS = lv_disp_get_inactive_time(NULL) / 1000;
  switch (s_ui) {
    case P_OFF:
      if (s_hold) snprintf(out, n, "Photos: paused for an update");
      else if (now - s_offlineSince < 2000) snprintf(out, n, "Photos: off while the machine is on");
      else if (s_retryWait) snprintf(out, n, "Photos: %s (looks again in %ld s)", s_why.load(),
                                     (long)((int32_t)(s_retryAt - now) / 1000));
      else snprintf(out, n, "Photos: machine away %lu s, last touch %lu s ago (both need %d s)",
                    (unsigned long)((now - s_offlineSince) / 1000), idleS, PHOTO_START_MS / 1000);
      break;
    case P_STARTING: snprintf(out, n, "Photos: reading the SD card"); break;
    case P_FIRST:    snprintf(out, n, "Photos: %d found, loading the first", (int)s_count); break;
    default:         snprintf(out, n, "Photos: showing %d", (int)s_count); break;
  }
  if (s_lastBad[0]) {
    const size_t l = strlen(out);
    if (l < n) snprintf(out + l, n - l, ". Can't show: %s", s_lastBad);
  }
}

// Seconds until the photos start (for the "Machine not found" pop-up), or -1 if they won't:
// the machine is on, an update is showing, they are already on, or the last look found no photos.
int photos_starts_in_s() {
  if (s_ui != P_OFF || s_hold || s_retryWait) return -1;
  const uint32_t now = millis();
  const uint32_t away = now - s_offlineSince;
  if (away < 2000) return -1;                                       // the machine is on
  const uint32_t idle = lv_disp_get_inactive_time(NULL);
  uint32_t left = 0;
  if (away < PHOTO_START_MS) left = PHOTO_START_MS - away;
  if (idle < PHOTO_START_MS && PHOTO_START_MS - idle > left) left = PHOTO_START_MS - idle;
  return (int)((left + 999) / 1000);
}
