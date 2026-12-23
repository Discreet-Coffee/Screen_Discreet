// The preview's hands and eyes: time, touches, pictures and checks. See tests/README.md.
#pragma once
#include <functional>
#include <string>
#include <vector>

void run(int ms);                       // let the screen live for this long
void tap(const char* text, int nth = 0);        // press the visible button (or anything that can be pressed) that says exactly this; nth: 0 = the one on top
void hold(const char* text, int ms);    // the same, held down
void tapAt(int x, int y);
bool shows(const char* part);           // some visible text contains this
void picture(const char* name);         // saves out/<name>.rgb and looks for text that does not fit
void check(bool ok, const char* what);
bool playShot(const char* csv, float untilS, float startTempC = 93.0f);   // a real logged shot, as the machine would report it

struct Scene { const char* name; std::function<void()> play; };
extern const std::vector<Scene> kScenes;
