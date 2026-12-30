// ============================================================================
//  Discreet Coffee - touchscreen UI (LVGL 8.4, 1024x600)
//
//  Pages:   BREW      live shot dashboard (pressure gauge, weight, temp, chart)
//           CONTROLS  big +/- tiles for the brew settings
//           SETTINGS  (Defaults, then Tuning until 2026-12-24; still "tuning" in this code) saved brew/steam temperature
//                     and brew weight, SAVE, scale calibration, the OPV check,
//                     brew by weight, and PID, dark mode and Wi-Fi
//           PID       PID and offsets (saved to the machine).
//                     No tab of its own: opened from SETTINGS
//           PROFILES  the machine's pressure profiles: the list, a graph of the
//                     chosen one, and Use / Edit / Copy / Delete
//           EDITOR    one profile's settings and steps. No tab: opened from PROFILES
//  The tabs along the top are Brew, Controls, Settings and Profiles.
//
//  All colours are in the block just below if you want to restyle it.
// ============================================================================
#include "screen_discreet_ui.h"
#include "screen_discreet_net.h"
#include "screen_discreet_config.h"
#include "screen_discreet_photos.h"
#include "lvgl.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

LV_IMG_DECLARE(logo);

// All the pages and cards together take about 190 KB of LVGL's own memory. As standard it has 128 KB, and when that
// runs out the screen freezes (found 2026-12-23: opening the profile editor was enough). So LVGL's settings file
// gives it 512 KB of the board's big memory (PSRAM).
#if LV_MEM_CUSTOM == 0 && LV_MEM_SIZE < (384U * 1024U)
#error "LVGL has too little memory for this screen: copy lvgl_settings/lv_conf.h from this repository next to the lvgl folder in your libraries (README.md)"
#endif

#if ENABLE_IDLE_DIM
#include "io_extension.h"
#endif

#ifdef ARDUINO
#include <Preferences.h>          // the screen's own saved settings (not the machine's)
#endif


// ------------------------------------------------------------- palette -----
// Light or dark: chosen with the Dark mode switch on the Settings page and kept
// by the screen (Preferences "darkMode"; UI_DARK until a choice is saved). It is
// read once at start-up, before anything is drawn, so a change restarts the screen.
// The same colours as the machine's web page (its app.css).
static bool g_dark = UI_DARK;
#define C_PICK(dark, light) lv_color_hex(g_dark ? (dark) : (light))
#define C_BG        C_PICK(0x0B0F14, 0xECEFF3)
#define C_CARD      C_PICK(0x151B22, 0xFFFFFF)
#define C_BORDER    C_PICK(0x232C36, 0xDADFE6)
#define C_TEXT      C_PICK(0xEAEFF4, 0x1F2933)
#define C_DIM       C_PICK(0x8795A3, 0x7B8794)
#define C_TRACK     C_PICK(0x27313C, 0xE3E7EC)
#define C_GREY      C_PICK(0x5B6773, 0xB8C0CA)
#define C_BTN       C_PICK(0x252F3A, 0xE4E8ED)
#define C_SHADOW    C_PICK(0x000000, 0x7B8794)
#define C_BLUE      lv_color_hex(0x3AA7F5)
#define C_RED       lv_color_hex(0xE8462F)
#define C_GREEN     lv_color_hex(0x43A047)
#define C_TEAL      lv_color_hex(0x00AEAE)
#define C_AMBER     lv_color_hex(0xF2A33A)
#define C_LTGREEN   C_PICK(0x3E7A42, 0xA5D6A7)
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

// smaller text for graph scales and notes
#if LV_FONT_MONTSERRAT_14
  #define FONT_XS (&lv_font_montserrat_14)
#else
  #define FONT_XS FONT_S
#endif
#if LV_FONT_MONTSERRAT_12
  #define FONT_XXS (&lv_font_montserrat_12)
#else
  #define FONT_XXS FONT_XS
#endif

#define DEG "\xC2\xB0"     // degree sign in UTF-8

// Temperature on the live graph: the set temperature is in the middle, with this
// many degrees above and below it filling the graph height.
#define TEMP_CHART_HALF_C 10.0f
#define C_TEMPLINE     lv_color_hex(0xE8462F)
#define C_TEMPTARGET   C_PICK(0x8A4136, 0xF3A99D)

// ------------------------------------------------------------- layout ------
#define SCR_W      1024
#define SCR_H      600
#define BAR_H      64
#define PAGE_H     (SCR_H - BAR_H)
#define N_PAGES    7
#define N_TABS     4
enum { PAGE_BREW = 0, PAGE_CONTROLS = 1, PAGE_TUNING = 2, PAGE_PID = 3, PAGE_PROFILES = 4, PAGE_EDITOR = 5,
       PAGE_ADVANCED = 6 };
// which page each tab opens (PID and Advanced have no tab: they are opened from Settings)
static const int g_tabPage[N_TABS] = {PAGE_BREW, PAGE_CONTROLS, PAGE_TUNING, PAGE_PROFILES};

// ------------------------------------------------------------- widgets -----
static lv_obj_t *g_pages[N_PAGES];
static lv_obj_t *g_tabs[N_TABS];
static bool      g_pageBuilt[N_PAGES] = {false};
static int       g_curPage = 0;

static lv_obj_t *g_dot, *g_lblConn, *g_banner, *g_bannerLbl;

// Brew page
static lv_obj_t *g_meter;           static lv_meter_indicator_t *g_needle;
static lv_obj_t *g_lblPress;
static lv_obj_t *g_arcW, *g_lblWeight, *g_lblWeightSub, *g_lblSrc;
static lv_obj_t *g_btnWeigh;                    // CHANGE on the weight card: what weighs the shots
static bool      g_weightBrewOn = false;
static int       g_weighWith = 0;               // 0 nothing, 1 Bluetooth scale, 2 load cell, 3 predicted weight
static lv_obj_t *g_arcT, *g_arcTMark, *g_lblTemp, *g_lblTempSub;
static lv_obj_t *g_chart;
static lv_chart_series_t *g_serP, *g_serW, *g_serT, *g_serTemp, *g_serTempT;
static lv_obj_t *g_lblTimer, *g_lblPump;
static lv_obj_t *g_lblInfo[4];
static lv_obj_t *g_btnTare, *g_btnBrew, *g_btnSteam, *g_btnProf;

// Controls page
#define N_CTL 6
static lv_obj_t *g_ctlVal[N_CTL];
static lv_obj_t *g_ctlArc[N_CTL];
static lv_obj_t *g_ctlCard[N_CTL];            // to grey out the tiles a pressure profile sets
static lv_obj_t *g_ctlBtn[N_CTL][2];
static lv_obj_t *g_ctlProfCard = NULL, *g_ctlProfName = NULL;   // slot 8: "Profile in use"
static lv_obj_t *g_lblMode, *g_btnBrew2, *g_btnSteam2, *g_btnProf2;

// Config pages (Settings, PID and Advanced share one working copy and one Save)
enum { F_KP, F_KI, F_KD, F_OFFSET, F_WOFFSET, F_SETPOINT, F_STEAM, F_TWEIGHT, N_FIELDS };
static lv_obj_t *g_fVal[N_FIELDS];        // value label of each tile (NULL until its page is built)
static lv_obj_t *g_fArc[N_FIELDS];        // ring of each tile
static lv_obj_t *g_sw;                    // PID only switch (PID page)
static lv_obj_t *g_swPredict = NULL;      // the learning switch (Settings > ADVANCED, PREDICTED WEIGHT)
// the config pages (Settings, PID, Advanced) share one working copy and one Save: [0] Settings, [1] PID, [2] Advanced
#define N_CFG_PAGES 3
static lv_obj_t *g_lblInfoBar[N_CFG_PAGES];  // info line
static lv_obj_t *g_btnSave[N_CFG_PAGES], *g_lblSave[N_CFG_PAGES], *g_lblSaveState[N_CFG_PAGES];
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
static bool g_wasShot = false;
#if ENABLE_IDLE_DIM
static bool     g_dimmed = false;
#endif

// Forward declarations for builders
static void build_brew_page(lv_obj_t *page);
static void build_controls_page(lv_obj_t *page);
static void build_tuning_page(lv_obj_t *page);   // the Settings tab
static void build_pid_page(lv_obj_t *page);      // opened from Settings, PID
static void build_advanced_page(lv_obj_t *page); // opened from Settings, ADVANCED
static void predict_tick(const MachineData &d, bool online);   // the cup weight pop-up
static void opv_tick();                                         // the OPV check card
static void pwc_tick();                                         // the predicted weight calibration card
static void inst_open();                                        // the new install test card
static void inst_tick();
static bool test_card_open();                                   // the install test, OPV check or calibration is open
static void build_profiles_page(lv_obj_t *page);
static void build_editor_page(lv_obj_t *page);
static void profiles_on_show();
static void fmt_bar(char *b, size_t n, float v);
static void wifi_open();        // the Wi-Fi setup screen
static void wifi_tick(int link, const MachineData &d, bool online);
static void wifi_open_note(const char *note);   // Wi-Fi setup, with a note
static void wifi_open_machine();                // MACHINE WI-FI

// ------------------------------------------------------------- helpers -----
static void set_text(lv_obj_t *l, const char *s) {
  if (strcmp(lv_label_get_text(l), s) != 0) lv_label_set_text(l, s);
}

// The pages are updated 20 times a second. LVGL redraws an object whenever one of its
// colours is set, even to the colour it already has, and whenever a shown object is shown
// again. These change a colour, an opacity or "shown" only when it differs from what the
// code last set on that object (LVGL keeps that value), so the screen looks exactly the same
// but only what changed is redrawn.
static bool has_color(lv_obj_t *o, lv_style_prop_t prop, lv_style_selector_t sel, lv_color_t c) {
  lv_style_value_t v;
  return lv_obj_get_local_style_prop(o, prop, &v, sel) == LV_STYLE_RES_FOUND && v.color.full == c.full;
}
static void set_bg(lv_obj_t *o, lv_color_t c) {
  if (!has_color(o, LV_STYLE_BG_COLOR, 0, c)) lv_obj_set_style_bg_color(o, c, 0);
}
static void set_fg(lv_obj_t *o, lv_color_t c) {                 // text colour
  if (!has_color(o, LV_STYLE_TEXT_COLOR, 0, c)) lv_obj_set_style_text_color(o, c, 0);
}
static void set_ring(lv_obj_t *arc, lv_color_t c) {             // a ring's coloured part
  if (!has_color(arc, LV_STYLE_ARC_COLOR, LV_PART_INDICATOR, c)) lv_obj_set_style_arc_color(arc, c, LV_PART_INDICATOR);
}
static void set_opa(lv_obj_t *o, lv_opa_t a) {
  lv_style_value_t v;
  if (lv_obj_get_local_style_prop(o, LV_STYLE_OPA, &v, 0) != LV_STYLE_RES_FOUND || v.num != a) lv_obj_set_style_opa(o, a, 0);
}
static void set_shown(lv_obj_t *o, bool on) {
  if (!on) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);              // hiding a hidden object already does nothing
  else if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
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
  lv_obj_set_style_shadow_color(c, C_SHADOW, 0);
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

// A button that does nothing at the moment: grey, with its text still readable (faded white text on a pale button is not).
static void set_greyed(lv_obj_t *b, bool grey, lv_color_t bg, lv_color_t fg) {
  set_bg(b, grey ? C_BTN : bg);
  set_fg(btn_label(b), grey ? C_DIM : fg);
}
// (not LV_STATE_DISABLED: LVGL then fades it by itself, to a grey that can't be read in dark mode)
static void set_can_tap(lv_obj_t *b, bool can) {
  if (can) lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); else lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
}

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

static bool g_brewingNow = false;        // the brew switch is on (ui_tick)
static void tare_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  if (!g_brewingNow) net_send_command("tare");                 // the machine ignores it during a shot: it would look like a knocked cup
  lv_label_set_text(btn_label(g_btnTare), g_brewingNow ? "NOT NOW" : "TARED");
  lv_timer_t *t = lv_timer_create(restore_tare_label, 900, NULL);
  lv_timer_set_repeat_count(t, 1);
}

// CHANGE on the weight card. Not while the brew switch is on: a shot keeps what it started with.
static void weigh_open();
static void weigh_open_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED && !g_weightBrewOn) weigh_open();
}

static void brew_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) net_send_command("steamOff");
}
static void steam_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) net_send_command("steamOn");
}

// ---- flush mode: a full-screen card; the brew switch just runs the pump ----
// After a tap it waits for the machine to say so before asking for the brew switch (Skorch, V1.4.16): the
// switch could get there first, and the machine then started a normal shot.
#define FLUSH_WAIT_MS 8000
static void note_show(const char *title, const char *text);
// the water tank's buttons (tank_cb, with the cards further down)
enum { TK_CANCEL, TK_REMIND_1, TK_REMIND_3 = TK_REMIND_1 + 2, TK_REMIND_5 = TK_REMIND_1 + 4, TK_EMPTY, TK_ASK_REFILLED, TK_NOT_REFILLED, TK_REFILLED, TK_SIZE_OPEN, TK_SIZE_SAVE, TK_SIZE_CLOSE };
static void tank_cb(lv_event_t *e);
static lv_obj_t *g_btnTank = NULL;
static lv_obj_t *g_flushOv = NULL, *g_flushState = NULL, *g_flushTitle = NULL, *g_flushText = NULL, *g_flushTemp = NULL, *g_flushNote = NULL;
static bool      g_flushHot = false;     // it was too hot for coffee when this flush began (after steaming)
// After steaming, enough water has gone through at this many degrees over the brew temperature: the reading keeps dropping after
// the pump has stopped. (Skorch's machine, 22 December 2026: stopped at 108, and it settled at 95.)
#define FLUSH_ENOUGH_C 15
static uint32_t  g_flushTapAt = 0;       // the machine's answer is ignored for a moment after a tap
static bool      g_flushWanted = false, g_flushWaiting = false;

static void flush_show(bool on) {
  if (!g_flushOv) return;
  if (on) {
    set_text(g_flushTitle, g_flushWaiting ? "GETTING READY..." : "FLUSH MODE ON");
    set_text(g_flushText, g_flushWaiting ? "Leave the brew switch off until this says FLUSH MODE ON."
                                         : "Turn the brew switch on to flush the group head.\n"
                                           "The pump runs until you turn it off.\n"
                                           "No scale, no profile and no shot checks while this is on.");
    if (g_flushWaiting) {
      set_text(g_flushState, "");
      set_text(g_flushTemp, "");
      set_text(g_flushNote, "");
    }
  } else g_flushHot = false;
  set_shown(g_flushOv, on);
}

static void flush_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  net_send_command("flushOn");
  g_flushWanted = g_flushWaiting = true;
  g_flushTapAt = lv_tick_get();
  flush_show(true);
}

static void flush_stop_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  net_send_command("flushOff");
  g_flushWanted = g_flushWaiting = false;
  g_flushTapAt = lv_tick_get();
  flush_show(false);
}

static void flush_build() {
  g_flushOv = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(g_flushOv, 0, 0);
  lv_obj_set_size(g_flushOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_flushOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_flushOv, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(g_flushOv, 0, 0);
  lv_obj_set_style_radius(g_flushOv, 0, 0);
  lv_obj_clear_flag(g_flushOv, LV_OBJ_FLAG_SCROLLABLE);
  g_flushTitle = mk_label(g_flushOv, "", FONT_XL, C_BLUE);
  lv_obj_align(g_flushTitle, LV_ALIGN_TOP_MID, 0, 62);
  g_flushText = mk_label(g_flushOv, "", FONT_M, C_TEXT);
  lv_obj_set_style_text_align(g_flushText, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_flushText, LV_ALIGN_TOP_MID, 0, 116);
  g_flushTemp = mk_label(g_flushOv, "", FONT_L, C_TEXT);
  lv_obj_align(g_flushTemp, LV_ALIGN_TOP_MID, 0, 204);
  g_flushNote = mk_label(g_flushOv, "", FONT_M, C_TEXT);
  lv_obj_set_style_text_align(g_flushNote, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_flushNote, LV_ALIGN_TOP_MID, 0, 246);
  g_flushState = mk_label(g_flushOv, "", FONT_L, C_AMBER);
  lv_obj_set_width(g_flushState, 600);
  lv_obj_set_style_text_align(g_flushState, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_flushState, LV_ALIGN_TOP_MID, 0, 326);
  lv_obj_t *b = mk_btn(g_flushOv, "STOP FLUSH MODE", 0, 0, 420, 90, C_RED, C_WHITE, FONT_L, flush_stop_cb, NULL);
  lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -60);
  lv_obj_add_flag(g_flushOv, LV_OBJ_FLAG_HIDDEN);
}

// Follows the machine (so a restart, which ends flush mode, closes the card).
static void flush_tick(const MachineData &d, bool online) {
  if (!g_flushOv) return;
  if (g_flushWaiting) {
    if (online && d.flushMode) g_flushWaiting = false;
    else if (lv_tick_elaps(g_flushTapAt) > FLUSH_WAIT_MS) {
      g_flushWanted = g_flushWaiting = false;
      note_show("FLUSH MODE DID NOT START", "The machine did not answer. Check it is on, then tap FLUSH again.");
    }
  } else if (online && lv_tick_elaps(g_flushTapAt) > 2000) g_flushWanted = d.flushMode;
  flush_show(g_flushWanted);
  if (!g_flushWanted || g_flushWaiting) return;
  char b[40];
  if (online && d.brewOn) snprintf(b, sizeof(b), "Flushing  %d s", d.actime);
  else                    snprintf(b, sizeof(b), "Brew switch off");
  set_text(g_flushState, b);
  if (!online) return;
  // the boiler: after steaming it is far too hot for coffee, and this is where it is cooled down (Skorch, 2026-12-27)
  const float enough = (float)(d.setpoint + FLUSH_ENOUGH_C);
  const bool hot = d.temp > enough;
  if (hot) g_flushHot = true;
  char n[160] = "";
  if (hot)             snprintf(n, sizeof(n), "Steam and very hot water come out: keep your hands clear.\n"
                                              "Flush until this is under %.0f" DEG "C. It keeps dropping after that.", (double)enough);
  else if (g_flushHot) snprintf(n, sizeof(n), "Cool enough: turn the brew switch off.\nIt keeps dropping for about half a minute.");
  snprintf(b, sizeof(b), "Boiler %.0f" DEG "C", (double)d.temp);
  set_text(g_flushTemp, b);
  set_fg(g_flushTemp, hot ? C_RED : g_flushHot ? C_GREEN : C_TEXT);
  set_text(g_flushNote, n);
}

// ---- steaming (Skorch, V1.5.2 with machine V2.4.2): a card over nearly the whole screen while steam is on ----
// With a graph of its own over the last two minutes: the temperature and the set one (scale on the left), and the pressure in the
// boiler (V1.5.3, blue, scale on the right), which drops when the steam valve is opened. The machine finds out by itself when the
// steam valve is open and when it is shut again, and then goes back to brew (its steam_watch.h). CLOSE is always there.
static lv_obj_t *mk_overlay();
#define STEAM_GRAPH_SECS 120
#define STEAM_GRAPH_BAR  12              // bar at the top of the graph: as far as the sensor reads
#define STEAM_GRAPH_TOP  160             // C at the top of the graph; at the bottom 80, or 0 while something on it is colder
static lv_obj_t *g_steamOv = NULL, *g_steamTitle, *g_steamText, *g_steamNow, *g_steamSet, *g_steamChart, *g_steamScale[5], *g_steamFlush, *g_steamClose;
static lv_obj_t *g_steamBar;               // the pressure now, over its scale
static lv_chart_series_t *g_steamSerT, *g_steamSerSet, *g_steamSerP;
static int      g_steamFrom = -1;        // the bottom of the graph now
static uint32_t g_steamTapAt = 0;        // the machine's answer is ignored for a moment after a tap

static void steam_close_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  net_send_command("steamOff");          // brew mode, whatever it was doing
  g_steamTapAt = lv_tick_get();
  set_shown(g_steamOv, false);
}
static void steam_flush_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  g_steamTapAt = lv_tick_get();
  set_shown(g_steamOv, false);
  flush_cb(e);                           // the same as FLUSH on the Brew page
}

static void steam_build() {
  g_steamOv = mk_overlay();
  lv_obj_t *c = mk_card(g_steamOv, 32, 24, 960, 552);
  g_steamTitle = mk_label(c, "", FONT_L, C_RED);
  lv_obj_set_pos(g_steamTitle, 28, 20);
  g_steamText = mk_label(c, "", FONT_M, C_TEXT);
  lv_label_set_long_mode(g_steamText, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_steamText, 660);
  lv_obj_set_pos(g_steamText, 28, 62);
  g_steamNow = mk_label(c, "", FONT_XL, C_TEXT);
  lv_obj_align(g_steamNow, LV_ALIGN_TOP_RIGHT, -28, 20);
  g_steamSet = mk_label(c, "", FONT_M, C_DIM);
  lv_obj_align(g_steamSet, LV_ALIGN_TOP_RIGHT, -28, 62);

  lv_obj_t *t = mk_label(c, "TEMPERATURE  " DEG "C  (light = target)", FONT_S, C_DIM);
  lv_obj_set_pos(t, 28, 112);
  g_steamBar = mk_label(c, "", FONT_S, C_BLUE);
  lv_obj_align(g_steamBar, LV_ALIGN_TOP_RIGHT, -28, 112);
  g_steamChart = lv_chart_create(c);
  lv_obj_set_pos(g_steamChart, 64, 142);
  lv_obj_set_size(g_steamChart, 838, 264);
  lv_chart_set_type(g_steamChart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(g_steamChart, STEAM_GRAPH_SECS * 1000 / CHART_SAMPLE_MS);
  lv_chart_set_div_line_count(g_steamChart, 5, 7);
  lv_obj_set_style_bg_opa(g_steamChart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_steamChart, 0, 0);
  lv_obj_set_style_pad_all(g_steamChart, 0, 0);
  lv_obj_set_style_line_color(g_steamChart, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_line_width(g_steamChart, 3, LV_PART_ITEMS);
  lv_obj_set_style_size(g_steamChart, 0, LV_PART_INDICATOR);              // lines, no dots
  lv_chart_set_range(g_steamChart, LV_CHART_AXIS_SECONDARY_Y, 0, STEAM_GRAPH_BAR * 100);
  g_steamSerP   = lv_chart_add_series(g_steamChart, C_BLUE, LV_CHART_AXIS_SECONDARY_Y);
  lv_chart_set_all_value(g_steamChart, g_steamSerP, LV_CHART_POINT_NONE);
  g_steamSerSet = lv_chart_add_series(g_steamChart, C_TEMPTARGET, LV_CHART_AXIS_PRIMARY_Y);
  g_steamSerT   = lv_chart_add_series(g_steamChart, C_TEMPLINE, LV_CHART_AXIS_PRIMARY_Y);
  lv_chart_set_all_value(g_steamChart, g_steamSerSet, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_steamChart, g_steamSerT, LV_CHART_POINT_NONE);
  for (int i = 0; i < 5; i++) {
    g_steamScale[i] = mk_label(c, "", FONT_XS, C_DIM);
    lv_obj_set_width(g_steamScale[i], 40);
    lv_obj_set_style_text_align(g_steamScale[i], LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(g_steamScale[i], 16, 142 + i * 66 - 8);
    char b[8];
    snprintf(b, sizeof(b), "%d", STEAM_GRAPH_BAR - i * STEAM_GRAPH_BAR / 4);
    lv_obj_t *bar = mk_label(c, b, FONT_XS, C_BLUE);
    lv_obj_set_pos(bar, 910, 142 + i * 66 - 8);
  }
  lv_obj_t *from = mk_label(c, "2 min ago", FONT_XS, C_DIM);
  lv_obj_set_pos(from, 64, 412);
  lv_obj_t *to = mk_label(c, "now", FONT_XS, C_DIM);
  lv_obj_align(to, LV_ALIGN_TOP_RIGHT, -58, 412);

  g_steamFlush = mk_btn(c, "FLUSH", 28, 440, 446, 88, C_BLUE, C_WHITE, FONT_L, steam_flush_cb, NULL);
  g_steamClose = mk_btn(c, "CLOSE", 28, 440, 904, 88, C_BTN, C_TEXT, FONT_L, steam_close_cb, NULL);
}

// A point on its graph, twice a second whether the card is up or not: so it opens with the last two minutes on it.
static void steam_point(const MachineData &d) {
  const float t = d.temp < 0 ? 0 : d.temp > STEAM_GRAPH_TOP ? STEAM_GRAPH_TOP : d.temp;
  lv_chart_set_next_value(g_steamChart, g_steamSerT, (lv_coord_t)lroundf(t * 10));
  lv_chart_set_next_value(g_steamChart, g_steamSerSet, (lv_coord_t)(d.setpoint * 10));
  const float bar = d.boilerBar > STEAM_GRAPH_BAR ? STEAM_GRAPH_BAR : d.boilerBar;
  lv_chart_set_next_value(g_steamChart, g_steamSerP, bar < 0 ? LV_CHART_POINT_NONE : (lv_coord_t)lroundf(bar * 100));
  bool cold = false;
  lv_chart_series_t *sers[2] = {g_steamSerT, g_steamSerSet};
  for (int s = 0; s < 2; s++) {
    const lv_coord_t *y = lv_chart_get_y_array(g_steamChart, sers[s]);
    for (int i = 0; i < lv_chart_get_point_count(g_steamChart); i++) cold = cold || (y[i] != LV_CHART_POINT_NONE && y[i] < 800);
  }
  const int from = cold ? 0 : 80;
  if (from != g_steamFrom) {
    g_steamFrom = from;
    lv_chart_set_range(g_steamChart, LV_CHART_AXIS_PRIMARY_Y, from * 10, STEAM_GRAPH_TOP * 10);
    for (int i = 0; i < 5; i++) {
      char b[8];
      snprintf(b, sizeof(b), "%d", STEAM_GRAPH_TOP - i * (STEAM_GRAPH_TOP - from) / 4);
      set_text(g_steamScale[i], b);
    }
  }
  lv_chart_refresh(g_steamChart);
}

static const char *steam_text(const MachineData &d, bool over) {
  if (d.steamHold) return over ? "The brew switch is still on. Turn it off. (If you tap FLUSH now, the pump starts straight away.)"
                               : "The brew switch is on, but the water is far too hot for coffee. Turn the switch off.";
  switch (d.steamState) {
    case STEAM_HEATING:   return "Heating up. Open the steam valve as soon as it beeps.";
    case STEAM_READY:     return d.steamByItself && !d.pidOnly ? "Ready. Open the steam valve now." : "Ready. Open the steam valve. Tap CLOSE when you have finished steaming.";
    case STEAM_OPEN:      return "The steam valve is open. When you close it, the machine beeps and goes back to brew by itself.";
    case STEAM_FINISHED:  return "Now flush the boiler with water: to cool it down before another shot, or to refill it before steaming again.";
    case STEAM_TIMED_OUT: return "Nobody steamed for 10 minutes, so the machine went back to brew. Flush the boiler before a shot if it is still hot.";
  }
  return "";
}

static void steam_tick(const MachineData &d, bool online) {
  // (tapped while a shot is still running: it waits until that is over)
  const bool on = online && d.steamState != STEAM_OFF && !d.shotRunning && !g_flushWanted && (!g_steamTapAt || lv_tick_elaps(g_steamTapAt) > 2000);
  if (on) {
    const bool over = d.steamState == STEAM_FINISHED || d.steamState == STEAM_TIMED_OUT;
    set_text(g_steamTitle, d.steamHold ? "THE PUMP STAYS OFF" : d.steamState == STEAM_FINISHED ? "STEAMING FINISHED" : over ? "STEAM SWITCHED OFF" : "STEAMING");
    set_fg(g_steamTitle, d.steamHold || d.steamState == STEAM_TIMED_OUT ? C_AMBER : over ? C_GREEN : C_RED);
    set_text(g_steamText, steam_text(d, over));
    char b[32];
    snprintf(b, sizeof(b), "%.1f" DEG "C", (double)d.temp);
    set_text(g_steamNow, b);
    snprintf(b, sizeof(b), "target %d" DEG "C", d.setpoint);
    set_text(g_steamSet, b);
    if (d.boilerBar >= 0) snprintf(b, sizeof(b), "PRESSURE  %.1f bar", (double)d.boilerBar);
    else                  b[0] = 0;
    set_text(g_steamBar, b);
    if (over == lv_obj_has_flag(g_steamFlush, LV_OBJ_FLAG_HIDDEN) || lv_obj_get_style_width(g_steamClose, 0) != (over ? 446 : 904)) {
      set_shown(g_steamFlush, over);                       // FLUSH once it is over; CLOSE gives it the left half
      lv_obj_set_pos(g_steamClose, over ? 486 : 28, 440);
      lv_obj_set_width(g_steamClose, over ? 446 : 904);
    }
  }
  set_shown(g_steamOv, on);
}

// The machine's messages that the card says already: steam ready, finished, the pump held, timed out.
static bool steam_card_says(int goodNews) {
  return (goodNews == 4 || goodNews == 7 || goodNews == 8 || goodNews == 9) && !lv_obj_has_flag(g_steamOv, LV_OBJ_FLAG_HIDDEN);
}

static void show_page(int idx) {
  g_curPage = idx;

  // Lazy-load page contents on first view to conserve RAM
  if (!g_pageBuilt[idx]) {
    g_pageBuilt[idx] = true;
    if (idx == 0) build_brew_page(g_pages[0]);
    else if (idx == 1) build_controls_page(g_pages[1]);
    else if (idx == 2) build_tuning_page(g_pages[2]);
    else if (idx == 3) build_pid_page(g_pages[3]);
    else if (idx == PAGE_ADVANCED) build_advanced_page(g_pages[PAGE_ADVANCED]);
    else if (idx == PAGE_PROFILES) build_profiles_page(g_pages[PAGE_PROFILES]);
    else if (idx == PAGE_EDITOR) build_editor_page(g_pages[PAGE_EDITOR]);
  }

  for (int i = 0; i < N_PAGES; i++) {
    if (i == idx) lv_obj_clear_flag(g_pages[i], LV_OBJ_FLAG_HIDDEN);
    else          lv_obj_add_flag(g_pages[i], LV_OBJ_FLAG_HIDDEN);
  }
  // the tab for this page is lit; PID and Advanced light Settings, the page they are opened from
  const int tabPage = (idx == PAGE_PID || idx == PAGE_ADVANCED) ? PAGE_TUNING : (idx == PAGE_EDITOR) ? PAGE_PROFILES : idx;
  for (int i = 0; i < N_TABS; i++) {
    bool on = (g_tabPage[i] == tabPage);
    lv_obj_set_style_bg_color(g_tabs[i], on ? C_BLUE : C_BTN, 0);
    lv_obj_set_style_text_color(btn_label(g_tabs[i]), on ? C_WHITE : C_TEXT, 0);
  }
  if ((idx == PAGE_TUNING || idx == PAGE_PID || idx == PAGE_ADVANCED) && !g_tDirty) net_request_config_load();
  if (idx == PAGE_PROFILES) profiles_on_show();
}

static void tab_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    show_page((int)(intptr_t)lv_event_get_user_data(e));
}

// the Brew page's profile line
static void open_profiles_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_page(PAGE_PROFILES);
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

  const char *names[N_TABS] = {"Brew", "Controls", "Settings", "Profiles"};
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
  // in the middle, under the target weight (Skorch, 2026-12-23)
  g_btnWeigh = mk_btn(c2, "CHANGE", 112, 208, 100, 36, C_BTN, C_TEXT, FONT_S, weigh_open_cb, NULL);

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
  lv_obj_set_size(g_arcTMark, 256, 256);          // a line across the ring, 3 px past it on both sides, as on the web page
  lv_obj_align(g_arcTMark, LV_ALIGN_TOP_MID, 0, 25);
  lv_arc_set_rotation(g_arcTMark, 135);
  lv_arc_set_bg_angles(g_arcTMark, 180, 184);
  lv_obj_remove_style(g_arcTMark, NULL, LV_PART_KNOB);
  lv_obj_clear_flag(g_arcTMark, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(g_arcTMark, 26, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(g_arcTMark, false, LV_PART_MAIN);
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
  // the profile line: tap it to open the Profiles page
  lv_label_set_long_mode(g_lblInfo[3], LV_LABEL_LONG_DOT);
  lv_obj_set_width(g_lblInfo[3], 182);
  lv_obj_set_style_text_color(g_lblInfo[3], C_BLUE, 0);
  lv_obj_add_flag(g_lblInfo[3], LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(g_lblInfo[3], 10);
  lv_obj_add_event_cb(g_lblInfo[3], open_profiles_cb, LV_EVENT_CLICKED, NULL);

  lv_obj_t *c6 = mk_card(page, 740, 312, 274, 214);
  g_btnProf = mk_btn(c6, "PROFILES", 12, 12, 250, 66, C_BLUE, C_WHITE, FONT_L, open_profiles_cb, NULL);
  g_btnTank = mk_btn(c6, "TANK\nREFILLED", 141, 12, 121, 66, C_BTN, C_TEXT, FONT_S, tank_cb, (void *)(intptr_t)TK_ASK_REFILLED);
  lv_obj_set_style_text_align(btn_label(g_btnTank), LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(g_btnTank, LV_OBJ_FLAG_HIDDEN);            // until the machine says it watches the tank (tank_tick)
  g_btnBrew = mk_btn(c6, "BREW", 12, 88, 121, 52, C_GREEN, C_WHITE, FONT_M, brew_cb, NULL);
  g_btnSteam = mk_btn(c6, "STEAM", 141, 88, 121, 52, C_BTN, C_TEXT, FONT_M, steam_cb, NULL);
  // PROFILES at the top; TARE and FLUSH where Pause Pump was (removed 2026-12-03)
  g_btnTare = mk_btn(c6, "TARE", 12, 150, 121, 52, C_BTN, C_TEXT, FONT_M, tare_cb, NULL);
  mk_btn(c6, "FLUSH", 141, 150, 121, 52, C_BTN, C_TEXT, FONT_M, flush_cb, NULL);
}

// ------------------------------------------------------- controls page -----
static AdjSpec g_adj[N_CTL][2];
// dial ranges; replaced by the machine's limits (apply_limits) once they are read
static float g_ctlMin[N_CTL] = {10, 3, 0, 1, 0, 0};
static float g_ctlMax[N_CTL] = {96, 12, 20, 9, 20, 100};

static void build_controls_page(lv_obj_t *page) {
  struct Tile { const char *title; const char *var; };
  static const Tile tiles[N_CTL] = {
    {"CURRENT BREW TEMP " DEG "C", "brewTempC"},
    {"PRESSURE  bar",          "extractionPressureBar"},
    {"PRE-INFUSION  sec",      "preinfusionS"},
    {"PRE-INF PRESSURE  bar",  "preinfusionPressureBar"},
    {"BLOOM  sec",             "bloomS"},
    {"CURRENT BREW WEIGHT  g", "targetWeightG"},
  };
  const lv_color_t cols[N_CTL] = {C_RED, C_BLUE, C_GREEN, C_TEAL, C_GREEN, C_BLUE};

  for (int i = 0; i <= N_CTL; i++) {           // the setting tiles, then the Mode tile; the last slot is empty
    int col = i % 4, row = i / 4;
    int x = 8 + col * 253, y = 8 + row * 252;
    lv_obj_t *c = mk_card(page, x, y, 242, 244);

    if (i < N_CTL) {
      lv_obj_t *t = mk_label(c, tiles[i].title, FONT_XS, C_DIM);
      lv_obj_set_pos(t, 16, 12);
      g_ctlArc[i] = mk_dial(c, cols[i], &g_ctlVal[i]);

      g_adj[i][0] = {tiles[i].var, -1};
      g_adj[i][1] = {tiles[i].var, +1};
      g_ctlCard[i] = c;
      g_ctlBtn[i][0] = mk_btn(c, LV_SYMBOL_MINUS, 14, 176, 100, 58, C_BTN, C_TEXT, FONT_L, adj_cb, &g_adj[i][0]);
      g_ctlBtn[i][1] = mk_btn(c, LV_SYMBOL_PLUS, 128, 176, 100, 58, C_BLUE, C_WHITE, FONT_L, adj_cb, &g_adj[i][1]);
    } else {
      lv_obj_t *t = mk_label(c, "MODE", FONT_XS, C_DIM);
      lv_obj_set_pos(t, 16, 12);
      g_lblMode = mk_label(c, "BREW", FONT_XL, C_GREEN);
      lv_obj_align(g_lblMode, LV_ALIGN_TOP_MID, 0, 70);
      lv_obj_t *u = mk_label(c, "machine mode", FONT_M, C_DIM);
      lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 130);
      g_btnBrew2 = mk_btn(c, "BREW", 14, 176, 100, 58, C_GREEN, C_WHITE, FONT_M, brew_cb, NULL);
      g_btnSteam2 = mk_btn(c, "STEAM", 128, 176, 100, 58, C_BTN, C_TEXT, FONT_M, steam_cb, NULL);
    }
  }

  // the last slot: shown while a pressure profile is in use (its tiles are greyed out)
  g_ctlProfCard = mk_card(page, 8 + 3 * 253, 8 + 252, 242, 244);
  lv_obj_t *t = mk_label(g_ctlProfCard, "PROFILE IN USE", FONT_XS, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  g_ctlProfName = mk_label(g_ctlProfCard, "", FONT_M, C_TEXT);
  lv_label_set_long_mode(g_ctlProfName, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_ctlProfName, 210);
  lv_obj_set_pos(g_ctlProfName, 16, 44);
  lv_obj_t *u = mk_label(g_ctlProfCard, "It sets the greyed-out\ntiles. Brew temp still\nnudges it.", FONT_XS, C_DIM);
  lv_obj_set_pos(u, 16, 96);
  g_btnProf2 = mk_btn(g_ctlProfCard, "PROFILES", 14, 176, 214, 58, C_BLUE, C_WHITE, FONT_M, open_profiles_cb, NULL);
  lv_obj_add_flag(g_ctlProfCard, LV_OBJ_FLAG_HIDDEN);
}

// ------------------------------------------ the screen's own saved settings ----
// Kept in the screen's flash (Preferences "discreet"), not on the machine: the graph time (a
// number) and dark mode (on/off, kept as a bool). pref_get gives def when nothing is saved.
static int pref_get(const char *key, int def, bool onOff) {
#ifdef ARDUINO
  Preferences p;
  if (p.begin("discreet", true)) { def = onOff ? p.getBool(key, def) : p.getInt(key, def); p.end(); }
#endif
  return def;
}

static void pref_put(const char *key, int v, bool onOff) {
#ifdef ARDUINO
  Preferences p;
  if (p.begin("discreet", false)) { if (onOff) p.putBool(key, v); else p.putInt(key, v); p.end(); }
#else
  (void)key; (void)v; (void)onOff;
#endif
}

static int load_graph_secs() {
  int v = pref_get("graphSecs", GRAPH_SECS_DEFAULT, false);
  if (v < GRAPH_SECS_MIN) v = GRAPH_SECS_MIN;
  if (v > GRAPH_SECS_MAX) v = GRAPH_SECS_MAX;
  return v;
}
static void save_graph_secs(int v) { pref_put("graphSecs", v, false); }
static bool load_dark()            { return pref_get("darkMode", UI_DARK, true); }
static void save_dark(bool v)      { pref_put("darkMode", v, true); }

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

// Tile on the Settings page: how many seconds of history the graph shows (bigger = slower scroll)
static void mk_graph_tile(lv_obj_t *page, int slot);

// ------------------------------------------ Settings, PID and Advanced pages ------
// Eight saved settings, edited on two pages. Save writes all eight at once.
struct FieldInfo {
  const char *title;
  float step, mn, mx;          // edit step and limits
  int   decimals;
  float ringMin, ringMax;      // value shown as empty / full on the dial ring
};
// edit limits and dial ranges: the machine's limits as of 2026-12-03, replaced by
// what the machine reports (apply_limits) once they are read
static FieldInfo g_fi[N_FIELDS] = {
  {"PID Kp  proportional",  1.0f,   0.0f, 500.0f, 0,   0.0f, 500.0f},
  {"PID Ki  integral",      0.1f,   0.0f, 200.0f, 1,   0.0f, 200.0f},
  {"PID Kd  derivative",    1.0f,   0.0f, 200.0f, 0,   0.0f, 200.0f},
  {"TEMP OFFSET " DEG "C",  1.0f,   0.0f,  15.0f, 0,   0.0f,  15.0f},
  {"WEIGHT OFFSET  g",      1.0f,   0.0f,  10.0f, 0,   0.0f,  10.0f},
  {"DEFAULT BREW TEMP " DEG "C",  1.0f,   0.0f, 100.0f, 0,   0.0f, 100.0f},
  {"DEFAULT STEAM TEMP " DEG "C", 1.0f, 120.0f, 150.0f, 0, 120.0f, 150.0f},
  {"DEFAULT BREW WEIGHT  g",  1.0f,   0.0f, 100.0f, 0,   0.0f, 100.0f},
};
static MachineLimits g_lim;              // starts as the built-in values

static void apply_limits() {
  if (!net_get_limits(g_lim, g_lim.version)) return;
  const Range r[N_FIELDS] = {g_lim.Kp, g_lim.Ki, g_lim.Kd, g_lim.tempOffset, g_lim.weightOffset,
                             g_lim.brewTemp, g_lim.steamTemp, g_lim.brewWeight};
  for (int i = 0; i < N_FIELDS; i++) {
    g_fi[i].mn = g_fi[i].ringMin = r[i].mn;
    g_fi[i].mx = g_fi[i].ringMax = r[i].mx;
  }
  const Range c[N_CTL] = {g_lim.brewTempAdjust, g_lim.extraction, g_lim.preinfusion,
                          g_lim.preinfPressure, g_lim.bloom, g_lim.brewWeight};
  for (int i = 0; i < N_CTL; i++) { g_ctlMin[i] = c[i].mn; g_ctlMax[i] = c[i].mx; }
}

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
  for (int i = 0; i < N_CFG_PAGES; i++) {
    if (!g_btnSave[i]) continue;
    lv_label_set_text(g_lblSave[i], txt);
    lv_obj_set_style_bg_color(g_btnSave[i], col, 0);
  }
}

static void set_save_state(const char *txt) {
  for (int i = 0; i < N_CFG_PAGES; i++) if (g_lblSaveState[i]) set_text(g_lblSaveState[i], txt);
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
  lv_obj_t *t = mk_label(c, g_fi[f].title, FONT_XS, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  const lv_color_t cols[N_FIELDS] = {C_RED, C_BLUE, C_GREEN, C_TEAL, C_AMBER, C_RED, C_RED, C_BLUE};
  g_fArc[f] = mk_dial(c, cols[f], &g_fVal[f]);
  g_fspec[f][0] = {f, -1};
  g_fspec[f][1] = {f, +1};
  mk_btn(c, LV_SYMBOL_MINUS, 14, 172, 100, 54, C_BTN, C_TEXT, FONT_L, field_cb, &g_fspec[f][0]);
  mk_btn(c, LV_SYMBOL_PLUS, 128, 172, 100, 54, C_BLUE, C_WHITE, FONT_L, field_cb, &g_fspec[f][1]);
}

// "Save etc." tile: Save, Revert and a status line. which: 0 Settings, 1 PID, 2 Advanced
static void mk_save_card(lv_obj_t *page, int slot, int which) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *cv = mk_card(page, x, y, 242, 236);
  lv_obj_t *tv = mk_label(cv, "MACHINE CONFIG", FONT_XS, C_DIM);
  lv_obj_set_pos(tv, 16, 12);
  g_btnSave[which] = mk_btn(cv, "SAVE", 14, 44, 214, 80, C_GREEN, C_WHITE, FONT_M, save_cb, NULL);
  g_lblSave[which] = btn_label(g_btnSave[which]);
  mk_btn(cv, "REVERT", 14, 136, 214, 56, C_BTN, C_TEXT, FONT_M, revert_cb, NULL);
  g_lblSaveState[which] = mk_label(cv, "", FONT_S, C_DIM);
  lv_obj_align(g_lblSaveState[which], LV_ALIGN_TOP_MID, 0, 204);

  g_lblInfoBar[which] = mk_label(page, "", &lv_font_montserrat_14, C_DIM);   // two lines: versions, then the machine's memory
  lv_obj_set_pos(g_lblInfoBar[which], 16, 500);   // under the cards (they end at 496)
}

static void mk_graph_tile(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "GRAPH TIME  sec", FONT_XS, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  g_graphArc = mk_dial(c, C_TEAL, &g_graphVal);
  mk_btn(c, LV_SYMBOL_MINUS, 14, 172, 100, 54, C_BTN, C_TEXT, FONT_L, graph_cb, (void *)(intptr_t)-1);
  mk_btn(c, LV_SYMBOL_PLUS, 128, 172, 100, 54, C_BLUE, C_WHITE, FONT_L, graph_cb, (void *)(intptr_t)1);
  graph_refresh_label();
}

// "Dark mode" tile on the Settings page: saves the choice on the screen (not the
// machine) and restarts the screen to draw everything in the new colours.
static lv_obj_t *g_darkNote = NULL;

static void restart_screen_cb(lv_timer_t *t) {
  (void)t;
#ifdef ARDUINO
  ESP.restart();
#endif
}

static void dark_sw_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  const bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  if (on == g_dark) return;
  save_dark(on);
  set_text(g_darkNote, "Restarting the screen...");
  lv_timer_t *t = lv_timer_create(restart_screen_cb, 600, NULL);   // time to show the note
  lv_timer_set_repeat_count(t, 1);
}

static void wifi_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) wifi_open();
}

// "Dark mode" tile on the Settings page (a screen setting, kept on the screen).
static void mk_dark_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "DARK MODE", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *sw = lv_switch_create(c);
  lv_obj_set_size(sw, 110, 56);
  lv_obj_align(sw, LV_ALIGN_TOP_MID, 0, 80);
  lv_obj_set_style_bg_color(sw, C_GREY, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, C_BLUE, (lv_style_selector_t)(LV_PART_INDICATOR | LV_STATE_CHECKED));
  if (g_dark) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw, dark_sw_cb, LV_EVENT_VALUE_CHANGED, NULL);
  g_darkNote = mk_label(c, "restarts the screen", FONT_XS, C_DIM);
  lv_obj_align(g_darkNote, LV_ALIGN_TOP_MID, 0, 160);
}

// A tile that opens another page: a title, a line saying what is there, and one button.
static void open_page_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) show_page((int)(intptr_t)lv_event_get_user_data(e));
}

static void mk_nav_card(lv_obj_t *page, int slot, const char *title, const char *what, const char *btn, int target,
                        lv_color_t bg, lv_color_t fg) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, title, FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *u = mk_label(c, what, FONT_S, C_TEXT);
  lv_obj_set_style_text_align(u, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 56);
  mk_btn(c, btn, 14, 144, 214, 80, bg, fg, FONT_M, open_page_cb, (void *)(intptr_t)target);
}

// "Wi-Fi" tile on the Settings page: the Wi-Fi setup screen.
static void mk_wifi_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "WI-FI", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *u = mk_label(c, "The screen's and\nthe machine's Wi-Fi", FONT_S, C_TEXT);
  lv_obj_set_style_text_align(u, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 56);
  mk_btn(c, LV_SYMBOL_WIFI "  WI-FI", 14, 144, 214, 80, C_BLUE, C_WHITE, FONT_M, wifi_btn_cb, NULL);
}

// BACK: slot 8 of every page opened from Settings.
// On Advanced it also has NEW INSTALL, the test for a newly built machine (Skorch, V1.4.14).
static void inst_open_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) inst_open();
}

static void mk_back_card(lv_obj_t *page, int slot, bool install = false) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, install ? "NEW MACHINE / BACK" : "BACK", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  if (install) mk_btn(c, "NEW INSTALL", 14, 48, 214, 80, C_BLUE, C_WHITE, FONT_M, inst_open_cb, NULL);
  mk_btn(c, LV_SYMBOL_LEFT "  SETTINGS", 14, 144, 214, 80, C_BTN, C_TEXT, FONT_M, open_page_cb, (void *)(intptr_t)PAGE_TUNING);
}

// "Scale calibration" (load cell): tare the empty scale, put 400 g on, calibrate.
// The machine averages its readings, checks they are steady and saves the result.
#define CAL_WEIGHT_G 400
static lv_obj_t *g_calStatus = NULL, *g_calInfo = NULL, *g_swRelay = NULL;
static uint32_t  g_calShownAt = 0;           // the message takes the instructions' place for a while
static uint32_t  g_relaySentAt = 0;          // the machine's answer is ignored for a moment after a tap
static bool      g_relayOn = true;           // the 3-way valve relay is fitted (the machine's setting)
static lv_obj_t *mk_small_switch(lv_obj_t *c, int x, int y, lv_event_cb_t cb);
static void note_show(const char *title, const char *text);
static const char *NEEDS_RELAY = "This needs the relay for the 3-way valve. If yours is fitted, switch it on first: "
                                 "Settings, ADVANCED, the 3-WAY VALVE / LOAD CELL tile.";
static bool      g_calWatching = false;
static uint32_t  g_calTappedAt = 0;

static void cal_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  if ((intptr_t)lv_event_get_user_data(e) == 0) {
    net_send_command("tare");
    g_calWatching = false;
    lv_obj_set_style_text_color(g_calStatus, C_TEXT, 0);
    set_text(g_calStatus, "Tared. Now put exactly 400 g on the scale.");
  } else {
    net_start_calibration(CAL_WEIGHT_G);
    g_calWatching = true;
    g_calTappedAt = lv_tick_get();
  }
}

// "3-way valve relay fitted" (Skorch, V1.4.14): sent at once, not with SAVE. The machine keeps predicted
// weight off without it.
static void relay_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  const bool want = lv_obj_has_state(g_swRelay, LV_STATE_CHECKED);
  if (g_weightBrewOn) {                      // not during a shot: the machine would ignore it
    if (want) lv_obj_clear_state(g_swRelay, LV_STATE_CHECKED); else lv_obj_add_state(g_swRelay, LV_STATE_CHECKED);
    note_show("NOT NOW", "Turn the brew switch off first.");
    return;
  }
  g_relaySentAt = lv_tick_get();
  g_relayOn = want;
  net_send_command(want ? "valveRelayOn" : "valveRelayOff");
  if (!want && g_weighWith == 3) {
    note_show("PREDICTED WEIGHT IS OFF TOO", "It needs the 3-way valve relay to stop the drips at the end of a shot.");
  }
}

// Follows the machine (the web page can change it too).
static void relay_tick(const MachineData &d, bool online) {
  if (!online || (g_relaySentAt && lv_tick_elaps(g_relaySentAt) < 2000)) return;
  g_relayOn = d.valveRelay;
  if (!g_swRelay) return;
  if (g_relayOn) lv_obj_add_state(g_swRelay, LV_STATE_CHECKED);
  else           lv_obj_clear_state(g_swRelay, LV_STATE_CHECKED);
}

static void mk_calib_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "3-WAY VALVE / LOAD CELL", FONT_XS, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *r = mk_label(c, "3-way valve\nrelay fitted", FONT_XS, C_TEXT);
  lv_obj_set_pos(r, 16, 37);
  g_swRelay = mk_small_switch(c, 154, 36, relay_cb);
  if (g_relayOn) lv_obj_add_state(g_swRelay, LV_STATE_CHECKED);
  g_calInfo = mk_label(c, "To calibrate the load cell: with nothing on it, tap TARE. Put exactly 400 g on it, wait 3 seconds, then tap CALIBRATE.", FONT_XS, C_TEXT);
  lv_label_set_long_mode(g_calInfo, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_calInfo, 214);
  lv_obj_set_pos(g_calInfo, 16, 84);
  g_calStatus = mk_label(c, "", FONT_XS, C_DIM);
  lv_label_set_long_mode(g_calStatus, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_calStatus, 214);
  lv_obj_set_pos(g_calStatus, 16, 84);
  lv_obj_add_flag(g_calStatus, LV_OBJ_FLAG_HIDDEN);
  mk_btn(c, "TARE", 14, 172, 88, 52, C_BLUE, C_WHITE, FONT_S, cal_btn_cb, (void *)(intptr_t)0);
  mk_btn(c, "CALIBRATE", 108, 172, 120, 52, C_GREEN, C_WHITE, FONT_S, cal_btn_cb, (void *)(intptr_t)1);
}

// Each tick: show how the calibration is going.
static void calib_tick() {
  if (g_calStatus) {                               // a message shows for 16 s, then the instructions again
    static char last[128] = "";
    const char *now = lv_label_get_text(g_calStatus);
    if (strcmp(now, last) != 0) { snprintf(last, sizeof(last), "%s", now); g_calShownAt = lv_tick_get(); }
    const bool showing = now[0] && lv_tick_elaps(g_calShownAt) < 16000;
    set_shown(g_calStatus, showing);
    set_shown(g_calInfo, !showing);
    if (now[0] && !showing && !g_calWatching) set_text(g_calStatus, "");
  }
  if (!g_calWatching || !g_calStatus) return;
  char m[96];
  const int st = net_calibration_status(m, sizeof(m));
  if (st == CAL_RUNNING && lv_tick_elaps(g_calTappedAt) > 15000) {   // the machine is out of reach
    set_fg(g_calStatus, C_RED);
    set_text(g_calStatus, "Not calibrated: no answer from the machine. Try again.");
    g_calWatching = false;
  } else if (st == CAL_RUNNING) {
    set_fg(g_calStatus, C_TEXT);
    set_text(g_calStatus, "Calibrating... keep the scale still");
  } else if (st == CAL_DONE) {
    set_fg(g_calStatus, C_GREEN);
    set_text(g_calStatus, "Done. The scale is calibrated and the result is saved.");
    g_calWatching = false;
  } else if (st == CAL_FAILED) {
    char b[128];
    snprintf(b, sizeof(b), "Not calibrated: %s", m);
    set_fg(g_calStatus, C_RED);
    set_text(g_calStatus, b);
    g_calWatching = false;
  }
}

// "OPV" tile: opens the pressure sensor / OPV check (a full-screen card, opv_ code below). Under it, the size of
// the water tank (Skorch, 2026-12-23).
static void opv_open();
static void opv_open_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  if (g_relayOn) opv_open(); else note_show("3-WAY VALVE RELAY", NEEDS_RELAY);
}

static void mk_opv_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "OPV", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *u = mk_label(c, "Checks the pressure\nsensor against your OPV", FONT_XS, C_TEXT);
  lv_obj_set_style_text_align(u, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(u, LV_ALIGN_TOP_MID, 0, 50);
  mk_btn(c, "TEST OPV", 14, 104, 214, 54, C_BLUE, C_WHITE, FONT_S, opv_open_cb, NULL);
  mk_btn(c, "CONFIGURE TANK SIZE", 14, 168, 214, 54, C_BTN, C_TEXT, FONT_S, tank_cb, (void *)(intptr_t)TK_SIZE_OPEN);
}

// "Predicted weight" tile: LEARNING (every shot logged; the first 5 keep it on) and CALIBRATE. It is chosen on the weight card.
static lv_obj_t *g_pwAskLbl = NULL, *g_pwWarnOv = NULL;
static bool      g_pwLearnOn = false, g_pwLearnLocked = false, g_pwLearnPosting = false;
static uint32_t  g_pwLearnPostAt = 0;
static void pwc_open();

// learning, from the machine's status (so it follows the web page and the calibration card too)
static void pw_learn_tick(const MachineData &d, bool online) {
  if (!g_swPredict) return;
  if (g_pwLearnPosting) {
    char m[96];
    const int ps = net_pcal_post_status(m, sizeof(m));
    if (ps == PRED_SENDING && lv_tick_elaps(g_pwLearnPostAt) < 5000) return;
    g_pwLearnPosting = false;
  }
  if (!online) return;
  g_pwLearnOn = d.learning;
  g_pwLearnLocked = d.weighWith == 3 && !d.learnDone;
  if (g_pwLearnOn) lv_obj_add_state(g_swPredict, LV_STATE_CHECKED);
  else             lv_obj_clear_state(g_swPredict, LV_STATE_CHECKED);
  char b[64];
  if (g_pwLearnLocked) snprintf(b, sizeof(b), "Learning\n%d of %d shots", d.learnShots, d.learnNeed);
  else                 snprintf(b, sizeof(b), "Learning\n(log every\nshot)");
  set_text(g_pwAskLbl, b);
  set_opa(g_swPredict, g_pwLearnLocked ? LV_OPA_40 : LV_OPA_COVER);
}

static void predict_sw_cb(lv_event_t *e) {                       // learning: sent at once
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  const bool want = lv_obj_has_state(g_swPredict, LV_STATE_CHECKED);
  if (!want && g_pwLearnLocked) { lv_obj_add_state(g_swPredict, LV_STATE_CHECKED); return; }   // the first 5 shots keep it on
  g_pwLearnPosting = true;
  g_pwLearnPostAt = lv_tick_get();
  net_pcal_post(want ? "{\"action\":\"log\",\"on\":true}" : "{\"action\":\"log\",\"on\":false}");
}

static void pw_cal_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) pwc_open();
}

static void pw_warn_ok_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) set_shown(g_pwWarnOv, false);
}

static lv_obj_t *mk_small_switch(lv_obj_t *c, int x, int y, lv_event_cb_t cb) {
  lv_obj_t *s = lv_switch_create(c);
  lv_obj_set_size(s, 72, 38);
  lv_obj_set_pos(s, x, y);
  lv_obj_set_style_bg_color(s, C_GREY, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, C_BLUE, (lv_style_selector_t)(LV_PART_INDICATOR | LV_STATE_CHECKED));
  lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, NULL);
  return s;
}

static void mk_bbw_card(lv_obj_t *page, int slot) {
  int x, y;
  slot_pos(slot, &x, &y);
  lv_obj_t *c = mk_card(page, x, y, 242, 236);
  lv_obj_t *t = mk_label(c, "PREDICTED WEIGHT", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  lv_obj_t *u = mk_label(c, "To use it: CHANGE, on\nthe weight card.", FONT_XS, C_TEXT);
  lv_obj_set_pos(u, 16, 46);
  g_pwAskLbl = mk_label(c, "Learning\n(log every\nshot)", FONT_XS, C_TEXT);
  lv_obj_set_pos(g_pwAskLbl, 16, 104);
  g_swPredict = mk_small_switch(c, 154, 114, predict_sw_cb);
  mk_btn(c, "CALIBRATE", 14, 176, 214, 48, C_BTN, C_TEXT, FONT_S, pw_cal_cb, NULL);
}

static lv_obj_t *mk_overlay();
// A short message with OK.
static lv_obj_t *g_noteOv = NULL, *g_noteTitle, *g_noteText;
static void note_ok_cb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) set_shown(g_noteOv, false);
}
static void note_build() {
  g_noteOv = mk_overlay();
  lv_obj_t *b = mk_card(g_noteOv, 212, 160, 600, 280);
  g_noteTitle = mk_label(b, "", FONT_M, C_AMBER);
  lv_obj_set_pos(g_noteTitle, 24, 20);
  g_noteText = mk_label(b, "", FONT_S, C_TEXT);
  lv_label_set_long_mode(g_noteText, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_noteText, 552);
  lv_obj_set_pos(g_noteText, 24, 64);
  mk_btn(b, "OK", 24, 192, 552, 68, C_GREEN, C_WHITE, FONT_L, note_ok_cb, NULL);
}
static void note_show(const char *title, const char *text) {
  if (!g_noteOv) return;
  set_text(g_noteTitle, title);
  set_text(g_noteText, text);
  set_shown(g_noteOv, true);
}

// ---- what weighs the shots: one choice, sent at once ----
static lv_obj_t *g_weighOv = NULL, *g_weighBtn[4];                    // the buttons by number: 0 off, 1 Bluetooth, 2 load cell, 3 predicted
static bool      g_weighLearnDone = false;
static void weigh_open() {
  for (int i = 0; i < 4; i++) {
    lv_obj_set_style_bg_color(g_weighBtn[i], i == g_weighWith ? C_GREEN : C_BTN, 0);
    set_fg(btn_label(g_weighBtn[i]), i == g_weighWith ? C_WHITE : C_TEXT);
  }
  set_shown(g_weighOv, true);
}
static void weigh_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const int what = (int)(intptr_t)lv_event_get_user_data(e);           // -1 = CLOSE
  if (what == 3 && !g_relayOn) { set_shown(g_weighOv, false); note_show("3-WAY VALVE RELAY", NEEDS_RELAY); return; }
  set_shown(g_weighOv, false);
  if (what < 0 || what == g_weighWith) return;
  static const char *const kCommands[] = {"weighOff", "weighBluetooth", "weighLoadCell", "weighPredict"};
  net_send_command(kCommands[what]);
  if (what == 3 && !g_weighLearnDone) set_shown(g_pwWarnOv, true);     // it has to learn the machine first
}
static void weigh_build() {
  g_weighOv = mk_overlay();
  lv_obj_t *b = mk_card(g_weighOv, 212, 60, 600, 480);
  lv_obj_t *t = mk_label(b, "WEIGH WITH", FONT_L, C_TEXT);
  lv_obj_set_pos(t, 24, 20);
  static const struct { int what; const char *name; } kRows[] = {{2, "LOAD CELL"}, {1, "BLUETOOTH SCALE"}, {3, "PREDICTED"}, {0, "OFF"}};
  for (int i = 0; i < 4; i++)
    g_weighBtn[kRows[i].what] = mk_btn(b, kRows[i].name, 24 + (i % 2) * 280, 76 + (i / 2) * 100, 272, 88, C_BTN, C_TEXT, FONT_M, weigh_cb, (void *)(intptr_t)kRows[i].what);
  lv_obj_t *m = mk_label(b, "Off: no weight stop, so you end the shot yourself.\nPredicted: no scale, the weight is worked out from the pump.", FONT_S, C_DIM);
  lv_obj_set_pos(m, 24, 286);
  mk_btn(b, "CLOSE", 24, 388, 552, 68, C_BTN, C_TEXT, FONT_L, weigh_cb, (void *)(intptr_t)-1);
}
static void weigh_tick(const MachineData &d) {
  g_weighWith = d.weighWith;
  g_weighLearnDone = d.learnDone;
  if (g_weighOv && d.brewOn) set_shown(g_weighOv, false);
}

// ---- a shot in Maintenance (Skorch, V1.4.14): the water is about 30 C, so the pump waits for an answer ----
static lv_obj_t *g_maintOv = NULL;
static uint32_t  g_maintSentAt = 0;
static void maint_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const bool go = (intptr_t)lv_event_get_user_data(e) == 1;
  g_maintSentAt = lv_tick_get();
  set_shown(g_maintOv, false);
  net_send_command(go ? "maintenanceContinue" : "maintenanceCancel");
  if (!go) note_show("SHOT CANCELLED", "Turn the brew switch off, then choose a profile: the PROFILES button.");
}
static void maint_build() {
  g_maintOv = mk_overlay();
  lv_obj_t *b = mk_card(g_maintOv, 162, 110, 700, 380);
  lv_obj_t *t = mk_label(b, "MAINTENANCE MODE", FONT_L, C_AMBER);
  lv_obj_set_pos(t, 28, 22);
  lv_obj_t *m = mk_label(b, "The water is only about 30" DEG "C, and the pump is waiting.\n\n"
                            "Making coffee? Cancel, turn the brew switch off, and choose another profile.", FONT_M, C_TEXT);
  lv_label_set_long_mode(m, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(m, 644);
  lv_obj_set_pos(m, 28, 78);
  mk_btn(b, "CANCEL SHOT", 28, 258, 316, 94, C_RED, C_WHITE, FONT_M, maint_cb, (void *)(intptr_t)0);
  mk_btn(b, "CONTINUE ANYWAY", 356, 258, 316, 94, C_BTN, C_TEXT, FONT_M, maint_cb, (void *)(intptr_t)1);
}
static void maint_tick(const MachineData &d, bool online) {
  if (g_maintOv) set_shown(g_maintOv, online && d.maintAsk && (!g_maintSentAt || lv_tick_elaps(g_maintSentAt) > 2000));
}

// ---- the water tank (Skorch, V1.5.0 with machine V2.4.0) ----
// No sensor: the machine counts the water since the last TANK REFILLED. With little left a shot waits, and this
// asks the user to look in the tank (Skorch's answers, V1.5.4): not empty yet, and when to ask again; it's empty,
// which teaches the count; or refilled already. The card stays when the brew switch goes off, until it is answered.
// TANK REFILLED asks on a full screen first, so a slip of the finger can't reset the count.
static lv_obj_t *g_tankOv = NULL, *g_tankWhy = NULL, *g_tankCancel = NULL;
static lv_obj_t *g_refillOv = NULL, *g_refillTitle = NULL, *g_refillText = NULL, *g_refillNow = NULL, *g_refillYes = NULL, *g_refillNo = NULL;
static lv_obj_t *g_sizeOv = NULL, *g_sizeNow = NULL, *g_sizeVal = NULL, *g_sizeTune = NULL, *g_sizeMsg = NULL;
static uint32_t  g_tankSentAt = 0;          // the old question is not shown again for a moment after an answer
static float     g_sizeL = 0, g_tankSizeNow = 0;
static bool      g_tankPosting = false, g_tankShared = false;
static bool      g_tankAsking = false, g_tankWaits = false;   // the question is open; a shot is waiting for the answer
static const char *g_tankDone = "";         // what the size card says once the machine has it

static void size_show_value() {
  char b[16];
  snprintf(b, sizeof(b), "%.1f l", (double)g_sizeL);
  set_text(g_sizeVal, b);
}
static void size_step_cb(lv_event_t *e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  g_sizeL = roundf(g_sizeL * 10.0f + (float)(intptr_t)lv_event_get_user_data(e)) / 10.0f;
  if (g_sizeL < 0) g_sizeL = 0;
  if (g_sizeL > 20) g_sizeL = 20;
  size_show_value();
}

static void tank_send(const char *json, const char *done) {
  g_tankSentAt = lv_tick_get();
  g_tankPosting = true;
  g_tankDone = done;
  set_shown(g_tankOv, false);
  set_text(g_sizeMsg, "Sending...");
  net_tank_post(json);
}

// The full-screen question: after TANK REFILLED or I'VE REFILLED IT, or what to do next after IT'S EMPTY.
static void refill_open(bool empty) {
  set_text(g_refillTitle, empty ? "FILL THE TANK" : "TANK REFILLED?");
  set_text(g_refillText, empty ? "Turn the brew switch off, and fill the tank to its MAX line.\nThen tell the machine, so that it counts from there." :
                         g_tankWaits ? "Only confirm if you have just filled the tank to its MAX line.\nThe machine counts the water from there, and the shot starts." :
                                       "Only confirm if you have just filled the tank to its MAX line.\nThe machine counts the water from there.");
  set_text(g_refillYes, empty ? "THE TANK IS FULL NOW" : "YES, THE TANK IS FULL");
  set_text(g_refillNo, empty ? "LATER" : "CANCEL");
  set_shown(g_refillOv, true);
}

static void tank_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const int what = (int)(intptr_t)lv_event_get_user_data(e);
  char json[48];
  switch (what) {
    case TK_REMIND_1:
    case TK_REMIND_3:
    case TK_REMIND_5:
      snprintf(json, sizeof(json), "{\"action\":\"continue\",\"shots\":%d}", what - TK_REMIND_1 + 1);
      tank_send(json, "");
      break;
    case TK_CANCEL:
      tank_send("{\"action\":\"cancel\"}", "");
      if (g_tankWaits) note_show("SHOT CANCELLED", "Turn the brew switch off. The next shot asks about the tank again.");
      break;
    case TK_EMPTY:
      tank_send("{\"action\":\"left\",\"part\":0}", "");
      set_shown(g_sizeOv, false);
      refill_open(true);
      break;
    case TK_ASK_REFILLED: refill_open(false); break;
    case TK_NOT_REFILLED: set_shown(g_refillOv, false); break;
    case TK_REFILLED:     set_shown(g_refillOv, false); tank_send("{\"action\":\"refilled\"}", ""); break;
    case TK_SIZE_OPEN:
      g_sizeL = g_tankSizeNow;
      size_show_value();
      set_text(g_sizeMsg, "");
      set_shown(g_sizeOv, true);
      break;
    case TK_SIZE_SAVE:
      g_tankPosting = true;
      g_tankDone = "Saved.";
      set_text(g_sizeMsg, "Saving...");
      net_tank_size(g_sizeL);
      break;
    case TK_SIZE_CLOSE:   set_shown(g_sizeOv, false); break;
  }
}

static lv_obj_t *mk_wrapped(lv_obj_t *parent, const char *text, int x, int y, int w, const lv_font_t *font, lv_color_t colour) {
  lv_obj_t *l = mk_label(parent, text, font, colour);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, w);
  lv_obj_set_pos(l, x, y);
  return l;
}
static void mk_rule(lv_obj_t *parent, int x, int y, int w) {
  lv_obj_t *r = lv_obj_create(parent);
  lv_obj_remove_style_all(r);
  lv_obj_set_pos(r, x, y);
  lv_obj_set_size(r, w, 1);
  lv_obj_set_style_bg_color(r, C_BORDER, 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
}

static void tank_build() {
  // little water left: the pump waits
  g_tankOv = mk_overlay();
  lv_obj_t *b = mk_card(g_tankOv, 112, 72, 800, 456);
  lv_obj_set_pos(mk_label(b, "CHECK THE WATER TANK", FONT_L, C_AMBER), 28, 18);
  g_tankWhy = mk_wrapped(b, "", 28, 66, 744, FONT_M, C_TEXT);
  lv_obj_set_pos(mk_label(b, "NOT EMPTY YET: MAKE THE SHOT, AND REMIND ME", FONT_S, C_DIM), 28, 112);
  mk_btn(b, "NEXT SHOT", 28, 140, 240, 88, C_GREEN, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_REMIND_1);
  mk_btn(b, "IN 3 SHOTS", 280, 140, 240, 88, C_GREEN, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_REMIND_3);
  mk_btn(b, "IN 5 SHOTS", 532, 140, 240, 88, C_GREEN, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_REMIND_5);
  mk_rule(b, 28, 250, 744);
  mk_btn(b, "IT'S EMPTY", 28, 272, 240, 88, C_RED, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_EMPTY);
  mk_btn(b, "I'VE REFILLED IT", 280, 272, 240, 88, C_BLUE, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_ASK_REFILLED);
  g_tankCancel = btn_label(mk_btn(b, "CANCEL SHOT", 532, 272, 240, 88, C_BTN, C_TEXT, FONT_M, tank_cb, (void *)(intptr_t)TK_CANCEL));
  mk_wrapped(b, "IT'S EMPTY: as low as you want it. The machine learns how fast your tank empties.\n"
                "Topped it up without telling the machine? Fill it, and tap I'VE REFILLED IT.", 28, 384, 744, FONT_S, C_DIM);

  // TANK REFILLED, and what comes after IT'S EMPTY: full screen, like flush mode
  g_refillOv = mk_overlay();
  lv_obj_set_style_bg_color(g_refillOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_refillOv, LV_OPA_COVER, 0);
  g_refillTitle = mk_label(g_refillOv, "", FONT_XL, C_BLUE);
  lv_obj_align(g_refillTitle, LV_ALIGN_TOP_MID, 0, 80);
  g_refillText = mk_label(g_refillOv, "", FONT_M, C_TEXT);
  lv_obj_set_style_text_align(g_refillText, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_refillText, LV_ALIGN_TOP_MID, 0, 164);
  g_refillNow = mk_label(g_refillOv, "", FONT_S, C_DIM);
  lv_obj_set_width(g_refillNow, 800);
  lv_obj_set_style_text_align(g_refillNow, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(g_refillNow, LV_ALIGN_TOP_MID, 0, 252);
  g_refillYes = btn_label(mk_btn(g_refillOv, "", 252, 310, 520, 110, C_GREEN, C_WHITE, FONT_L, tank_cb, (void *)(intptr_t)TK_REFILLED));
  g_refillNo  = btn_label(mk_btn(g_refillOv, "", 252, 440, 520, 84, C_BTN, C_TEXT, FONT_L, tank_cb, (void *)(intptr_t)TK_NOT_REFILLED));

  // its size, and "it's empty" at any time
  g_sizeOv = mk_overlay();
  b = mk_card(g_sizeOv, 162, 22, 700, 556);
  lv_obj_set_pos(mk_label(b, "WATER TANK SIZE", FONT_S, C_DIM), 24, 16);
  g_sizeNow = mk_wrapped(b, "", 24, 44, 652, FONT_S, C_TEXT);
  mk_btn(b, LV_SYMBOL_MINUS, 24, 78, 140, 72, C_BTN, C_TEXT, FONT_L, size_step_cb, (void *)(intptr_t)-1);
  g_sizeVal = mk_label(b, "", FONT_XL, C_TEXT);
  lv_obj_align(g_sizeVal, LV_ALIGN_TOP_MID, 0, 86);
  mk_btn(b, LV_SYMBOL_PLUS, 536, 78, 140, 72, C_BLUE, C_WHITE, FONT_L, size_step_cb, (void *)(intptr_t)1);
  mk_wrapped(b, "The standard Gaggia Classic Evo Pro tank holds 2.1 litres. Plumbed in? Set it to 0, and the machine stops watching the water.", 24, 162, 652, FONT_XS, C_DIM);
  mk_btn(b, "SAVE", 24, 208, 652, 64, C_GREEN, C_WHITE, FONT_L, tank_cb, (void *)(intptr_t)TK_SIZE_SAVE);
  g_sizeTune = lv_obj_create(b);                                // hidden while there is no tank to watch
  lv_obj_remove_style_all(g_sizeTune);
  lv_obj_set_pos(g_sizeTune, 24, 286);
  lv_obj_set_size(g_sizeTune, 652, 176);
  lv_obj_clear_flag(g_sizeTune, LV_OBJ_FLAG_SCROLLABLE);
  mk_rule(g_sizeTune, 0, 0, 652);
  lv_obj_set_pos(mk_label(g_sizeTune, "EMPTY WITH NO WARNING?", FONT_S, C_DIM), 0, 12);
  mk_wrapped(g_sizeTune, "Tap this before you fill it: the machine learns how fast your tank empties, and warns you in time from then on. "
                         "Not if you have added water since you last tapped TANK REFILLED.", 0, 34, 652, FONT_XS, C_TEXT);
  mk_btn(g_sizeTune, "IT'S EMPTY NOW", 0, 90, 320, 68, C_RED, C_WHITE, FONT_M, tank_cb, (void *)(intptr_t)TK_EMPTY);
  g_sizeMsg = mk_wrapped(b, "", 24, 472, 460, FONT_S, C_AMBER);
  mk_btn(b, "CLOSE", 498, 484, 178, 56, C_BTN, C_TEXT, FONT_M, tank_cb, (void *)(intptr_t)TK_SIZE_CLOSE);
}

static void tank_tick(const MachineData &d, bool online) {
  if (!g_tankOv) return;
  g_tankSizeNow = d.tankSizeL;
  char b[128], m[96];
  const int st = g_tankPosting ? net_tank_status(m, sizeof(m)) : PRED_IDLE;
  if (st == PRED_OK || st == PRED_FAILED) {
    g_tankPosting = false;
    if (st == PRED_OK) set_text(g_sizeMsg, g_tankDone);
    else {
      snprintf(b, sizeof(b), "Not done: %s", m);
      if (lv_obj_has_flag(g_sizeOv, LV_OBJ_FLAG_HIDDEN)) note_show("WATER TANK", b); else set_text(g_sizeMsg, b);
    }
  }
  if (online && d.tankAsk && !g_tankAsking) {                   // a new question is never behind another tank card
    set_shown(g_sizeOv, false);
    set_shown(g_refillOv, false);
  }
  g_tankAsking = online && d.tankAsk;
  g_tankWaits  = g_tankAsking && d.brewOn;
  set_text(g_tankWhy, g_tankWaits ? "By the machine's count the water is low, so the pump is waiting. Please look in the tank."
                                  : "By the machine's count the water is low. Please look in the tank.");
  set_text(g_tankCancel, g_tankWaits ? "CANCEL SHOT" : "CLOSE");
  set_shown(g_tankOv, g_tankAsking && lv_obj_has_flag(g_refillOv, LV_OBJ_FLAG_HIDDEN) && (!g_tankSentAt || lv_tick_elaps(g_tankSentAt) > 2000));
  if (d.tankOn) snprintf(b, sizeof(b), "About %.1f of %.1f litres left, by the machine's count.", (double)d.tankLeftL, (double)d.tankSizeL);
  else          snprintf(b, sizeof(b), "%s", d.tankSizeL > 0 ? "Not watched in PID only." : "Not watched: the size is 0.");
  set_text(g_refillNow, b);
  set_text(g_sizeNow, b);
  set_shown(g_sizeTune, d.tankOn);
  if (d.tankOn != g_tankShared) {                               // Brew page: PROFILES shares its place with TANK REFILLED
    g_tankShared = d.tankOn;
    lv_obj_set_width(g_btnProf, g_tankShared ? 121 : 250);
    lv_obj_set_style_text_font(btn_label(g_btnProf), g_tankShared ? FONT_S : FONT_L, 0);
    set_shown(g_btnTank, g_tankShared);
  }
}

// The warning when predicted weight is switched on (Skorch, 2026-12-20).
static void pw_warn_build() {
  g_pwWarnOv = mk_overlay();
  lv_obj_t *b = mk_card(g_pwWarnOv, 112, 30, 800, 540);
  lv_obj_t *t = mk_label(b, "PREDICTED WEIGHT: USE WITH CAUTION", FONT_M, C_AMBER);
  lv_obj_set_pos(t, 24, 18);
  lv_obj_t *m = mk_label(b,
      "With no scale, shots stop at a weight worked out from the pump. First it has to learn your machine.\n\n"
      "1  It needs the pressure release valve (version 2 board).\n"
      "2  Learning comes on with it. While learning, predicted weight does not stop the shot: stop it with the brew switch, then weigh what is in the cup and enter it.\n"
      "3  After 5 shots you can switch learning off, and predicted weight stops your shots. Up to about 5 g either way is normal.\n"
      "4  Check it with scales every few weeks. If it is way off, switch learning on and weigh your shots until it is back in line.\n"
      "5  Weigh the cup on any scale.", FONT_S, C_TEXT);
  lv_label_set_long_mode(m, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(m, 752);
  lv_obj_set_pos(m, 24, 62);
  mk_btn(b, "OK", 24, 452, 752, 68, C_GREEN, C_WHITE, FONT_L, pw_warn_ok_cb, NULL);
}

// SETTINGS: Brew Temp   - Steam Temp    - Brew Weight    - Machine config (Save)
//           PID >       - ADVANCED >    - Wi-Fi          - Dark mode
static void build_tuning_page(lv_obj_t *page) {
  mk_field_tile(page, F_SETPOINT, 0);
  mk_field_tile(page, F_STEAM, 1);
  mk_field_tile(page, F_TWEIGHT, 2);
  mk_save_card(page, 3, 0);
  mk_nav_card(page, 4, "PID", "Kp, Ki, Kd\nand PID only mode", "PID", PAGE_PID, C_BLUE, C_WHITE);
  mk_nav_card(page, 5, "ADVANCED", "Offsets, valve, scale,\nOPV and new install", "ADVANCED", PAGE_ADVANCED, C_BLUE, C_WHITE);
  mk_wifi_card(page, 6);
  mk_dark_card(page, 7);
  config_refresh_labels();
}

// ADVANCED:  Temp Offset - Weight Offset - Graph Time     - Machine config (Save)
//            Valve, scale - OPV          - Brew by weight - NEW INSTALL, BACK
static void build_advanced_page(lv_obj_t *page) {
  mk_field_tile(page, F_OFFSET, 0);
  mk_field_tile(page, F_WOFFSET, 1);
  mk_graph_tile(page, 2);
  mk_save_card(page, 3, 2);
  mk_calib_card(page, 4);
  mk_opv_card(page, 5);
  mk_bbw_card(page, 6);
  mk_back_card(page, 7, true);
  config_refresh_labels();
}

// PID:      PID Kp   - PID Ki - PID Kd - Machine config (Save)
//           PID only - (empty) - (empty) - BACK
static void build_pid_page(lv_obj_t *page) {
  mk_field_tile(page, F_KP, 0);
  mk_field_tile(page, F_KI, 1);
  mk_field_tile(page, F_KD, 2);

  mk_save_card(page, 3, 1);

  // PID-only switch tile (slot 5)
  int x, y;
  slot_pos(4, &x, &y);
  lv_obj_t *cs = mk_card(page, x, y, 242, 236);
  lv_obj_t *ts = mk_label(cs, "PID ONLY", FONT_S, C_DIM);
  lv_obj_set_pos(ts, 16, 12);
  lv_obj_t *us = mk_label(cs, "Heats the water only.\nThe brew switch works the\npump, as on a standard\nmachine.", FONT_XS, C_TEXT);
  lv_obj_set_style_text_align(us, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(us, LV_ALIGN_TOP_MID, 0, 56);
  g_sw = lv_switch_create(cs);
  lv_obj_set_size(g_sw, 110, 56);
  lv_obj_align(g_sw, LV_ALIGN_TOP_MID, 0, 150);
  lv_obj_set_style_bg_color(g_sw, C_GREY, LV_PART_MAIN);
  lv_obj_set_style_bg_color(g_sw, C_BLUE, (lv_style_selector_t)(LV_PART_INDICATOR | LV_STATE_CHECKED));
  lv_obj_add_event_cb(g_sw, sw_cb, LV_EVENT_VALUE_CHANGED, NULL);

  mk_back_card(page, 7);
  config_refresh_labels();
}

// ------------------------------------------------------------ updating -----

static void clear_chart() {
  lv_chart_set_all_value(g_chart, g_serP, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serW, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_chart, g_serT, LV_CHART_POINT_NONE);
  lv_chart_refresh(g_chart);
}

// temperature (deg C) -> chart height (0..120 on the primary axis), clamped.
// The set temperature is always in the middle (60), with TEMP_CHART_HALF_C
// degrees either side, whatever the temperature is set to.
static float g_tempCentre = NAN;    // the set temperature the lines are drawn around
static lv_coord_t temp_to_chart(float t) {
  float v = 60.0f + (t - g_tempCentre) / TEMP_CHART_HALF_C * 60.0f;
  if (v < 0.0f) v = 0.0f;
  if (v > 120.0f) v = 120.0f;
  return (lv_coord_t)v;
}

// The set temperature has changed (or this is the first reading): move the
// temperature lines already drawn, so they stay right against the new middle.
static void centre_temp_lines(float setC) {
  if (setC == g_tempCentre) return;
  if (!isnan(g_tempCentre)) {
    const int shift = (int)lroundf((g_tempCentre - setC) / TEMP_CHART_HALF_C * 60.0f);
    lv_chart_series_t *sers[2] = {g_serTemp, g_serTempT};
    const uint16_t n = lv_chart_get_point_count(g_chart);
    for (int s = 0; s < 2; s++) {
      lv_coord_t *y = lv_chart_get_y_array(g_chart, sers[s]);
      for (uint16_t i = 0; i < n; i++) {
        if (y[i] == LV_CHART_POINT_NONE) continue;
        const int v = y[i] + shift;
        y[i] = (lv_coord_t)(v < 0 ? 0 : v > 120 ? 120 : v);
      }
    }
  }
  g_tempCentre = setC;
}

// The weight to draw, or no point. When the brew switch goes on the scale still reads the cup (257 g) until it has been zeroed, and
// that drew a green line from the bottom of the graph to the top (Skorch, 2026-12-24). So the line starts at 0 with the pump, once the
// scale has been zeroed for the shot, and only goes where coffee can take it: 8 g a second (the machine's own limit) and 4 g for the
// scale itself. Anything else (a knock, a cup that slides off or is lifted) leaves a gap: a jump is never drawn. A flush, or a scale
// that was not zeroed, draws no weight at all.
enum { WL_WAIT, WL_DRAW, WL_NEVER };
static int      g_weightLine = WL_WAIT;       // back to WL_WAIT when the brew switch goes on
static float    g_weightDrawn = 0;            // the last weight drawn, and when
static uint32_t g_weightDrawnAt = 0;
static lv_coord_t weight_point(const MachineData &d) {
  if (g_weightLine == WL_WAIT && d.shotRunning) {                    // weightStopOff: the machine does not trust the scale
    g_weightLine = d.flushMode || d.weightStopOff ? WL_NEVER : WL_DRAW;
    g_weightDrawn = 0;
    g_weightDrawnAt = lv_tick_get() - 1000u * (uint32_t)d.actime;    // when the pump started
  }
  const float most = 4.0f + 8.0f * (float)lv_tick_elaps(g_weightDrawnAt) / 1000.0f;
  if (g_weightLine != WL_DRAW || d.weight < -3.0f || fabsf(d.weight - g_weightDrawn) > most) return LV_CHART_POINT_NONE;
  g_weightDrawn = d.weight;
  g_weightDrawnAt = lv_tick_get();
  return (lv_coord_t)(d.weight > 0 ? d.weight * 10.0f : 0);
}

static void push_chart(const MachineData &d, bool shot) {
  if (shot) {
    // weight: 0 at the bottom, the target weight at the top (60 g with no weight stop)
    const float wmax = d.targetweight > 0 ? d.targetweight : 60.0f;
    lv_chart_set_range(g_chart, LV_CHART_AXIS_SECONDARY_Y, 0, (lv_coord_t)lroundf(wmax * 10));

    lv_chart_set_next_value(g_chart, g_serP, (lv_coord_t)(d.pressure * 10.0f));
    if (d.scaleOn) {
      lv_chart_set_next_value(g_chart, g_serW, weight_point(d));
      // no target yet (0 on the shot's first reading): no point, or the line jumps up from 0 g
      lv_chart_set_next_value(g_chart, g_serT, d.targetweight > 0 ? (lv_coord_t)(d.targetweight * 10.0f) : LV_CHART_POINT_NONE);
    } else {
      lv_chart_set_next_value(g_chart, g_serW, LV_CHART_POINT_NONE);
      lv_chart_set_next_value(g_chart, g_serT, LV_CHART_POINT_NONE);
    }
  }

  // temperature always scrolls, around the set temperature, after a shot too (Skorch, 2026-12-27). Pressure and
  // weight hold still by themselves until the next shot, so it can be looked at: they are only added during one (above)
  centre_temp_lines((float)d.setpoint);
  lv_chart_set_next_value(g_chart, g_serTemp, temp_to_chart(d.temp));
  lv_chart_set_next_value(g_chart, g_serTempT, temp_to_chart((float)d.setpoint));
  lv_chart_refresh(g_chart);
}

// Blue PROFILES button, greyed out and not tappable while steaming (choosing a profile
// saves the settings, and the machine drops back to brew mode on every save).
static void set_prof_btn(lv_obj_t *b, bool steaming) {
  if (!b) return;
  set_bg(b, steaming ? C_BTN : C_BLUE);
  set_fg(btn_label(b), steaming ? C_DIM : C_WHITE);
  if (steaming) lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
  else          lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
}

// The mode buttons on the Brew and Controls pages: BREW green or STEAM red, whichever the
// machine is in, and PROFILES (above).
static void set_mode_btns(lv_obj_t *brew, lv_obj_t *steam, lv_obj_t *prof, bool steaming) {
  set_bg(brew, steaming ? C_BTN : C_GREEN);
  set_fg(btn_label(brew), steaming ? C_TEXT : C_WHITE);
  set_bg(steam, steaming ? C_RED : C_BTN);
  set_fg(btn_label(steam), steaming ? C_WHITE : C_TEXT);
  set_prof_btn(prof, steaming);
}

static void update_brew(const MachineData &d, bool shotActive) {
  g_dispP += (d.pressure - g_dispP) * 0.35f;
  g_dispT += (d.temp - g_dispT) * 0.25f;
  g_dispW += (d.weight - g_dispW) * 0.35f;

  const int32_t needle = (int32_t)(g_dispP * 10.0f);
  if (g_needle->start_value != needle || g_needle->end_value != needle)   // (setting it redraws it)
    lv_meter_set_indicator_value(g_meter, g_needle, needle);
  set_f(g_lblPress, "%.1f", d.pressure);

  g_weightBrewOn = d.brewOn;
  set_opa(g_btnWeigh, d.brewOn ? LV_OPA_40 : LV_OPA_COVER);   // it can't be changed during a shot
  weigh_tick(d);

  if (!d.weighWith) {
    set_text(g_lblWeight, "--");
    lv_arc_set_value(g_arcW, 0);
    set_text(g_lblWeightSub, "no weight stop");
    set_text(g_lblSrc, "WEIGHT OFF");
    set_fg(g_lblSrc, C_DIM);
  } else if (d.scaleOn) {
    set_f(g_lblWeight, "%.1f g", fabsf(d.weight) < 0.05f ? 0.0f : d.weight);      // (never "-0.0 g")
    float tgt = d.targetweight > 1.0f ? d.targetweight : 1.0f;
    int pm = (int)(g_dispW / tgt * 1000.0f);
    if (pm < 0) pm = 0;
    if (pm > 1000) pm = 1000;
    lv_arc_set_value(g_arcW, pm);
    bool done = (d.weight >= d.targetweight - d.weightoffset) && d.targetweight > 0;
    set_ring(g_arcW, done ? C_GREEN : C_BLUE);
    char b[40];
    snprintf(b, sizeof(b), "target %.0f g", (double)d.targetweight);
    set_text(g_lblWeightSub, b);
    const char *src = (d.weightSource == 1) ? "BLE SCALE" : (d.weightSource == 2) ? "LOAD CELL" : (d.weightSource == 3) ? "PREDICT" : "SCALE";
    set_text(g_lblSrc, src);
    set_fg(g_lblSrc, C_GREEN);
  } else {
    set_text(g_lblWeight, "--");
    lv_arc_set_value(g_arcW, 0);
    char b[40];
    snprintf(b, sizeof(b), "target %.0f g", (double)d.targetweight);
    set_text(g_lblWeightSub, b);
    set_text(g_lblSrc, "DISABLED");                 // no scale fitted, or it stopped answering
    set_fg(g_lblSrc, C_DIM);
  }
  // during a shot the label says what the scale is doing
  if (!d.weighWith) {
    // WEIGHT OFF, set above
  } else if (d.scaleWaiting) {
    set_text(g_lblSrc, "SCALE PROBLEM");
    set_fg(g_lblSrc, C_RED);
  } else if (d.scaleHold) {
    set_text(g_lblSrc, "ZEROING SCALE...");
    set_fg(g_lblSrc, C_AMBER);
  } else if (d.weightStopOff) {
    set_text(g_lblSrc, "NO WEIGHT STOP");
    set_fg(g_lblSrc, C_AMBER);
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
    set_ring(g_arcT, col);

    int from = (int)lroundf(270.0f * (float)d.setpoint / 150.0f - 1.5f);      // 3 degrees wide, the target in its middle
    if (from < 0) from = 0;
    if (from > 267) from = 267;
    lv_arc_set_bg_angles(g_arcTMark, from, from + 3);
  }

  {
    char b[32];
    snprintf(b, sizeof(b), "%d:%02d", d.actime / 60, d.actime % 60);
    set_text(g_lblTimer, b);
    set_fg(g_lblTimer, shotActive ? C_BLUE : C_TEXT);
    if (d.pidOnly) snprintf(b, sizeof(b), "PID only");          // the pump is at full power for the brew switch to work
    else           snprintf(b, sizeof(b), "Pump power %d", d.pumppower);
    set_text(g_lblPump, b);

    if (d.profileName[0] == 0) {                     // Classic: its settings
      snprintf(b, sizeof(b), "Pre-inf  %ds @ %.0f bar", d.preinftime, (double)d.prepressure);
      set_text(g_lblInfo[0], b);
      snprintf(b, sizeof(b), "Bloom    %d s", d.bloomtime);
      set_text(g_lblInfo[1], b);
      snprintf(b, sizeof(b), "Pressure %d bar", d.pressuresetpoint);
      set_text(g_lblInfo[2], b);
      set_text(g_lblInfo[3], "Profile  Classic");
    } else {                                         // a pressure profile
      set_text(g_lblInfo[0], "Pressure profile");
      if (d.profileStep > 0) {
        snprintf(b, sizeof(b), "Step %d of %d", d.profileStep, d.profileSteps);
        set_text(g_lblInfo[1], b);
        char bar[8];
        fmt_bar(bar, sizeof(bar), d.profileTargetBar);
        snprintf(b, sizeof(b), d.profileTargetBar > 0 ? "Target %s bar" : "Pump off", bar);
        set_text(g_lblInfo[2], b);
      } else {
        set_text(g_lblInfo[1], "Ready");
        if (d.targetweight > 0) snprintf(b, sizeof(b), "Stop at %.0f g", (double)d.targetweight);
        else                    snprintf(b, sizeof(b), "No weight stop");
        set_text(g_lblInfo[2], b);
      }
      char pl[64];
      snprintf(pl, sizeof(pl), "Profile  %s", d.profileName);
      set_text(g_lblInfo[3], pl);
    }
  }

  set_mode_btns(g_btnBrew, g_btnSteam, g_btnProf, d.steaming);
}

static void update_controls(const MachineData &d) {
  const float v[N_CTL] = {(float)d.setpoint, (float)d.pressuresetpoint, (float)d.preinftime,
                          d.prepressure, (float)d.bloomtime, d.targetweight};
  for (int i = 0; i < N_CTL; i++) {
    set_trim(g_ctlVal[i], v[i]);
    set_dial(g_ctlArc[i], v[i], g_ctlMin[i], g_ctlMax[i]);
  }

  // A pressure profile sets everything here except brew temperature (tile 0),
  // which can still nudge the profile's temperature for this session.
  const bool prof = d.profileName[0] != 0;
  for (int i = 1; i < N_CTL; i++) {
    set_opa(g_ctlCard[i], prof ? LV_OPA_40 : LV_OPA_COVER);
    for (int k = 0; k < 2; k++) {
      if (prof) lv_obj_clear_flag(g_ctlBtn[i][k], LV_OBJ_FLAG_CLICKABLE);
      else      lv_obj_add_flag(g_ctlBtn[i][k], LV_OBJ_FLAG_CLICKABLE);
    }
  }
  if (prof) set_text(g_ctlProfName, d.profileName);
  set_shown(g_ctlProfCard, prof);

  set_text(g_lblMode, d.steaming ? "STEAM" : "BREW");
  set_fg(g_lblMode, d.steaming ? C_RED : C_GREEN);
  set_mode_btns(g_btnBrew2, g_btnSteam2, g_btnProf2, d.steaming);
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

  // info line on whichever config page is showing
  if (g_curPage == PAGE_TUNING || g_curPage == PAGE_PID || g_curPage == PAGE_ADVANCED) {
    lv_obj_t *bar = g_lblInfoBar[g_curPage == PAGE_TUNING ? 0 : g_curPage == PAGE_PID ? 1 : 2];
    if (bar) {
      char b[320];
      if (!g_tLoaded)      snprintf(b, sizeof(b), "Loading configuration from the machine...");
      else if (g_tDirty)   snprintf(b, sizeof(b), "Unsaved changes - press SAVE to write them to the machine.");
      else                 net_info(b, sizeof(b));
      // The photo frame's line (photos_status) was taken off once it worked (Skorch, 2026-12-18).
      // To find out why photos don't show, put it back: append '\n' then photos_status(...).
      set_text(bar, b);
    }
  }
}

// ---------------------------------------------------- pressure profiles -----
//  PROFILES page: the list (Maintenance, Classic, then the rest as the machine sorts them), and on the right the chosen one with
//  a graph of its pressure over time and Use / Edit / Copy / Delete.
//  EDITOR page (no tab; the Profiles tab stays lit and leads back, dropping
//  unsaved changes): name, temperature, stop weight, what happens at the weight,
//  the graph, and a row of step cards. Tapping a card opens the step panel.
//  The machine checks every profile it is sent and says why if it refuses one.

static ProfileList g_plist;                 // the profiles on the machine
static uint32_t    g_plistVersion = 0;
static char        g_listSel[PROFILE_NAME_MAX + 1] = "";   // row chosen in the list ("" = Classic)
static bool        g_listSelSet = false;    // false until the first list arrives (then the one in use)
static ProfileData g_detail;                // the chosen profile, for the right-hand side
static uint32_t    g_detailVersion = 0;
static bool        g_detailValid = false;
static ProfileData g_edit;                  // the profile in the editor
static bool        g_editIsNew = false;
static int         g_stepSel = -1;          // the step open in the step panel
static int         g_pendingOp = 0;         // 0 none, 1 save, 2 delete, 3 select
static uint32_t    g_pendingAt = 0;         // when it was sent (gives up if the machine never answers)
static char        g_editOrigName[PROFILE_NAME_MAX + 1] = "";   // the name it was opened with ("" = new)
static bool        g_deleteArmed = false;
static uint32_t    g_deleteArmedAt = 0;

// page objects
static lv_obj_t *g_listBox, *g_pName, *g_pInfo, *g_pSteps, *g_pMsg;
static lv_obj_t *g_btnUse, *g_btnEdit, *g_btnCopy, *g_btnDelete;
static lv_obj_t *g_eName, *g_eTemp, *g_eStop, *g_eDump, *g_eRamp, *g_eSave, *g_eMsg, *g_eCards;
static lv_obj_t *g_spOv, *g_spTitle, *g_spPressure, *g_spPumpOff, *g_spJump, *g_spRamp;
static lv_obj_t *g_spBar, *g_spSec, *g_spUntilBar, *g_spUntilG;
static lv_obj_t *g_kbOv, *g_kbText;
static lv_obj_t *g_tplOv;

// ---- small helpers ----
static void set_btn_on(lv_obj_t *b, bool on) {
  lv_obj_set_style_bg_color(b, on ? C_BLUE : C_BTN, 0);
  lv_obj_set_style_text_color(btn_label(b), on ? C_WHITE : C_TEXT, 0);
}

static void set_enabled(lv_obj_t *b, bool on) {
  if (on) { lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_opa(b, LV_OPA_COVER, 0); }
  else    { lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_opa(b, LV_OPA_40, 0); }
}

static void fmt_bar(char *b, size_t n, float v) {
  if (fabsf(v - roundf(v)) < 0.05f) snprintf(b, n, "%.0f", (double)v);
  else                              snprintf(b, n, "%.1f", (double)v);
}

static lv_obj_t *mk_plain(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, lv_opa_t opa) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, bg, 0);
  lv_obj_set_style_bg_opa(o, opa, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

// One line of text describing a step: "3 bar, 8 s, until 3 bar" (plain characters only:
// the fonts have no "·" or other symbols, which showed as squares)
static void step_text(const ProfileStep &s, char *b, size_t n, bool twoLines) {
  char bar[8], until[40] = "";
  fmt_bar(bar, sizeof(bar), s.pressureBar);
  if (s.untilPressureBar > 0) { char u[8]; fmt_bar(u, sizeof(u), s.untilPressureBar); snprintf(until, sizeof(until), "until %s bar", u); }
  else if (s.untilWeightG > 0) snprintf(until, sizeof(until), "until %.0f g", (double)s.untilWeightG);
  const char *sep = twoLines ? "\n" : ", ";
  if (s.pumpOff) snprintf(b, n, "pump off, %d s%s%s", s.seconds, until[0] ? sep : "", until);
  else snprintf(b, n, "%s%s bar, %d s%s%s", s.ramp ? "ramp to " : "", bar, s.seconds, until[0] ? sep : "", until);
}

// ---- the graph: target pressure over time, the steps shaded ----
struct ProfileGraph {
  lv_obj_t  *box;
  int        w, h;
  lv_point_t pts[3 * PROFILE_MAX_STEPS + 2];
  lv_point_t hold[2];
};
static ProfileGraph g_listGraph, g_editGraph;

static void draw_graph(ProfileGraph &g, const ProfileData &p, int sel) {
  static const lv_color_t shade[4] = {C_TEAL, C_BLUE, C_GREEN, C_AMBER};
  lv_obj_clean(g.box);
  const int X = 34, Y = 12, W = g.w - X - 14, H = g.h - Y - 30;
  int total = 0;
  for (int i = 0; i < p.stepCount; i++) total += p.steps[i].seconds;
  const int holdS = total / 5 > 4 ? total / 5 : 4;
  const int span = total + holdS;
  auto px = [&](float t) { return (lv_coord_t)(X + t * W / span); };
  auto py = [&](float b) { return (lv_coord_t)(Y + H - b * H / 12.0f); };

  for (int b = 0; b <= 12; b += 3) {                         // grid and scale
    mk_plain(g.box, X, py(b), W, 1, C_TRACK, LV_OPA_COVER);
    char t[4]; snprintf(t, sizeof(t), "%d", b);
    lv_obj_t *l = mk_label(g.box, t, FONT_XXS, C_DIM);
    lv_obj_set_pos(l, X - 26, py(b) - 7);
  }
  int t = 0, n = 0;
  float prev = 0;
  for (int i = 0; i < p.stepCount; i++) {
    const ProfileStep &s = p.steps[i];
    const lv_coord_t x0 = px(t), x1 = px(t + s.seconds);
    mk_plain(g.box, x0, Y, x1 - x0 > 1 ? x1 - x0 : 1, H, s.pumpOff ? C_GREY : shade[i % 4], i == sel ? LV_OPA_30 : LV_OPA_10);
    char num[12]; snprintf(num, sizeof(num), "%d", i + 1);
    lv_obj_t *l = mk_label(g.box, num, FONT_XS, i == sel ? C_BLUE : C_DIM);
    lv_obj_set_pos(l, (x0 + x1) / 2 - 4, Y + H + 6);
    const float to = s.pumpOff ? 0 : s.pressureBar;
    g.pts[n++] = {x0, py(prev)};
    if (!s.ramp) g.pts[n++] = {(lv_coord_t)(x0 + 1), py(to)};
    g.pts[n++] = {x1, py(to)};
    prev = to;
    t += s.seconds;
  }
  if (n > 0) {
    lv_obj_t *line = lv_line_create(g.box);
    lv_line_set_points(line, g.pts, n);
    lv_obj_set_style_line_width(line, 3, 0);
    lv_obj_set_style_line_color(line, C_TEXT, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    g.hold[0] = {px(t), py(prev)};
    g.hold[1] = {px(span), py(prev)};
    lv_obj_t *hl = lv_line_create(g.box);
    lv_line_set_points(hl, g.hold, 2);
    lv_obj_set_style_line_width(hl, 3, 0);
    lv_obj_set_style_line_color(hl, C_TEXT, 0);
    lv_obj_set_style_line_dash_width(hl, 6, 0);
    lv_obj_set_style_line_dash_gap(hl, 6, 0);
    char hold[32];
    if (p.stopAtWeightG > 0) snprintf(hold, sizeof(hold), "holds until %.0f g", (double)p.stopAtWeightG);
    else                     snprintf(hold, sizeof(hold), "holds");
    lv_obj_t *hlab = mk_label(g.box, hold, FONT_XXS, C_DIM);
    lv_obj_set_pos(hlab, px(t) + 4, py(prev) - 18 < Y ? py(prev) + 6 : py(prev) - 18);
  }
  char secs[12]; snprintf(secs, sizeof(secs), "%d s", total);
  lv_obj_t *sl = mk_label(g.box, secs, FONT_XS, C_DIM);
  lv_obj_align(sl, LV_ALIGN_BOTTOM_RIGHT, -4, -4);
}

// ---- profile list ----
static void show_detail();

static void list_row_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0) g_listSel[0] = 0;
  else snprintf(g_listSel, sizeof(g_listSel), "%s", g_plist.names[i]);
  g_detailValid = false;
  g_deleteArmed = false;
  if (g_listSel[0]) net_request_profile(g_listSel);
  // rows show which one is chosen
  for (uint32_t c = 0; c < lv_obj_get_child_cnt(g_listBox); c++) {
    lv_obj_t *row = lv_obj_get_child(g_listBox, c);
    const bool on = (lv_obj_t *)lv_event_get_current_target(e) == row;
    lv_obj_set_style_border_width(row, on ? 3 : 1, 0);
    lv_obj_set_style_border_color(row, on ? C_BLUE : C_BORDER, 0);
  }
  show_detail();
}

static void add_row(const char *title, const char *sub, bool inUse, bool chosen, int index) {
  lv_obj_t *row = lv_obj_create(g_listBox);
  lv_obj_set_size(row, 372, 62);
  lv_obj_set_style_radius(row, 14, 0);
  lv_obj_set_style_bg_color(row, C_CARD, 0);
  lv_obj_set_style_border_width(row, chosen ? 3 : 1, 0);
  lv_obj_set_style_border_color(row, chosen ? C_BLUE : C_BORDER, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(row, list_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)index);
  lv_obj_t *t = mk_label(row, title, FONT_S, C_TEXT);
  lv_obj_set_pos(t, 14, 9);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t, inUse ? 250 : 340);
  lv_obj_t *s = mk_label(row, sub, FONT_XS, C_DIM);
  lv_obj_set_pos(s, 14, 34);
  if (inUse) {
    lv_obj_t *tag = lv_obj_create(row);
    lv_obj_set_size(tag, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(tag, C_GREEN, 0);
    lv_obj_set_style_radius(tag, 8, 0);
    lv_obj_set_style_border_width(tag, 0, 0);
    lv_obj_set_style_pad_hor(tag, 8, 0);
    lv_obj_set_style_pad_ver(tag, 4, 0);
    lv_obj_clear_flag(tag, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(tag, LV_ALIGN_TOP_RIGHT, -10, 10);
    mk_label(tag, "IN USE", FONT_XS, C_WHITE);
  }
}

static void rebuild_list() {
  lv_obj_clean(g_listBox);
  for (int i = 0; i <= g_plist.count; i++) {                 // Maintenance, Classic, then the rest (Skorch, V1.4.14)
    if (i == g_plist.builtIn) add_row("Classic", "Controls page settings", g_plist.selected[0] == 0, g_listSel[0] == 0, -1);
    if (i == g_plist.count) break;
    add_row(g_plist.names[i], i < g_plist.builtIn ? "30" DEG "C, for working on the machine" : "", strcmp(g_plist.names[i], g_plist.selected) == 0, strcmp(g_plist.names[i], g_listSel) == 0, i);
  }
}

// Built into the machine (Maintenance): it can be copied, not edited or deleted.
static bool is_built_in(const char *name) {
  for (int i = 0; i < g_plist.builtIn; i++) if (strcmp(g_plist.names[i], name) == 0) return true;
  return false;
}

static void show_detail() {
  const bool classic = (g_listSel[0] == 0);
  const bool inUse = classic ? (g_plist.selected[0] == 0) : (strcmp(g_listSel, g_plist.selected) == 0);
  lv_label_set_text(btn_label(g_btnUse), inUse ? "IN USE" : "USE THIS");
  lv_obj_set_style_bg_color(g_btnUse, inUse ? C_BTN : C_GREEN, 0);
  lv_obj_set_style_text_color(btn_label(g_btnUse), inUse ? C_DIM : C_WHITE, 0);
  set_can_tap(g_btnUse, !inUse);
  lv_label_set_text(btn_label(g_btnDelete), "DELETE");
  if (classic) {
    set_text(g_pName, "Classic");
    set_text(g_pInfo, "The Controls page settings");
    set_text(g_pSteps, "Pre-infusion, bloom, pressure and brew weight\nfrom the Controls page, as before profiles.");
    lv_obj_add_flag(g_listGraph.box, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_btnEdit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_btnCopy, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_btnDelete, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const bool fixed = is_built_in(g_listSel);
  set_shown(g_btnEdit, !fixed);
  lv_obj_clear_flag(g_btnCopy, LV_OBJ_FLAG_HIDDEN);
  set_shown(g_btnDelete, !fixed);
  set_text(g_pName, g_listSel);
  if (!g_detailValid) {
    set_text(g_pInfo, "Loading...");
    set_text(g_pSteps, "");
    lv_obj_add_flag(g_listGraph.box, LV_OBJ_FLAG_HIDDEN);
    set_enabled(g_btnEdit, false);
    set_enabled(g_btnCopy, false);
    return;
  }
  set_enabled(g_btnEdit, true);
  set_enabled(g_btnCopy, true);
  char b[96];
  if (g_detail.stopAtWeightG > 0)
    snprintf(b, sizeof(b), "%.0f" DEG "C   |   stop at %.0f g   |   then %s", (double)g_detail.temperatureC,
             (double)g_detail.stopAtWeightG, g_detail.rampDownAtWeight ? "ramp down" : "dump the pressure");
  else
    snprintf(b, sizeof(b), "%.0f" DEG "C   |   no weight stop", (double)g_detail.temperatureC);
  set_text(g_pInfo, b);
  static char steps[640];
  steps[0] = 0;
  const int shown = g_detail.stepCount > 5 ? 4 : g_detail.stepCount;
  for (int i = 0; i < shown; i++) {
    const ProfileStep &s = g_detail.steps[i];
    char line[96], st[72];
    step_text(s, st, sizeof(st), false);
    snprintf(line, sizeof(line), "%sStep %d   %s", i ? "\n" : "", i + 1, st);   // numbered, never named
    strncat(steps, line, sizeof(steps) - strlen(steps) - 1);
  }
  if (shown < g_detail.stepCount) {
    char more[32]; snprintf(more, sizeof(more), "\n... and %d more", g_detail.stepCount - shown);
    strncat(steps, more, sizeof(steps) - strlen(steps) - 1);
  }
  set_text(g_pSteps, steps);
  lv_obj_clear_flag(g_listGraph.box, LV_OBJ_FLAG_HIDDEN);
  draw_graph(g_listGraph, g_detail, -1);
}

// ---- editor ----
static void open_step_panel(int i);
static void refresh_editor();

static void editor_open(const ProfileData &p, bool isNew) {
  g_edit = p;
  g_editIsNew = isNew;
  snprintf(g_editOrigName, sizeof(g_editOrigName), "%s", isNew ? "" : p.name);
  g_pendingOp = 0;
  net_clear_profile_status();
  show_page(PAGE_EDITOR);
  refresh_editor();
}

static void step_card_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0) {                                   // "+ Add step": a copy of the last one, then open it
    if (g_edit.stepCount >= PROFILE_MAX_STEPS) return;
    ProfileStep s;
    if (g_edit.stepCount > 0) { s = g_edit.steps[g_edit.stepCount - 1]; s.name[0] = 0; s.untilPressureBar = 0; s.untilWeightG = 0; }
    s.seconds = 10;                              // a new step always starts at 10 s
    g_edit.steps[g_edit.stepCount++] = s;
    refresh_editor();
    open_step_panel(g_edit.stepCount - 1);
    return;
  }
  open_step_panel(i);
}

static void rebuild_cards() {
  lv_obj_clean(g_eCards);
  for (int i = 0; i <= g_edit.stepCount; i++) {
    const bool add = (i == g_edit.stepCount);
    if (add && g_edit.stepCount >= PROFILE_MAX_STEPS) break;
    lv_obj_t *c = lv_obj_create(g_eCards);
    lv_obj_set_size(c, 176, 118);
    lv_obj_set_style_radius(c, 16, 0);
    lv_obj_set_style_bg_color(c, C_CARD, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_event_cb(c, step_card_cb, LV_EVENT_CLICKED, (void *)(intptr_t)(add ? -1 : i));
    if (add) {
      lv_obj_set_style_border_width(c, 2, 0);
      lv_obj_set_style_border_color(c, C_BLUE, 0);
      lv_obj_t *p = mk_label(c, "+", FONT_XL, C_BLUE);
      lv_obj_align(p, LV_ALIGN_TOP_MID, 0, 22);
      lv_obj_t *a = mk_label(c, "Add step", FONT_S, C_BLUE);
      lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 66);
      continue;
    }
    const ProfileStep &s = g_edit.steps[i];
    const bool sel = (i == g_stepSel);
    lv_obj_set_style_border_width(c, sel ? 3 : 1, 0);
    lv_obj_set_style_border_color(c, sel ? C_BLUE : C_BORDER, 0);
    char t[48];
    snprintf(t, sizeof(t), "STEP %d", i + 1);   // steps are numbered, never named
    lv_obj_t *tl = mk_label(c, t, FONT_XS, sel ? C_BLUE : C_DIM);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(tl, 156);
    lv_obj_set_height(tl, 18);          // one line: a long name ends in "..." instead of wrapping onto the pressure
    lv_obj_set_pos(tl, 10, 8);
    char big[16], bar[8];
    fmt_bar(bar, sizeof(bar), s.pressureBar);
    if (s.pumpOff) snprintf(big, sizeof(big), "off");
    else           snprintf(big, sizeof(big), "%s bar", bar);
    lv_obj_t *bl = mk_label(c, big, FONT_L, C_TEXT);
    lv_obj_set_pos(bl, 10, 32);
    char sub[64], until[24] = "";
    if (s.untilPressureBar > 0) { char u[8]; fmt_bar(u, sizeof(u), s.untilPressureBar); snprintf(until, sizeof(until), "\nuntil %s bar", u); }
    else if (s.untilWeightG > 0) snprintf(until, sizeof(until), "\nuntil %.0f g", (double)s.untilWeightG);
    if (s.pumpOff) snprintf(sub, sizeof(sub), "%d s%s", s.seconds, until);
    else           snprintf(sub, sizeof(sub), "%d s, %s%s", s.seconds, s.ramp ? "ramp" : "jump", until);
    lv_obj_t *sl = mk_label(c, sub, FONT_XS, C_DIM);
    lv_obj_set_pos(sl, 10, 72);
  }
}

static void refresh_editor() {
  set_text(g_eName, g_edit.name[0] ? g_edit.name : "(tap to name it)");
  char b[16];
  snprintf(b, sizeof(b), "%.0f", (double)g_edit.temperatureC);
  set_text(g_eTemp, b);
  if (g_edit.stopAtWeightG > 0) snprintf(b, sizeof(b), "%.0f", (double)g_edit.stopAtWeightG);
  else                          snprintf(b, sizeof(b), "off");
  set_text(g_eStop, b);
  set_btn_on(g_eDump, !g_edit.rampDownAtWeight);
  set_btn_on(g_eRamp, g_edit.rampDownAtWeight);
  draw_graph(g_editGraph, g_edit, g_stepSel);
  rebuild_cards();
}

static void edit_temp_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  const int d = (int)(intptr_t)lv_event_get_user_data(e);
  g_edit.temperatureC = constrain(g_edit.temperatureC + d, g_lim.brewTemp.mn, g_lim.brewTemp.mx);
  refresh_editor();
}

static void edit_stop_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  const int d = (int)(intptr_t)lv_event_get_user_data(e);
  float v = g_edit.stopAtWeightG + d;
  if (v < 1) v = 0;                               // below 1 g: no weight stop
  g_edit.stopAtWeightG = constrain(v, 0.0f, g_lim.profileMaxWeightG);
  refresh_editor();
}

static void edit_atweight_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  g_edit.rampDownAtWeight = (bool)(intptr_t)lv_event_get_user_data(e);
  refresh_editor();
}

static bool name_taken(const char *name) {
  // the SD card ignores capitals: "Test" and "test" are the same file
  for (int i = 0; i < g_plist.count; i++) if (strcasecmp(g_plist.names[i], name) == 0) return true;
  return false;
}

static void edit_save_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_pendingOp) return;
  if (!g_edit.name[0]) { set_text(g_eMsg, "Give the profile a name first (tap the name)"); return; }
  // a new profile, or a renamed one, must not take another profile's name (it would replace it)
  const bool renamed = g_editIsNew || strcasecmp(g_edit.name, g_editOrigName) != 0;
  if (renamed && name_taken(g_edit.name)) {
    set_text(g_eMsg, "There is already a profile with that name. Change the name.");
    return;
  }
  set_text(g_eMsg, "Saving...");
  g_pendingOp = 1;
  g_pendingAt = lv_tick_get();
  net_save_profile(g_edit);
}

// ---- the step panel ----
static void refresh_step_panel() {
  if (g_stepSel < 0 || g_stepSel >= g_edit.stepCount) return;
  const ProfileStep &s = g_edit.steps[g_stepSel];
  char b[40];
  snprintf(b, sizeof(b), "Step %d   of %d", g_stepSel + 1, g_edit.stepCount);
  set_text(g_spTitle, b);
  set_btn_on(g_spPressure, !s.pumpOff);
  set_btn_on(g_spPumpOff, s.pumpOff);
  set_btn_on(g_spJump, !s.pumpOff && !s.ramp);
  set_btn_on(g_spRamp, !s.pumpOff && s.ramp);
  set_enabled(g_spJump, !s.pumpOff);
  set_enabled(g_spRamp, !s.pumpOff);
  if (s.pumpOff) snprintf(b, sizeof(b), "-");
  else fmt_bar(b, sizeof(b), s.pressureBar);
  set_text(g_spBar, b);
  snprintf(b, sizeof(b), "%d", s.seconds);
  set_text(g_spSec, b);
  if (s.untilPressureBar > 0) { char u[8]; fmt_bar(u, sizeof(u), s.untilPressureBar); snprintf(b, sizeof(b), "%s bar", u); }
  else snprintf(b, sizeof(b), "off");
  set_text(g_spUntilBar, b);
  if (s.untilWeightG > 0) snprintf(b, sizeof(b), "%.0f g", (double)s.untilWeightG);
  else snprintf(b, sizeof(b), "off");
  set_text(g_spUntilG, b);
}

static void open_step_panel(int i) {
  g_stepSel = i;
  refresh_editor();
  refresh_step_panel();
  lv_obj_clear_flag(g_spOv, LV_OBJ_FLAG_HIDDEN);
}

// what each button in the step panel does
enum { SP_PRESSURE, SP_PUMPOFF, SP_JUMP, SP_RAMP, SP_BAR_DN, SP_BAR_UP, SP_SEC_DN, SP_SEC_UP,
       SP_UBAR_DN, SP_UBAR_UP, SP_UG_DN, SP_UG_UP, SP_LEFT, SP_RIGHT, SP_DELETE, SP_DONE };

static void step_panel_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  const int what = (int)(intptr_t)lv_event_get_user_data(e);
  const bool repeatable = (what >= SP_BAR_DN && what <= SP_UG_UP);
  if (!(code == LV_EVENT_SHORT_CLICKED || (repeatable && code == LV_EVENT_LONG_PRESSED_REPEAT))) return;
  if (g_stepSel < 0 || g_stepSel >= g_edit.stepCount) return;
  ProfileStep &s = g_edit.steps[g_stepSel];
  switch (what) {
    case SP_PRESSURE: s.pumpOff = false; break;
    case SP_PUMPOFF:  s.pumpOff = true; break;
    case SP_JUMP:     s.ramp = false; break;
    case SP_RAMP:     s.ramp = true; break;
    case SP_BAR_DN:   s.pressureBar = constrain(s.pressureBar - 0.5f, 1.0f, 12.0f); break;
    case SP_BAR_UP:   s.pressureBar = constrain(s.pressureBar + 0.5f, 1.0f, 12.0f); break;
    case SP_SEC_DN:   s.seconds = constrain(s.seconds - 1, 1, 90); break;
    case SP_SEC_UP:   s.seconds = constrain(s.seconds + 1, 1, 90); break;
    case SP_UBAR_DN:  s.untilPressureBar = s.untilPressureBar <= 0.5f ? 0 : s.untilPressureBar - 0.5f; break;
    case SP_UBAR_UP:  s.untilPressureBar = s.untilPressureBar <= 0 ? (s.pumpOff ? 3.0f : s.pressureBar)
                                                                   : constrain(s.untilPressureBar + 0.5f, 0.5f, 12.0f); break;
    case SP_UG_DN:    s.untilWeightG = s.untilWeightG <= 1 ? 0 : s.untilWeightG - 1; break;
    case SP_UG_UP:    s.untilWeightG = s.untilWeightG <= 0 ? 10.0f : constrain(s.untilWeightG + 1, 1.0f, g_lim.profileMaxWeightG); break;
    case SP_LEFT:
    case SP_RIGHT: {
      const int j = g_stepSel + (what == SP_LEFT ? -1 : 1);
      if (j < 0 || j >= g_edit.stepCount) return;
      ProfileStep tmp = g_edit.steps[j];
      g_edit.steps[j] = g_edit.steps[g_stepSel];
      g_edit.steps[g_stepSel] = tmp;
      g_stepSel = j;
      break;
    }
    case SP_DELETE:
      if (g_edit.stepCount <= 1) return;                     // a profile keeps at least one step
      for (int k = g_stepSel; k < g_edit.stepCount - 1; k++) g_edit.steps[k] = g_edit.steps[k + 1];
      g_edit.stepCount--;
      g_stepSel = -1;
      lv_obj_add_flag(g_spOv, LV_OBJ_FLAG_HIDDEN);
      refresh_editor();
      return;
    case SP_DONE:
      g_stepSel = -1;
      lv_obj_add_flag(g_spOv, LV_OBJ_FLAG_HIDDEN);
      refresh_editor();
      return;
  }
  refresh_step_panel();
  refresh_editor();
}

static lv_obj_t *sp_btn(lv_obj_t *box, const char *t, int x, int y, int w, int h, int what, bool blue, const lv_font_t *f) {
  return mk_btn(box, t, x, y, w, h, blue ? C_BLUE : C_BTN, blue ? C_WHITE : C_TEXT, f, step_panel_cb, (void *)(intptr_t)what);
}

static lv_obj_t *sp_value(lv_obj_t *box, int x, int y, const lv_font_t *f) {
  lv_obj_t *l = mk_label(box, "", f, C_TEXT);
  lv_obj_set_width(l, 190);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(l, x, y);
  return l;
}

static lv_obj_t *mk_overlay() {
  lv_obj_t *ov = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(ov, 0, 0);
  lv_obj_set_size(ov, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(ov, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(ov, LV_OPA_50, 0);
  lv_obj_set_style_border_width(ov, 0, 0);
  lv_obj_set_style_radius(ov, 0, 0);
  lv_obj_set_style_pad_all(ov, 0, 0);
  lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(ov, LV_OBJ_FLAG_HIDDEN);
  return ov;
}

static void build_step_panel() {
  g_spOv = mk_overlay();
  lv_obj_t *b = mk_card(g_spOv, 112, 84, 800, 500);
  g_spTitle = mk_label(b, "", FONT_L, C_TEXT);
  lv_obj_set_pos(g_spTitle, 24, 18);
  lv_obj_t *l;
  l = mk_label(b, "THE PUMP", FONT_S, C_DIM);       lv_obj_set_pos(l, 24, 76);
  g_spPressure = sp_btn(b, "Pressure", 24, 98, 170, 54, SP_PRESSURE, true, FONT_M);
  g_spPumpOff  = sp_btn(b, "Pump off", 204, 98, 170, 54, SP_PUMPOFF, false, FONT_M);
  l = mk_label(b, "GET THERE BY", FONT_S, C_DIM);   lv_obj_set_pos(l, 420, 76);
  g_spJump = sp_btn(b, "Jump", 420, 98, 170, 54, SP_JUMP, false, FONT_M);
  g_spRamp = sp_btn(b, "Ramp", 600, 98, 170, 54, SP_RAMP, true, FONT_M);
  l = mk_label(b, "PRESSURE  bar", FONT_S, C_DIM);  lv_obj_set_pos(l, 24, 178);
  sp_btn(b, LV_SYMBOL_MINUS, 24, 200, 80, 64, SP_BAR_DN, false, FONT_L);
  g_spBar = sp_value(b, 104, 216, FONT_L);
  sp_btn(b, LV_SYMBOL_PLUS, 294, 200, 80, 64, SP_BAR_UP, true, FONT_L);
  l = mk_label(b, "TIME  seconds", FONT_S, C_DIM);  lv_obj_set_pos(l, 420, 178);
  sp_btn(b, LV_SYMBOL_MINUS, 420, 200, 80, 64, SP_SEC_DN, false, FONT_L);
  g_spSec = sp_value(b, 500, 216, FONT_L);
  sp_btn(b, LV_SYMBOL_PLUS, 690, 200, 80, 64, SP_SEC_UP, true, FONT_L);
  l = mk_label(b, "END EARLY WHEN PRESSURE REACHES", FONT_S, C_DIM); lv_obj_set_pos(l, 24, 290);
  sp_btn(b, LV_SYMBOL_MINUS, 24, 312, 80, 54, SP_UBAR_DN, false, FONT_L);
  g_spUntilBar = sp_value(b, 104, 330, FONT_M);
  sp_btn(b, LV_SYMBOL_PLUS, 294, 312, 80, 54, SP_UBAR_UP, true, FONT_L);
  l = mk_label(b, "END EARLY WHEN THE CUP HOLDS", FONT_S, C_DIM); lv_obj_set_pos(l, 420, 290);
  sp_btn(b, LV_SYMBOL_MINUS, 420, 312, 80, 54, SP_UG_DN, false, FONT_L);
  g_spUntilG = sp_value(b, 500, 330, FONT_M);
  sp_btn(b, LV_SYMBOL_PLUS, 690, 312, 80, 54, SP_UG_UP, true, FONT_L);
  sp_btn(b, LV_SYMBOL_LEFT " MOVE", 24, 416, 110, 60, SP_LEFT, false, FONT_M);
  sp_btn(b, "MOVE " LV_SYMBOL_RIGHT, 144, 416, 110, 60, SP_RIGHT, false, FONT_M);
  lv_obj_t *del = mk_btn(b, "DELETE STEP", 264, 416, 150, 60, C_CARD, C_RED, FONT_M, step_panel_cb, (void *)(intptr_t)SP_DELETE);
  lv_obj_set_style_border_width(del, 2, 0);
  lv_obj_set_style_border_color(del, C_RED, 0);
  mk_btn(b, "DONE", 590, 416, 180, 60, C_GREEN, C_WHITE, FONT_M, step_panel_cb, (void *)(intptr_t)SP_DONE);
}

// ---- the name keyboard ----
static void kb_cb(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_READY) {
    const char *t = lv_textarea_get_text(g_kbText);
    while (*t == ' ') t++;                                      // no leading spaces
    snprintf(g_edit.name, sizeof(g_edit.name), "%s", t);
    size_t n = strlen(g_edit.name);
    while (n > 0 && g_edit.name[n - 1] == ' ') g_edit.name[--n] = 0;   // nor trailing ones
    lv_obj_add_flag(g_kbOv, LV_OBJ_FLAG_HIDDEN);
    refresh_editor();
  } else if (code == LV_EVENT_CANCEL) {
    lv_obj_add_flag(g_kbOv, LV_OBJ_FLAG_HIDDEN);
  }
}

static void build_keyboard() {
  g_kbOv = mk_overlay();
  lv_obj_set_style_bg_opa(g_kbOv, LV_OPA_90, 0);          // the title is on the dark part: keep the page behind out of it
  lv_obj_t *l = mk_label(g_kbOv, "PROFILE NAME  (letters, digits, spaces, - _ .)", FONT_S, C_WHITE);
  lv_obj_set_pos(l, 112, 120);
  g_kbText = lv_textarea_create(g_kbOv);
  lv_obj_set_pos(g_kbText, 112, 150);
  lv_obj_set_size(g_kbText, 800, 64);
  lv_textarea_set_one_line(g_kbText, true);
  lv_textarea_set_max_length(g_kbText, PROFILE_NAME_MAX);
  lv_textarea_set_accepted_chars(g_kbText, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.");
  lv_obj_set_style_text_font(g_kbText, FONT_L, 0);
  lv_obj_set_style_bg_color(g_kbText, C_CARD, 0);           // light or dark, not the library's own colours
  lv_obj_set_style_text_color(g_kbText, C_TEXT, 0);
  lv_obj_set_style_border_color(g_kbText, C_BORDER, 0);
  lv_obj_t *kb = lv_keyboard_create(g_kbOv);
  lv_obj_set_style_bg_color(kb, C_BG, 0);
  lv_obj_set_style_bg_color(kb, C_BTN, LV_PART_ITEMS);
  lv_obj_set_style_text_color(kb, C_TEXT, LV_PART_ITEMS);
  lv_obj_set_size(kb, SCR_W, 300);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_keyboard_set_textarea(kb, g_kbText);
  lv_obj_add_event_cb(kb, kb_cb, LV_EVENT_ALL, NULL);
}

static void edit_name_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  lv_textarea_set_text(g_kbText, g_edit.name);
  lv_obj_clear_flag(g_kbOv, LV_OBJ_FLAG_HIDDEN);
}

// ---- templates and new profiles ----
static ProfileStep mk_step(const char *name, float bar, int s, bool ramp, float untilBar, float untilG, bool off) {
  ProfileStep st;
  snprintf(st.name, sizeof(st.name), "%s", name);
  st.pressureBar = bar; st.seconds = s; st.ramp = ramp; st.untilPressureBar = untilBar; st.untilWeightG = untilG; st.pumpOff = off;
  return st;
}

// All at 90 C, a good middle ground (Skorch, V1.4.14): about 93 for light roasts, 88 for dark.
static ProfileData mk_template(int which) {
  ProfileData p;
  p.stepCount = 0;
  switch (which) {
    case 0:   // Blooming
      snprintf(p.name, sizeof(p.name), "Blooming");
      p.temperatureC = 90; p.stopAtWeightG = 36; p.rampDownAtWeight = true;
      p.steps[p.stepCount++] = mk_step("Pre-infusion", 3, 8, false, 3, 0, false);
      p.steps[p.stepCount++] = mk_step("Bloom", 0, 5, false, 0, 0, true);
      p.steps[p.stepCount++] = mk_step("", 10, 5, true, 0, 0, false);
      p.steps[p.stepCount++] = mk_step("", 7, 5, true, 0, 0, false);
      break;
    case 1:   // Lever: a high start, then a slow decline
      snprintf(p.name, sizeof(p.name), "Lever");
      p.temperatureC = 90; p.stopAtWeightG = 36; p.rampDownAtWeight = false;
      p.steps[p.stepCount++] = mk_step("Pre-infusion", 3, 8, false, 3, 0, false);
      p.steps[p.stepCount++] = mk_step("Peak", 9, 6, true, 0, 0, false);
      p.steps[p.stepCount++] = mk_step("Decline", 6, 25, true, 0, 0, false);
      break;
    case 2:   // Turbo: low pressure, fast and long ratio
      snprintf(p.name, sizeof(p.name), "Turbo");
      p.temperatureC = 90; p.stopAtWeightG = 45; p.rampDownAtWeight = false;
      p.steps[p.stepCount++] = mk_step("", 6, 30, false, 0, 0, false);
      break;
    default:  // Simple: pre-infusion, then 9 bar
      snprintf(p.name, sizeof(p.name), "Simple");
      p.temperatureC = 90; p.stopAtWeightG = 36; p.rampDownAtWeight = false;
      p.steps[p.stepCount++] = mk_step("Pre-infusion", 3, 8, false, 0, 0, false);
      p.steps[p.stepCount++] = mk_step("", 9, 30, false, 0, 0, false);
      break;
  }
  return p;
}

static void tpl_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const int which = (int)(intptr_t)lv_event_get_user_data(e);
  lv_obj_add_flag(g_tplOv, LV_OBJ_FLAG_HIDDEN);
  if (which >= 0) editor_open(mk_template(which), true);
}

static void build_templates() {
  g_tplOv = mk_overlay();
  lv_obj_t *b = mk_card(g_tplOv, 262, 110, 500, 400);
  lv_obj_t *t = mk_label(b, "START FROM A TEMPLATE", FONT_S, C_DIM);
  lv_obj_set_pos(t, 24, 18);
  const char *names[4] = {"Blooming  (bloom, then 10 to 7 bar)", "Lever  (9 bar, declining to 6)", "Turbo  (6 bar, long ratio)", "Simple  (pre-infusion, then 9 bar)"};
  for (int i = 0; i < 4; i++) mk_btn(b, names[i], 24, 50 + i * 70, 452, 58, C_BTN, C_TEXT, FONT_M, tpl_cb, (void *)(intptr_t)i);
  mk_btn(b, "CANCEL", 326, 330, 150, 50, C_CARD, C_DIM, FONT_M, tpl_cb, (void *)(intptr_t)-1);
}

// ---- the Profiles page buttons ----
static void prof_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_pendingOp) return;
  const int what = (int)(intptr_t)lv_event_get_user_data(e);
  if (what != 3) g_deleteArmed = false;
  switch (what) {
    case 0: {                                                  // + NEW
      ProfileData p = mk_template(3);
      snprintf(p.name, sizeof(p.name), "New profile");
      editor_open(p, true);
      break;
    }
    case 1: lv_obj_clear_flag(g_tplOv, LV_OBJ_FLAG_HIDDEN); break;   // FROM TEMPLATE
    case 2:                                                     // USE THIS
      set_text(g_pMsg, "");
      g_pendingOp = 3;
      g_pendingAt = lv_tick_get();
      net_select_profile(g_listSel);
      break;
    case 3:                                                     // DELETE (tap twice)
      if (!g_deleteArmed) {
        g_deleteArmed = true;
        g_deleteArmedAt = lv_tick_get();
        lv_label_set_text(btn_label(g_btnDelete), "SURE?");
      } else {
        g_deleteArmed = false;
        g_pendingOp = 2;
        g_pendingAt = lv_tick_get();
        net_delete_profile(g_listSel);
      }
      break;
    case 4: if (g_detailValid) editor_open(g_detail, false); break;   // EDIT
    case 5:                                                     // COPY
      if (g_detailValid) {
        ProfileData p = g_detail;
        char n[PROFILE_NAME_MAX + 1];
        snprintf(n, sizeof(n), "%.35s copy", g_detail.name);
        snprintf(p.name, sizeof(p.name), "%s", n);
        editor_open(p, true);
      }
      break;
  }
}

static void build_profiles_page(lv_obj_t *page) {
  lv_obj_t *l = mk_card(page, 10, 10, 396, 516);
  lv_obj_t *t = mk_label(l, "PROFILES", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  g_listBox = lv_obj_create(l);
  lv_obj_set_pos(g_listBox, 0, 38);
  lv_obj_set_size(g_listBox, 394, 392);
  lv_obj_set_style_bg_opa(g_listBox, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_listBox, 0, 0);
  lv_obj_set_style_pad_hor(g_listBox, 11, 0);
  lv_obj_set_style_pad_ver(g_listBox, 4, 0);
  lv_obj_set_style_pad_row(g_listBox, 10, 0);
  lv_obj_set_flex_flow(g_listBox, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(g_listBox, LV_DIR_VER);
  mk_btn(l, "+ NEW", 12, 440, 180, 62, C_BLUE, C_WHITE, FONT_M, prof_btn_cb, (void *)(intptr_t)0);
  mk_btn(l, "FROM TEMPLATE", 204, 440, 180, 62, C_BTN, C_TEXT, FONT_M, prof_btn_cb, (void *)(intptr_t)1);

  lv_obj_t *r = mk_card(page, 416, 10, 598, 516);
  g_pName = mk_label(r, "", FONT_L, C_TEXT);
  lv_obj_set_pos(g_pName, 20, 16);
  lv_label_set_long_mode(g_pName, LV_LABEL_LONG_DOT);
  lv_obj_set_width(g_pName, 556);
  g_pInfo = mk_label(r, "", FONT_S, C_DIM);
  lv_obj_set_pos(g_pInfo, 20, 58);
  g_listGraph.box = mk_plain(r, 10, 86, 578, 220, C_CARD, LV_OPA_TRANSP);
  g_listGraph.w = 578; g_listGraph.h = 220;
  g_pSteps = mk_label(r, "", FONT_XS, C_TEXT);
  lv_obj_set_pos(g_pSteps, 20, 316);
  g_pMsg = mk_label(r, "", FONT_XS, C_RED);
  lv_obj_align(g_pMsg, LV_ALIGN_TOP_RIGHT, -16, 64);
  g_btnUse = mk_btn(r, "USE THIS", 16, 438, 200, 62, C_GREEN, C_WHITE, FONT_M, prof_btn_cb, (void *)(intptr_t)2);
  g_btnEdit = mk_btn(r, "EDIT", 228, 438, 110, 62, C_BTN, C_TEXT, FONT_M, prof_btn_cb, (void *)(intptr_t)4);
  g_btnCopy = mk_btn(r, "COPY", 350, 438, 110, 62, C_BTN, C_TEXT, FONT_M, prof_btn_cb, (void *)(intptr_t)5);
  g_btnDelete = mk_btn(r, "DELETE", 472, 438, 110, 62, C_CARD, C_RED, FONT_M, prof_btn_cb, (void *)(intptr_t)3);
  lv_obj_set_style_border_width(g_btnDelete, 2, 0);
  lv_obj_set_style_border_color(g_btnDelete, C_RED, 0);

  build_templates();
  rebuild_list();
  show_detail();
}

static void build_editor_page(lv_obj_t *page) {
  lv_obj_t *h = mk_card(page, 10, 10, 1004, 76);
  lv_obj_t *l;
  l = mk_label(h, "NAME", FONT_S, C_DIM); lv_obj_set_pos(l, 16, 8);
  lv_obj_t *nb = lv_obj_create(h);
  lv_obj_set_pos(nb, 16, 30);
  lv_obj_set_size(nb, 250, 38);
  lv_obj_set_style_radius(nb, 10, 0);
  lv_obj_set_style_bg_color(nb, C_CARD, 0);
  lv_obj_set_style_border_width(nb, 1, 0);
  lv_obj_set_style_border_color(nb, C_BORDER, 0);
  lv_obj_set_style_pad_all(nb, 0, 0);
  lv_obj_clear_flag(nb, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(nb, edit_name_cb, LV_EVENT_CLICKED, NULL);
  g_eName = mk_label(nb, "", FONT_S, C_TEXT);
  lv_label_set_long_mode(g_eName, LV_LABEL_LONG_DOT);
  lv_obj_set_width(g_eName, 228);
  lv_obj_align(g_eName, LV_ALIGN_LEFT_MID, 10, 0);

  // each label is centred over the controls it names; - value + sit close together
  l = mk_label(h, "TEMP " DEG "C", FONT_S, C_DIM); lv_obj_set_width(l, 128); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(l, 290, 8);
  mk_btn(h, LV_SYMBOL_MINUS, 290, 30, 44, 38, C_BTN, C_TEXT, FONT_S, edit_temp_cb, (void *)(intptr_t)-1);
  g_eTemp = mk_label(h, "", FONT_S, C_TEXT); lv_obj_set_width(g_eTemp, 40); lv_obj_set_style_text_align(g_eTemp, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(g_eTemp, 334, 40);
  mk_btn(h, LV_SYMBOL_PLUS, 374, 30, 44, 38, C_BLUE, C_WHITE, FONT_S, edit_temp_cb, (void *)(intptr_t)1);
  l = mk_label(h, "STOP AT g", FONT_S, C_DIM); lv_obj_set_width(l, 128); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(l, 444, 8);
  mk_btn(h, LV_SYMBOL_MINUS, 444, 30, 44, 38, C_BTN, C_TEXT, FONT_S, edit_stop_cb, (void *)(intptr_t)-1);
  g_eStop = mk_label(h, "", FONT_S, C_TEXT); lv_obj_set_width(g_eStop, 40); lv_obj_set_style_text_align(g_eStop, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(g_eStop, 488, 40);
  mk_btn(h, LV_SYMBOL_PLUS, 528, 30, 44, 38, C_BLUE, C_WHITE, FONT_S, edit_stop_cb, (void *)(intptr_t)1);
  l = mk_label(h, "AT THE WEIGHT", FONT_S, C_DIM); lv_obj_set_width(l, 222); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(l, 598, 8);
  g_eDump = mk_btn(h, "Dump", 598, 30, 98, 38, C_BTN, C_TEXT, FONT_S, edit_atweight_cb, (void *)(intptr_t)0);
  g_eRamp = mk_btn(h, "Ramp down", 702, 30, 118, 38, C_BLUE, C_WHITE, FONT_S, edit_atweight_cb, (void *)(intptr_t)1);
  mk_btn(h, "BACK", 834, 14, 74, 50, C_BTN, C_TEXT, FONT_M, open_profiles_cb, NULL);   // back to the list, changes dropped
  g_eSave = mk_btn(h, "SAVE", 916, 14, 74, 50, C_GREEN, C_WHITE, FONT_M, edit_save_cb, NULL);

  lv_obj_t *gc = mk_card(page, 10, 96, 1004, 250);
  g_editGraph.box = mk_plain(gc, 0, 6, 1004, 240, C_CARD, LV_OPA_TRANSP);
  g_editGraph.w = 1000; g_editGraph.h = 240;
  g_eMsg = mk_label(gc, "", FONT_XS, C_RED);
  lv_obj_align(g_eMsg, LV_ALIGN_TOP_RIGHT, -16, 8);

  lv_obj_t *sc = mk_card(page, 10, 356, 1004, 170);
  l = mk_label(sc, "STEPS   (tap one to change it, swipe for more)", FONT_S, C_DIM); lv_obj_set_pos(l, 16, 10);
  g_eCards = lv_obj_create(sc);
  lv_obj_set_pos(g_eCards, 0, 36);
  lv_obj_set_size(g_eCards, 1002, 132);
  lv_obj_set_style_bg_opa(g_eCards, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_eCards, 0, 0);
  lv_obj_set_style_pad_hor(g_eCards, 12, 0);
  lv_obj_set_style_pad_ver(g_eCards, 2, 0);
  lv_obj_set_style_pad_column(g_eCards, 12, 0);
  lv_obj_set_flex_flow(g_eCards, LV_FLEX_FLOW_ROW);
  lv_obj_set_scroll_dir(g_eCards, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(g_eCards, LV_SCROLLBAR_MODE_OFF);

  build_step_panel();
  build_keyboard();
}

// The Profiles page has opened: fetch the list (and the chosen profile)
static void profiles_on_show() {
  g_pendingOp = 0;
  g_deleteArmed = false;
  if (g_pMsg) set_text(g_pMsg, "");
  net_request_profile_list();
  if (g_listSel[0]) net_request_profile(g_listSel);
}

// Every tick while a profile page is open: new data from the machine, and the
// result of a save, delete or select.
static void profiles_tick() {
  if (g_curPage != PAGE_PROFILES && g_curPage != PAGE_EDITOR) return;
  static ProfileList l;
  if (net_get_profile_list(l, g_plistVersion)) {
    g_plist = l;
    g_plistVersion = l.version;
    if (!g_listSelSet) {                                        // first time: the profile in use
      g_listSelSet = true;
      snprintf(g_listSel, sizeof(g_listSel), "%s", g_plist.selected);
      g_detailValid = false;
      if (g_listSel[0]) net_request_profile(g_listSel);
    }
    if (g_curPage == PAGE_PROFILES) { rebuild_list(); show_detail(); }
  }
  static ProfileData p;
  if (net_get_profile(p, g_detailVersion) && strcmp(p.name, g_listSel) == 0) {
    g_detail = p;
    g_detailValid = true;
    if (g_curPage == PAGE_PROFILES) show_detail();
  }
  if (g_deleteArmed && lv_tick_elaps(g_deleteArmedAt) > 3000) {   // the second tap did not come
    g_deleteArmed = false;
    lv_label_set_text(btn_label(g_btnDelete), "DELETE");
  }
  if (!g_pendingOp) return;
  char why[96];
  const int st = net_profile_status(why, sizeof(why));
  if ((st == PROF_BUSY || st == PROF_IDLE) && lv_tick_elaps(g_pendingAt) > 12000) {   // no answer: let them try again
    set_text(g_pendingOp == 1 ? g_eMsg : g_pMsg, "Not done: no answer from the machine. Try again.");
    g_pendingOp = 0;
    net_clear_profile_status();
    return;
  }
  if (st == PROF_BUSY || st == PROF_IDLE) return;
  const int op = g_pendingOp;
  g_pendingOp = 0;
  net_clear_profile_status();
  if (st == PROF_FAILED) {
    char b[128];
    snprintf(b, sizeof(b), "Not done: %s", why);
    set_text(op == 1 ? g_eMsg : g_pMsg, b);
    return;
  }
  if (op == 1) {                                                // saved: back to the list, on it
    snprintf(g_listSel, sizeof(g_listSel), "%s", g_edit.name);
    g_detail = g_edit;
    g_detailValid = true;
    set_text(g_eMsg, "");
    show_page(PAGE_PROFILES);
    if (g_pMsg) set_text(g_pMsg, "");
  } else if (op == 2) {                                         // deleted: back to Classic in the list
    g_listSel[0] = 0;
    g_detailValid = false;
  } else if (op == 3 && g_curPage == PAGE_PROFILES) {           // in use: straight back to Brew
    show_page(PAGE_BREW);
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
#define SCREEN_WIFI_ALERT_AFTER_MS 20000   // "No Wi-Fi" waits longer: joining after a restart can take a while
#define ALERT_REMEMBER         30
#define KEY_NO_WIFI            0xFFFFFF01u
#define KEY_NO_MACHINE         0xFFFFFF02u
#define KEY_OWN_WIFI           0xFFFFFF03u    // the machine is on its own network (amber, OK)
#define KEY_HOME_BACK          0xFFFFFF04u    // your Wi-Fi is back: switch? (amber, STAY / SWITCH BACK)

struct PopupItem { uint32_t key; char code[16]; char title[48]; char advice[256]; bool latched; bool scale; bool wifi; bool amber; bool question; };
// scale: E10, with Continue; wifi: No Wi-Fi, with Change Wi-Fi; amber: the machine's Wi-Fi
// (not an error); question: your Wi-Fi is back, STAY or SWITCH BACK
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
#define SHOT_LONGEST_MS 90000            // the machine ends every shot by then (its kMaxShotMs)
static bool      g_lostShot = false;     // out of reach, and a shot was running when it last answered
static uint32_t  g_lastAnswerAt = 0;
static uint32_t  g_offlineSince = 0;
static uint32_t  g_screenAlertKey = 0;   // the screen note queued (KEY_NO_WIFI / KEY_NO_MACHINE), 0 none
static uint32_t  g_screenCond = 0;       // what is wrong now (same keys), since g_offlineSince
static lv_obj_t *g_popBox = NULL;
static lv_obj_t *g_popOv, *g_popCode, *g_popTitle, *g_popAdvice, *g_popNote, *g_popOk, *g_popContinue;
static int32_t   g_popIndex = 0;        // the pop-up's place among the top layer's overlays when built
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
  // E10 (scale problem): OK on the left, CONTINUE WITH SHOT on the right.
  // No Wi-Fi: OK on the left, CHANGE WI-FI on the right.
  // Your Wi-Fi is back: STAY on the left, SWITCH BACK on the right.
  const lv_color_t col = p.amber ? C_AMBER : C_RED;
  lv_obj_set_style_border_color(g_popBox, col, 0);
  lv_obj_set_style_text_color(g_popCode, col, 0);
  lv_obj_set_style_bg_color(g_popOk, col, 0);
  set_text(btn_label(g_popOk), p.question ? "STAY" : "OK");
  const bool two = p.scale || p.wifi || p.question;
  lv_obj_set_pos(g_popOk, two ? 40 : 220, 262);
  lv_obj_set_width(g_popOk, two ? 180 : 200);
  set_text(btn_label(g_popContinue), p.question ? "SWITCH BACK" : p.wifi ? "CHANGE WI-FI" : "CONTINUE WITH SHOT");
  lv_obj_set_style_bg_color(g_popContinue, (p.wifi || p.question) ? C_BLUE : C_GREEN, 0);
  if (two) lv_obj_clear_flag(g_popContinue, LV_OBJ_FLAG_HIDDEN);
  else     lv_obj_add_flag(g_popContinue, LV_OBJ_FLAG_HIDDEN);
  // The machine's alerts come in front of every overlay opened since (Wi-Fi setup, step panel,
  // keyboards, templates), so an error is never hidden (SC-02). The screen's own notes keep
  // their old place behind those: a slow join in Wi-Fi setup is not covered by "No Wi-Fi".
  if (p.key < KEY_NO_WIFI) lv_obj_move_foreground(g_popOv);
  else                     lv_obj_move_to_index(g_popOv, g_popIndex);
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
  p.scale = strcmp(code, "ERROR E10") == 0;
  p.wifi = key == KEY_NO_WIFI;
  p.amber = key == KEY_OWN_WIFI || key == KEY_HOME_BACK;
  p.question = key == KEY_HOME_BACK;
  if (g_popN == 1) popup_show_next();
}

static void popup_ok_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_popN == 0) return;
  if (g_popQ[0].question) net_send_command("wifiStayOwn");   // asked again next time your Wi-Fi comes back
  else                    alert_remember(g_popQ[0].key);
  popup_remove(0);
  popup_show_next();
}

// E10: start the pump without the scale (predicted weight once it is set up on the
// machine, otherwise no weight stop for this shot).
// No Wi-Fi: open the Wi-Fi setup screen.
static void popup_continue_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_popN == 0) return;
  if (g_popQ[0].question) {
    // switch back. The screen must know your Wi-Fi to follow the machine there.
    if (net_wifi_saved(NULL, 0)) net_send_command("wifiUseHome");
    else                          wifi_open_note("First choose your home Wi-Fi here, so the screen can follow the machine back to it. Then tap SWITCH BACK again.");
  } else {
    if (g_popQ[0].wifi) wifi_open();
    else                net_send_command("continueShot");
    alert_remember(g_popQ[0].key);
  }
  popup_remove(0);
  popup_show_next();
}

static void message_show_next() {
  if (g_msgN == 0) { g_msgShowing = false; lv_obj_add_flag(g_msgBox, LV_OBJ_FLAG_HIDDEN); return; }
  const AlertInfo m = g_msgQ[0];
  for (int j = 0; j < g_msgN - 1; j++) g_msgQ[j] = g_msgQ[j + 1];
  g_msgN--;
  char b[320];                                   // code + title + advice always fit
  if (m.kind == ALERT_HEADS_UP) snprintf(b, sizeof(b), "%s  %s. %s", m.code, m.title, m.advice);
  else                          snprintf(b, sizeof(b), "%s", m.title);
  set_text(g_msgLbl, b);
  lv_obj_set_style_border_color(g_msgBox, m.kind == ALERT_HEADS_UP ? C_AMBER : C_GREEN, 0);
  // at the top, just under the top bar, or under the banner if that is showing
  const bool bannerShown = !lv_obj_has_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(g_msgBox, LV_ALIGN_TOP_MID, 0, BAR_H + (bannerShown ? 48 : 8));
  lv_obj_move_foreground(g_msgBox);              // over any overlay opened since (SC-02)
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
  g_popIndex = (int32_t)lv_obj_get_index(g_popOv);
  lv_obj_set_pos(g_popOv, 0, 0);
  lv_obj_set_size(g_popOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_popOv, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(g_popOv, LV_OPA_50, 0);
  lv_obj_set_style_border_width(g_popOv, 0, 0);
  lv_obj_set_style_radius(g_popOv, 0, 0);
  lv_obj_clear_flag(g_popOv, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *box = lv_obj_create(g_popOv);
  g_popBox = box;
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
  g_popOk = mk_btn(box, "OK", 220, 262, 200, 66, C_RED, C_WHITE, FONT_L, popup_ok_cb, NULL);
  g_popContinue = mk_btn(box, "CONTINUE WITH SHOT", 240, 262, 360, 66, C_GREEN, C_WHITE, FONT_M, popup_continue_cb, NULL);
  lv_obj_add_flag(g_popContinue, LV_OBJ_FLAG_HIDDEN);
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

// The screen's own problems: "No Wi-Fi" pops up if it lasts SCREEN_WIFI_ALERT_AFTER_MS (joining
// after a restart can take a while), "Machine not found" if it lasts SCREEN_ALERT_AFTER_MS. Each
// closes by itself once it is no longer true: when Wi-Fi joins, "No Wi-Fi" goes (and "Machine not
// found" follows if the machine still isn't there); when the machine answers, both go.
static void screen_alert_drop() {
  if (!g_screenAlertKey) return;
  for (int i = g_popN - 1; i >= 0; i--) {
    if (g_popQ[i].key != g_screenAlertKey) continue;
    popup_remove(i);
    if (i == 0) popup_show_next();                // it was the one on show
  }
  g_screenAlertKey = 0;
}

static void alerts_screen_tick(bool online, int link) {
  if (g_lostShot && !g_screenAlertKey) { g_offlineSince = lv_tick_get(); return; }   // the banner says it; no "check it is switched on" over a shot
  if (online) {
    g_offlineSince = 0;
    g_screenCond = 0;
    if (g_screenAlertKey) {
      screen_alert_drop();
      alert_forget(KEY_NO_WIFI);
      alert_forget(KEY_NO_MACHINE);
    }
    return;
  }
  // What is wrong now: nothing to say while no Wi-Fi is set (the Wi-Fi setup screen asks instead)
  const uint32_t cond = link == NET_NO_WIFI_SET ? 0 : link == NET_WIFI_DOWN ? KEY_NO_WIFI : KEY_NO_MACHINE;
  if (cond != g_screenCond) {                     // it changed: the old note is out of date
    g_screenCond = cond;
    g_offlineSince = lv_tick_get();
    if (g_screenAlertKey && g_screenAlertKey != cond) screen_alert_drop();
  }
  if (!cond || g_screenAlertKey == cond) return;
  const uint32_t wait = cond == KEY_NO_WIFI ? SCREEN_WIFI_ALERT_AFTER_MS : SCREEN_ALERT_AFTER_MS;
  if (lv_tick_elaps(g_offlineSince) < wait) return;
  g_screenAlertKey = cond;
  if (cond == KEY_NO_WIFI) {
    char ssid[33], advice[224];
    net_wifi_saved(ssid, sizeof(ssid));
    snprintf(advice, sizeof(advice), "The screen can't join %s. Check the router is on. "
             "If the Wi-Fi name or password has changed, tap CHANGE WI-FI.", ssid);
    popup_queue(KEY_NO_WIFI, "SCREEN", "No Wi-Fi", advice, false);
  } else
    popup_queue(KEY_NO_MACHINE, "SCREEN", "Machine not found",
                "Wi-Fi is fine, but the screen can't reach the coffee machine\n(" MACHINE_HOST "). "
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
    } else if (e.kind != ALERT_GOOD_NEWS || !steam_card_says(e.number)) {
      message_queue(e);
    }
  }
  g_alertSeenId = g_al.lastId;
  g_alertFirst = false;

  // E10 closes by itself once it is no longer active (brew switch off, or continued elsewhere)
  for (int i = g_popN - 1; i >= 0; i--) {
    if (!g_popQ[i].scale) continue;
    bool still = false;
    for (int k = 0; k < g_al.activeCount; k++) if (g_al.active[k].id == g_popQ[i].key) still = true;
    if (!still) {
      popup_remove(i);
      if (i == 0) popup_show_next();
    }
  }
}

// "Machine not found" counts down to the photo frame (when it will start: photos on the card)
static void photo_countdown_tick() {
  if (g_popN == 0 || g_popQ[0].key != KEY_NO_MACHINE || lv_obj_has_flag(g_popOv, LV_OBJ_FLAG_HIDDEN)) return;
  const int s = photos_starts_in_s();
  char b[48] = "";
  if (s > 0) snprintf(b, sizeof(b), "Photos in %d s", s);
  set_text(g_popNote, b);
}

static void alerts_tick(bool online, int link) {
  alerts_screen_tick(online, link);
  photo_countdown_tick();
  if (online) alerts_machine_tick();
  if (g_msgShowing && lv_tick_elaps(g_msgShownAt) >= ALERT_MESSAGE_MS) message_show_next();
}

// Contact lost while a shot was running: the machine carries on without the screen, so say that, and whether it will stop by
// itself, instead of "can't reach the machine" (Skorch, 2026-12-24: his screen lost the machine, it looked as if the shot had
// run for ages, and he switched it off 3 s before its weight stop). The rest of the data is the last answer.
static void lost_shot_tick(const MachineData &d, bool online) {
  if (online) g_lastAnswerAt = lv_tick_get();
  g_lostShot = !online && d.shotRunning && !test_card_open() && lv_tick_elaps(g_lastAnswerAt) < SHOT_LONGEST_MS;
}

static void lost_shot_text(const MachineData &d, char *b, size_t n) {
  const bool stops = !d.flushMode && d.weightSource > 0 && !d.weightStopOff && d.targetweight > 0;
  if (stops) snprintf(b, n, "LOST CONTACT.  The shot is still running and will stop by itself at %.0f g.", (double)d.targetweight);
  else       snprintf(b, n, "LOST CONTACT.  The %s is still running. Switch it off by hand.", d.flushMode ? "flush" : "shot");
}

static void ui_tick(lv_timer_t *t) {
  MachineData d;
  bool online = net_get_data(d);
  int link = net_link_state();
  lost_shot_tick(d, online);
  alerts_tick(online, link);
  wifi_tick(link, d, online);
  profiles_tick();
  calib_tick();
  apply_limits();
  g_brewingNow = online && d.brewOn;
  flush_tick(d, online);
  steam_tick(d, online);
  predict_tick(d, online);
  pw_learn_tick(d, online);
  opv_tick();
  pwc_tick();
  relay_tick(d, online);
  maint_tick(d, online);
  tank_tick(d, online);
  inst_tick();
  photos_tick(online || g_lostShot);

  // connection indicator and banner (red strip of the machine's active errors while online)
  if (online) {
    set_bg(g_dot, C_GREEN);
    set_text(g_lblConn, net_on_own() ? "Discreet AP" : "Online");   // on the machine's own network (access point)
    if (g_al.activeCount > 0) {
      char b[200] = "";
      for (int i = 0; i < g_al.activeCount; i++) {
        size_t n = strlen(b);
        snprintf(b + n, sizeof(b) - n, "%s%s %s", i ? "    |    " : "", g_al.active[i].code, g_al.active[i].title);
      }
      set_bg(g_banner, C_RED);
      set_fg(g_bannerLbl, C_WHITE);
      set_text(g_bannerLbl, b);
      set_shown(g_banner, true);
    } else {
      lv_obj_add_flag(g_banner, LV_OBJ_FLAG_HIDDEN);
    }
  } else if (g_lostShot) {
    set_bg(g_dot, C_AMBER);
    set_text(g_lblConn, link == NET_WIFI_DOWN ? "No Wi-Fi" : "No machine");
    set_bg(g_banner, C_AMBER);
    set_fg(g_bannerLbl, lv_color_hex(0x1F2933));
    char b[112];
    lost_shot_text(d, b, sizeof(b));
    set_text(g_bannerLbl, b);
    set_shown(g_banner, true);
  } else if (link == NET_WIFI_DOWN || link == NET_NO_WIFI_SET) {
    set_bg(g_dot, C_RED);
    set_text(g_lblConn, "No Wi-Fi");
    set_bg(g_banner, C_RED);
    set_fg(g_bannerLbl, C_WHITE);
    char b[120], ssid[33];
    if (link == NET_NO_WIFI_SET) snprintf(b, sizeof(b), "NO WI-FI SET UP  -  tap here to choose your network");
    else { net_wifi_saved(ssid, sizeof(ssid)); snprintf(b, sizeof(b), "NO WI-FI  -  joining %s ...  (tap to change)", ssid); }
    set_text(g_bannerLbl, b);
    set_shown(g_banner, true);
  } else {
    set_bg(g_dot, C_AMBER);
    set_text(g_lblConn, "No machine");
    set_bg(g_banner, C_AMBER);
    set_fg(g_bannerLbl, lv_color_hex(0x1F2933));
    set_text(g_bannerLbl, "WI-FI OK  -  can't reach the coffee machine (" MACHINE_HOST ")");
    set_shown(g_banner, true);
  }

  // A shot runs while the machine says the brew switch is on, and a new one starts
  // only when the switch goes from off to on. (It used to be guessed from the
  // timer, so a second or two without replies mid-shot wiped the graph.) While
  // the machine is out of reach, the last answer stands.
  const bool shotActive = online ? d.brewOn && !d.steamHold : g_wasShot;   // (steam on: the switch starts nothing)

  if (online) {
    update_brew(d, shotActive);
    if (g_pageBuilt[1]) update_controls(d);
    if (shotActive && !g_wasShot) { clear_chart(); g_weightLine = WL_WAIT; }   // brew switch on: empty pressure and weight lines
    if (lv_tick_elaps(g_lastChartPush) >= CHART_SAMPLE_MS) {   // fixed rate, so the setting is in real seconds
      g_lastChartPush = lv_tick_get();
      push_chart(d, shotActive);
      steam_point(d);
    }
    g_wasShot = shotActive;
  }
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

// ------------------------------------------------------------ Wi-Fi setup ----
// Full screen: the networks the screen can see (strongest first). Tap one, type its
// password on the keyboard, and the screen joins it and keeps it (net_wifi_set).
// Opens by itself when no Wi-Fi is saved yet; also from Defaults > WI-FI, the red
// "No Wi-Fi" banner and the No Wi-Fi pop-up. Built the first time it is opened.
#define WIFI_JOIN_TIMEOUT_MS 15000
#define WIFI_SEND_TIMEOUT_MS 15000     // MACHINE WI-FI: the machine out of reach this long, and nothing sent
static lv_obj_t *g_wfOv = NULL, *g_wfList, *g_wfStatus, *g_wfNow, *g_wfTitle, *g_wfMachineBtn;
// MACHINE WI-FI (machine V2.2.1): the list sets the machine's Wi-Fi instead of the screen's.
// The machine tries it at once; once it has joined, the screen moves to it too.
enum { WFM_OFF = 0, WFM_PICK, WFM_SENDING, WFM_TRYING, WFM_FOLLOWING };
static int       g_wfm = WFM_OFF;
static uint32_t  g_wfmTryId = 0, g_wfmAt = 0;
static lv_obj_t *g_wfKbOv, *g_wfKbTitle, *g_wfPass;
static WifiNetwork g_wfNets[WIFI_SCAN_MAX];
static bool      g_wfScanning = false, g_wfJoining = false, g_wfAutoShown = false, g_wfNoteShown = false;
// Opened by itself (nothing saved, no network found for 30 s) and not touched yet: it looks
// again every 15 s, and closes by itself once the machine's own network shows up (V1.3.2).
static bool      g_wfAutoOpen = false;
static uint32_t  g_wfAutoScanAt = 0;
static uint32_t  g_wfJoinAt = 0, g_wfCloseAt = 0;
static char      g_wfChosen[33] = "";

static bool wifi_is_open() { return g_wfOv && !lv_obj_has_flag(g_wfOv, LV_OBJ_FLAG_HIDDEN); }

static void wf_status(const char *t, lv_color_t c) {
  lv_obj_set_style_text_color(g_wfStatus, c, 0);
  set_text(g_wfStatus, t);
}

static void wf_scan() {
  lv_obj_clean(g_wfList);
  net_wifi_scan();
  g_wfScanning = true;
  if (!g_wfJoining) wf_status("Looking for Wi-Fi networks...", C_TEXT);
}

static void wifi_close() {
  if (!g_wfOv) return;
  lv_obj_add_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(g_wfOv, LV_OBJ_FLAG_HIDDEN);
  g_wfJoining = false;
  g_wfCloseAt = 0;
  if (g_wfm == WFM_SENDING) net_machine_wifi_cancel();   // closed before it went: it must not go later by itself
  g_wfm = WFM_OFF;
  net_wifi_setup_mode(false);
}

static void wf_join(const char *ssid, const char *pass) {
  if (g_wfm == WFM_PICK) {                              // for the machine
    net_machine_wifi(ssid, pass);
    g_wfm = WFM_SENDING;
    g_wfmAt = lv_tick_get();
    wf_status("Sending it to the machine...", C_TEXT);
    return;
  }
  net_wifi_set(ssid, pass);
  g_wfJoining = true;
  g_wfJoinAt = lv_tick_get();
  char b[80];
  snprintf(b, sizeof(b), "Joining %s ...", ssid);
  wf_status(b, C_TEXT);
}

static void wf_net_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_wfJoining || g_wfm > WFM_PICK) return;
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  g_wfAutoOpen = false;                                // the user is choosing: leave it open
  if (strcmp(g_wfNets[i].ssid, OWN_WIFI_NAME) == 0) {   // not a home network: the screen joins it by itself
    wf_status("That is the coffee machine's own network. The screen joins it by itself when it needs to. "
              "Pick your home Wi-Fi, or tap CLOSE.", C_TEXT);
    return;
  }
  snprintf(g_wfChosen, sizeof(g_wfChosen), "%s", g_wfNets[i].ssid);
  if (g_wfNets[i].open) { wf_join(g_wfChosen, ""); return; }
  char b[64];
  snprintf(b, sizeof(b), "PASSWORD FOR  %s", g_wfChosen);
  set_text(g_wfKbTitle, b);
  lv_textarea_set_text(g_wfPass, "");
  lv_obj_clear_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
}

static void wf_kb_cb(lv_event_t *e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_READY) {
    lv_obj_add_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
    wf_join(g_wfChosen, lv_textarea_get_text(g_wfPass));
  } else if (code == LV_EVENT_CANCEL) {
    lv_obj_add_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
  }
}

static void wf_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const intptr_t which = (intptr_t)lv_event_get_user_data(e);
  if (which == 0)      wf_scan();
  else if (which == 2) wifi_open_machine();
  else                 wifi_close();
}

static void wf_fill(int n) {
  lv_obj_clean(g_wfList);
  for (int i = 0; i < n; i++) {
    lv_obj_t *r = mk_btn(g_wfList, "", 0, 0, 620, 64, C_BTN, C_TEXT, FONT_M, wf_net_cb, (void *)(intptr_t)i);
    lv_obj_t *l = btn_label(r);
    lv_label_set_text(l, g_wfNets[i].ssid);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, 420);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 8, 0);
    const int rssi = g_wfNets[i].rssi;
    char s[32];
    snprintf(s, sizeof(s), "%s%s", rssi >= -60 ? "strong" : rssi >= -72 ? "good" : "weak",
             strcmp(g_wfNets[i].ssid, OWN_WIFI_NAME) == 0 ? ",  the machine" : g_wfNets[i].open ? ",  no password" : "");
    lv_obj_t *sl = mk_label(r, s, FONT_S, C_DIM);
    lv_obj_align(sl, LV_ALIGN_RIGHT_MID, -8, 0);
  }
}

static void wf_build() {
  g_wfOv = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(g_wfOv, 0, 0);
  lv_obj_set_size(g_wfOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_wfOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_wfOv, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(g_wfOv, 0, 0);
  lv_obj_set_style_radius(g_wfOv, 0, 0);
  lv_obj_set_style_pad_all(g_wfOv, 0, 0);
  lv_obj_clear_flag(g_wfOv, LV_OBJ_FLAG_SCROLLABLE);

  g_wfTitle = mk_label(g_wfOv, "", FONT_L, C_TEXT);
  lv_obj_set_pos(g_wfTitle, 40, 28);
  g_wfNow = mk_label(g_wfOv, "", FONT_S, C_TEXT);
  lv_obj_set_pos(g_wfNow, 40, 72);                      // two lines: what to do, then who is on what (wf_where)
  lv_label_set_long_mode(g_wfNow, LV_LABEL_LONG_DOT);
  lv_obj_set_size(g_wfNow, 944, 40);

  g_wfList = lv_obj_create(g_wfOv);
  lv_obj_set_pos(g_wfList, 40, 120);
  lv_obj_set_size(g_wfList, 640, 456);
  lv_obj_set_style_bg_opa(g_wfList, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_wfList, 0, 0);
  lv_obj_set_style_pad_all(g_wfList, 0, 0);
  lv_obj_set_style_pad_row(g_wfList, 10, 0);
  lv_obj_set_flex_flow(g_wfList, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(g_wfList, LV_DIR_VER);

  mk_btn(g_wfOv, "SCAN AGAIN", 712, 120, 272, 70, C_BLUE, C_WHITE, FONT_M, wf_btn_cb, (void *)(intptr_t)0);
  mk_btn(g_wfOv, "CLOSE", 712, 202, 272, 70, C_BTN, C_TEXT, FONT_M, wf_btn_cb, (void *)(intptr_t)1);
  g_wfMachineBtn = mk_btn(g_wfOv, "MACHINE WI-FI", 712, 284, 272, 70, C_TEAL, C_WHITE, FONT_M, wf_btn_cb, (void *)(intptr_t)2);
  g_wfStatus = mk_label(g_wfOv, "", FONT_S, C_TEXT);
  lv_label_set_long_mode(g_wfStatus, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_wfStatus, 272);
  lv_obj_set_pos(g_wfStatus, 712, 376);

  // the password keyboard, over the list
  g_wfKbOv = mk_overlay();
  lv_obj_set_style_bg_opa(g_wfKbOv, LV_OPA_90, 0);        // the title and the hint are on the dark part: keep the list behind out of them
  g_wfKbTitle = mk_label(g_wfKbOv, "", FONT_S, C_WHITE);
  lv_obj_set_pos(g_wfKbTitle, 112, 104);
  g_wfPass = lv_textarea_create(g_wfKbOv);
  lv_obj_set_pos(g_wfPass, 112, 134);
  lv_obj_set_size(g_wfPass, 800, 64);
  lv_textarea_set_one_line(g_wfPass, true);
  lv_textarea_set_max_length(g_wfPass, 63);
  lv_obj_set_style_text_font(g_wfPass, FONT_L, 0);
  lv_obj_set_style_bg_color(g_wfPass, C_CARD, 0);
  lv_obj_set_style_text_color(g_wfPass, C_TEXT, 0);
  lv_obj_set_style_border_color(g_wfPass, C_BORDER, 0);
  lv_obj_t *h = mk_label(g_wfKbOv, "Capitals count. Tap the tick to join, or the keyboard key to go back.", FONT_XS, C_WHITE);
  lv_obj_set_pos(h, 112, 208);
  lv_obj_t *kb = lv_keyboard_create(g_wfKbOv);
  lv_obj_set_style_bg_color(kb, C_BG, 0);
  lv_obj_set_style_bg_color(kb, C_BTN, LV_PART_ITEMS);
  lv_obj_set_style_text_color(kb, C_TEXT, LV_PART_ITEMS);
  lv_obj_set_size(kb, SCR_W, 300);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_keyboard_set_textarea(kb, g_wfPass);
  lv_obj_add_event_cb(kb, wf_kb_cb, LV_EVENT_ALL, NULL);
}

// Under the title, kept up to date while it is open: what to choose, and which Wi-Fi the screen and the machine
// have now (Skorch, 2026-12-23: "so we know what Wi-Fi the machine is trying to connect to"; machine V2.4.0).
static void wf_where(const MachineData &d, bool online) {
  char ssid[33], me[64], it[150], b[380];
  if (net_wifi_saved(ssid, sizeof(ssid))) snprintf(me, sizeof(me), "The screen uses %s.", ssid);
  else snprintf(me, sizeof(me), "The screen has no Wi-Fi yet.");
  it[0] = 0;
  if (!online)                      snprintf(it, sizeof(it), "The screen can't see the machine at the moment.");
  else if (d.wifiTryState == 1)     snprintf(it, sizeof(it), "The machine is joining %s.", d.wifiHome);
  else if (d.wifiMode == 0 && d.wifiHome[0]) snprintf(it, sizeof(it), "The machine is on %s.", d.wifiHome);
  else if (d.wifiMode == 1 && !d.wifiHome[0] && !strcmp(d.wifiReason, "notSet")) snprintf(it, sizeof(it), "The machine has no Wi-Fi yet, so it runs its own.");
  else if (d.wifiMode == 1 && d.wifiHome[0]) snprintf(it, sizeof(it), d.wifiHomeBack ? "The machine can see %s again, but still runs its own Wi-Fi." : "The machine can't join %s, so it runs its own Wi-Fi.", d.wifiHome);
  const bool machine = g_wfMachineBtn && lv_obj_has_flag(g_wfMachineBtn, LV_OBJ_FLAG_HIDDEN);      // which of the two pages this is
  snprintf(b, sizeof(b), "%s\n%s   %s", machine ? "Choose the Wi-Fi for the coffee machine. The screen moves to it too." : "Choose the same network as the coffee machine.",
           machine ? it : me, machine ? me : it);
  set_text(g_wfNow, b);
}

static void wifi_open() {
  if (!g_wfOv) wf_build();
  g_wfAutoOpen = false;                                // opened by the user (the automatic open sets it after)
  set_text(g_wfTitle, LV_SYMBOL_WIFI "  SCREEN WI-FI");
  lv_obj_clear_flag(g_wfMachineBtn, LV_OBJ_FLAG_HIDDEN);
  g_wfm = WFM_OFF;
  g_wfJoining = false;
  g_wfCloseAt = 0;
  lv_obj_add_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(g_wfOv, LV_OBJ_FLAG_HIDDEN);
  net_wifi_setup_mode(true);
  wf_scan();
}

// MACHINE WI-FI: the same list, but for the coffee machine. The screen stays connected to
// the machine meanwhile (no setup mode), and saves the same network once the machine has joined.
static void wifi_open_machine() {
  if (!g_wfOv) wf_build();
  g_wfAutoOpen = false;
  lv_obj_clear_flag(g_wfOv, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(g_wfKbOv, LV_OBJ_FLAG_HIDDEN);
  set_text(g_wfTitle, LV_SYMBOL_WIFI "  MACHINE WI-FI");
  lv_obj_add_flag(g_wfMachineBtn, LV_OBJ_FLAG_HIDDEN);
  g_wfJoining = false;
  g_wfCloseAt = 0;
  net_wifi_setup_mode(false);
  MachineData d;
  if (!net_get_data(d)) {
    g_wfm = WFM_OFF;
    lv_obj_clean(g_wfList);
    wf_status("The screen can't reach the machine, so it can't set its Wi-Fi. Wait until it shows Online or Discreet AP.", C_RED);
    return;
  }
  g_wfm = WFM_PICK;
  wf_scan();
}

// Opens Wi-Fi setup with a note in place of "Looking for Wi-Fi networks...".
static void wifi_open_note(const char *note) {
  wifi_open();
  wf_status(note, C_AMBER);
  g_wfNoteShown = true;
}

static void banner_cb(lv_event_t *e) {
  (void)e;
  const int link = net_link_state();
  if (link == NET_WIFI_DOWN || link == NET_NO_WIFI_SET) wifi_open();
}

// The machine's own network (machine V2.2.0): an amber box (OK) while it is on it, and
// the question when your Wi-Fi is back (STAY / SWITCH BACK). Both close by themselves
// once they no longer apply.
static void popup_drop(uint32_t key) {
  for (int i = g_popN - 1; i >= 0; i--) {
    if (g_popQ[i].key != key) continue;
    popup_remove(i);
    if (i == 0) popup_show_next();
  }
}

// S2 (Skorch, 2026-12-18): the own network keeps its public default password, and each message says so.
static void wifi_machine_tick(const MachineData &d, bool online) {
  if (!online || d.wifiMode < 0) return;               // not reachable, or an older machine
  if (d.wifiMode == 1) {
    const char *title, *advice;
    if (strcmp(d.wifiReason, "notSet") == 0) {
      title = "Machine's own Wi-Fi";
      advice = "No Wi-Fi is set up, so the machine runs its own network, Discreet Coffee. Its password is the public default. "
               "To join your Wi-Fi: Settings, WI-FI, then MACHINE WI-FI.";
    } else if (strcmp(d.wifiReason, "dropped") == 0) {
      title = "Your Wi-Fi dropped";
      advice = "So the machine started its own network, Discreet Coffee. Its password is the public default. "
               "It keeps trying your Wi-Fi, and asks before going back.";
    } else {
      title = "Couldn't join your Wi-Fi";
      advice = "So the machine started its own network, Discreet Coffee. Its password is the public default. "
               "Check the Wi-Fi name and password in the machine's config.json.";
    }
    popup_queue(KEY_OWN_WIFI, "WI-FI", title, advice, false);
  } else {                                             // back on your Wi-Fi: show it again next time
    popup_drop(KEY_OWN_WIFI);
    alert_forget(KEY_OWN_WIFI);
  }
  if (d.wifiHomeBack)
    popup_queue(KEY_HOME_BACK, "WI-FI", "Your Wi-Fi is back",
                "Switch the machine back to your Wi-Fi? This closes its own network, Discreet Coffee, "
                "and the screen follows it.", false);
  else
    popup_drop(KEY_HOME_BACK);
}

// MACHINE WI-FI: follows the machine's try (/api/status "wifi": tryId, tryState).
static void wf_machine_tick(const MachineData &d) {
  char b[160], m[96];
  if (g_wfm == WFM_SENDING) {
    uint32_t id = 0;
    const int s = net_machine_wifi_status(&id, m, sizeof(m));
    if (s == MW_SENT) {
      g_wfm = WFM_TRYING; g_wfmTryId = id; g_wfmAt = lv_tick_get();
      snprintf(b, sizeof(b), "The machine is joining %s ... (up to 20 s)", g_wfChosen);
      wf_status(b, C_TEXT);
    } else if (s == MW_FAILED) {
      g_wfm = WFM_PICK; net_wifi_next_clear();
      snprintf(b, sizeof(b), "Not sent: %s.", m);
      wf_status(b, C_RED);
    } else if (lv_tick_elaps(g_wfmAt) > WIFI_SEND_TIMEOUT_MS && net_machine_wifi_cancel()) {
      // it waited here for ever when the machine was out of reach, then sent it once it was back (Skorch, 2026-12-23)
      g_wfm = WFM_PICK;
      wf_status("Not sent: the screen can't reach the machine. Check it is switched on and in range, then tap the network again.", C_RED);
    } else if (lv_tick_elaps(g_wfmAt) > 4000) {
      wf_status("Looking for the machine, to send it...", C_AMBER);
    }
  } else if (g_wfm == WFM_TRYING) {
    const bool ours = d.wifiTryId == g_wfmTryId;
    if (ours && d.wifiTryState == 2) {
      g_wfm = WFM_FOLLOWING; g_wfmAt = lv_tick_get();
      net_wifi_use_next();
      snprintf(b, sizeof(b), "The machine joined %s. The screen is moving to it too...", g_wfChosen);
      wf_status(b, C_GREEN);
    } else if (ours && d.wifiTryState == 3) {
      g_wfm = WFM_PICK; net_wifi_next_clear();
      snprintf(b, sizeof(b), "The machine couldn't join %s. Check the password and try again. Nothing else changed.", g_wfChosen);
      wf_status(b, C_RED);
    } else if (lv_tick_elaps(g_wfmAt) > 45000) {
      // lost touch: the screen tries the new network itself if the machine's disappears
      g_wfm = WFM_PICK;
      wf_status("No answer from the machine. It may have moved to the new Wi-Fi: the screen will look for it there too.", C_AMBER);
    }
  } else if (g_wfm == WFM_FOLLOWING) {
    if (lv_tick_elaps(g_wfmAt) > 1500 && net_wifi_connected()) {
      g_wfm = WFM_OFF;
      snprintf(b, sizeof(b), "Done. The machine and the screen are both on %s.", g_wfChosen);
      wf_status(b, C_GREEN);
      g_wfCloseAt = lv_tick_get();
    } else if (lv_tick_elaps(g_wfmAt) > 30000) {
      g_wfm = WFM_OFF;
      snprintf(b, sizeof(b), "The machine is on %s, but the screen couldn't join it. Tap CLOSE, open WI-FI again and choose it for the screen.", g_wfChosen);
      wf_status(b, C_RED);
    }
  }
}

static uint32_t g_noWifiSetSince = 0;

static void wifi_tick(int link, const MachineData &d, bool online) {
  wifi_machine_tick(d, online);
  // nothing saved and the machine's own network not found either: ask (after 30 s, so a
  // machine that is still starting its own network gets the chance)
  if (link != NET_NO_WIFI_SET) g_noWifiSetSince = 0;
  else if (g_noWifiSetSince == 0) g_noWifiSetSince = lv_tick_get();
  if (g_noWifiSetSince && lv_tick_elaps(g_noWifiSetSince) > 30000 && !g_wfAutoShown) {
    g_wfAutoShown = true;
    wifi_open();
    g_wfAutoOpen = true;
    g_wfAutoScanAt = lv_tick_get();
  }
  if (!wifi_is_open()) { g_wfAutoOpen = false; return; }
  wf_where(d, online);
  if (g_wfAutoOpen && g_wfm == WFM_OFF && !g_wfJoining && !g_wfScanning && !g_wfCloseAt &&
      lv_tick_elaps(g_wfAutoScanAt) > 15000) {
    g_wfAutoScanAt = lv_tick_get();
    wf_scan();                                         // the machine may have started its network since
  }
  if (g_wfScanning) {
    const int n = net_wifi_scan_results(g_wfNets, WIFI_SCAN_MAX);
    if (n >= 0) {
      g_wfScanning = false;
      wf_fill(n);
      bool machineSeen = false;
      for (int i = 0; i < n; i++) if (strcmp(g_wfNets[i].ssid, OWN_WIFI_NAME) == 0) machineSeen = true;
      if (g_wfAutoOpen && machineSeen && !g_wfJoining && g_wfm == WFM_OFF) {
        g_wfAutoOpen = false;                          // the screen joins it once this closes
        wf_status("Found the coffee machine's own network. Joining it...", C_GREEN);
        g_wfCloseAt = lv_tick_get();
        return;
      }
      if (g_wfNoteShown) g_wfNoteShown = false;        // keep the note
      else if (!g_wfJoining)
        wf_status(n ? "Tap your network." : "No networks found. Move the screen nearer the router, then tap SCAN AGAIN.",
                  n ? C_TEXT : C_RED);
    }
  }
  char b[120];
  if (g_wfJoining && lv_tick_elaps(g_wfJoinAt) > 1000 && net_wifi_connected()) {
    g_wfJoining = false;
    snprintf(b, sizeof(b), "Connected to %s. Saved: the screen will use it from now on.", g_wfChosen);
    wf_status(b, C_GREEN);
    g_wfCloseAt = lv_tick_get();
  } else if (g_wfJoining && lv_tick_elaps(g_wfJoinAt) > WIFI_JOIN_TIMEOUT_MS) {
    g_wfJoining = false;
    net_wifi_cancel();                                 // back to the network that worked (if any)
    snprintf(b, sizeof(b), "Couldn't join %s. Check the password and try again.", g_wfChosen);
    wf_status(b, C_RED);
  }
  wf_machine_tick(d);
  if (g_wfCloseAt && lv_tick_elaps(g_wfCloseAt) > 2500) wifi_close();
}

// ---------------------------------------------------------------- init -----
// ------------------------------------------ predicted weight: the cup ------
// After a learning shot (Skorch, 2026-12-21; machine V2.3.12), once the brew switch is off:
// - no scale: "I predicted X g. What was in the cup?" It starts at the prediction; SAVE sends
//   it, and the machine refits its numbers at once.
// - weighed by a Bluetooth scale or the load cell: a report, the weight against the prediction (OK).
// With the first 5 shots done, I'M HAPPY saves the answer and switches learning off.
static lv_obj_t *g_pdOv = NULL, *g_pdTitle, *g_pdAim, *g_pdRow, *g_pdDiff, *g_pdNote, *g_pdSave, *g_pdSkip, *g_pdDone, *g_pdMsg, *g_pdVal;
static float     g_pdCupG = 0, g_pdPredG = 0, g_pdKey = -1;
static bool      g_pdBusy = false, g_pdReport = false, g_pdStopAfter = false;
static uint32_t  g_pdClosedAt = 0;

static void pd_show_value() {
  char b[48];
  snprintf(b, sizeof(b), "%.1f g", (double)g_pdCupG);
  set_text(g_pdVal, b);
  const float diff = roundf((g_pdCupG - g_pdPredG) * 10.0f) / 10.0f;
  if (fabsf(diff) < 0.05f) { set_fg(g_pdDiff, C_GREEN); set_text(g_pdDiff, "Spot on"); }
  else {
    snprintf(b, sizeof(b), "%.1f g %s than predicted", (double)fabsf(diff), diff > 0 ? "more" : "less");
    set_fg(g_pdDiff, C_AMBER);
    set_text(g_pdDiff, b);
  }
}

static void pd_step_cb(lv_event_t *e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  g_pdCupG += 0.5f * (float)(intptr_t)lv_event_get_user_data(e);
  if (g_pdCupG < 0) g_pdCupG = 0;
  pd_show_value();
}

// 0 SAVE (or OK on a report), 1 SKIP, 2 I'M HAPPY (save, then learning off)
static void pd_send_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || g_pdBusy) return;
  const int kind = (int)(intptr_t)lv_event_get_user_data(e);
  g_pdBusy = true;
  g_pdStopAfter = kind == 2;
  set_fg(g_pdMsg, C_DIM);
  set_text(g_pdMsg, "Saving...");
  net_predict_answer(g_pdCupG, kind == 1 || g_pdReport);
}

static void predict_build() {
  g_pdOv = mk_overlay();
  lv_obj_t *b = mk_card(g_pdOv, 162, 30, 700, 540);
  g_pdTitle = mk_label(b, "WHAT WAS IN THE CUP?", FONT_S, C_DIM);
  lv_obj_set_pos(g_pdTitle, 24, 18);
  g_pdAim = mk_label(b, "", FONT_S, C_TEXT);
  lv_label_set_long_mode(g_pdAim, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_pdAim, 652);
  lv_obj_set_pos(g_pdAim, 24, 50);
  g_pdRow = lv_obj_create(b);                                   // the - value + row (hidden on a report)
  lv_obj_remove_style_all(g_pdRow);
  lv_obj_set_pos(g_pdRow, 24, 116);
  lv_obj_set_size(g_pdRow, 652, 84);
  lv_obj_clear_flag(g_pdRow, LV_OBJ_FLAG_SCROLLABLE);
  mk_btn(g_pdRow, LV_SYMBOL_MINUS, 0, 0, 140, 80, C_BTN, C_TEXT, FONT_L, pd_step_cb, (void *)(intptr_t)-1);
  g_pdVal = mk_label(g_pdRow, "", FONT_XL, C_TEXT);
  lv_obj_align(g_pdVal, LV_ALIGN_TOP_MID, 0, 12);
  mk_btn(g_pdRow, LV_SYMBOL_PLUS, 512, 0, 140, 80, C_BLUE, C_WHITE, FONT_L, pd_step_cb, (void *)(intptr_t)1);
  g_pdDiff = mk_label(b, "", FONT_M, C_GREEN);
  lv_obj_align(g_pdDiff, LV_ALIGN_TOP_MID, 0, 208);
  g_pdNote = mk_label(b, "", FONT_XS, C_DIM);
  lv_label_set_long_mode(g_pdNote, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_pdNote, 652);
  lv_obj_set_pos(g_pdNote, 24, 248);
  g_pdSave = mk_btn(b, "SAVE", 24, 332, 652, 72, C_GREEN, C_WHITE, FONT_L, pd_send_cb, (void *)(intptr_t)0);
  g_pdSkip = mk_btn(b, "SKIP THIS SHOT", 24, 416, 260, 60, C_BTN, C_TEXT, FONT_M, pd_send_cb, (void *)(intptr_t)1);
  g_pdDone = mk_btn(b, "I'M HAPPY: STOP LEARNING", 296, 416, 380, 60, C_BLUE, C_WHITE, FONT_S, pd_send_cb, (void *)(intptr_t)2);
  g_pdMsg = mk_label(b, "", FONT_S, C_DIM);
  lv_label_set_long_mode(g_pdMsg, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_pdMsg, 652);
  lv_obj_set_pos(g_pdMsg, 24, 486);
}

static void predict_tick(const MachineData &d, bool online) {
  if (!g_pdOv) return;
  int shots = 0;
  char m[96];
  const int st = net_predict_status(&shots, m, sizeof(m));
  if (g_pdBusy && st == PRED_OK) {
    g_pdBusy = false;
    net_predict_clear();
    if (g_pdStopAfter) net_pcal_post("{\"action\":\"log\",\"on\":false}");   // I'M HAPPY: learning off
    g_pdStopAfter = false;
    set_shown(g_pdOv, false);
    g_pdKey = -1;
    g_pdClosedAt = lv_tick_get();
    return;
  }
  if (g_pdBusy && st == PRED_FAILED) {
    g_pdBusy = false;
    g_pdStopAfter = false;
    net_predict_clear();
    char b[128];
    snprintf(b, sizeof(b), "Not saved: %s", m);
    set_fg(g_pdMsg, C_RED);
    set_text(g_pdMsg, b);
  }
  if (g_pdBusy) return;
  // shown while the machine asks or reports (not mid-shot); a moment after an answer, so the old one isn't shown again
  const bool asking = d.predictAsk, reporting = d.reportPending && !asking;
  const bool show = online && (asking || reporting) && !d.brewOn && lv_tick_elaps(g_pdClosedAt) > 1500;
  if (!show) { set_shown(g_pdOv, false); g_pdKey = -1; return; }
  char b[280];
  if (d.learning) {
    int n = 0;
    if (d.weighWith == 3 && !d.learnDone) n = snprintf(b, sizeof(b), "Learning: %d of %d shots. ", d.learnShots, d.learnNeed);
    else                                n = snprintf(b, sizeof(b), "Learning is on. ");
    snprintf(b + n, sizeof(b) - n, "Pull at least %d shots before relying on predicted weight. Up to about 5 g either way is normal. "
             "Check it with scales every few weeks: if it is way off, keep weighing your shots until it is back in line.", d.learnNeed);
  } else b[0] = 0;
  set_text(g_pdNote, b);
  set_shown(g_pdDone, d.learning && d.learnDone);
  const float key = asking ? d.predictAskTargetG : 10000.0f + d.reportCupG;
  if (g_pdKey == key && !lv_obj_has_flag(g_pdOv, LV_OBJ_FLAG_HIDDEN)) return;
  g_pdKey = key;
  g_pdReport = reporting;
  set_shown(g_pdRow, !reporting);
  set_shown(g_pdDiff, !reporting);
  set_shown(g_pdSkip, !reporting);
  set_text(btn_label(g_pdSave), reporting ? "OK" : "SAVE");
  if (reporting) {
    const float off = roundf((d.reportCupG - d.reportPredictedG) * 10.0f) / 10.0f;
    char o[32];
    if (fabsf(off) < 0.05f) snprintf(o, sizeof(o), "spot on");
    else                    snprintf(o, sizeof(o), "%.1f g %s", (double)fabsf(off), off > 0 ? "under" : "over");
    set_text(g_pdTitle, "SHOT WEIGHED");
    snprintf(b, sizeof(b), "The %s weighed %.1f g in the cup. I predicted %.1f g (%s).", d.reportBy, (double)d.reportCupG, (double)d.reportPredictedG, o);
    set_text(g_pdAim, b);
  } else {
    g_pdPredG = d.predictAskTargetG;
    g_pdCupG = roundf(d.predictAskTargetG * 10.0f) / 10.0f;
    set_text(g_pdTitle, "WHAT WAS IN THE CUP?");
    snprintf(b, sizeof(b), "I predicted %.1f g. Weigh what is in the cup (not the cup itself) and set it here.", (double)d.predictAskTargetG);
    set_text(g_pdAim, b);
    pd_show_value();
  }
  set_fg(g_pdMsg, C_DIM);
  set_text(g_pdMsg, "");
  set_shown(g_pdOv, true);
}

// ----------------------------------------- the pressure sensor / OPV check ----
// The machine's opv_check (machine V2.3.7), the same as its web page opv.html:
//   I KNOW MY OPV: set it, START, brew switch on; it stops 1 bar past it and asks
//                  "did you see water?" (no: one more run 2 bar past).
//   NOT SURE:      START, brew switch on, tap WATER when water drips from the OPV's pipe:
//                  the machine works out the pressure it opened at.
// A full-screen card: the controls on the left, the pressure graph on the right.
#define OPV_MIN_BAR   6.0f
#define OPV_MAX_BAR  12.0f      // Skorch: 12 bar is the highest OPV fitted
#define OPV_PTS      300        // graph points (a reading every 0.2 s at most)
enum { OPV_NEXT_NONE = 0, OPV_NEXT_AGAIN, OPV_NEXT_USE, OPV_NEXT_FIND };
static lv_obj_t *g_opvOv = NULL, *g_opvKnownBtn, *g_opvUnsureBtn, *g_opvRow, *g_opvVal, *g_opvHint;
static lv_obj_t *g_opvStepOpv, *g_opvStepStart, *g_opvStepEnd;
static lv_obj_t *g_opvStatus, *g_opvWater, *g_opvAsk, *g_opvResult, *g_opvNext, *g_opvNow, *g_opvChart;
static lv_chart_series_t *g_opvSerP, *g_opvSerOpv, *g_opvSerTarget, *g_opvSerLine;
static bool      g_opvKnown = true, g_opvSynced = false;
static float     g_opvBar = 12.0f;
static int       g_opvRowsSeen = 0, g_opvPts = 0, g_opvLastT = -100;
static int       g_opvNextKind = OPV_NEXT_NONE;
static float     g_opvNextBar = 12.0f, g_opvNextAbove = 1.0f;
static bool      g_opvPosting = false;
static char      g_opvNote[128] = "";      // a note of the screen's own over the machine's message, for 4 s
static uint32_t  g_opvNoteAt = 0;
static void opv_note(const char *s) { snprintf(g_opvNote, sizeof(g_opvNote), "%s", s); g_opvNoteAt = lv_tick_get(); }

static void opv_show_mode() {
  set_bg(g_opvKnownBtn, g_opvKnown ? C_BLUE : C_BTN);
  set_fg(btn_label(g_opvKnownBtn), g_opvKnown ? C_WHITE : C_TEXT);
  set_bg(g_opvUnsureBtn, g_opvKnown ? C_BTN : C_BLUE);
  set_fg(btn_label(g_opvUnsureBtn), g_opvKnown ? C_TEXT : C_WHITE);
  set_shown(g_opvRow, g_opvKnown);
  set_shown(g_opvStepOpv, g_opvKnown);
  set_shown(g_opvHint, !g_opvKnown);
  set_text(g_opvStepStart, g_opvKnown ? "4  Tap START, then the brew switch within 10 s." : "3  Tap START, then the brew switch within 10 s.");
  set_text(g_opvStepEnd, g_opvKnown ? "5  It stops 1 bar past your OPV, beeps twice\n    and asks if water came out."
                                    : "4  Tap WATER the moment water drips from the\n    OPV's pipe. It lights up after the flush.");
  char b[24];
  if (fabsf(g_opvBar - roundf(g_opvBar)) < 0.05f) snprintf(b, sizeof(b), "%.0f bar", (double)g_opvBar);
  else                                            snprintf(b, sizeof(b), "%.1f bar", (double)g_opvBar);
  set_text(g_opvVal, b);
}

static void opv_send(const char *json) {
  g_opvPosting = true;
  net_opv_post(json);
}

static void opv_start(float bar, float above) {
  char j[96];
  if (g_opvKnown) snprintf(j, sizeof(j), "{\"action\":\"start\",\"opvBar\":%.1f,\"known\":true,\"aboveBar\":%.0f}", (double)bar, (double)above);
  else            snprintf(j, sizeof(j), "{\"action\":\"start\",\"known\":false}");
  opv_send(j);
}

// Switching between the two clears the last result (not while a check runs).
static void opv_mode_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  const bool k = (intptr_t)lv_event_get_user_data(e) == 1;
  if (k == g_opvKnown) return;
  g_opvKnown = k;
  opv_show_mode();
  OpvState s;
  const bool running = net_opv_get(s) && (s.armed || !strcmp(s.phase, "flush") || !strcmp(s.phase, "dump") ||
                                           !strcmp(s.phase, "settle") || !strcmp(s.phase, "climb"));
  if (!running && s.valid && s.result[0]) opv_send("{\"action\":\"reset\"}");
}

static void opv_step_cb(lv_event_t *e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
  g_opvBar += 0.5f * (float)(intptr_t)lv_event_get_user_data(e);
  if (g_opvBar < OPV_MIN_BAR) g_opvBar = OPV_MIN_BAR;
  if (g_opvBar > OPV_MAX_BAR) g_opvBar = OPV_MAX_BAR;
  opv_show_mode();
}

static void opv_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  switch ((intptr_t)lv_event_get_user_data(e)) {
    case 0: opv_start(g_opvBar, 1.0f); break;                                         // START
    case 1: opv_send("{\"action\":\"stop\"}"); break;                                  // STOP
    case 2: set_shown(g_opvWater, false); opv_send("{\"action\":\"water\"}"); break;   // WATER
    case 3: opv_send("{\"action\":\"answer\",\"water\":true}"); break;                // YES
    case 4: opv_send("{\"action\":\"answer\",\"water\":false}"); break;               // NO
    case 6:                                                                           // RESET
      g_opvNote[0] = 0;
      opv_send("{\"action\":\"reset\"}");
      break;
    case 5:                                                                           // the result's button
      if (g_opvNextKind == OPV_NEXT_AGAIN) { g_opvBar = g_opvNextBar; opv_show_mode(); opv_start(g_opvNextBar, g_opvNextAbove); }
      else if (g_opvNextKind == OPV_NEXT_USE) { g_opvKnown = true; g_opvBar = g_opvNextBar; opv_show_mode(); opv_note("Brew switch off, then START to check it"); }
      else if (g_opvNextKind == OPV_NEXT_FIND) { g_opvKnown = false; opv_show_mode(); opv_note("Brew switch off, then START"); }
      break;
  }
}

static void opv_close_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  OpvState s;
  if (net_opv_get(s) && (s.armed || !strcmp(s.phase, "flush") || !strcmp(s.phase, "dump") ||
                         !strcmp(s.phase, "settle") || !strcmp(s.phase, "climb"))) {
    net_opv_post("{\"action\":\"stop\"}");        // never leave the pump running behind a closed card
  }
  net_opv_watch(false);
  set_shown(g_opvOv, false);
}

static void opv_chart_clear() {
  lv_chart_set_all_value(g_opvChart, g_opvSerP, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_opvChart, g_opvSerOpv, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_opvChart, g_opvSerTarget, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_opvChart, g_opvSerLine, LV_CHART_POINT_NONE);
  g_opvPts = 0;
  g_opvRowsSeen = 0;
  g_opvLastT = -100;
}

static void opv_open() {
  if (!g_opvOv) return;
  g_opvNote[0] = 0;
  g_opvSynced = false;
  opv_chart_clear();
  lv_chart_refresh(g_opvChart);
  set_text(g_opvStatus, "Looking for the machine...");
  set_shown(g_opvWater, false);
  set_shown(g_opvAsk, false);
  set_shown(g_opvResult, false);
  set_shown(g_opvNext, false);
  opv_show_mode();
  net_opv_watch(true);
  set_shown(g_opvOv, true);
}

static void opv_build() {
  g_opvOv = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(g_opvOv, 0, 0);
  lv_obj_set_size(g_opvOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_opvOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_opvOv, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(g_opvOv, 0, 0);
  lv_obj_set_style_radius(g_opvOv, 0, 0);
  lv_obj_set_style_pad_all(g_opvOv, 0, 0);
  lv_obj_clear_flag(g_opvOv, LV_OBJ_FLAG_SCROLLABLE);

  // the controls
  lv_obj_t *c = mk_card(g_opvOv, 16, 16, 400, 568);
  lv_obj_t *t = mk_label(c, "PRESSURE SENSOR / OPV", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  g_opvKnownBtn  = mk_btn(c, "I KNOW MY OPV", 16, 42, 180, 50, C_BLUE, C_WHITE, FONT_S, opv_mode_cb, (void *)(intptr_t)1);
  g_opvUnsureBtn = mk_btn(c, "NOT SURE", 204, 42, 180, 50, C_BTN, C_TEXT, FONT_S, opv_mode_cb, (void *)(intptr_t)0);
  // the steps, top to bottom (Skorch, 2026-12-20): pipe, basket, (OPV), START + brew switch, then what to watch for
  lv_obj_t *s1 = mk_label(c, "1  Lift the OPV's pipe in the water tank above\n    the water line, so you can see the water.", FONT_XS, C_AMBER);
  lv_obj_set_pos(s1, 16, 104);
  lv_obj_t *s2 = mk_label(c, "2  Put the blind basket in.", FONT_XS, C_TEXT);
  lv_obj_set_pos(s2, 16, 146);
  g_opvStepOpv = mk_label(c, "3  Set your OPV:", FONT_XS, C_TEXT);
  lv_obj_set_pos(g_opvStepOpv, 16, 172);
  g_opvRow = lv_obj_create(c);                              // - 12 bar +
  lv_obj_set_pos(g_opvRow, 16, 194);
  lv_obj_set_size(g_opvRow, 368, 56);
  lv_obj_set_style_bg_opa(g_opvRow, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_opvRow, 0, 0);
  lv_obj_set_style_pad_all(g_opvRow, 0, 0);
  lv_obj_clear_flag(g_opvRow, LV_OBJ_FLAG_SCROLLABLE);
  mk_btn(g_opvRow, LV_SYMBOL_MINUS, 0, 0, 90, 56, C_BTN, C_TEXT, FONT_L, opv_step_cb, (void *)(intptr_t)-1);
  g_opvVal = mk_label(g_opvRow, "12 bar", FONT_L, C_TEXT);
  lv_obj_align(g_opvVal, LV_ALIGN_CENTER, 0, 0);
  mk_btn(g_opvRow, LV_SYMBOL_PLUS, 278, 0, 90, 56, C_BLUE, C_WHITE, FONT_L, opv_step_cb, (void *)(intptr_t)1);
  g_opvHint = mk_label(c, "No need to set it: we'll find it.", FONT_S, C_DIM);
  lv_obj_align(g_opvHint, LV_ALIGN_TOP_MID, 0, 202);
  g_opvStepStart = mk_label(c, "", FONT_XS, C_TEXT);
  lv_obj_set_pos(g_opvStepStart, 16, 256);
  lv_obj_t *wn = mk_label(c, "    The pump runs flat out for 5 s to fill the\n    OPV's pipe, a click lets the pressure out,\n    then it climbs.", FONT_XS, C_DIM);
  lv_obj_set_pos(wn, 16, 274);
  mk_btn(c, "START", 16, 332, 180, 52, C_GREEN, C_WHITE, FONT_M, opv_btn_cb, (void *)(intptr_t)0);
  mk_btn(c, "STOP", 204, 332, 180, 52, C_RED, C_WHITE, FONT_M, opv_btn_cb, (void *)(intptr_t)1);
  g_opvStepEnd = mk_label(c, "", FONT_XS, C_TEXT);
  lv_obj_set_pos(g_opvStepEnd, 16, 392);
  // what comes next, in one place: WATER (not sure), the question (known), or the result
  g_opvWater = mk_btn(c, "WATER", 16, 434, 368, 118, C_BLUE, C_WHITE, FONT_XL, opv_btn_cb, (void *)(intptr_t)2);
  g_opvAsk = lv_obj_create(c);
  lv_obj_set_pos(g_opvAsk, 16, 434);
  lv_obj_set_size(g_opvAsk, 368, 120);
  lv_obj_set_style_bg_opa(g_opvAsk, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_opvAsk, 0, 0);
  lv_obj_set_style_pad_all(g_opvAsk, 0, 0);
  lv_obj_clear_flag(g_opvAsk, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *q = mk_label(g_opvAsk, "DID YOU SEE WATER FROM THE OPV?", FONT_S, C_DIM);
  lv_obj_align(q, LV_ALIGN_TOP_MID, 0, 0);
  mk_btn(g_opvAsk, "YES", 0, 28, 180, 88, C_GREEN, C_WHITE, FONT_L, opv_btn_cb, (void *)(intptr_t)3);
  mk_btn(g_opvAsk, "NO", 188, 28, 180, 88, C_RED, C_WHITE, FONT_L, opv_btn_cb, (void *)(intptr_t)4);
  g_opvResult = mk_label(c, "", FONT_XS, C_TEXT);
  lv_label_set_long_mode(g_opvResult, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_opvResult, 368);
  lv_obj_set_pos(g_opvResult, 16, 434);
  g_opvNext = mk_btn(c, "", 16, 506, 368, 48, C_BLUE, C_WHITE, FONT_S, opv_btn_cb, (void *)(intptr_t)5);

  // the graph: 0 to 16 bar over 60 s (x in tenths of a second, y in tenths of a bar)
  lv_obj_t *g = mk_card(g_opvOv, 432, 16, 576, 568);
  lv_obj_t *gt = mk_label(g, "PRESSURE  bar", FONT_S, C_DIM);
  lv_obj_set_pos(gt, 16, 12);
  mk_btn(g, "RESET", 300, 10, 124, 52, C_AMBER, C_WHITE, FONT_M, opv_btn_cb, (void *)(intptr_t)6);
  mk_btn(g, "CLOSE", 436, 10, 124, 52, C_BTN, C_TEXT, FONT_M, opv_close_cb, NULL);
  g_opvStatus = mk_label(g, "", FONT_M, C_BLUE);              // what is happening now, and what to do
  lv_label_set_long_mode(g_opvStatus, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(g_opvStatus, 544);
  lv_obj_set_style_text_align(g_opvStatus, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(g_opvStatus, 16, 70);
  g_opvChart = lv_chart_create(g);
  lv_obj_set_pos(g_opvChart, 48, 128);
  lv_obj_set_size(g_opvChart, 512, 372);
  lv_chart_set_type(g_opvChart, LV_CHART_TYPE_SCATTER);
  lv_chart_set_point_count(g_opvChart, OPV_PTS);
  lv_chart_set_range(g_opvChart, LV_CHART_AXIS_PRIMARY_X, 0, 600);
  lv_chart_set_range(g_opvChart, LV_CHART_AXIS_PRIMARY_Y, 0, 160);
  lv_chart_set_div_line_count(g_opvChart, 5, 7);
  lv_obj_set_style_bg_opa(g_opvChart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_opvChart, 0, 0);
  lv_obj_set_style_line_color(g_opvChart, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_size(g_opvChart, 0, LV_PART_INDICATOR);              // lines, no dots
  lv_obj_set_style_line_width(g_opvChart, 3, LV_PART_ITEMS);
  g_opvSerOpv    = lv_chart_add_series(g_opvChart, C_RED, LV_CHART_AXIS_PRIMARY_Y);
  g_opvSerTarget = lv_chart_add_series(g_opvChart, C_AMBER, LV_CHART_AXIS_PRIMARY_Y);
  g_opvSerLine   = lv_chart_add_series(g_opvChart, C_TEAL, LV_CHART_AXIS_PRIMARY_Y);
  g_opvSerP      = lv_chart_add_series(g_opvChart, C_BLUE, LV_CHART_AXIS_PRIMARY_Y);
  const int pad = lv_obj_get_style_pad_left(g_opvChart, LV_PART_MAIN);   // the lines are drawn this far inside the chart
  for (int b = 0; b <= 16; b += 4) {                        // the bar scale on the left
    char s[4];
    snprintf(s, sizeof(s), "%d", b);
    lv_obj_t *l = mk_label(g, s, FONT_XS, C_DIM);
    lv_obj_set_pos(l, 18, 128 + 372 - pad - b * (372 - 2 * pad) / 16 - 9);
  }
  for (int t = 0; t <= 60; t += 20) {                       // the seconds underneath, each under its own line
    char s[8];
    snprintf(s, sizeof(s), "%d s", t);
    lv_obj_t *l = mk_label(g, s, FONT_XS, C_DIM);
    lv_obj_set_width(l, 60);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(l, 48 + pad + t * (512 - 2 * pad) / 60 - 30, 508);
  }
  g_opvNow = mk_label(g, "", FONT_S, C_TEXT);
  lv_obj_set_pos(g_opvNow, 16, 534);
  opv_chart_clear();
  lv_obj_add_flag(g_opvOv, LV_OBJ_FLAG_HIDDEN);
}

// The result and the next step, from the last check and its answer (as opv_page.js).
static void opv_result(const OpvState &s, char *out, size_t n, lv_color_t *col) {
  out[0] = 0;
  *col = C_TEXT;
  g_opvNextKind = OPV_NEXT_NONE;
  const char *spring = " This mod needs a 12 bar spring, so pressure profiles can go past 9 bar.";
  const double t = s.targetBar, o = s.opvBar;
  if (!strcmp(s.result, "noDrop")) { *col = C_RED; snprintf(out, n, "The pressure did not drop after the flush. This check needs the valve relay (version 2 board)."); return; }
  if (!strcmp(s.result, "stopped")) { snprintf(out, n, "Stopped before the end."); return; }
  if (!s.known) {
    if (!strcmp(s.result, "water")) {
      const float b = s.foundBar;
      *col = C_GREEN;
      snprintf(out, n, "Your OPV opens at about %.1f bar.%s", (double)b, b < 11 ? spring : b > 13 ? " Higher than the usual 12 bar spring." : "");
      g_opvNextKind = OPV_NEXT_USE;
      g_opvNextBar = fminf(OPV_MAX_BAR, fmaxf(OPV_MIN_BAR, roundf(b * 2) / 2));
    } else if (!strcmp(s.result, "target")) {
      *col = C_RED;
      snprintf(out, n, "No water 6 s after 12 bar. Your OPV is set above about 14 bar, likely the original spring (12 to 15 bar).%s", spring);
    } else if (!strcmp(s.result, "notReached")) {
      snprintf(out, n, "No tap in 30 s. The pressure levelled at %.1f bar: if water was coming out, that is about your OPV.", (double)s.stopBar);
      g_opvNextKind = OPV_NEXT_USE;
      g_opvNextBar = fminf(OPV_MAX_BAR, fmaxf(OPV_MIN_BAR, roundf(s.stopBar * 2) / 2));
    }
    return;
  }
  if (!s.answer) return;
  const bool yes = s.answer == 1;
  if (!strcmp(s.result, "notReached")) {
    if (yes) snprintf(out, n, "The OPV opened by %.1f bar on the sensor, below the target.", (double)s.stopBar);
    else { *col = C_RED; snprintf(out, n, "The pump could not get past %.1f bar. Check the blind basket is locked in, and try again.", (double)s.stopBar); }
    return;
  }
  if (s.aboveBar < 2) {
    if (yes) { *col = C_GREEN; snprintf(out, n, "The sensor reads right. Water by %.1f bar%s, just past your %.1f bar OPV.", t, s.predicted ? " (predicted)" : "", o); }
    else {
      *col = C_RED;
      snprintf(out, n, "No water by %.1f bar. Try once more, going 1 bar further. Brew switch off first.", t);
      g_opvNextKind = OPV_NEXT_AGAIN; g_opvNextBar = s.opvBar; g_opvNextAbove = 2;
    }
    return;
  }
  if (yes) { *col = C_GREEN; snprintf(out, n, "Water between %.1f and %.1f bar. The sensor reads about 1 bar high, or your OPV is set a little higher than %.1f bar.", o + 1, t, o); }
  else {
    *col = C_RED;
    snprintf(out, n, "No water even at %.1f bar. Are you sure your OPV is %.1f bar? Try NOT SURE to find it.", t, o);
    g_opvNextKind = OPV_NEXT_FIND;
  }
}

// Puts the 2-point line from (x0, y0) to (x1, y1) on a series (tenths of a second and of a bar).
static void opv_seg(lv_chart_series_t *ser, int x0, float y0, int x1, float y1) {
  lv_chart_set_all_value(g_opvChart, ser, LV_CHART_POINT_NONE);
  lv_chart_set_value_by_id2(g_opvChart, ser, 0, x0, (lv_coord_t)lroundf(fminf(160, fmaxf(0, y0 * 10))));
  lv_chart_set_value_by_id2(g_opvChart, ser, 1, x1, (lv_coord_t)lroundf(fminf(160, fmaxf(0, y1 * 10))));
}

static void opv_tick() {
  if (!g_opvOv || lv_obj_has_flag(g_opvOv, LV_OBJ_FLAG_HIDDEN)) return;
  char m[96];
  if (g_opvPosting) {
    const int ps = net_opv_post_status(m, sizeof(m));
    if (ps == PRED_FAILED) { char b[128]; snprintf(b, sizeof(b), "Not done: %s", m); opv_note(b); g_opvPosting = false; }
    else if (ps != PRED_OK) return;
    else g_opvPosting = false;
  }
  OpvState s;
  if (!net_opv_get(s)) return;
  if (!g_opvSynced) {                              // start from the last check's settings
    g_opvSynced = true;
    g_opvKnown = s.known;
    if (s.opvBar >= OPV_MIN_BAR && s.opvBar <= OPV_MAX_BAR) g_opvBar = s.opvBar;
    opv_show_mode();
  }
  const bool running = !strcmp(s.phase, "flush") || !strcmp(s.phase, "dump") || !strcmp(s.phase, "settle") || !strcmp(s.phase, "climb");
  if (g_opvNote[0] && lv_tick_elaps(g_opvNoteAt) < 4000) set_text(g_opvStatus, g_opvNote);
  else if (s.armed) set_text(g_opvStatus, "Now turn the brew switch on within 10 seconds, and leave it on");
  else set_text(g_opvStatus, s.message[0] && (strcmp(s.phase, "idle") || s.forgotten) ? s.message : "");
  char b[300];
  snprintf(b, sizeof(b), running ? "Brew switch %s    %.1f bar" : "Brew switch %s", s.brewSwitchOn ? "on" : "off", (double)s.pressureBar);
  set_text(g_opvNow, b);

  const bool climbing = !strcmp(s.phase, "climb");
  const bool asking = (!strcmp(s.phase, "hold") || !strcmp(s.phase, "done")) && s.known && s.answer == 0 &&
                      (!strcmp(s.result, "target") || !strcmp(s.result, "notReached"));
  lv_color_t col;
  opv_result(s, b, sizeof(b), &col);
  // not sure: WATER is there from the start, greyed until the pump starts climbing after the flush
  set_shown(g_opvWater, !g_opvKnown && !asking && !b[0]);
  if (climbing && !s.known) {
    set_can_tap(g_opvWater, true);
    set_greyed(g_opvWater, false, C_BLUE, C_WHITE);
    set_text(btn_label(g_opvWater), "WATER");
  } else {
    set_can_tap(g_opvWater, false);
    set_greyed(g_opvWater, true, C_BLUE, C_WHITE);
    set_text(btn_label(g_opvWater), running ? "WAIT..." : "WATER");
  }
  set_shown(g_opvAsk, asking);
  set_shown(g_opvResult, !asking && b[0]);
  if (b[0]) { set_text(g_opvResult, b); set_fg(g_opvResult, col); }
  set_shown(g_opvNext, !asking && g_opvNextKind != OPV_NEXT_NONE);
  if (g_opvNextKind != OPV_NEXT_NONE) {
    char lbl[40];
    if (g_opvNextKind == OPV_NEXT_AGAIN)    snprintf(lbl, sizeof(lbl), "GO 1 BAR FURTHER");
    else if (g_opvNextKind == OPV_NEXT_USE) snprintf(lbl, sizeof(lbl), "USE %.1f BAR AS MY OPV", (double)g_opvNextBar);
    else                                    snprintf(lbl, sizeof(lbl), "NOT SURE: FIND MY OPV");
    set_text(btn_label(g_opvNext), lbl);
  }

  // the graph: new readings, one every 0.2 s at most
  if (s.rowCount < g_opvRowsSeen) opv_chart_clear();          // a new run
  bool changed = false;
  int16_t tt[64], bb[64];
  for (;;) {
    const int got = net_opv_rows(g_opvRowsSeen, tt, bb, 64);
    if (got <= 0) break;
    for (int i = 0; i < got; i++) {
      if (tt[i] - g_opvLastT < 2 || g_opvPts >= OPV_PTS || tt[i] > 600) continue;
      lv_chart_set_value_by_id2(g_opvChart, g_opvSerP, g_opvPts++, tt[i], bb[i] > 160 ? 160 : bb[i]);
      g_opvLastT = tt[i];
      changed = true;
    }
    g_opvRowsSeen += got;
  }
  // the OPV and target lines, and the rise at 150 carried on past what the sensor reads
  static float lastOpv = -1, lastTarget = -1, lastSlope = -1;
  static int32_t lastStop = -2;
  const float opvLine = s.known ? s.opvBar : (!strcmp(s.result, "water") ? s.foundBar : 0);
  if (changed || opvLine != lastOpv || s.targetBar != lastTarget || s.lineSlope != lastSlope || s.stopMs != lastStop) {
    lastOpv = opvLine; lastTarget = s.targetBar; lastSlope = s.lineSlope; lastStop = s.stopMs;
    if (opvLine > 0) opv_seg(g_opvSerOpv, 0, opvLine, 600, opvLine);
    else lv_chart_set_all_value(g_opvChart, g_opvSerOpv, LV_CHART_POINT_NONE);
    if (s.known) opv_seg(g_opvSerTarget, 0, s.targetBar, 600, s.targetBar);   // Not sure has no target
    else lv_chart_set_all_value(g_opvChart, g_opvSerTarget, LV_CHART_POINT_NONE);
    if (s.lineSlope > 0 && s.climbMs >= 0) {
      const float a = s.climbMs / 1000.0f;
      const float e = (s.stopMs >= 0 ? s.stopMs / 1000.0f : g_opvLastT / 10.0f);
      if (e > a) opv_seg(g_opvSerLine, (int)(a * 10), s.lineSlope * a + s.lineAt0, (int)(e * 10), s.lineSlope * e + s.lineAt0);
    } else {
      lv_chart_set_all_value(g_opvChart, g_opvSerLine, LV_CHART_POINT_NONE);
    }
    lv_chart_refresh(g_opvChart);
  }
}

// ------------------------------------------------- the new install test (card) ----
// The machine's install_test (machine V2.3.13), the same as its web page install.html: pressure with
// cold water, the 3-way valve, then the heater. The machine decides everything; this starts and stops
// it and shows where it is. A full-screen card: the steps and checks on the left, the graph on the right.
#define INST_LINES (2 + INST_TEMPS_MAX)
#define INST_TOP   292                   // the checks start here, one every INST_ROW
#define INST_ROW   26
static lv_obj_t *g_instOv = NULL, *g_instName[INST_LINES], *g_instRes[INST_LINES], *g_instNote, *g_instStatus, *g_instChart;
static lv_obj_t *g_instBar[INST_BARS_MAX], *g_instBarRes[INST_BARS_MAX];
static lv_obj_t *g_instNow, *g_instGraphTitle, *g_instY[5], *g_instXEnd, *g_instStart, *g_instRelayOv, *g_instSwitchOv, *g_instPassOv, *g_instPassTitle, *g_instPassWarn;
static lv_chart_series_t *g_instSer, *g_instSerTarget;
static bool      g_instPosting = false, g_instEndShown = true, g_instHeat = false;
static int       g_instSeen = 0;
static char      g_instOwnNote[140] = "";
static uint32_t  g_instOwnNoteAt = 0;

static void inst_send(const char *action) {
  g_instPosting = true;
  if (!strcmp(action, "start")) { set_text(g_instStatus, "Starting..."); set_fg(g_instStatus, C_BLUE); }   // the tap shows at once
  net_inst_post(action);
}

static void inst_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  InstState s;
  const bool have = net_inst_get(s);
  switch ((intptr_t)lv_event_get_user_data(e)) {
    case 0:                                                   // START (asks about the relay first, if it is off)
      if (!have || s.running) break;
      g_instOwnNote[0] = 0;
      if (g_relayOn) inst_send("start"); else set_shown(g_instRelayOv, true);
      break;
    case 1: inst_send("stop"); break;                          // STOP
    case 2:                                                   // CLOSE: never leave it running behind a closed card
      if (have && s.running) net_inst_post("stop");
      net_inst_watch(false);
      set_shown(g_instOv, false);
      break;
    case 3:                                                   // the relay is fitted: turn it on, then start
      g_relaySentAt = lv_tick_get();
      g_relayOn = true;
      net_send_command("valveRelayOn");
      // fall through
    case 4: set_shown(g_instRelayOv, false); inst_send("start"); break;    // not fitted: start without it
    case 5: set_shown(g_instRelayOv, false); break;
    case 6:                                                   // SWITCH TO CLASSIC, and off to the Brew page
      net_select_profile("");
      set_shown(g_instPassOv, false);
      net_inst_watch(false);
      set_shown(g_instOv, false);
      show_page(PAGE_BREW);
      break;
    case 7: set_shown(g_instPassOv, false); break;            // STAY IN MAINTENANCE
  }
}

// The graph's scale: pressure 0 to 12 bar, or temperature 20 to 100 C.
static void inst_graph(bool heat) {
  g_instHeat = heat;
  g_instSeen = 0;
  set_text(g_instGraphTitle, heat ? "TEMPERATURE  " DEG "C" : "PRESSURE  bar");
  lv_chart_set_range(g_instChart, LV_CHART_AXIS_PRIMARY_Y, heat ? 200 : 0, heat ? 1000 : 120);
  lv_chart_set_all_value(g_instChart, g_instSer, LV_CHART_POINT_NONE);
  lv_chart_set_all_value(g_instChart, g_instSerTarget, LV_CHART_POINT_NONE);
  lv_chart_set_series_color(g_instChart, g_instSer, heat ? C_RED : C_BLUE);
  for (int i = 0; i < 5; i++) { char b[8]; snprintf(b, sizeof(b), "%d", heat ? 20 + i * 20 : i * 3); set_text(g_instY[i], b); }
}

static void inst_open() {
  if (!g_instOv) return;
  g_instOwnNote[0] = 0;
  g_instEndShown = true;                         // the end's pop-up: only for a test seen running here
  inst_graph(false);
  lv_chart_refresh(g_instChart);
  set_text(g_instStatus, "Looking for the machine...");
  set_shown(g_instSwitchOv, false);
  net_inst_watch(true);
  set_shown(g_instOv, true);
}

static lv_obj_t *inst_wrap(lv_obj_t *c, const char *t, int x, int y, int w, const lv_font_t *f, lv_color_t col) {
  lv_obj_t *l = mk_label(c, t, f, col);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, w);
  lv_obj_set_pos(l, x, y);
  return l;
}

static void inst_build() {
  g_instOv = mk_overlay();
  lv_obj_set_style_bg_color(g_instOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_instOv, LV_OPA_COVER, 0);

  lv_obj_t *c = mk_card(g_instOv, 16, 16, 400, 568);
  lv_obj_t *t = mk_label(c, "NEW INSTALL TEST", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  inst_wrap(c, "1  Fill the tank\n"
               "2  Blind basket in, locked firmly\n"
               "3  Tap START, then the brew switch within 10 s", 16, 40, 368, FONT_XS, C_TEXT);
  g_instStart = mk_btn(c, "START", 16, 112, 180, 60, C_GREEN, C_WHITE, FONT_M, inst_btn_cb, (void *)(intptr_t)0);
  mk_btn(c, "STOP", 204, 112, 180, 60, C_RED, C_WHITE, FONT_M, inst_btn_cb, (void *)(intptr_t)1);
  g_instStatus = inst_wrap(c, "", 16, 186, 368, FONT_S, C_BLUE);       // right under START (Skorch, V1.4.15)
  // the checks: the pressure, with 3 to 10 bar under it in two columns (Skorch, 2026-12-24), the valve, then each temperature
  for (int i = 0; i < INST_LINES; i++) {
    const int y = INST_TOP + INST_ROW * (i ? i + INST_BARS_MAX / 2 : 0);
    g_instName[i] = mk_label(c, "", FONT_S, C_TEXT);
    lv_obj_set_pos(g_instName[i], 16, y);
    g_instRes[i] = mk_label(c, "", FONT_S, C_DIM);
    lv_obj_align(g_instRes[i], LV_ALIGN_TOP_RIGHT, -16, y);
  }
  for (int i = 0; i < INST_BARS_MAX; i++) {
    const bool right = i >= INST_BARS_MAX / 2;
    const int y = INST_TOP + INST_ROW * (1 + i % (INST_BARS_MAX / 2));
    g_instBar[i] = mk_label(c, "", FONT_S, C_TEXT);
    lv_obj_set_pos(g_instBar[i], right ? 206 : 24, y);
    g_instBarRes[i] = mk_label(c, "", FONT_S, C_DIM);
    lv_obj_align(g_instBarRes[i], LV_ALIGN_TOP_RIGHT, right ? -16 : -212, y);
  }

  lv_obj_t *g = mk_card(g_instOv, 432, 16, 576, 568);
  g_instGraphTitle = mk_label(g, "", FONT_S, C_DIM);
  lv_obj_set_pos(g_instGraphTitle, 16, 12);
  mk_btn(g, "CLOSE", 436, 10, 124, 52, C_BTN, C_TEXT, FONT_M, inst_btn_cb, (void *)(intptr_t)2);
  g_instNote = inst_wrap(g, "", 16, 72, 544, FONT_XS, C_AMBER);         // something to check (a 9 bar OPV)
  g_instChart = lv_chart_create(g);
  lv_obj_set_pos(g_instChart, 48, 134);
  lv_obj_set_size(g_instChart, 512, 366);
  lv_chart_set_type(g_instChart, LV_CHART_TYPE_SCATTER);
  lv_chart_set_point_count(g_instChart, INST_ROWS_MAX);
  lv_chart_set_div_line_count(g_instChart, 5, 6);
  lv_obj_set_style_bg_opa(g_instChart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(g_instChart, 0, 0);
  lv_obj_set_style_pad_all(g_instChart, 0, 0);
  lv_obj_set_style_line_color(g_instChart, C_TRACK, LV_PART_MAIN);
  lv_obj_set_style_size(g_instChart, 0, LV_PART_INDICATOR);             // lines, no dots
  lv_obj_set_style_line_width(g_instChart, 3, LV_PART_ITEMS);
  g_instSerTarget = lv_chart_add_series(g_instChart, C_AMBER, LV_CHART_AXIS_PRIMARY_Y);
  g_instSer       = lv_chart_add_series(g_instChart, C_BLUE, LV_CHART_AXIS_PRIMARY_Y);
  for (int i = 0; i < 5; i++) {
    g_instY[i] = mk_label(g, "", FONT_XS, C_DIM);
    lv_obj_set_pos(g_instY[i], 14, 134 + 366 - i * 366 / 4 - 9);
  }
  lv_obj_t *x0 = mk_label(g, "0", FONT_XS, C_DIM);
  lv_obj_set_pos(x0, 48, 506);
  g_instXEnd = mk_label(g, "", FONT_XS, C_DIM);
  lv_obj_align(g_instXEnd, LV_ALIGN_TOP_RIGHT, -16, 506);
  g_instNow = mk_label(g, "", FONT_S, C_TEXT);
  lv_obj_set_pos(g_instNow, 16, 534);

  // the relay is switched off in the settings
  g_instRelayOv = mk_overlay();
  lv_obj_t *r = mk_card(g_instRelayOv, 162, 70, 700, 460);
  inst_wrap(r, "3-WAY VALVE CONTROL IS OFF", 24, 20, 652, FONT_M, C_AMBER);
  inst_wrap(r, "Have you fitted the relay for the 3-way valve? If so, turn it on, so the test can check it and let the pressure out.\n\n"
               "If not, you can still run the test, but it can't check the valve. You can change this later in Settings, ADVANCED, 3-WAY VALVE / LOAD CELL.",
            24, 62, 652, FONT_S, C_TEXT);
  mk_btn(r, "IT'S FITTED: TURN ON", 24, 206, 652, 74, C_GREEN, C_WHITE, FONT_M, inst_btn_cb, (void *)(intptr_t)3);
  mk_btn(r, "NOT FITTED: CONTINUE", 24, 292, 652, 74, C_BTN, C_TEXT, FONT_M, inst_btn_cb, (void *)(intptr_t)4);
  mk_btn(r, "CANCEL", 24, 378, 652, 58, C_CARD, C_DIM, FONT_M, inst_btn_cb, (void *)(intptr_t)5);

  // the pressure part is done: full screen, so it is not missed (Skorch, 2026-12-23). inst_tick() shows and hides it.
  g_instSwitchOv = mk_overlay();
  lv_obj_set_style_bg_color(g_instSwitchOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_instSwitchOv, LV_OPA_COVER, 0);
  lv_obj_align(mk_label(g_instSwitchOv, "TURN THE BREW SWITCH OFF", FONT_XL, C_BLUE), LV_ALIGN_TOP_MID, 0, 90);
  lv_obj_t *w = mk_label(g_instSwitchOv, "The pressure test is done.\n\nNext is the temperature test: 40, 60, 80 and 90" DEG "C.\n"
                         "It starts by itself when the brew switch goes off.\nStay with the machine.", FONT_M, C_TEXT);
  lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(w, LV_ALIGN_TOP_MID, 0, 190);
  lv_obj_align(mk_btn(g_instSwitchOv, "STOP THE TEST", 0, 0, 420, 90, C_RED, C_WHITE, FONT_L, inst_btn_cb, (void *)(intptr_t)1), LV_ALIGN_BOTTOM_MID, 0, -60);

  // the end
  g_instPassOv = mk_overlay();
  lv_obj_t *p = mk_card(g_instPassOv, 142, 70, 740, 460);
  g_instPassTitle = mk_label(p, "", FONT_M, C_GREEN);
  lv_obj_set_pos(g_instPassTitle, 24, 20);
  inst_wrap(p, "Your machine is ready. Switch to Classic and start making coffee? Take the blind basket out first.\n\n"
               "New machines come with every profile set to 90" DEG "C, a good middle ground. Try about 93" DEG "C for light roasts and 88" DEG "C for dark.",
            24, 62, 692, FONT_S, C_TEXT);
  g_instPassWarn = inst_wrap(p, "", 24, 184, 692, FONT_S, C_AMBER);
  mk_btn(p, "SWITCH TO CLASSIC", 24, 270, 692, 80, C_GREEN, C_WHITE, FONT_L, inst_btn_cb, (void *)(intptr_t)6);
  mk_btn(p, "STAY IN MAINTENANCE", 24, 364, 692, 70, C_BTN, C_TEXT, FONT_M, inst_btn_cb, (void *)(intptr_t)7);
}

// One line of the checks: its name, and how it went.
static void inst_show(lv_obj_t *nameLbl, lv_obj_t *resLbl, const char *name, const char *result, bool now) {
  const char *r = !strcmp(result, "ok") ? "OK" : !strcmp(result, "warning") ? "CHECK IT" : !strcmp(result, "skipped") ? "SKIPPED"
                : !strcmp(result, "failed") ? "FAILED" : result[0] ? result : now ? "TESTING..." : "-";
  set_text(nameLbl, name);
  set_text(resLbl, r);
  set_fg(resLbl, !strcmp(result, "failed") ? C_RED : !strncmp(r, "OK", 2) ? C_GREEN : r[0] == '-' ? C_DIM : C_AMBER);
}
static void inst_line(int i, const char *name, const char *result, bool now) { inst_show(g_instName[i], g_instRes[i], name, result, now); }

// 3 to 10 bar, one by one. Each passes once it has held for 2 s with the pump off, and says what it held.
static void inst_bars(const InstState &s) {
  int at = 0;                                                 // the one it is on, or stopped at
  while (at < s.barCount && s.bars[at].held > 0) at++;
  for (int i = 0; i < INST_BARS_MAX; i++) {
    if (i >= s.barCount) { set_text(g_instBar[i], ""); set_text(g_instBarRes[i], ""); continue; }
    char n[16], r[24] = "";
    snprintf(n, sizeof(n), "%.0f bar", (double)s.bars[i].bar);
    if (s.bars[i].held > 0) snprintf(r, sizeof(r), "OK, held %.1f", (double)s.bars[i].held);
    else if (!strcmp(s.pressure, "ok")) snprintf(r, sizeof(r), "ok");       // (the machine restarted since)
    else if (i == at) snprintf(r, sizeof(r), "%s", !strcmp(s.pressure, "failed") ? "failed" : !strcmp(s.pressure, "warning") ? "NOT REACHED"
                               : !strcmp(s.phase, "climb") ? "CLIMBING..." : !strcmp(s.phase, "hold") ? "HOLDING..." : "");
    inst_show(g_instBar[i], g_instBarRes[i], n, r, false);
  }
}

static void inst_tick() {
  if (!g_instOv || lv_obj_has_flag(g_instOv, LV_OBJ_FLAG_HIDDEN)) return;
  if (g_instPosting) {
    char m[128];
    const int ps = net_inst_post_status(m, sizeof(m));
    if (ps == PRED_SENDING) return;
    g_instPosting = false;
    if (ps == PRED_FAILED) { snprintf(g_instOwnNote, sizeof(g_instOwnNote), "%s", m); g_instOwnNoteAt = lv_tick_get(); }
  }
  static InstState s;
  if (!net_inst_get(s)) return;
  const bool climbing = !strcmp(s.phase, "climb") || !strcmp(s.phase, "hold");
  const bool valve = !strcmp(s.phase, "release") || !strcmp(s.phase, "reopen");
  const bool heating = !strcmp(s.phase, "heat"), failed = !strcmp(s.phase, "failed");
  if (s.running) g_instEndShown = false;
  set_shown(g_instSwitchOv, !strcmp(s.phase, "switchOff"));

  // under START: a refusal for 6 s, else what the machine says (after START: "Test started. Now turn the brew switch on...")
  const bool own = g_instOwnNote[0] && lv_tick_elaps(g_instOwnNoteAt) < 6000;
  set_text(g_instStatus, own ? g_instOwnNote : s.message);
  set_fg(g_instStatus, own || failed ? C_RED : !strcmp(s.phase, "armed") ? C_GREEN : C_BLUE);
  set_text(g_instNote, s.warning);
  set_greyed(g_instStart, s.running, C_GREEN, C_WHITE);

  inst_line(0, "Pressure, held for 2 s at each", s.pressure, climbing);
  inst_bars(s);
  inst_line(1, "3-way valve", s.valve, valve);
  for (int i = 0; i < INST_TEMPS_MAX; i++) {
    if (i >= s.tempCount) { set_text(g_instName[2 + i], ""); set_text(g_instRes[2 + i], ""); continue; }
    char n[32], r[24] = "";
    snprintf(n, sizeof(n), "Heater, %.0f" DEG "C", (double)s.temps[i].c);
    if (s.temps[i].skipped) snprintf(r, sizeof(r), "ALREADY HOTTER");
    else if (s.temps[i].seconds >= 90) snprintf(r, sizeof(r), "OK, %d min", (s.temps[i].seconds + 30) / 60);
    else if (s.temps[i].seconds > 0) snprintf(r, sizeof(r), "OK, %d s", s.temps[i].seconds);
    else if (!strcmp(s.heater, "failed") && i == s.step) snprintf(r, sizeof(r), "failed");
    inst_line(2 + i, n, r, heating && i == s.step);
  }
  char b[96];
  if (climbing || valve) snprintf(b, sizeof(b), "Brew switch %s    %.1f" DEG "C    %.1f bar    pump %d", s.brewSwitchOn ? "on" : "off", (double)s.temperatureC, (double)s.pressureBar, s.pumpPower);
  else snprintf(b, sizeof(b), "Brew switch %s    %.1f" DEG "C", s.brewSwitchOn ? "on" : "off", (double)s.temperatureC);
  set_text(g_instNow, b);

  // the graph
  if (s.heatGraph != g_instHeat || s.rowCount < g_instSeen) inst_graph(s.heatGraph);
  int16_t tt[64], vv[64];
  static int last = 0;                          // the newest reading's time
  static float shownGoal = -1;
  if (g_instSeen == 0) last = 0;
  // the target line moves with the step: the next temperature reading can be 10 s away
  const float goal = g_instHeat ? (heating && s.step < s.tempCount ? s.temps[s.step].c : 0) : (climbing ? s.stepBar : 0);
  bool changed = goal != shownGoal;
  shownGoal = goal;
  for (;;) {
    const int got = net_inst_rows(g_instSeen, tt, vv, 64);
    if (got <= 0) break;
    for (int i = 0; i < got; i++) {
      if (g_instSeen + i >= INST_ROWS_MAX) break;
      lv_chart_set_value_by_id2(g_instChart, g_instSer, g_instSeen + i, tt[i], vv[i]);
      last = tt[i];
    }
    g_instSeen += got;
    changed = true;
  }
  if (changed) {
    const int xMax = g_instHeat ? (last > 285 ? last * 21 / 20 : 300) : (last > 285 ? last * 21 / 20 : 300);   // 5 min, or 30 s, at least
    lv_chart_set_range(g_instChart, LV_CHART_AXIS_PRIMARY_X, 0, xMax);
    if (g_instHeat) snprintf(b, sizeof(b), "%d min", (xMax + 30) / 60); else snprintf(b, sizeof(b), "%d s", xMax / 10);
    set_text(g_instXEnd, b);
    lv_chart_set_all_value(g_instChart, g_instSerTarget, LV_CHART_POINT_NONE);
    if (goal > 0) {
      lv_chart_set_value_by_id2(g_instChart, g_instSerTarget, 0, 0, (lv_coord_t)lroundf(goal * 10));
      lv_chart_set_value_by_id2(g_instChart, g_instSerTarget, 1, xMax, (lv_coord_t)lroundf(goal * 10));
    }
    lv_chart_refresh(g_instChart);
  }

  if (!strcmp(s.phase, "passed") && !g_instEndShown) {
    g_instEndShown = true;
    set_text(g_instPassTitle, s.warning[0] ? "FINISHED, WITH ONE THING TO CHECK" : "ALL TESTS PASSED");
    set_fg(g_instPassTitle, s.warning[0] ? C_AMBER : C_GREEN);
    set_text(g_instPassWarn, s.warning);
    set_shown(g_instPassOv, true);
  }
}

// ------------------------------------ calibrating predicted weight (card) ----
// The machine's calibration (machine V2.3.9, /api/flowtest), the same as its web page
// calibrate.html: 1 the pump test (a jug on a Bluetooth scale or the load cell), 2 learning
// (every shot logged; cup weights from the scale or the pop-up; the machine refits after each
// one, 2026-12-21), and the numbers in use (BUILT-IN goes back to Skorch's).
static lv_obj_t *g_pwcOv = NULL, *g_pwcFlowStatus, *g_pwcMeasured, *g_pwcFlowSave, *g_pwcLogSw, *g_pwcLogStatus,
                *g_pwcShots, *g_pwcFit, *g_pwcInUse, *g_pwcBuiltIn;
static bool      g_pwcPosting = false, g_pwcSureBuiltIn = false;
static char      g_pwcNote[128] = "";
static uint32_t  g_pwcNoteAt = 0, g_pwcSureAt = 0;

static bool test_card_open() {
  for (lv_obj_t *o : {g_instOv, g_opvOv, g_pwcOv}) if (o && !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return true;
  return false;
}

static void pwc_note(const char *t) { snprintf(g_pwcNote, sizeof(g_pwcNote), "%s", t); g_pwcNoteAt = lv_tick_get(); set_text(g_pwcFlowStatus, t); }
static void pwc_send(const char *json) { g_pwcPosting = true; net_pcal_post(json); }

static void pwc_btn_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  CalState s;
  const bool have = net_pcal_get(s);
  switch ((intptr_t)lv_event_get_user_data(e)) {
    case 0:                                                        // START
      if (have && s.brewSwitchOn) { pwc_note("Turn the brew switch off first"); break; }
      pwc_send("{\"action\":\"arm\"}");
      pwc_note("Ready: portafilter out, jug on the scale, then brew switch on within 10 seconds");
      break;
    case 1: pwc_send("{\"action\":\"stop\"}"); pwc_note("Stopped"); break;                                        // STOP
    case 2: pwc_send("{\"action\":\"saveFlow\"}"); pwc_note("Saved: the pump test is now the flow table"); break;  // SAVE PUMP TEST
    case 4:                                                        // BUILT-IN: tap twice
      if (!g_pwcSureBuiltIn || lv_tick_elaps(g_pwcSureAt) > 3000) {
        g_pwcSureBuiltIn = true;
        g_pwcSureAt = lv_tick_get();
        set_text(btn_label(g_pwcBuiltIn), "TAP AGAIN TO GO BACK");
        set_bg(g_pwcBuiltIn, C_RED);
        set_fg(btn_label(g_pwcBuiltIn), C_WHITE);
        break;
      }
      g_pwcSureBuiltIn = false;
      pwc_send("{\"action\":\"builtIn\"}");
      pwc_note("Back to the built-in numbers");
      break;
  }
}

static void pwc_log_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  pwc_send(lv_obj_has_state(g_pwcLogSw, LV_STATE_CHECKED) ? "{\"action\":\"log\",\"on\":true}" : "{\"action\":\"log\",\"on\":false}");
}

static void pwc_close_cb(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  CalState s;
  if (net_pcal_get(s) && (!strcmp(s.phase, "settle") || !strcmp(s.phase, "zero") || !strcmp(s.phase, "pump") || !strcmp(s.phase, "drain")))
    net_pcal_post("{\"action\":\"stop\"}");                       // never leave the pump running behind a closed card
  net_pcal_watch(false);
  set_shown(g_pwcOv, false);
  if (!g_tDirty) net_request_config_load();                    // the machine's settings may have changed
}

static void pwc_open() {
  if (!g_pwcOv) return;
  g_pwcNote[0] = 0;
  g_pwcSureBuiltIn = false;
  set_text(g_pwcFlowStatus, "Looking for the machine...");
  net_pcal_watch(true);
  set_shown(g_pwcOv, true);
}

static lv_obj_t *pwc_text(lv_obj_t *c, const char *txt, int y, const lv_font_t *f, lv_color_t col) {
  lv_obj_t *l = mk_label(c, txt, f, col);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, 452);
  lv_obj_set_pos(l, 16, y);
  return l;
}

static void pwc_build() {
  g_pwcOv = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(g_pwcOv, 0, 0);
  lv_obj_set_size(g_pwcOv, SCR_W, SCR_H);
  lv_obj_set_style_bg_color(g_pwcOv, C_BG, 0);
  lv_obj_set_style_bg_opa(g_pwcOv, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(g_pwcOv, 0, 0);
  lv_obj_set_style_radius(g_pwcOv, 0, 0);
  lv_obj_set_style_pad_all(g_pwcOv, 0, 0);
  lv_obj_clear_flag(g_pwcOv, LV_OBJ_FLAG_SCROLLABLE);

  // 1. the pump test
  lv_obj_t *c = mk_card(g_pwcOv, 16, 16, 484, 568);
  lv_obj_t *t = mk_label(c, "1  PUMP TEST", FONT_S, C_DIM);
  lv_obj_set_pos(t, 16, 12);
  pwc_text(c, "Needs a Bluetooth scale or the load cell.", 44, FONT_XS, C_AMBER);
  pwc_text(c, "1  Portafilter out. An empty 1 litre jug on the scale,\n    under the group.\n"
              "2  Tap START, then the brew switch within 10 seconds.\n    Leave it on (about 4 minutes).\n"
              "3  When it says All done, brew switch off, empty\n    the jug. Twice is better.", 72, FONT_XS, C_TEXT);
  mk_btn(c, "START", 16, 222, 220, 60, C_GREEN, C_WHITE, FONT_M, pwc_btn_cb, (void *)(intptr_t)0);
  mk_btn(c, "STOP", 248, 222, 220, 60, C_RED, C_WHITE, FONT_M, pwc_btn_cb, (void *)(intptr_t)1);
  g_pwcFlowStatus = pwc_text(c, "", 298, FONT_S, C_BLUE);
  g_pwcMeasured = pwc_text(c, "", 400, FONT_XS, C_DIM);
  g_pwcFlowSave = mk_btn(c, "SAVE PUMP TEST", 16, 484, 452, 68, C_BLUE, C_WHITE, FONT_M, pwc_btn_cb, (void *)(intptr_t)2);

  // 2. learning, and the numbers in use
  lv_obj_t *g = mk_card(g_pwcOv, 516, 16, 492, 568);
  lv_obj_t *t2 = mk_label(g, "2  LEARNING", FONT_S, C_DIM);
  lv_obj_set_pos(t2, 16, 12);
  mk_btn(g, "CLOSE", 352, 10, 124, 52, C_BTN, C_TEXT, FONT_M, pwc_close_cb, NULL);
  pwc_text(g, "Any scale. No Bluetooth scale or load cell?\nAnswer the pop-up after each shot.", 70, FONT_XS, C_AMBER);
  pwc_text(g, "1  Every shot is logged, the last 30 kept.\n2  While learning, the brew switch ends the shot.\n3  Updated after every shot. After the first 5,\n    learning can be switched off.", 116, FONT_XS, C_TEXT);
  lv_obj_t *ll = mk_label(g, "LEARNING", FONT_M, C_TEXT);
  lv_obj_set_pos(ll, 16, 196);
  g_pwcLogSw = mk_small_switch(g, 160, 192, pwc_log_cb);
  g_pwcLogStatus = mk_label(g, "", FONT_XS, C_BLUE);
  lv_obj_set_pos(g_pwcLogStatus, 250, 202);
  g_pwcShots = pwc_text(g, "", 244, FONT_XS, C_TEXT);
  g_pwcFit = pwc_text(g, "", 296, FONT_XS, C_TEXT);
  g_pwcInUse = pwc_text(g, "", 380, FONT_XS, C_DIM);
  g_pwcBuiltIn = mk_btn(g, "BACK TO THE BUILT-IN NUMBERS", 16, 484, 460, 68, C_BTN, C_TEXT, FONT_S, pwc_btn_cb, (void *)(intptr_t)4);
  lv_obj_add_flag(g_pwcOv, LV_OBJ_FLAG_HIDDEN);
}

static void pwc_enable(lv_obj_t *b, bool on) {
  if (on) lv_obj_clear_state(b, LV_STATE_DISABLED); else lv_obj_add_state(b, LV_STATE_DISABLED);
}

static void pwc_tick() {
  if (!g_pwcOv || lv_obj_has_flag(g_pwcOv, LV_OBJ_FLAG_HIDDEN)) return;
  if (g_pwcSureBuiltIn && lv_tick_elaps(g_pwcSureAt) > 3000) {
    g_pwcSureBuiltIn = false;
    set_text(btn_label(g_pwcBuiltIn), "BACK TO THE BUILT-IN NUMBERS");
    set_bg(g_pwcBuiltIn, C_BTN);
    set_fg(btn_label(g_pwcBuiltIn), C_TEXT);
  }
  char m[96];
  if (g_pwcPosting) {
    const int ps = net_pcal_post_status(m, sizeof(m));
    if (ps == PRED_FAILED) { char b[128]; snprintf(b, sizeof(b), "Not done: %s", m); pwc_note(b); g_pwcPosting = false; }
    else if (ps != PRED_OK) return;
    else g_pwcPosting = false;
  }
  CalState s;
  if (!net_pcal_get(s)) return;
  char b[256];
  // the pump test
  const bool running = !strcmp(s.phase, "settle") || !strcmp(s.phase, "zero") || !strcmp(s.phase, "pump") || !strcmp(s.phase, "drain");
  if (g_pwcNote[0] && lv_tick_elaps(g_pwcNoteAt) < 5000) set_text(g_pwcFlowStatus, g_pwcNote);
  else if (s.armed && !s.brewSwitchOn) set_text(g_pwcFlowStatus, "Now turn the brew switch on within 10 seconds, and leave it on");
  else if (s.forgotten && !s.armed) set_text(g_pwcFlowStatus, s.message);
  else if (!strcmp(s.phase, "pump") || !strcmp(s.phase, "drain")) { snprintf(b, sizeof(b), "%s: %.1f g", s.message, (double)s.liveG); set_text(g_pwcFlowStatus, b); }
  else if (!s.scale && !running) set_text(g_pwcFlowStatus, "No scale answering: connect the Bluetooth scale, or check the load cell");
  else set_text(g_pwcFlowStatus, strcmp(s.phase, "idle") || s.armed ? s.message : "");
  if (s.measured) snprintf(b, sizeof(b), "%d powers measured. SAVE PUMP TEST uses their averages.", s.measured);
  else            snprintf(b, sizeof(b), "Nothing measured yet.");
  set_text(g_pwcMeasured, b);
  set_can_tap(g_pwcFlowSave, s.flowOk && !running);
  set_greyed(g_pwcFlowSave, !(s.flowOk && !running), C_BLUE, C_WHITE);
  // learning
  const bool locked = s.on && !s.learnDone;                     // the first 5 shots keep it on
  if (s.logOn) lv_obj_add_state(g_pwcLogSw, LV_STATE_CHECKED); else lv_obj_clear_state(g_pwcLogSw, LV_STATE_CHECKED);
  pwc_enable(g_pwcLogSw, !locked);
  set_opa(g_pwcLogSw, locked ? LV_OPA_40 : LV_OPA_COVER);
  if (s.logging) set_text(g_pwcLogStatus, "Logging this shot...");
  else if (locked) { snprintf(b, sizeof(b), "%d of %d shots", s.learnShots, s.learnNeed); set_text(g_pwcLogStatus, b); }
  else set_text(g_pwcLogStatus, s.logOn ? "Pull a shot" : "");
  if (!s.shots) snprintf(b, sizeof(b), "No shots logged yet.");
  else if (s.lastCupG > 0) snprintf(b, sizeof(b), "%d shot%s logged, %d with a cup weight.\nLast: predicted %.1f g, in the cup %.1f g.", s.shots, s.shots > 1 ? "s" : "", s.withCup, (double)s.lastPredictedG, (double)s.lastCupG);
  else snprintf(b, sizeof(b), "%d shot%s logged, %d with a cup weight.\nLast: predicted %.1f g, no cup weight yet.", s.shots, s.shots > 1 ? "s" : "", s.withCup, (double)s.lastPredictedG);
  set_text(g_pwcShots, b);
  if (s.withCup) snprintf(b, sizeof(b), "With the numbers in use, these shots are off by\nabout %.1f g.", (double)s.rmsNowG);
  else b[0] = 0;
  set_text(g_pwcFit, b);
  set_fg(g_pwcFit, s.withCup && s.rmsNowG <= 5.0f ? C_GREEN : C_TEXT);
  int n = snprintf(b, sizeof(b), "Predicted weight %s, learning %s (Settings > ADVANCED).\nNumbers: %s. %.1f g never reaches the cup",
                   s.on ? "on" : "off", s.logOn ? "on" : "off", s.builtIn ? "built in" : "your own", (double)s.retainG);
  if (s.highLossGPerS > 0) snprintf(b + n, sizeof(b) - n, ", + %.2f g/s above 7 bar.", (double)s.highLossGPerS);   // (machines before V2.4.0)
  else                     snprintf(b + n, sizeof(b) - n, ".");
  set_text(g_pwcInUse, b);
}


void ui_init() {
  g_graphSecs = load_graph_secs();                // before the graph is created
  g_dark = load_dark();                           // before anything is drawn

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
  lv_obj_add_flag(g_banner, LV_OBJ_FLAG_CLICKABLE);       // with no Wi-Fi, tapping it opens the Wi-Fi setup
  lv_obj_add_event_cb(g_banner, banner_cb, LV_EVENT_CLICKED, NULL);

  flush_build();     // under the alert pop-ups, so an error still shows on top
  steam_build();     // the same
  predict_build();   // the same: under the alerts
  opv_build();
  pwc_build();
  pw_warn_build();
  inst_build();
  maint_build();
  weigh_build();
  tank_build();
  note_build();
  alerts_build();

  show_page(0);
  lv_timer_create(ui_tick, 50, NULL);
}

// ---------------------------------------------------------------- OTA ------
static lv_obj_t *g_otaOv = NULL, *g_otaArc = NULL, *g_otaPct = NULL, *g_otaMsg = NULL;

void ui_ota_show(int pct, const char *msg) {
  photos_hold(true);                     // the update's progress must show, not photos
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
  photos_hold(false);
}