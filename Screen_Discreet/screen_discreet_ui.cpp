// ============================================================================
//  Discreet Coffee - touchscreen UI (LVGL 8.4, 1024x600)
//
//  Pages:   BREW      live shot dashboard (pressure gauge, weight, temp, chart)
//           CONTROLS  big +/- tiles for the brew settings
//           DEFAULTS  saved brew/steam temperature and brew weight defaults,
//                     and the button to TUNING
//           TUNING    PID and machine configuration (saved to the machine).
//                     No tab of its own: opened from DEFAULTS
//           PROFILES  empty for now
//  The tabs along the top are Brew, Controls, Defaults and Profiles.
//
//  All colours are in the block just below if you want to restyle it.
// ============================================================================
#include "screen_discreet_ui.h"
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"
#include "lvgl.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

LV_IMG_DECLARE(logo);

#if ENABLE_IDLE_DIM
#include "io_extension.h"
#endif

#ifdef ARDUINO
#include <Preferences.h>          // the screen's own saved settings (not the machine's)
#endif


// ------------------------------------------------------------- palette -----
#if UI_DARK
  #define C_BG        lv_color_hex(0x0B0F14)
  #define C_CARD      lv_color_hex(0x151B22)
  #define C_BORDER    lv_color_hex(0x232C36)
  #define C_TEXT      lv_color_hex(0xEAEFF4)
  #define C_DIM       lv_color_hex(0x8795A3)
  #define C_TRACK     lv_color_hex(0x27313C)
  #define C_GREY      lv_color_hex(0x5B6773)
  #define C_BTN       lv_color_hex(0x252F3A)
#else
  #define C_BG        lv_color_hex(0xECEFF3)
  #define C_CARD      lv_color_hex(0xFFFFFF)
  #define C_BORDER    lv_color_hex(0xDADFE6)
  #define C_TEXT      lv_color_hex(0x1F2933)
  #define C_DIM       lv_color_hex(0x7B8794)
  #define C_TRACK     lv_color_hex(0xE3E7EC)
  #define C_GREY      lv_color_hex(0xB8C0CA)
  #define C_BTN       lv_color_hex(0xE4E8ED)
#endif
#define C_BLUE      lv_color_hex(0x3AA7F5)
#define C_RED       lv_color_hex(0xE8462F)
#define C_GREEN     lv_color_hex(0x43A047)
#define C_TEAL      lv_color_hex(0x00AEAE)
#define C_AMBER     lv_color_hex(0xF2A33A)
#define C_LTGREEN   lv_color_hex(0xA5D6A7)
#define C_WHITE     lv_color_hex(0xFFFFFF)

// ------------------------------------------------------------- fonts -------
#if LV_FONT_MONTSERRAT_48
  #define FONT_XL (&lv_font_montserrat_48)
#elif LV_FONT_MONTSERRAT_44
  #define FONT_XL (&lv_font_montserrat_44)
#elif LV_FONT_MONTSERRAT_40
  #define FONT_XL (&lv_font_montserrat_40)
#elif LV_FONT_MONTSERRAT_36
  #define FONT_XL (&lv_font_montserrat_36)
#elif LV_FONT_MONTSERRAT_32
  #define FONT_XL (&lv_font_montserrat_32)
#elif LV_FONT_MONTSERRAT_30
  #define FONT_XL (&lv_font_montserrat_30)
#else
  #define FONT_XL LV_FONT_DEFAULT
#endif

#if LV_FONT_MONTSERRAT_32
  #define FONT_L (&lv_font_montserrat_32)
#elif LV_FONT_MONTSERRAT_30
  #define FONT_L (&lv_font_montserrat_30)
#elif LV_FONT_MONTSERRAT_28
  #define FONT_L (&lv_font_montserrat_28)
#elif LV_FONT_MONTSERRAT_26
  #define FONT_L (&lv_font_montserrat_26)
#elif LV_FONT_MONTSERRAT_24
  #define FONT_L (&lv_font_montserrat_24)
#else
  #define FONT_L LV_FONT_DEFAULT
#endif

#if LV_FONT_MONTSERRAT_22
  #define FONT_M (&lv_font_montserrat_22)
#elif LV_FONT_MONTSERRAT_20
  #define FONT_M (&lv_font_montserrat_20)
#elif LV_FONT_MONTSERRAT_18
  #define FONT_M (&lv_font_montserrat_18)
#elif LV_FONT_MONTSERRAT_16
  #define FONT_M (&lv_font_montserrat_16)
#else
  #define FONT_M LV_FONT_DEFAULT
#endif

#if LV_FONT_MONTSERRAT_16
  #define FONT_S (&lv_font_montserrat_16)
#elif LV_FONT_MONTSERRAT_14
  #define FONT_S (&lv_font_montserrat_14)
#elif LV_FONT_MONTSERRAT_12
  #define FONT_S (&lv_font_montserrat_12)
#else
  #define FONT_S LV_FONT_DEFAULT
#endif

#define DEG "\xC2\xB0"     // degree sign in UTF-8

// Temperature on the live graph: this window of degrees fills the graph height.
// (80 at the bottom, 100 at the top. Widen it if your brew or steam temp is outside this.)
#define TEMP_CHART_MIN 80.0f
#define TEMP_CHART_MAX 100.0f
#define C_TEMPLINE     lv_color_hex(0xE8462F)
#define C_TEMPTARGET   lv_color_hex(0xF3A99D)

// ------------------------------------------------------------- layout ------
#define SCR_W      1024
#define SCR_H      600
#define BAR_H      64
#define PAGE_H     (SCR_H - BAR_H)
#define N_PAGES    5
#define N_TABS     4
enum { PAGE_BREW = 0, PAGE_CONTROLS = 1, PAGE_DEFAULTS = 2, PAGE_TUNING = 3, PAGE_PROFILES = 4 };
// which page each tab opens (Tuning has no tab: it is opened from Defaults)
static const int g_tabPage[N_TABS] = {PAGE_BREW, PAGE_CONTROLS, PAGE_DEFAULTS, PAGE_PROFILES};

// ------------------------------------------------------------- widgets -----
static lv_obj_t *g_pages[N_PAGES];
static lv_obj_t *g_tabs[N_TABS];
static bool      g_pageBuilt[N_PAGES] = {false, false, false, false, false};
static int       g_curPage = 0;

static lv_obj_t *g_dot, *g_lblConn, *g_banner, *g_bannerLbl;

// Brew page
static lv_obj_t *g_meter;           static lv_meter_indicator_t *g_needle;
static lv_obj_t *g_lblPress;
static lv_obj_t *g_arcW, *g_lblWeight, *g_lblWeightSub, *g_lblSrc;
static lv_obj_t *g_arcT, *g_arcTMark, *g_lblTemp, *g_lblTempSub;
static lv_obj_t *g_chart;
static lv_chart_series_t *g_serP, *g_serW, *g_serT, *g_serTemp, *g_serTempT;
static lv_obj_t *g_lblTimer, *g_lblPump;
static lv_obj_t *g_lblInfo[4];
static lv_obj_t *g_btnTare, *g_btnBrew, *g_btnSteam, *g_btnPause, *g_lblPause;
static bool      g_paused = false;

// Controls page
#define N_CTL 6
static lv_obj_t *g_ctlVal[N_CTL];
static lv_obj_t *g_ctlArc[N_CTL];
static lv_obj_t *g_lblMode, *g_btnBrew2, *g_btnSteam2;

// Config pages (Defaults + Tuning share one working copy and one Save)
enum { F_KP, F_KI, F_KD, F_OFFSET, F_WOFFSET, F_SETPOINT, F_STEAM, F_TWEIGHT, N_FIELDS };
static lv_obj_t *g_fVal[N_FIELDS];        // value label of each tile (NULL until its page is built)
static lv_obj_t *g_fArc[N_FIELDS];        // ring of each tile
static lv_obj_t *g_sw;                    // PID only switch (Tuning page)
static lv_obj_t *g_lblInfoBar[2];         // info line: [0] Defaults page, [1] Tuning page
static lv_obj_t *g_btnSave[2], *g_lblSave[2], *g_lblSaveState[2];
static MachineConfig g_tcfg;
static bool      g_tLoaded = false, g_tDirty = false;
static uint32_t  g_tVersion = 0;
static int       g_saveStage = 0;            // 0 idle, 1 waiting for confirm
static uint32_t  g_saveStageAt = 0;
static int       g_lastSaveStatus = 0;
static uint32_t  g_saveDoneAt = 0;

// Graph scroll setting (a screen setting, kept in the screen's own flash)
static int       g_graphSecs = GRAPH_SECS_DEFAULT;
static lv_obj_t *g_graphVal = NULL, *g_graphArc = NULL;
static bool      g_graphSavePending = false;
static uint32_t  g_graphSaveAt = 0;
static uint32_t  g_lastChartPush = 0;
static int graph_points() { return g_graphSecs * 1000 / CHART_SAMPLE_MS; }   // points that make up the window

// Animated (smoothed) display values
static float g_dispP = 0, g_dispT = 0, g_dispW = 0;
static uint32_t g_lastSeq = 0;
static int      g_lastActime = -1;
static uint32_t g_lastActChange = 0;
static bool g_wasShot = false;
#if ENABLE_IDLE_DIM
static bool     g_dimmed = false;
#endif

// Forward declarations for builders
static void build_brew_page(lv_obj_t *page);
static void build_controls_page(lv_obj_t *page);
static void build_defaults_page(lv_obj_t *page);
static void build_tuning_page(lv_obj_t *page);

// ------------------------------------------------------------- helpers -----
static void set_text(lv_obj_t *l, const char *s) {
  if (strcmp(lv_label_get_text(l), s) != 0) lv_label_set_text(l, s);
}

static void set_f(lv_obj_t *l, const char *fmt, float v) {
  char b[32];
  snprintf(b, sizeof(b), fmt, (double)v);
  set_text(l, b);
}

static void set_trim(lv_obj_t *l, float v) {
  char b[24];
  if (fabsf(v - roundf(v)) < 0.05f) snprintf(b, sizeof(b), "%.0f", (double)v);
  else                              snprintf(b, sizeof(b), "%.1f", (double)v);
  set_text(l, b);
}

static lv_obj_t *mk_label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t col) {
  lv_obj_t *l = lv_label_create(parent);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, col, 0);
  return l;
}

static lv_obj_t *mk_card(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *c = lv_obj_create(parent);
  lv_obj_set_pos(c, x, y);
  lv_obj_set_size(c, w, h);
  lv_obj_set_style_bg_color(c, C_CARD, 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(c, 18, 0);
  lv_obj_set_style_border_width(c, 1, 0);
  lv_obj_set_style_border_color(c, C_BORDER, 0);
  lv_obj_set_style_shadow_width(c, 10, 0);
  lv_obj_set_style_shadow_ofs_y(c, 2, 0);
  lv_obj_set_style_shadow_opa(c, LV_OPA_20, 0);
  lv_obj_set_style_shadow_color(c, lv_color_hex(0x7B8794), 0);
  lv_obj_set_style_pad_all(c, 0, 0);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  return c;
}

static lv_obj_t *mk_btn(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                        lv_color_t bg, lv_color_t fg, const lv_font_t *font,
                        lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, bg, 0);
  lv_obj_set_style_bg_color(b, lv_color_darken(bg, LV_OPA_20), LV_STATE_PRESSED);
  lv_obj_set_style_radius(b, 16, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, fg, 0);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_ALL, ud);
  return b;
}

static lv_obj_t *btn_label(lv_obj_t *btn) { return lv_obj_get_child(btn, 0); }

static lv_obj_t *mk_page() {
  lv_obj_t *p = lv_obj_create(lv_scr_act());
  lv_obj_set_pos(p, 0, BAR_H);
  lv_obj_set_size(p, SCR_W, PAGE_H);
  lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(p, 0, 0);
  lv_obj_set_style_radius(p, 0, 0);
  lv_obj_set_style_pad_all(p, 0, 0);
  lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
  return p;
}

static void style_ring(lv_obj_t *arc, lv_color_t ind, int width) {
  lv_arc_set_rotation(arc, 135);
  lv_arc_set_bg_angles(arc, 0, 270);
  lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_arc_color(arc, ind, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
}

static lv_obj_t *mk_dial(lv_obj_t *card, lv_color_t col, lv_obj_t **valOut) {
  lv_obj_t *arc = lv_arc_create(card);
  lv_obj_set_size(arc, 134, 134);
  lv_obj_align(arc, LV_ALIGN_TOP_MID, 0, 34);
  lv_arc_set_range(arc, 0, 1000);
  lv_arc_set_value(arc, 0);
  style_ring(arc, col, 13);
  lv_obj_t *v = mk_label(card, "--", FONT_XL, C_TEXT);
  lv_obj_align(v, LV_ALIGN_TOP_MID, 0, 34 + 67 - lv_font_get_line_height(FONT_XL) / 2);
  *valOut = v;
  return arc;
}

static void set_dial(lv_obj_t *arc, float v, float mn, float mx) {
  float f = (v - mn) / (mx - mn);
  if (f < 0.0f) f = 0.0f;
  if (f > 1.0f) f = 1.0f;
  lv_arc_set_value(arc, (int)(f * 1000.0f));
}

// ------------------------------------------------------- event handlers ----
struct AdjSpec { const char *var; int delta; };

static void adj_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT) {
    AdjSpec *s = (AdjSpec *)lv_event_get_user_data(e);
    net_send_adjust(s->var, s->delta);
  }
}

static void restore_tare_label(lv_timer_t *t) {
  lv_label_set_text(btn_label(g_btnTare), "TARE");
}

static void tare_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  net_send_command("tare");
  lv_label_set_text(btn_label(g_btnTare), "TARED");
  lv_timer_t *t = lv_timer_create(restore_tare_label, 900, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void brew_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) net_send_command("steamOff");
}
static void steam_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) net_send_command("steamOn");
}

static void pause_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  g_paused = !g_paused;
  net_send_command(g_paused ? "pumpPause" : "pumpResume");
  lv_label_set_text(g_lblPause, g_paused ? "RESUME PUMP" : "PAUSE PUMP");
  lv_obj_set_style_bg_color(g_btnPause, g_paused ? C_RED : C_BTN, 0);
  lv_obj_set_style_text_color(g_lblPause, g_paused ? C_WHITE : C_TEXT, 0);
}

static void show_page(int idx) {
  g_curPage = idx;

  // Lazy-load page contents on first view to conserve RAM
  if (!g_pageBuilt[idx]) {
    g_pageBuilt[idx] = true;
    if (idx == 0) build_brew_page(g_pages[0]);
    else if (idx == 1) build_controls_page(g_pages[1]);
    else if (idx == 2) build_defaults_page(g_pages[2]);
    else if (idx == 3) build_tuning_page(g_pages[3]);
    // PAGE_PROFILES: nothing on it yet
  }

  for (int i = 0; i < N_PAGES; i++) {
    if (i == idx) lv_obj_clear_flag(g_pages[i], LV_OBJ_FLAG_HIDDEN);
    else          lv_obj_add_flag(g_pages[i], LV_OBJ_FLAG_HIDDEN);
  }
  // the tab for this page is lit; Tuning lights Defaults, the page it is opened from
  const int tabPage = (idx == PAGE_TUNING) ? PAGE_DEFAULTS : idx;
  for (int i = 0; i < N_TABS; i++) {
    bool on = (g_tabPage[i] == tabPage);
    lv_obj_set_style_bg_color(g_tabs[i], on ? C_BLUE : C_BTN, 0);
    lv_obj_set_style_text_color(btn_label(g_tabs[i]), on ? C_WHITE : C_TEXT, 0);
  }
  if ((idx == 2 || idx == 3) && !g_tDirty) net_request_config_load();
}

static void tab_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    show_page((int)(intptr_t)lv_event_get_user_data(e));
}

static void meter_label_cb(lv_event_t *e) {
  lv_obj_draw_part_dsc_t *dsc = lv_event_get_draw_part_dsc(e);
  if (dsc->type == LV_METER_DRAW_PART_TICK && dsc->text) {
    lv_snprintf(dsc->text, 16, "%d", (int)(dsc->value / 10));
  }
}

// ------------------------------------------------------------ top bar ------
static void build_topbar() {
  lv_obj_t *bar = lv_obj_create(lv_scr_act());
  lv_obj_set_pos(bar, 0, 0);
  lv_obj_set_size(bar, SCR_W, BAR_H);
  lv_obj_set_style_bg_color(bar, C_CARD, 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_shadow_width(bar, 8, 0);
  lv_obj_set_style_shadow_opa(bar, LV_OPA_20, 0);
  lv_obj_set_style_pad_all(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lg = lv_img_create(bar);
  lv_img_set_src(lg, &logo);
  lv_obj_set_pos(lg, 14, 2);

  lv_obj_t *t = mk_label(bar, "Discreet Coffee", FONT_M, C_TEXT);
  lv_obj_set_pos(t, 84, 20);

  const char *names[N_TABS] = {"Brew", "Controls", "Defaults", "Profiles"};
  for (int i = 0; i < N_TABS; i++) {
    g_tabs[i] = mk_btn(bar, names[i], 280 + i * 142, 8, 134, 48, C_BTN, C_TEXT, FONT_M,
                       tab_cb, (void *)(intptr_t)g_tabPage[i]);
  }

  g_dot = lv_obj_create(bar);
  lv_obj_set_pos(g_dot, 862, 25);
  lv_obj_set_size(g_dot, 14, 14);
  lv_obj_set_style_radius(g_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(g_dot, C_RED, 0);
  lv_obj_set_style_border_width(g_dot, 0, 0);
  lv_obj_clear_flag(g_dot, LV_OBJ_FLAG_SCROLLABLE);

  g_lblConn = mk_label(bar, "Offline", FONT_S, C_DIM);
  lv_obj_set_pos(g_lblConn, 886, 22);
}

// ------------------------------------------------------------ brew page ----
static void build_brew_page(lv_obj_t *page) {
  lv_obj_t *c1 = mk_card(page, 10, 10, 330, 292);
  lv_obj_t *t1 = mk_label(c1, "PRESSURE", FONT_S, C_DIM);
  lv_obj_set_pos(t1, 16, 12);

  g_meter = lv_meter_create(c1);
  lv_obj_set_size(g_meter, 284, 284);
  lv_obj_set_pos(g_meter, 23, 4);
  lv_obj_set_style_bg_opa(g_meter, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_meter, 0, 0);
  lv_obj_set_style_text_font(g_meter, FONT_S, LV_PART_TICKS);
  lv_obj_set_style_text_color(g_meter, C_DIM, LV_PART_TICKS);

  lv_meter_scale_t *sc = lv_meter_add_scale(g_meter);
  lv_meter_set_scale_ticks(g_meter, sc, 61, 2, 9, C_GREY);
  lv_meter_set_scale_major_ticks(g_meter, sc, 5, 4, 16, C_DIM, 16);
  lv_meter_set_scale_range(g_meter, sc, 0, 120, 240, 150);

  lv_meter_indicator_t *z;
  z = lv_meter_add_scale_lines(g_meter, sc, C_GREY, C_GREY, false, 0);
  lv_meter_set_indicator_start_value(g_meter, z, 0);   lv_meter_set_indicator_end_value(g_meter, z, 30);
  z = lv_meter_add_scale_lines(g_meter, sc, C_BLUE, C_BLUE, false, 0);
  lv_meter_set_indicator_start_value(g_meter, z, 30);  lv_meter_set_indicator_end_value(g_meter, z, 70);
  z = lv_meter_add_scale_lines(g_meter, sc, C_GREEN, C_GREEN, false, 0);
  lv_meter_set_indicator_start_value(g_meter, z, 70);  lv_meter_set_indicator_end_value(g_meter, z, 100);
  z = lv_meter_add_scale_lines(g_meter, sc, C_RED, C_RED, false, 0);
  lv_meter_set_indicator_start_value(g_meter, z, 100); lv_meter_set_indicator_end_value(g_meter, z, 120);

  g_needle = lv_meter_add_needle_line(g_meter, sc, 5, C_TEXT, -24);
  lv_meter_set_indicator_value(g_meter, g_needle, 0);
  lv_obj_add_event_cb(g_meter, meter_label_cb, LV_EVENT_DRAW_PART_BEGIN, NULL);

  g_lblPress = mk_label(c1, "0.0", FONT_XL, C_TEXT);
  lv_obj_align(g_lblPress, LV_ALIGN_TOP_MID, 0, 196);
  lv_obj_t *bar = mk_label(c1, "bar", FONT_M, C_DIM);
  lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 252);

  lv_obj_t *c2 = mk_card(page, 350, 10, 324, 292);
  lv_obj_t *t2 = mk_label(c2, "BREW WEIGHT", FONT_S, C_DIM);
  lv_obj_set_pos(t2, 16, 12);
  g_lblSrc = mk_label(c2, "NO SCALE", FONT_S, C_DIM);
  lv_obj_align(g_lblSrc, LV_ALIGN_TOP_RIGHT, -16, 12);

  g_arcW = lv_arc_create(c2);
  lv_obj_set_size(g_arcW, 250, 250);
  lv_obj_align(g_arcW, LV_ALIGN_TOP_MID, 0, 28);
  lv_arc_set_range(g_arcW, 0, 1000);
  lv_arc_set_value(g_arcW, 0);
  style_ring(g_arcW, C_BLUE, 20);

  g_lblWeight = mk_label(c2, "--", FONT_XL, C_TEXT);
  lv_obj_align(g_lblWeight, LV_ALIGN_TOP_MID, 0, 108);
  g_lblWeightSub = mk_label(c2, "target --", FONT_M, C_DIM);
  lv_obj_align(g_lblWeightSub, LV_ALIGN_TOP_MID, 0, 174);

  lv_obj_t *c3 = mk_card(page, 684, 10, 330, 292);
  lv_obj_t *t3 = mk_label(c3, "TEMPERATURE", FONT_S, C_DIM);
  lv_obj_set_pos(t3, 16, 12);

  g_arcT = lv_arc_create(c3);
  lv_obj_set_size(g_arcT, 250, 250);
  lv_obj_align(g_arcT, LV_ALIGN_TOP_MID, 0, 28);
  lv_arc_set_range(g_arcT, 0, 1500);
  lv_arc_set_value(g_arcT, 0);
  style_ring(g_arcT, C_BLUE, 20);

  g_arcTMark = lv_arc_create(c3);
  lv_obj_set_size(g_arcTMark, 262, 262);
  lv_obj_align(g_arcTMark, LV_ALIGN_TOP_MID, 0, 22);
  lv_arc_set_rotation(g_arcTMark, 135);
  lv_arc_set_bg_angles(g_arcTMark, 180, 184);
  lv_obj_remove_style(g_arcTMark, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(g_arcTMark, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(g_arcTMark, 26, LV_PART_MAIN);
  lv_obj_set_style_arc_color(g_arcTMark, C_TEXT, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(g_arcTMark, LV_OPA_TRANSP, LV_PART_INDICATOR);

  g_lblTemp = mk_label(c3, "--", FONT_XL, C_TEXT);
  lv_obj_align(g_lblTemp, LV_ALIGN_TOP_MID, 0, 108);
  g_lblTempSub = mk_label(c3, "target --", FONT_M, C_DIM);
  lv_obj_align(g_lblTempSub, LV_ALIGN_TOP_MID, 0, 174);
  
  lv_obj_t *c4 = mk_card(page, 10, 312, 500, 214);
  lv_obj_t *t4 = mk_label(c4, "LIVE SHOT  (light = target)", FONT_S, C_DIM);
  lv_obj_set_pos(t4, 16, 10);
  lv_obj_t *lg1 = mk_label(c4, "Pressure", FONT_S, C_BLUE);
  lv_obj_align(lg1, LV_ALIGN_TOP_RIGHT, -150, 10);
  lv_obj_t *lg2 = mk_label(c4, "Weight", FONT_S, C_GREEN);
  lv_obj_align(lg2, LV_ALIGN_TOP_RIGHT, -80, 10);
  lv_obj_t *lg3 = mk_label(c4, "Temp", FONT_S, C_TEMPLINE);
  lv_obj_align(lg3, LV_ALIGN_TOP_RIGHT, -20, 10);

  g_chart = lv_chart_create(c4);
  lv_obj_set_size(g_chart, 470, 162);
  lv_obj_set_pos(g_chart, 14, 38);
  lv_chart_set_type(g_chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(g_chart, graph_points());
  lv_chart_set_div_line_count(g_chart, 4, 6);
  lv_chart_set_range(g_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 120);
  lv_chart_set_range(g_chart, LV_CHART_AXIS_SECONDARY_Y, 0, 600);
  lv_obj_set_style_bg_opa(g_chart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_chart, 0, 0);
  lv_obj_set_style_pad_all(g_chart, 4, 0);
  lv_obj_set_style_line_color(g_chart, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_line_width(g_chart, 3, LV_PART_ITEMS);
  lv_obj_set_style_size(g_chart, 0, LV_PART_INDICATOR);
  g_serP = lv_chart_add_series(g_chart, C_BLUE, LV_CHART_AXIS_PRIMARY_Y);
  g_serW = lv_chart_add_series(g_chart, C_GREEN, LV_CHART_AXIS_SECONDARY_Y);
  g_serT = lv_chart_add_series(g_chart, C_LTGREEN, LV_CHART_AXIS_SECONDARY_Y);
  g_serTemp  = lv_chart_add_series(g_chart, C_TEMPLINE, LV_CHART_AXIS_PRIMARY_Y);
  g_serTempT = lv_chart_add_series(g_chart, C_TEMPTARGET, LV_CHART_AXIS_PRIMARY_Y);
  lv_chart_set_all_value(g_chart, g_serTemp, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serTempT, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serP, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serW, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serT, LV_CHART_POINT_NONE);

  lv_obj_t *c5 = mk_card(page, 520, 312, 210, 214);
  lv_obj_t *t5 = mk_label(c5, "SHOT TIMER", FONT_S, C_DIM);
  lv_obj_set_pos(t5, 16, 10);
  g_lblTimer = mk_label(c5, "0:00", FONT_XL, C_TEXT);
  lv_obj_align(g_lblTimer, LV_ALIGN_TOP_MID, 0, 32);
  g_lblPump = mk_label(c5, "Pump 0", FONT_S, C_DIM);
  lv_obj_align(g_lblPump, LV_ALIGN_TOP_MID, 0, 92);
  for (int i = 0; i < 4; i++) {
    g_lblInfo[i] = mk_label(c5, "-", FONT_S, C_TEXT);
    lv_obj_set_pos(g_lblInfo[i], 16, 120 + i * 21);
  }

  lv_obj_t *c6 = mk_card(page, 740, 312, 274, 214);
  g_btnTare = mk_btn(c6, "TARE", 12, 12, 250, 66, C_BLUE, C_WHITE, FONT_L, tare_cb, NULL);
  g_btnBrew = mk_btn(c6, "BREW", 12, 88, 121, 52, C_GREEN, C_WHITE, FONT_M, brew_cb, NULL);
  g_btnSteam = mk_btn(c6, "STEAM", 141, 88, 121, 52, C_BTN, C_TEXT, FONT_M, steam_cb, NULL);
  g_btnPause = mk_btn(c6, "PAUSE PUMP", 12, 150, 250, 52, C_BTN, C_TEXT, FONT_M, pause_cb, NULL);
  g_lblPause = btn_label(g_btnPause);
}

// ------------------------------------------------------- controls page -----
static AdjSpec g_adj[N_CTL][2];
static const float g_ctlMin[N_CTL] = {80, 3, 0, 1, 0, 0};
static const float g_ctlMax[N_CTL] = {100, 13, 20, 9, 20, 60};

static void build_controls_page(lv_obj_t *page) {
  struct Tile { const char *title; const char *var; };
  static const Tile tiles[N_CTL] = {
    {"BREW TEMP " DEG "C",     "brewTempC"},
    {"PRESSURE  bar",          "extractionPressureBar"},
    {"PRE-INFUSION  sec",      "preinfusionS"},
    {"PRE-INF PRESSURE  bar",  "preinfusionPressureBar"},
    {"BLOOM  sec",             "bloomS"},
    {"BREW WEIGHT  g",         "targetWeightG"},
  };
  const lv_color_t cols[N_CTL] = {C_RED, C_BLUE, C_GREEN, C_TEAL, C_GREEN, C_BLUE};

  for (int i = 0; i <= N_CTL; i++) {           // the setting tiles, then the Mode tile; the last slot is empty
    int col = i % 4, row = i / 4;
    int x = 8 + col * 253, y = 8 + row * 252;
    lv_obj_t *c = mk_card(page, x, y, 242, 244);

    if (i < N_CTL) {
      lv_obj_t *t = mk_label(c, tiles[i].title, FONT_S, C_DIM);
      lv_obj_set_pos(t, 16, 12);
      g_ctlArc[i] = mk_dial(c, cols[i], &g_ctlVal[i]);

      g_adj[i][0] = {tiles[i].var, -1};
      g_adj[i][1] = {tiles[i].var, +1};
      mk_btn(c, LV_SYMBOL_MINUS, 14, 176, 100, 58, C_BTN, C_TEXT, FONT_L, adj_cb, &g_adj[i][0]);
      mk_btn(c, LV_SYMBOL_PLUS, 128, 176, 100, 58, C_BLUE, C_WHITE, FONT_L, adj_cb, &g_adj[i][1]);
    } else {
      lv_obj_t *t = mk_label(c, "MODE", FONT_S, C_DIM);
      lv_obj_set_pos(t, 16, 12);
      g_lblMode = mk_label(c, "BREW", FONT_XL, C_GREEN);
      lv_obj_align(g_lblMode, LV_ALIGN_TOP_MID, 0, 70);
      lv_obj_t *u = mk_label(c, "machine mode", FONT_M, C_DIM);
      lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 130);
      g_btnBrew2 = mk_btn(c, "BREW", 14, 176, 100, 58, C_GREEN, C_WHITE, FONT_M, brew_cb, NULL);
      g_btnSteam2 = mk_btn(c, "STEAM", 128, 176, 100, 58, C_BTN, C_TEXT, FONT_M, steam_cb, NULL);
    }
  }
}

// ------------------------------------------------------ graph time setting ----
static int load_graph_secs() {
  int v = GRAPH_SECS_DEFAULT;
#ifdef ARDUINO
  Preferences p;
  if (p.begin("discreet", true)) { v = p.getInt("graphSecs", GRAPH_SECS_DEFAULT); p.end(); }
#endif
  if (v < GRAPH_SECS_MIN) v = GRAPH_SECS_MIN;
  if (v > GRAPH_SECS_MAX) v = GRAPH_SECS_MAX;
  return v;
}

static void save_graph_secs(int v) {
#ifdef ARDUINO
  Preferences p;
  if (p.begin("discreet", false)) { p.putInt("graphSecs", v); p.end(); }
#else
  (void)v;
#endif
}

static void graph_refresh_label() {
  if (!g_graphVal) return;
  set_f(g_graphVal, "%.0f", (float)g_graphSecs);
  set_dial(g_graphArc, (float)g_graphSecs, GRAPH_SECS_MIN, GRAPH_SECS_MAX);
}

static void graph_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  int dir = (int)(intptr_t)lv_event_get_user_data(e);
  int v = g_graphSecs + dir * GRAPH_SECS_STEP;
  if (v < GRAPH_SECS_MIN) v = GRAPH_SECS_MIN;
  if (v > GRAPH_SECS_MAX) v = GRAPH_SECS_MAX;
  if (v == g_graphSecs) return;
  g_graphSecs = v;
  if (g_chart) lv_chart_set_point_count(g_chart, graph_points());
  graph_refresh_label();
  g_graphSavePending = true;                    // written to flash 1.5 s after the last press
  g_graphSaveAt = lv_tick_get();
}

// Tile on the Tuning page: how many seconds of history the graph shows (bigger = slower scroll)
static void mk_graph_tile(lv_obj_t *page, int slot);

// ------------------------------------------ Defaults + Tuning pages ------
// Eight saved settings, edited on two pages. Save writes all eight at once.
struct FieldInfo {
  const char *title;
  float step, mn, mx;          // edit step and limits
  int   decimals;
  float ringMin, ringMax;      // value shown as empty / full on the dial ring
};
static const FieldInfo g_fi[N_FIELDS] = {
  {"PID Kp  proportional",  1.0f,   0.0f, 500.0f, 0,   0.0f, 200.0f},
  {"PID Ki  integral",      0.1f,   0.0f,  50.0f, 1,   0.0f,  10.0f},
  {"PID Kd  derivative",    1.0f,   0.0f, 500.0f, 0,   0.0f, 100.0f},
  {"TEMP OFFSET " DEG "C",  1.0f, -30.0f,  50.0f, 0, -10.0f,  30.0f},
  {"WEIGHT OFFSET  g",      1.0f,   0.0f,  20.0f, 0,   0.0f,  20.0f},
  {"BREW TEMP " DEG "C",    1.0f,  70.0f,  96.0f, 0,  80.0f, 100.0f},
  {"STEAM TEMP " DEG "C",   1.0f, 100.0f, 170.0f, 0, 100.0f, 170.0f},
  {"BREW WEIGHT  g",        1.0f,   0.0f, 100.0f, 0,   0.0f,  60.0f},
};

struct FieldSpec { int idx; int dir; };
static FieldSpec g_fspec[N_FIELDS][2];

static float *field_ptr(int idx) {
  switch (idx) {
    case F_KP:       return &g_tcfg.Kp;
    case F_KI:       return &g_tcfg.Ki;
    case F_KD:       return &g_tcfg.Kd;
    case F_OFFSET:   return &g_tcfg.offset;
    case F_WOFFSET:  return &g_tcfg.weightOffset;
    case F_SETPOINT: return &g_tcfg.setpoint;
    case F_STEAM:    return &g_tcfg.steamSetpoint;
    default:         return &g_tcfg.targetWeight;
  }
}

// Save button text/colour on both pages
static void set_save_ui(const char *txt, lv_color_t col) {
  for (int i = 0; i < 2; i++) {
    if (!g_btnSave[i]) continue;
    lv_label_set_text(g_lblSave[i], txt);
    lv_obj_set_style_bg_color(g_btnSave[i], col, 0);
  }
}

static void set_save_state(const char *txt) {
  for (int i = 0; i < 2; i++) if (g_lblSaveState[i]) set_text(g_lblSaveState[i], txt);
}

static void config_refresh_labels() {
  for (int i = 0; i < N_FIELDS; i++) {
    if (!g_fVal[i]) continue;                    // that page isn't built yet
    if (!g_tLoaded) {
      set_text(g_fVal[i], "--");
      lv_arc_set_value(g_fArc[i], 0);
      continue;
    }
    char fmt[8];
    snprintf(fmt, sizeof(fmt), "%%.%df", g_fi[i].decimals);
    set_f(g_fVal[i], fmt, *field_ptr(i));
    set_dial(g_fArc[i], *field_ptr(i), g_fi[i].ringMin, g_fi[i].ringMax);
  }
  if (g_sw && g_tLoaded) {
    if (g_tcfg.PIDonly) lv_obj_add_state(g_sw, LV_STATE_CHECKED);
    else                lv_obj_clear_state(g_sw, LV_STATE_CHECKED);
  }
}

static void field_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  if (!g_tLoaded) return;
  FieldSpec *s = (FieldSpec *)lv_event_get_user_data(e);
  const FieldInfo &fi = g_fi[s->idx];
  float *f = field_ptr(s->idx);
  float v = *f + (float)s->dir * fi.step;
  if (v < fi.mn) v = fi.mn;
  if (v > fi.mx) v = fi.mx;
  *f = roundf(v * 10.0f) / 10.0f;
  g_tDirty = true;
  g_saveStage = 0;
  set_save_ui("SAVE", C_GREEN);
  config_refresh_labels();
}

static void sw_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED || !g_tLoaded) return;
  g_tcfg.PIDonly = lv_obj_has_state(g_sw, LV_STATE_CHECKED);
  g_tDirty = true;
  g_saveStage = 0;
  set_save_ui("SAVE", C_GREEN);
}

static void save_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || !g_tLoaded) return;
  if (net_save_status() == 1) return;
  if (g_saveStage == 0) {                       // first tap: ask to confirm
    g_saveStage = 1;
    g_saveStageAt = lv_tick_get();
    set_save_ui("TAP AGAIN TO CONFIRM", C_RED);
  } else {                                      // second tap: save everything
    g_saveStage = 0;
    net_save_config(g_tcfg);
    set_save_ui("SAVING...", C_AMBER);
  }
}

static void revert_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  g_tDirty = false;
  g_tLoaded = false;
  g_tVersion = 0;
  g_saveStage = 0;
  set_save_ui("SAVE", C_GREEN);
  set_save_state("");
  config_refresh_labels();
  net_request_config_load();
}

// grid slot 0..7 -> position (4 columns x 2 rows, same grid as the Controls page)
static void slot_pos(int slot, int *x, int *y) {
  *x = 8 + (slot % 4) * 253;
  *y = 8 + (slot / 4) * 252;
}

static void mk_field_tile(lv_obj_t *page, int f, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, g_fi[f].title, FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  const lv_color_t cols[N_FIELDS] = {C_RED, C_BLUE, C_GREEN, C_TEAL, C_AMBER, C_RED, C_RED, C_BLUE};
  g_fArc[f] = mk_dial(c, cols[f], &g_fVal[f]);
  g_fspec[f][0] = {f, -1};
  g_fspec[f][1] = {f, +1};
  mk_btn(c, LV_SYMBOL_MINUS, 14, 172, 100, 54, C_BTN, C_TEXT, FONT_L, field_cb, &g_fspec[f][0]);
  mk_btn(c, LV_SYMBOL_PLUS, 128, 172, 100, 54, C_BLUE, C_WHITE, FONT_L, field_cb, &g_fspec[f][1]);
}

// "Save etc." tile: Save, Revert and a status line. which: 0 = Defaults page, 1 = Tuning page
static void mk_save_card(lv_obj_t *page, int slot, int which) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *cv = mk_card(page, x, y, 242, 236);
  lv_obj_t *tv = mk_label(cv, "MACHINE CONFIG", FONT_S, C_DIM);
  lv_obj_set_pos(tv, 16, 12);
  g_btnSave[which] = mk_btn(cv, "SAVE", 14, 44, 214, 80, C_GREEN, C_WHITE, FONT_M, save_cb, NULL);
  g_lblSave[which] = btn_label(g_btnSave[which]);
  mk_btn(cv, "REVERT", 14, 136, 214, 56, C_BTN, C_TEXT, FONT_M, revert_cb, NULL);
  g_lblSaveState[which] = mk_label(cv, "", FONT_S, C_DIM);
  lv_obj_align(g_lblSaveState[which], LV_ALIGN_TOP_MID, 0, 204);

  g_lblInfoBar[which] = mk_label(page, "", FONT_S, C_DIM);
  lv_obj_set_pos(g_lblInfoBar[which], 16, 510);
}

static void mk_graph_tile(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "GRAPH TIME  sec", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  g_graphArc = mk_dial(c, C_TEAL, &g_graphVal);
  mk_btn(c, LV_SYMBOL_MINUS, 14, 172, 100, 54, C_BTN, C_TEXT, FONT_L, graph_cb, (void *)(intptr_t)-1);
  mk_btn(c, LV_SYMBOL_PLUS, 128, 172, 100, 54, C_BLUE, C_WHITE, FONT_L, graph_cb, (void *)(intptr_t)1);
  graph_refresh_label();
}

static void open_tuning_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_page(PAGE_TUNING);
}

// "Tuning" tile on the Defaults page: the way into the Tuning page (it has no tab)
static void mk_tuning_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "TUNING", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *u = mk_label(c, "PID, offsets,\ngraph time", FONT_M, C_DIM);
  lv_obj_set_style_text_align(u, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 56);
  mk_btn(c, "OPEN TUNING", 14, 136, 214, 80, C_BLUE, C_WHITE, FONT_M, open_tuning_cb, NULL);
}

// DEFAULTS:  Brew Temp - Steam Temp - Brew Weight - Tuning
//            (blank)   - (blank)    - (blank)      - Save
static void build_defaults_page(lv_obj_t *page) {
  mk_field_tile(page, F_SETPOINT, 0);
  mk_field_tile(page, F_STEAM, 1);
  mk_field_tile(page, F_TWEIGHT, 2);
  mk_tuning_card(page, 3);
  mk_save_card(page, 7, 0);
  config_refresh_labels();
}

// TUNING:    PID Kp      - PID Ki         - PID Kd - PID only
//            Temp Offset - Weight Offset  - Graph Time - Save
static void build_tuning_page(lv_obj_t *page) {
  mk_field_tile(page, F_KP, 0);
  mk_field_tile(page, F_KI, 1);
  mk_field_tile(page, F_KD, 2);

  // PID-only switch tile (slot 3)
  int x, y;
  slot_pos(3, &x, &y);
  lv_obj_t *cs = mk_card(page, x, y, 242, 236);
  lv_obj_t *ts = mk_label(cs, "PID ONLY", FONT_S, C_DIM);
  lv_obj_set_pos(ts, 16, 12);
  lv_obj_t *us = mk_label(cs, "PIDonly setting", FONT_M, C_DIM);
  lv_obj_align(us, LV_ALIGN_TOP_MID, 0, 80);
  g_sw = lv_switch_create(cs);
  lv_obj_set_size(g_sw, 110, 56);
  lv_obj_align(g_sw, LV_ALIGN_TOP_MID, 0, 150);
  lv_obj_set_style_bg_color(g_sw, C_GREY, LV_PART_MAIN);
  lv_obj_set_style_bg_color(g_sw, C_BLUE, (lv_style_selector_t)(LV_PART_INDICATOR | LV_STATE_CHECKED));
  lv_obj_add_event_cb(g_sw, sw_cb, LV_EVENT_VALUE_CHANGED, NULL);

  mk_field_tile(page, F_OFFSET, 4);
  mk_field_tile(page, F_WOFFSET, 5);
  mk_graph_tile(page, 6);
  mk_save_card(page, 7, 1);
  config_refresh_labels();
}

// ------------------------------------------------------------ updating -----

static void clear_chart() {
  lv_chart_set_all_value(g_chart, g_serP, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serW, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serT, LV_CHART_POINT_NONE);
  lv_chart_refresh(g_chart);
}

// temperature (deg C) -> chart height (0..120 on the primary axis), clamped
static lv_coord_t temp_to_chart(float t) {
  float v = (t - TEMP_CHART_MIN) / (TEMP_CHART_MAX - TEMP_CHART_MIN) * 120.0f;
  if (v < 0.0f) v = 0.0f;
  if (v > 120.0f) v = 120.0f;
  return (lv_coord_t)v;
}

static void push_chart(const MachineData &d, bool shot) {
  if (shot) {
    float wmax = 60.0f;
    float need = d.targetweight * 1.4f;
    if (need > wmax) wmax = ceilf(need / 10.0f) * 10.0f;
    lv_chart_set_range(g_chart, LV_CHART_AXIS_SECONDARY_Y, 0, (lv_coord_t)(wmax * 10));

    lv_chart_set_next_value(g_chart, g_serP, (lv_coord_t)(d.pressure * 10.0f));
    if (d.scaleOn) {
      lv_chart_set_next_value(g_chart, g_serW, (lv_coord_t)(d.weight * 10.0f));
      lv_chart_set_next_value(g_chart, g_serT, (lv_coord_t)(d.targetweight * 10.0f));
    } else {
      lv_chart_set_next_value(g_chart, g_serW, LV_CHART_POINT_NONE);
      lv_chart_set_next_value(g_chart, g_serT, LV_CHART_POINT_NONE);
    }
  }

  // temperature always scrolls
  lv_chart_set_next_value(g_chart, g_serTemp, temp_to_chart(d.temp));
  lv_chart_set_next_value(g_chart, g_serTempT, temp_to_chart((float)d.setpoint));
  lv_chart_refresh(g_chart);
}

static void update_brew(const MachineData &d, bool shotActive) {
  g_dispP += (d.pressure - g_dispP) * 0.35f;
  g_dispT += (d.temp - g_dispT) * 0.25f;
  g_dispW += (d.weight - g_dispW) * 0.35f;

  lv_meter_set_indicator_value(g_meter, g_needle, (int32_t)(g_dispP * 10.0f));
  set_f(g_lblPress, "%.1f", d.pressure);

  if (d.scaleOn) {
    set_f(g_lblWeight, "%.1f g", d.weight);
    float tgt = d.targetweight > 1.0f ? d.targetweight : 1.0f;
    int pm = (int)(g_dispW / tgt * 1000.0f);
    if (pm < 0) pm = 0;
    if (pm > 1000) pm = 1000;
    lv_arc_set_value(g_arcW, pm);
    bool done = (d.weight >= d.targetweight - d.weightoffset) && d.targetweight > 0;
    lv_obj_set_style_arc_color(g_arcW, done ? C_GREEN : C_BLUE, LV_PART_INDICATOR);
    char b[40];
    snprintf(b, sizeof(b), "target %.0f g", (double)d.targetweight);
    set_text(g_lblWeightSub, b);
    const char *src = (d.weightSource == 1) ? "BLE SCALE" : (d.weightSource == 2) ? "LOAD CELL" : "SCALE";
    set_text(g_lblSrc, src);
    lv_obj_set_style_text_color(g_lblSrc, C_GREEN, 0);
  } else {
    set_text(g_lblWeight, "--");
    lv_arc_set_value(g_arcW, 0);
    char b[40];
    snprintf(b, sizeof(b), "target %.0f g", (double)d.targetweight);
    set_text(g_lblWeightSub, b);
    set_text(g_lblSrc, "NO SCALE");
    lv_obj_set_style_text_color(g_lblSrc, C_DIM, 0);
  }

  {
    char b[32];
    snprintf(b, sizeof(b), "%.1f" DEG "C", (double)d.temp);
    set_text(g_lblTemp, b);
    snprintf(b, sizeof(b), "target %d" DEG "C", d.setpoint);
    set_text(g_lblTempSub, b);

    int v = (int)(g_dispT * 10.0f);
    if (v < 0) v = 0;
    if (v > 1500) v = 1500;
    lv_arc_set_value(g_arcT, v);

    float diff = d.temp - (float)d.setpoint;
    lv_color_t col = (fabsf(diff) <= 2.0f) ? C_GREEN : (diff < 0 ? C_BLUE : C_RED);
    lv_obj_set_style_arc_color(g_arcT, col, LV_PART_INDICATOR);

    int rel = (int)(270.0f * (float)d.setpoint / 150.0f);
    if (rel < 2) rel = 2;
    if (rel > 268) rel = 268;
    lv_arc_set_bg_angles(g_arcTMark, rel - 2, rel + 2);
  }

  {
    char b[32];
    snprintf(b, sizeof(b), "%d:%02d", d.actime / 60, d.actime % 60);
    set_text(g_lblTimer, b);
    lv_obj_set_style_text_color(g_lblTimer, shotActive ? C_BLUE : C_TEXT, 0);
    snprintf(b, sizeof(b), "Pump power %d", d.pumppower);
    set_text(g_lblPump, b);

    snprintf(b, sizeof(b), "Pre-inf  %ds @ %.0f bar", d.preinftime, (double)d.prepressure);
    set_text(g_lblInfo[0], b);
    snprintf(b, sizeof(b), "Bloom    %d s", d.bloomtime);
    set_text(g_lblInfo[1], b);
    snprintf(b, sizeof(b), "Pressure %d bar", d.pressuresetpoint);
    set_text(g_lblInfo[2], b);
    snprintf(b, sizeof(b), "Profile ", "Pre-Inf");
    set_text(g_lblInfo[3], b);
  }

  lv_obj_set_style_bg_color(g_btnBrew, d.steaming ? C_BTN : C_GREEN, 0);
  lv_obj_set_style_text_color(btn_label(g_btnBrew), d.steaming ? C_TEXT : C_WHITE, 0);
  lv_obj_set_style_bg_color(g_btnSteam, d.steaming ? C_RED : C_BTN, 0);
  lv_obj_set_style_text_color(btn_label(g_btnSteam), d.steaming ? C_WHITE : C_TEXT, 0);
}

static void update_controls(const MachineData &d) {
  const float v[N_CTL] = {(float)d.setpoint, (float)d.pressuresetpoint, (float)d.preinftime,
                          d.prepressure, (float)d.bloomtime, d.targetweight};
  for (int i = 0; i < N_CTL; i++) {
    set_trim(g_ctlVal[i], v[i]);
    set_dial(g_ctlArc[i], v[i], g_ctlMin[i], g_ctlMax[i]);
  }

  set_text(g_lblMode, d.steaming ? "STEAM" : "BREW");
  lv_obj_set_style_text_color(g_lblMode, d.steaming ? C_RED : C_GREEN, 0);
  lv_obj_set_style_bg_color(g_btnBrew2, d.steaming ? C_BTN : C_GREEN, 0);
  lv_obj_set_style_text_color(btn_label(g_btnBrew2), d.steaming ? C_TEXT : C_WHITE, 0);
  lv_obj_set_style_bg_color(g_btnSteam2, d.steaming ? C_RED : C_BTN, 0);
  lv_obj_set_style_text_color(btn_label(g_btnSteam2), d.steaming ? C_WHITE : C_TEXT, 0);
}

static void update_tuning() {
  uint32_t now = lv_tick_get();

  // pick up (re)loaded config unless the user is mid-edit
  MachineConfig c;
  if (net_get_config(c) && c.version != g_tVersion && !g_tDirty) {
    g_tcfg = c;
    g_tVersion = c.version;
    g_tLoaded = true;
    config_refresh_labels();
  }

  // confirm-tap timeout
  if (g_saveStage == 1 && lv_tick_elaps(g_saveStageAt) > 3000) {
    g_saveStage = 0;
    set_save_ui("SAVE", C_GREEN);
  }

  // save result
  int st = net_save_status();
  if (st != g_lastSaveStatus) {
    g_lastSaveStatus = st;
    if (st == 2) {
      g_tDirty = false;
      g_tVersion = 0;                           // take the machine's copy again
      set_save_ui("SAVED", C_GREEN);
      set_save_state("Saved to machine");
      g_saveDoneAt = now;
    } else if (st == 3) {
      set_save_ui("FAILED", C_RED);
      set_save_state("Could not save - try again");
      g_saveDoneAt = now;
    }
  }
  if ((st == 2 || st == 3) && lv_tick_elaps(g_saveDoneAt) > 2500) {
    net_clear_save_status();
    g_lastSaveStatus = 0;
    set_save_ui("SAVE", C_GREEN);
    set_save_state("");
  }

  // info line on whichever config page is showing (page 2 = Defaults, 3 = Tuning)
  if (g_curPage == 2 || g_curPage == 3) {
    lv_obj_t *bar = g_lblInfoBar[g_curPage - 2];
    if (bar) {
      char b[120];
      if (!g_tLoaded)      snprintf(b, sizeof(b), "Loading configuration from the machine...");
      else if (g_tDirty)   snprintf(b, sizeof(b), "Unsaved changes - press SAVE to write them to the machine.");
      else                 net_info(b, sizeof(b));
      set_text(bar, b);
    }
  }
}

// ------------------------------------------------------------- alerts -----
//  The machine's errors, heads-ups and good news (/api/alerts), plus the
//  screen's own "no Wi-Fi" and "machine not found":
//    - an error pops up in the middle with an OK button; afterwards the banner
//      under the top bar stays red while it is still active
//    - a heads-up or good news shows at the top (under the top bar) for 3 seconds
//  OK only dismisses it on this screen. Same rules as the web page (alerts.js).
#define ALERT_MESSAGE_MS       3000
#define ALERT_FRESH_S          10      // on start-up, older heads-ups and good news are skipped
#define SCREEN_ALERT_AFTER_MS  5000    // the screen's own problems pop up only if they last this long
#define ALERT_REMEMBER         30
#define KEY_NO_WIFI            0xFFFFFF01u
#define KEY_NO_MACHINE         0xFFFFFF02u

struct PopupItem { uint32_t key; char code[16]; char title[48]; char advice[224]; bool latched; };
static PopupItem g_popQ[6];
static int       g_popN = 0;
static AlertInfo g_msgQ[6];
static int       g_msgN = 0;
static bool      g_msgShowing = false;
static uint32_t  g_msgShownAt = 0;
static uint32_t  g_dismissed[ALERT_REMEMBER];
static int       g_dismissedN = 0, g_dismissedNext = 0;
static uint32_t  g_alertSeenId = 0, g_alertSeq = 0;
static bool      g_alertFirst = true;
static MachineAlerts g_al;
static uint32_t  g_offlineSince = 0;
static bool      g_screenAlertQueued = false;
static lv_obj_t *g_popOv, *g_popCode, *g_popTitle, *g_popAdvice, *g_popNote;
static lv_obj_t *g_msgBox, *g_msgLbl;

static bool alert_dismissed(uint32_t key) {
  for (int i = 0; i < g_dismissedN; i++) if (g_dismissed[i] == key) return true;
  return false;
}
static void alert_remember(uint32_t key) {
  g_dismissed[g_dismissedNext] = key;
  g_dismissedNext = (g_dismissedNext + 1) % ALERT_REMEMBER;
  if (g_dismissedN < ALERT_REMEMBER) g_dismissedN++;
}
static void alert_forget(uint32_t key) {
  for (int i = 0; i < g_dismissedN; i++) if (g_dismissed[i] == key) g_dismissed[i] = 0;
}

static void popup_show_next() {
  if (g_popN == 0) { lv_obj_add_flag(g_popOv, LV_OBJ_FLAG_HIDDEN); return; }
  const PopupItem &p = g_popQ[0];
  set_text(g_popCode, p.code);
  set_text(g_popTitle, p.title);
  set_text(g_popAdvice, p.advice);
  set_text(g_popNote, p.latched ? "Locked until the machine is switched off and on." : "");
  lv_obj_clear_flag(g_popOv, LV_OBJ_FLAG_HIDDEN);
}

static void popup_remove(int i) {
  for (int j = i; j < g_popN - 1; j++) g_popQ[j] = g_popQ[j + 1];
  g_popN--;
}

static void popup_queue(uint32_t key, const char *code, const char *title, const char *advice, bool latched) {
  if (alert_dismissed(key)) return;
  for (int i = 0; i < g_popN; i++) if (g_popQ[i].key == key) return;
  if (g_popN >= (int)(sizeof(g_popQ) / sizeof(g_popQ[0]))) return;
  PopupItem &p = g_popQ[g_popN++];
  p.key = key;
  snprintf(p.code, sizeof(p.code), "%s", code);
  snprintf(p.title, sizeof(p.title), "%s", title);
  snprintf(p.advice, sizeof(p.advice), "%s", advice);
  p.latched = latched;
  if (g_popN == 1) popup_show_next();
}

static void popup_ok_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_popN == 0) return;
  alert_remember(g_popQ[0].key);
  popup_remove(0);
  popup_show_next();
}

static void message_show_next() {
  if (g_msgN == 0) { g_msgShowing = false; lv_obj_add_flag(g_msgBox, LV_OBJ_FLAG_HIDDEN); return; }
  const AlertInfo m = g_msgQ[0];
  for (int j = 0; j < g_msgN - 1; j++) g_msgQ[j] = g_msgQ[j + 1];
  g_msgN--;
  char b[300];
  if (m.kind == ALERT_HEADS_UP) snprintf(b, sizeof(b), "%s  %s. %s", m.code, m.title, m.advice);
  else                          snprintf(b, sizeof(b), "%s", m.title);
  set_text(g_msgLbl, b);
  lv_obj_set_style_border_color(g_msgBox, m.kind == ALERT_HEADS_UP ? C_AMBER : C_GREEN, 0);
  // at the top, just under the top bar, or under the banner if that is showing
  const bool bannerShown = !lv_obj_has_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(g_msgBox, LV_ALIGN_TOP_MID, 0, BAR_H + (bannerShown ? 48 : 8));
  lv_obj_clear_flag(g_msgBox, LV_OBJ_FLAG_HIDDEN);
  g_msgShowing = true;
  g_msgShownAt = lv_tick_get();
}

static void message_queue(const AlertInfo &m) {
  if (g_msgN >= (int)(sizeof(g_msgQ) / sizeof(g_msgQ[0]))) return;
  g_msgQ[g_msgN++] = m;
  if (!g_msgShowing) message_show_next();
}

static void alerts_build() {
  g_popOv = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(g_popOv, 0, 0);
  lv_obj_set_size(g_popOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_popOv, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(g_popOv, LV_OPA_50, 0);
  lv_obj_set_style_border_width(g_popOv, 0, 0);
  lv_obj_set_style_radius(g_popOv, 0, 0);
  lv_obj_clear_flag(g_popOv, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *box = lv_obj_create(g_popOv);
  lv_obj_set_size(box, 640, 360);
  lv_obj_center(box);
  lv_obj_set_style_bg_color(box, C_CARD, 0);
  lv_obj_set_style_radius(box, 18, 0);
  lv_obj_set_style_border_width(box, 3, 0);
  lv_obj_set_style_border_color(box, C_RED, 0);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

  g_popCode = mk_label(box, "", FONT_S, C_RED);
  lv_obj_align(g_popCode, LV_ALIGN_TOP_MID, 0, 22);
  g_popTitle = mk_label(box, "", FONT_L, C_TEXT);
  lv_obj_align(g_popTitle, LV_ALIGN_TOP_MID, 0, 50);
  g_popAdvice = mk_label(box, "", FONT_M, C_TEXT);
  lv_label_set_long_mode(g_popAdvice, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_popAdvice, 560);
  lv_obj_set_style_text_align(g_popAdvice, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_popAdvice, LV_ALIGN_TOP_MID, 0, 106);
  g_popNote = mk_label(box, "", FONT_S, C_RED);
  lv_obj_align(g_popNote, LV_ALIGN_TOP_MID, 0, 214);
  mk_btn(box, "OK", 220, 262, 200, 66, C_RED, C_WHITE, FONT_L, popup_ok_cb, NULL);
  lv_obj_add_flag(g_popOv, LV_OBJ_FLAG_HIDDEN);

  g_msgBox = lv_obj_create(lv_layer_top());
  lv_obj_set_size(g_msgBox, 820, LV_SIZE_CONTENT);
  lv_obj_align(g_msgBox, LV_ALIGN_TOP_MID, 0, BAR_H + 8);
  lv_obj_set_style_bg_color(g_msgBox, C_CARD, 0);
  lv_obj_set_style_radius(g_msgBox, 16, 0);
  lv_obj_set_style_border_width(g_msgBox, 3, 0);
  lv_obj_set_style_border_color(g_msgBox, C_AMBER, 0);
  lv_obj_set_style_shadow_width(g_msgBox, 16, 0);
  lv_obj_set_style_shadow_opa(g_msgBox, LV_OPA_30, 0);
  lv_obj_set_style_pad_all(g_msgBox, 16, 0);
  lv_obj_clear_flag(g_msgBox, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(g_msgBox, LV_OBJ_FLAG_CLICKABLE);         // touches go through to the page
  g_msgLbl = mk_label(g_msgBox, "", FONT_M, C_TEXT);
  lv_label_set_long_mode(g_msgLbl, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_msgLbl, 780);
  lv_obj_set_style_text_align(g_msgLbl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(g_msgBox, LV_OBJ_FLAG_HIDDEN);
}

// The screen's own problems: pop up once if they last more than 5 seconds, and
// close by themselves when the connection is back.
static void alerts_screen_tick(bool online, int link) {
  if (online) {
    g_offlineSince = 0;
    if (g_screenAlertQueued) {
      for (int i = g_popN - 1; i >= 0; i--)
        if (g_popQ[i].key == KEY_NO_WIFI || g_popQ[i].key == KEY_NO_MACHINE) popup_remove(i);
      popup_show_next();
      alert_forget(KEY_NO_WIFI);
      alert_forget(KEY_NO_MACHINE);
      g_screenAlertQueued = false;
    }
    return;
  }
  if (g_offlineSince == 0) { g_offlineSince = lv_tick_get(); return; }
  if (g_screenAlertQueued || lv_tick_elaps(g_offlineSince) < SCREEN_ALERT_AFTER_MS) return;
  g_screenAlertQueued = true;
  if (link == NET_WIFI_DOWN)
    popup_queue(KEY_NO_WIFI, "SCREEN", "No Wi-Fi",
                "The screen can't connect to " WIFI_SSID ". Check the router, and the Wi-Fi name and "
                "password in screen_discreet_wifi_secrets.h.", false);
  else
    popup_queue(KEY_NO_MACHINE, "SCREEN", "Machine not found",
                "Wi-Fi is fine, but the screen can't reach the coffee machine (" MACHINE_HOST "). "
                "Check the machine is switched on.", false);
}

// The machine's alerts: new events since the last one shown, and every active error.
static void alerts_machine_tick() {
  if (!net_get_alerts(g_al, g_alertSeq)) return;
  g_alertSeq = g_al.seq;
  if (g_al.lastId < g_alertSeenId) {                     // the machine restarted: start afresh
    g_alertSeenId = 0;
    g_dismissedN = 0;
    g_dismissedNext = 0;
  }
  char code[16];
  for (int i = 0; i < g_al.activeCount; i++) {          // first: these also say if it is locked
    const AlertInfo &a = g_al.active[i];
    snprintf(code, sizeof(code), "ERROR %s", a.code);
    popup_queue(a.id, code, a.title, a.advice, a.latched);
  }
  for (int i = 0; i < g_al.eventCount; i++) {
    const AlertInfo &e = g_al.events[i];
    if (e.id <= g_alertSeenId) continue;
    if (g_alertFirst && e.agoS > ALERT_FRESH_S) continue;  // old news when the screen starts
    if (e.kind == ALERT_ERROR) {
      // an error that has already cleared (for example E1 ended by the brew switch) still pops up once
      snprintf(code, sizeof(code), "ERROR %s", e.code);
      popup_queue(e.id, code, e.title, e.advice, false);
    } else {
      message_queue(e);
    }
  }
  g_alertSeenId = g_al.lastId;
  g_alertFirst = false;
}

static void alerts_tick(bool online, int link) {
  alerts_screen_tick(online, link);
  if (online) alerts_machine_tick();
  if (g_msgShowing && lv_tick_elaps(g_msgShownAt) >= ALERT_MESSAGE_MS) message_show_next();
}

static void ui_tick(lv_timer_t *t) {
  MachineData d;
  bool online = net_get_data(d);
  int link = net_link_state();
  alerts_tick(online, link);

  // connection indicator and banner (red strip of the machine's active errors while online)
  if (online) {
    lv_obj_set_style_bg_color(g_dot, C_GREEN, 0);
    set_text(g_lblConn, "Online");
    if (g_al.activeCount > 0) {
      char b[200] = "";
      for (int i = 0; i < g_al.activeCount; i++) {
        size_t n = strlen(b);
        snprintf(b + n, sizeof(b) - n, "%s%s %s", i ? "    |    " : "", g_al.active[i].code, g_al.active[i].title);
      }
      lv_obj_set_style_bg_color(g_banner, C_RED, 0);
      lv_obj_set_style_text_color(g_bannerLbl, C_WHITE, 0);
      set_text(g_bannerLbl, b);
      lv_obj_clear_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
    }
  } else if (link == NET_WIFI_DOWN) {
    lv_obj_set_style_bg_color(g_dot, C_RED, 0);
    set_text(g_lblConn, "No Wi-Fi");
    lv_obj_set_style_bg_color(g_banner, C_RED, 0);
    lv_obj_set_style_text_color(g_bannerLbl, C_WHITE, 0);
    set_text(g_bannerLbl, "NO WI-FI  -  connecting to " WIFI_SSID " ...");
    lv_obj_clear_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_set_style_bg_color(g_dot, C_AMBER, 0);
    set_text(g_lblConn, "No machine");
    lv_obj_set_style_bg_color(g_banner, C_AMBER, 0);
    lv_obj_set_style_text_color(g_bannerLbl, lv_color_hex(0x1F2933), 0);
    set_text(g_bannerLbl, "WI-FI OK  -  can't reach the coffee machine (" MACHINE_HOST ")");
    lv_obj_clear_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
  }

  if (d.actime != g_lastActime) { g_lastActime = d.actime; g_lastActChange = lv_tick_get(); }
  bool shotActive = online && d.actime > 0 && lv_tick_elaps(g_lastActChange) < 2000;

  if (online) {
    update_brew(d, shotActive);
    if (g_pageBuilt[1]) update_controls(d);
    if (shotActive && !g_wasShot) clear_chart();      // new shot: empty pressure and weight lines
    if (lv_tick_elaps(g_lastChartPush) >= CHART_SAMPLE_MS) {   // fixed rate, so the setting is in real seconds
      g_lastChartPush = lv_tick_get();
      push_chart(d, shotActive);
    }
  }
  g_wasShot = shotActive;
  update_tuning();

  if (g_graphSavePending && lv_tick_elaps(g_graphSaveAt) > 1500) {
    g_graphSavePending = false;
    save_graph_secs(g_graphSecs);
  }

#if ENABLE_IDLE_DIM
  bool wantDim = (lv_disp_get_inactive_time(NULL) > IDLE_DIM_MS) && !shotActive;
  if (wantDim != g_dimmed) {
    g_dimmed = wantDim;
    IO_EXTENSION_Pwm_Output(g_dimmed ? DIM_LEVEL : FULL_LEVEL);
  }
#endif
}

// ---------------------------------------------------------------- init -----
void ui_init() {
  g_graphSecs = load_graph_secs();                // before the graph is created

  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, C_BG, 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < N_PAGES; i++) g_pages[i] = mk_page();
  
  // Build ONLY the brew page initially to save RAM and prevent white screen lockup
  g_pageBuilt[0] = true;
  build_brew_page(g_pages[0]);

  build_topbar();

  g_banner = lv_obj_create(scr);
  lv_obj_set_pos(g_banner, 0, BAR_H);
  lv_obj_set_size(g_banner, SCR_W, 40);
  lv_obj_set_style_bg_color(g_banner, C_RED, 0);
  lv_obj_set_style_bg_opa(g_banner, LV_OPA_90, 0);
  lv_obj_set_style_radius(g_banner, 0, 0);
  lv_obj_set_style_border_width(g_banner, 0, 0);
  lv_obj_clear_flag(g_banner, LV_OBJ_FLAG_SCROLLABLE);
  g_bannerLbl = mk_label(g_banner, "", FONT_M, C_WHITE);
  lv_obj_center(g_bannerLbl);

  alerts_build();

  g_lastActChange = lv_tick_get();
  show_page(0);
  lv_timer_create(ui_tick, 50, NULL);
}

// ---------------------------------------------------------------- OTA ------
static lv_obj_t *g_otaOv = NULL, *g_otaArc = NULL, *g_otaPct = NULL, *g_otaMsg = NULL;

void ui_ota_show(int pct, const char *msg) {
  if (!g_otaOv) {
    g_otaOv = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(g_otaOv, 0, 0);
    lv_obj_set_size(g_otaOv, SCR_W, SCR_H);
    lv_obj_set_style_bg_color(g_otaOv, C_BG, 0);
    lv_obj_set_style_bg_opa(g_otaOv, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_otaOv, 0, 0);
    lv_obj_set_style_radius(g_otaOv, 0, 0);
    lv_obj_clear_flag(g_otaOv, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = mk_label(g_otaOv, "FIRMWARE UPDATE", FONT_L, C_TEXT);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 40);

    g_otaArc = lv_arc_create(g_otaOv);
    lv_obj_set_size(g_otaArc, 260, 260);
    lv_obj_align(g_otaArc, LV_ALIGN_CENTER, 0, 10);
    lv_arc_set_range(g_otaArc, 0, 100);
    lv_arc_set_value(g_otaArc, 0);
    style_ring(g_otaArc, C_BLUE, 22);

    g_otaPct = mk_label(g_otaOv, "0%", FONT_XL, C_TEXT);
    lv_obj_align(g_otaPct, LV_ALIGN_CENTER, 0, 10);
    g_otaMsg = mk_label(g_otaOv, "", FONT_M, C_DIM);
    lv_obj_align(g_otaMsg, LV_ALIGN_BOTTOM_MID, 0, -40);
  }
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  lv_arc_set_value(g_otaArc, pct);
  char b[16];
  snprintf(b, sizeof(b), "%d%%", pct);
  lv_label_set_text(g_otaPct, b);
  lv_label_set_text(g_otaMsg, msg);
}

void ui_ota_hide() {
  if (g_otaOv) { lv_obj_del(g_otaOv); g_otaOv = NULL; }
}