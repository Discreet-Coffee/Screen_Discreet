// See tests/README.md. Runs each scene in its own process, so no scene can disturb the next one.
#include "preview.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>

#include "Arduino.h"
#include "Preferences.h"
#include "lvgl.h"
#include "screen_discreet_ui.h"

static const int W = 1024, H = 600;
static volatile uint32_t s_now = 1000;
static bool s_restarted = false;
extern "C" uint32_t millis(void) { return s_now; }
void (*eachStep)() = nullptr;
EspClass ESP;
void EspClass::restart() { s_restarted = true; }

static lv_color_t s_frame[W * H];
static bool s_down = false;
static int s_x = 0, s_y = 0;
static int s_problems = 0;
static std::string s_scene, s_outDir = "out";

static void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  for (int y = a->y1; y <= a->y2; y++) {
    memcpy(&s_frame[y * W + a->x1], px, (a->x2 - a->x1 + 1) * sizeof(lv_color_t));
    px += a->x2 - a->x1 + 1;
  }
  lv_disp_flush_ready(drv);
}
static void touch(lv_indev_drv_t*, lv_indev_data_t* d) {
  d->point.x = s_x; d->point.y = s_y;
  d->state = s_down ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

// (the clock: on the touchscreen the board's driver calls lv_tick_inc)
void run(int ms) {
  for (int t = 0; t < ms; t += 5) {
    s_now = s_now + 5;
#if !LV_TICK_CUSTOM
    lv_tick_inc(5);
#endif
    lv_timer_handler();
    if (eachStep) eachStep();
  }
}

static void problem(const std::string& what) { s_problems++; printf("  PROBLEM  %s: %s\n", s_scene.c_str(), what.c_str()); }
void check(bool ok, const char* what) { if (ok) printf("  ok       %s: %s\n", s_scene.c_str(), what); else problem(what); }

extern "C" void previewStopped(const char* file, int line) {   // the graphics library gave up: on the touchscreen it would freeze here
  problem(std::string("the graphics library stopped (out of memory?) at ") + file + ":" + std::to_string(line));
  fflush(stdout);
  _exit(99);
}

// ---- finding things on the screen ----
static bool hidden(lv_obj_t* o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }
static void walk(lv_obj_t* o, const std::function<void(lv_obj_t*)>& f) {
  if (hidden(o)) return;
  f(o);
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) walk(lv_obj_get_child(o, i), f);
}
// what the user is looking at: the topmost card over everything, else the page
static lv_obj_t* front() {
  lv_obj_t* top = lv_layer_top();
  for (int i = (int)lv_obj_get_child_cnt(top) - 1; i >= 0; i--) {
    lv_obj_t* c = lv_obj_get_child(top, i);
    if (!hidden(c) && lv_obj_get_width(c) >= W - 2 && lv_obj_get_height(c) >= H - 2) return c;
  }
  return lv_scr_act();
}
static std::string oneLine(const char* t) {
  std::string s = t;
  for (char& c : s) if (c == '\n') c = ' ';
  return s.size() > 70 ? s.substr(0, 67) + "..." : s;
}
static lv_obj_t* findButton(const char* text, int nth) {
  std::vector<lv_obj_t*> found;
  lv_obj_update_layout(lv_scr_act());
  walk(front(), [&](lv_obj_t* o) {
    if (!lv_obj_check_type(o, &lv_label_class) || strcmp(lv_label_get_text(o), text) != 0) return;
    lv_obj_t* b = o;
    while (b && !lv_obj_has_flag(b, LV_OBJ_FLAG_CLICKABLE)) b = lv_obj_get_parent(b);
    if (b) found.push_back(b);
  });
  if ((int)found.size() <= nth) return nullptr;
  return found[found.size() - 1 - nth];
}
static bool pressAt(const char* text, int nth) {
  lv_obj_t* b = findButton(text, nth);
  if (!b) {
    std::string seen; int n = 0;
    walk(front(), [&](lv_obj_t* o) { if (lv_obj_check_type(o, &lv_label_class) && lv_label_get_text(o)[0] && n++ < 8) seen += (n > 1 ? " | " : "") + oneLine(lv_label_get_text(o)); });
    problem("no button says \"" + oneLine(text) + "\". In front: " + seen);
    return false;
  }
  lv_area_t a; lv_obj_get_coords(b, &a);
  s_x = (a.x1 + a.x2) / 2; s_y = (a.y1 + a.y2) / 2;
  s_down = true;
  return true;
}
void hold(const char* text, int ms) { if (!pressAt(text, 0)) return; run(ms); s_down = false; run(80); }
void tap(const char* text, int nth) { if (!pressAt(text, nth)) return; run(80); s_down = false; run(80); }
void tapAt(int x, int y) { s_x = x; s_y = y; s_down = true; run(80); s_down = false; run(80); }
// types on the keyboard that is showing, one real key after the other
static lv_obj_t* keyboard() {
  lv_obj_t* kb = nullptr;
  walk(front(), [&](lv_obj_t* o) { if (lv_obj_check_type(o, &lv_keyboard_class)) kb = o; });
  return kb;
}
static bool tapKey(const char* key) {
  lv_obj_t* kb = keyboard();
  if (!kb) { problem("no keyboard to type on"); return false; }
  lv_btnmatrix_t* m = (lv_btnmatrix_t*)kb;
  for (uint16_t i = 0; i < m->btn_cnt; i++) {
    const char* k = lv_btnmatrix_get_btn_text(kb, i);
    if (!k || strcmp(k, key) != 0) continue;
    const lv_area_t& a = m->button_areas[i];
    tapAt(kb->coords.x1 + (a.x1 + a.x2) / 2, kb->coords.y1 + (a.y1 + a.y2) / 2);
    return true;
  }
  return false;
}
void typeText(const char* text) {
  for (; *text; text++) {
    const char one[2] = {*text, 0};
    if (tapKey(one)) continue;
    // on another set of keys: small letters, capitals, or figures
    bool done = false;
    for (const char* set : {"abc", "1#", "ABC"}) if (!done && tapKey(set)) done = tapKey(one);
    if (!done) problem(std::string("no key for \"") + one + "\"");
  }
}
void typeEnter() { if (!tapKey(LV_SYMBOL_OK)) problem("no tick on the keyboard"); }
bool shows(const char* part) {
  bool yes = false;
  walk(front(), [&](lv_obj_t* o) { if (lv_obj_check_type(o, &lv_label_class) && strstr(lv_label_get_text(o), part)) yes = true; });
  return yes;
}

// ---- does all the text fit? ----
struct Box { lv_area_t a; lv_obj_t* o; std::string text; bool label; };
static bool meet(const lv_area_t& a, const lv_area_t& b, int slack) {
  return std::min(a.x2, b.x2) - std::max(a.x1, b.x1) > slack && std::min(a.y2, b.y2) - std::max(a.y1, b.y1) > slack;
}
static bool inside(lv_obj_t* child, lv_obj_t* parent) { for (lv_obj_t* p = child; p; p = lv_obj_get_parent(p)) if (p == parent) return true; return false; }

static void lookOver(lv_obj_t* root) {
  lv_obj_update_layout(root);
  std::vector<Box> boxes;
  std::function<void(lv_obj_t*, lv_area_t, bool)> go = [&](lv_obj_t* o, lv_area_t clip, bool scrolls) {
    if (hidden(o) || lv_obj_get_style_opa(o, 0) < LV_OPA_10) return;
    lv_area_t a; lv_obj_get_coords(o, &a);
    if (lv_obj_check_type(o, &lv_label_class)) {
      const char* text = lv_label_get_text(o);
      if (!text[0]) return;
      const lv_font_t* font = lv_obj_get_style_text_font(o, 0);
      lv_point_t need;
      const bool wraps = lv_label_get_long_mode(o) == LV_LABEL_LONG_WRAP;
      const int inner = lv_obj_get_content_width(o);
      lv_txt_get_size(&need, text, font, lv_obj_get_style_text_letter_space(o, 0), lv_obj_get_style_text_line_space(o, 0), wraps ? inner : LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      // where the letters really are (a label can be wider than its text)
      lv_area_t t = a;
      const lv_text_align_t al = lv_obj_get_style_text_align(o, 0);
      if (need.x < inner) {
        if (al == LV_TEXT_ALIGN_CENTER) t.x1 = a.x1 + (inner - need.x) / 2;
        else if (al == LV_TEXT_ALIGN_RIGHT) t.x1 = a.x2 - need.x;
        t.x2 = t.x1 + need.x - 1;
      }
      t.y2 = t.y1 + need.y - 1;
      if (need.y > lv_obj_get_height(o) + 1 || (!wraps && need.x > inner + 1)) problem("text too long for its box: \"" + oneLine(text) + "\"");
      if (!scrolls) {
        const int out = std::max({clip.x1 - t.x1, t.x2 - clip.x2, clip.y1 - t.y1, t.y2 - clip.y2});
        if (out > 1) problem("text cut off by " + std::to_string(out) + " px: \"" + oneLine(text) + "\"");
      }
      boxes.push_back({t, o, text, true});
      return;
    }
    const bool plain = lv_obj_check_type(o, &lv_btn_class) || lv_obj_check_type(o, &lv_switch_class) || lv_obj_check_type(o, &lv_chart_class) || lv_obj_check_type(o, &lv_bar_class);
    if (plain) boxes.push_back({a, o, lv_obj_check_type(o, &lv_btn_class) ? "a button" : lv_obj_check_type(o, &lv_switch_class) ? "a switch" : "a graph or bar", false});
    lv_area_t in = {std::max(clip.x1, a.x1), std::max(clip.y1, a.y1), std::min(clip.x2, a.x2), std::min(clip.y2, a.y2)};
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) in = clip;
    const bool s = scrolls || (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_bottom(o) > 0 || lv_obj_get_scroll_top(o) > 0));
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) go(lv_obj_get_child(o, i), in, s);
  };
  go(root, {0, 0, W - 1, H - 1}, false);
  for (size_t i = 0; i < boxes.size(); i++)
    for (size_t j = 0; j < boxes.size(); j++) {
      if (i == j || !boxes[i].label || (boxes[j].label && j < i)) continue;
      if (!boxes[j].label && inside(boxes[i].o, boxes[j].o)) continue;
      if (!meet(boxes[i].a, boxes[j].a, 2)) continue;
      // the red or amber strip under the tabs covers the titles behind it on purpose
      if (lv_obj_get_parent(boxes[i].o) != root && lv_obj_get_width(lv_obj_get_parent(boxes[i].o)) >= W - 2 && lv_obj_get_height(lv_obj_get_parent(boxes[i].o)) == 40) continue;
      if (boxes[j].label && lv_obj_get_width(lv_obj_get_parent(boxes[j].o)) >= W - 2 && lv_obj_get_height(lv_obj_get_parent(boxes[j].o)) == 40) continue;
      problem("\"" + oneLine(boxes[i].text.c_str()) + "\" lies over " + (boxes[j].label ? "\"" + oneLine(boxes[j].text.c_str()) + "\"" : boxes[j].text));
    }
}

// The graphics library's own memory (only in the 32-bit build, where everything takes the room it takes on the ESP32).
static void memory(const char* when) {
#ifdef MEASURE
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  const unsigned used = m.total_size - m.free_size;
  printf("  memory   %-28s %6u bytes of %u (%u%%)\n", when, used, (unsigned)m.total_size, used * 100 / (unsigned)m.total_size);
  if (used * 100ull > m.total_size * 70ull) problem(std::string("the graphics memory is over 70% full: ") + when);
#else
  (void)when;
#endif
}

void picture(const char* name) {
  run(400);                               // the smoothed values and animations settle
  lv_refr_now(NULL);
  lv_obj_t* f0 = front();
  lookOver(f0);
  lv_obj_t* top = lv_layer_top();         // small messages above it too
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(top); i++) {
    lv_obj_t* c = lv_obj_get_child(top, i);
    if (c != f0 && !hidden(c) && (lv_obj_get_width(c) < W - 2 || lv_obj_get_height(c) < H - 2)) lookOver(c);
  }
  memory(name);
#ifdef MEASURE
  return;                                 // (no pictures from this one)
#endif
  const std::string path = s_outDir + "/" + name + ".rgb";
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) { problem("can't write " + path); return; }
  std::vector<uint8_t> row(W * 3);
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      const uint32_t c = lv_color_to32(s_frame[y * W + x]);
      row[x * 3] = c >> 16; row[x * 3 + 1] = c >> 8; row[x * 3 + 2] = c;
    }
    fwrite(row.data(), 1, row.size(), f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  bool dark = false;
  std::vector<std::string> only;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--dark")) dark = true;
    else if (!strncmp(argv[i], "--out=", 6)) s_outDir = argv[i] + 6;
    else only.push_back(argv[i]);
  }
  int bad = 0, count = 0;
  for (const Scene& sc : kScenes) {
    if (!only.empty() && std::find(only.begin(), only.end(), sc.name) == only.end()) continue;
    count++;
    fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
      s_scene = sc.name;
      Preferences().putBool("darkMode", dark);
      lv_init();
      static lv_color_t buf[W * H];
      static lv_disp_draw_buf_t db;
      lv_disp_draw_buf_init(&db, buf, NULL, W * H);
      static lv_disp_drv_t dd;
      lv_disp_drv_init(&dd);
      dd.hor_res = W; dd.ver_res = H; dd.draw_buf = &db; dd.flush_cb = flush;
      lv_disp_drv_register(&dd);
      static lv_indev_drv_t id;
      lv_indev_drv_init(&id);
      id.type = LV_INDEV_TYPE_POINTER; id.read_cb = touch;
      lv_indev_drv_register(&id);
      sceneSetup();
      ui_init();
      run(600);
      memory("after start-up");
      sc.play();
      fflush(stdout);
      _exit(s_problems > 200 ? 200 : s_problems);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    if (WIFSIGNALED(st)) { printf("  PROBLEM  %s: crashed (signal %d)\n", sc.name, WTERMSIG(st)); bad++; }
    else bad += WEXITSTATUS(st);
  }
  printf("%d scenes%s, %d problems\n", count, dark ? " (dark)" : "", bad);
  return bad ? 1 : 0;
}
