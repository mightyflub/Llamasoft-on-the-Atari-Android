// The second screen of a dual-screen handheld (Ayn Thor; owner 2026-12-02): the settings panel lives there, always
// open, worked by touch while the game plays on the main screen. Android gives the app the second display as a
// Presentation (android/: LlamasoftActivity.java); SDL has one window, so the panel is drawn into a texture on our
// renderer, read back and copied into that display's surface (android_display.cpp), ~30 times a second at most.
// Touches there come back here and go to menu::Touch.
//
// Desktop tests: --companion=WxH pretends there is one (nothing shown), --companion-shot=N:<bmp> saves what it
// shows at its Nth frame, --companion-tap=N:<x>,<y> taps it (its pixels).
#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "settings_menu.h"

namespace companion {

// A second screen is there now.
bool Active();
// Once per presented frame of the main screen (before the present): the panel drawn there when due.
void Frame(SDL_Renderer* r);
// Touches on the second screen since the last call, given to the panel: what it asks of the game (PAUSE / RESUME
// / QUIT TO THE DISKS), else kNone.
menu::Result Pump();
void Shutdown();
// Another program's picture there instead of the panel (Defender 2000 in-process: its own menu), drawn at the second
// screen's size; null = the panel again. Its touches are then read with PopTouch, not Pump.
void SetContent(void (*draw)(SDL_Renderer*, int, int));
bool PopTouch(float* x, float* y, int* phase);

// Tests (desktop).
void SetTest(int w, int h);
void AddTestShot(int frame, const std::string& path);
void AddTestTap(int frame, float x, float y);

// The platform's side (android_display.cpp; the test stand-in elsewhere).
namespace platform {
struct TouchEvent {
  float x, y;  // the surface's pixels
  int phase;   // 0 down, 1 move, 2 up
};
bool Size(int* w, int* h);                                  // a surface to draw on, its size
void Post(const void* rgba, int w, int h, int pitch);       // RGBA bytes, top line first
bool PopTouch(TouchEvent* t);
}  // namespace platform

}  // namespace companion
