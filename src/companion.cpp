// companion.cpp - see companion.h.
#include "companion.h"

#include <deque>
#include <vector>

#include "log.h"

namespace companion {
namespace {

SDL_Texture* g_target = nullptr;
int g_tw = 0, g_th = 0;
bool g_was_active = false;
bool g_dirty = true;        // touched since the last picture: draw at once
uint64_t g_last_ns = 0;     // the last picture sent
constexpr uint64_t kFrameNs = 33000000;  // ~30 a second at most (the panel is text; the readback costs)

// Tests: a pretend second screen.
int g_test_w = 0, g_test_h = 0;
int g_frame = 0;
struct Shot {
  int frame;
  std::string path;
};
struct Tap {
  int frame;
  float x, y;
};
std::vector<Shot> g_shots;
std::vector<Tap> g_taps;
std::deque<platform::TouchEvent> g_test_touches;
std::vector<uint8_t> g_test_picture;
void (*g_content)(SDL_Renderer*, int, int) = nullptr;  // SetContent

}  // namespace

#ifndef SDL_PLATFORM_ANDROID
namespace platform {
bool Size(int* w, int* h) {
  if (g_test_w <= 0) return false;
  *w = g_test_w, *h = g_test_h;
  return true;
}
void Post(const void* rgba, int w, int h, int pitch) {
  g_test_picture.resize(size_t(w) * size_t(h) * 4);
  for (int y = 0; y < h; ++y)
    SDL_memcpy(g_test_picture.data() + size_t(y) * size_t(w) * 4, static_cast<const uint8_t*>(rgba) + size_t(y) * size_t(pitch),
               size_t(w) * 4);
}
bool PopTouch(TouchEvent* t) {
  if (g_test_touches.empty()) return false;
  *t = g_test_touches.front();
  g_test_touches.pop_front();
  return true;
}
}  // namespace platform
#endif

void SetTest(int w, int h) { g_test_w = w, g_test_h = h; }
void AddTestShot(int frame, const std::string& path) { g_shots.push_back({frame, path}); }
void AddTestTap(int frame, float x, float y) { g_taps.push_back({frame, x, y}); }

bool Active() {
  int w = 0, h = 0;
  return platform::Size(&w, &h);
}

void Frame(SDL_Renderer* r) {
  int w = 0, h = 0;
  const bool on = r && platform::Size(&w, &h) && w > 0 && h > 0;
  if (on != g_was_active) {
    LOG("companion: second screen %s (%d x %d)", on ? "there" : "gone", w, h);
    menu::SetExternal(on);
    if (!on) menu::Undock();
    g_was_active = on, g_dirty = true;
  }
  if (!on) return;
  ++g_frame;
  for (const Tap& t : g_taps)
    if (t.frame == g_frame) {
      g_test_touches.push_back({t.x, t.y, 0});
      g_test_touches.push_back({t.x, t.y, 2});
    }
  const uint64_t now = SDL_GetTicksNS();
  bool shot_due = false;
  for (const Shot& s : g_shots) shot_due |= s.frame == g_frame;
  if (!g_dirty && !shot_due && now - g_last_ns < kFrameNs) return;
  g_dirty = false, g_last_ns = now;

  if (!g_target || g_tw != w || g_th != h) {
    if (g_target) SDL_DestroyTexture(g_target);
    g_target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h);
    g_tw = w, g_th = h;
    if (!g_target) {
      LOG("companion: no texture (%s)", SDL_GetError());
      return;
    }
  }
  SDL_Texture* was = SDL_GetRenderTarget(r);
  Uint8 cr, cg, cb, ca;
  SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
  SDL_BlendMode blend;
  SDL_GetRenderDrawBlendMode(r, &blend);
  SDL_SetRenderTarget(r, g_target);
  SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
  SDL_RenderClear(r);
  if (g_content) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    g_content(r, w, h);
  } else {
    menu::Draw(r);
  }
  SDL_Surface* got = SDL_RenderReadPixels(r, nullptr);
  SDL_SetRenderTarget(r, was);
  SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
  SDL_SetRenderDrawBlendMode(r, blend);
  if (!got) return;
  SDL_Surface* rgba = got->format == SDL_PIXELFORMAT_ABGR8888 ? got : SDL_ConvertSurface(got, SDL_PIXELFORMAT_ABGR8888);
  if (rgba) {
    platform::Post(rgba->pixels, rgba->w, rgba->h, rgba->pitch);
    for (const Shot& s : g_shots)
      if (s.frame == g_frame) {
        SDL_SaveBMP(rgba, s.path.c_str());
        LOG("companion: picture %s", s.path.c_str());
      }
  }
  if (rgba && rgba != got) SDL_DestroySurface(rgba);
  SDL_DestroySurface(got);
}

menu::Result Pump() {
  menu::Result result = menu::Result::kNone;
  platform::TouchEvent t;
  while (platform::PopTouch(&t)) {
    const menu::Result r = menu::Touch(t.x, t.y, t.phase);
    if (r != menu::Result::kNone) result = r;
    g_dirty = true;
  }
  return result;
}

void SetContent(void (*draw)(SDL_Renderer*, int, int)) {
  g_content = draw;
  g_dirty = true;
}

bool PopTouch(float* x, float* y, int* phase) {
  platform::TouchEvent t;
  if (!platform::PopTouch(&t)) return false;
  *x = t.x, *y = t.y, *phase = t.phase;
  return true;
}

void Shutdown() {
  if (g_target) SDL_DestroyTexture(g_target), g_target = nullptr;
}

}  // namespace companion
