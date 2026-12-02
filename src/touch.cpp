// touch.cpp - see touch.h. Fingers are tracked in an event watch (on Android the touch events arrive from the
// Java thread); the virtual pad's Update (called by SDL on the main thread as joysticks update) turns them into
// sticks and buttons.
#include "touch.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

#include "glyphs.h"
#include "log.h"

namespace touch {
namespace {

enum class Kind { kNone, kLeftStick, kRightStick, kButton, kTrigger };

struct Finger {
  SDL_FingerID id;
  Kind kind = Kind::kNone;
  int control = 0;      // kButton: an SDL_GamepadButton; kTrigger: an SDL_GamepadAxis
  float x0 = 0, y0 = 0;  // where it landed (window 0..1); a stick's centre
  float x = 0, y = 0;    // now
};

// A button's place in units of u (the screen height x kUnit) from a corner.
struct Place {
  int control;
  bool trigger;
  const char* label;
  float cx, cy;  // centre: + from the left / top, - from the right / bottom
  float radius;
};
constexpr float kUnit = 0.11f;
const Place kPlaces[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, false, "A", -2.2f, -1.2f, 0.62f},
    {SDL_GAMEPAD_BUTTON_EAST, false, "B", -1.1f, -2.3f, 0.62f},
    {SDL_GAMEPAD_BUTTON_WEST, false, "X", -3.3f, -2.3f, 0.62f},
    {SDL_GAMEPAD_BUTTON_NORTH, false, "Y", -2.2f, -3.4f, 0.62f},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false, "LB", 2.4f, 0.8f, 0.55f},
    {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true, "LT", 1.0f, 0.8f, 0.55f},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false, "RB", -2.4f, 0.8f, 0.55f},
    {SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true, "RT", -1.0f, 0.8f, 0.55f},
    {SDL_GAMEPAD_BUTTON_BACK, false, "BACK", 0.0f, 0.8f, 0.5f},  // (BACK / START: either side of the middle, Centre())
    {SDL_GAMEPAD_BUTTON_START, false, "START", 0.0f, 0.8f, 0.5f},
};
constexpr float kStickRadius = 1.3f;  // full deflection, in u

std::mutex g_mutex;
std::vector<Finger> g_fingers;
float g_aspect = 16.0f / 9.0f;  // window width / height, for the layout in 0..1 coordinates
bool g_enabled = false;
bool g_touched = false;  // a finger since the virtual pad last went
SDL_JoystickID g_virtual = 0;
SDL_Joystick* g_joystick = nullptr;

// A place's centre in window 0..1 coordinates.
void Centre(const Place& p, float* x, float* y) {
  const float ux = kUnit / g_aspect, uy = kUnit;
  if (p.control == SDL_GAMEPAD_BUTTON_BACK && !p.trigger) {
    *x = 0.5f - 0.9f * ux, *y = p.cy * uy;
    return;
  }
  if (p.control == SDL_GAMEPAD_BUTTON_START && !p.trigger) {
    *x = 0.5f + 0.9f * ux, *y = p.cy * uy;
    return;
  }
  *x = p.cx >= 0 ? p.cx * ux : 1 + p.cx * ux;
  *y = p.cy >= 0 ? p.cy * uy : 1 + p.cy * uy;
}

const Place* PlaceAt(float x, float y) {
  for (const Place& p : kPlaces) {
    float cx, cy;
    Centre(p, &cx, &cy);
    const float dx = (x - cx) * g_aspect, dy = y - cy;  // in screen heights
    if (dx * dx + dy * dy <= std::pow(p.radius * kUnit * 1.15f, 2)) return &p;
  }
  return nullptr;
}

bool SDLCALL Watch(void*, SDL_Event* e) {
  if (e->type != SDL_EVENT_FINGER_DOWN && e->type != SDL_EVENT_FINGER_MOTION && e->type != SDL_EVENT_FINGER_UP &&
      e->type != SDL_EVENT_FINGER_CANCELED)
    return true;
  std::lock_guard<std::mutex> lock(g_mutex);
  const SDL_FingerID id = e->tfinger.fingerID;
  auto it = std::find_if(g_fingers.begin(), g_fingers.end(), [&](const Finger& f) { return f.id == id; });
  const float x = e->tfinger.x, y = e->tfinger.y;
  if (e->type == SDL_EVENT_FINGER_DOWN) {
    if (it != g_fingers.end()) g_fingers.erase(it);
    Finger f{id};
    f.x0 = f.x = x, f.y0 = f.y = y;
    if (const Place* p = PlaceAt(x, y)) f.kind = p->trigger ? Kind::kTrigger : Kind::kButton, f.control = p->control;
    else if (y > 1.6f * kUnit) f.kind = x < 0.5f ? Kind::kLeftStick : Kind::kRightStick;
    g_fingers.push_back(f);
    g_touched = true;
  } else if (it != g_fingers.end()) {
    if (e->type == SDL_EVENT_FINGER_MOTION) it->x = x, it->y = y;
    else g_fingers.erase(it);
  }
  return true;
}

Sint16 Axis(float v) { return Sint16(std::clamp(v, -1.0f, 1.0f) * 32767); }

void SDLCALL Update(void*) {
  if (!g_joystick) return;
  bool buttons[SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1] = {};
  bool triggers[2] = {};
  float sticks[4] = {};
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const Finger& f : g_fingers) {
      switch (f.kind) {
        case Kind::kButton: buttons[f.control] = true; break;
        case Kind::kTrigger: triggers[f.control == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = true; break;
        case Kind::kLeftStick: case Kind::kRightStick: {
          const float r = kStickRadius * kUnit;
          float dx = (f.x - f.x0) * g_aspect / r, dy = (f.y - f.y0) / r;
          const float len = std::sqrt(dx * dx + dy * dy);
          if (len > 1) dx /= len, dy /= len;
          const int at = f.kind == Kind::kLeftStick ? 0 : 2;
          sticks[at] = dx, sticks[at + 1] = dy;
          break;
        }
        case Kind::kNone: break;
      }
    }
  }
  for (int b = 0; b <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT; ++b) SDL_SetJoystickVirtualButton(g_joystick, b, buttons[b]);
  for (int a = 0; a < 4; ++a) SDL_SetJoystickVirtualAxis(g_joystick, a, Axis(sticks[a]));
  SDL_SetJoystickVirtualAxis(g_joystick, 4, triggers[0] ? 32767 : -32768);
  SDL_SetJoystickVirtualAxis(g_joystick, 5, triggers[1] ? 32767 : -32768);
}

bool RealPadConnected() {
  int n = 0;
  bool real = false;
  if (SDL_JoystickID* ids = SDL_GetGamepads(&n)) {
    for (int i = 0; i < n; ++i) real |= ids[i] != g_virtual && !SDL_IsJoystickVirtual(ids[i]);
    SDL_free(ids);
  }
  return real;
}

void Attach() {
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.naxes = 6;
  desc.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
  desc.button_mask = (1u << (SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1)) - 1;
  desc.axis_mask = (1u << 6) - 1;
  desc.name = "Touch screen";
  desc.Update = Update;
  g_virtual = SDL_AttachVirtualJoystick(&desc);
  g_joystick = g_virtual ? SDL_OpenJoystick(g_virtual) : nullptr;
  LOG("touch: on-screen pad %s", g_joystick ? "on" : SDL_GetError());
}

void Detach() {
  if (g_joystick) SDL_CloseJoystick(g_joystick), g_joystick = nullptr;
  if (g_virtual) SDL_DetachVirtualJoystick(g_virtual), g_virtual = 0;
  LOG("touch: on-screen pad off (a pad is connected)");
}

void Circle(SDL_Renderer* r, float cx, float cy, float radius, SDL_FColor c, bool filled) {
  constexpr int kSegments = 40;
  if (filled) {
    std::vector<SDL_Vertex> v;
    v.reserve(kSegments * 3);
    for (int i = 0; i < kSegments; ++i) {
      const float a0 = float(i) / kSegments * 6.2831853f, a1 = float(i + 1) / kSegments * 6.2831853f;
      v.push_back({{cx, cy}, c, {}});
      v.push_back({{cx + radius * std::cos(a0), cy + radius * std::sin(a0)}, c, {}});
      v.push_back({{cx + radius * std::cos(a1), cy + radius * std::sin(a1)}, c, {}});
    }
    SDL_RenderGeometry(r, nullptr, v.data(), int(v.size()), nullptr, 0);
    return;
  }
  SDL_FPoint pts[kSegments + 1];
  for (int i = 0; i <= kSegments; ++i) {
    const float a = float(i) / kSegments * 6.2831853f;
    pts[i] = {cx + radius * std::cos(a), cy + radius * std::sin(a)};
  }
  SDL_SetRenderDrawColorFloat(r, c.r, c.g, c.b, c.a);
  SDL_RenderLines(r, pts, kSegments + 1);
}

}  // namespace

void Init(bool enabled) {
  g_enabled = enabled;
  if (!enabled) return;
  SDL_AddEventWatch(Watch, nullptr);
  LOG("touch: on-screen pad when the screen is touched and no pad is connected");
}

void Shutdown() {
  if (g_enabled) SDL_RemoveEventWatch(Watch, nullptr);
  if (g_virtual) Detach();
}

bool Active() { return g_joystick != nullptr; }

void Draw(SDL_Renderer* r) {
  if (!g_enabled || !r) return;
  const bool real = RealPadConnected();
  if (g_joystick && real) {
    Detach();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_touched = false;
  } else if (!g_joystick && !real && g_touched) {
    Attach();
  }
  if (!g_joystick) return;

  int lw = 0, lh = 0;
  SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
  SDL_GetRenderLogicalPresentation(r, &lw, &lh, &mode);
  SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
  int iw = 0, ih = 0;
  SDL_GetCurrentRenderOutputSize(r, &iw, &ih);
  if (iw <= 0 || ih <= 0) return;
  const float w = float(iw), h = float(ih), u = kUnit * h;
  std::vector<Finger> fingers;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_aspect = w / h;
    fingers = g_fingers;
  }
  SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
  const SDL_FColor idle{1, 1, 1, 0.16f}, held{1, 0.78f, 0.35f, 0.45f}, ring{1, 1, 1, 0.35f};
  for (const Place& p : kPlaces) {
    bool down = false;
    for (const Finger& f : fingers)
      down |= (f.kind == Kind::kButton || f.kind == Kind::kTrigger) && f.control == p.control &&
              (f.kind == Kind::kTrigger) == p.trigger;
    float cx, cy;
    Centre(p, &cx, &cy);
    cx *= w, cy *= h;
    Circle(r, cx, cy, p.radius * u, down ? held : idle, true);
    Circle(r, cx, cy, p.radius * u, ring, false);
    const float scale = std::max(1.0f, std::floor(u / 40));
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
    const float tw = float(SDL_strlen(p.label)) * 8 * scale;
    glyphs::Text(r, (cx - tw / 2) / scale, (cy - 4 * scale) / scale, p.label);
    SDL_SetRenderScale(r, 1, 1);
  }
  for (const Finger& f : fingers) {  // the sticks where the thumbs are
    if (f.kind != Kind::kLeftStick && f.kind != Kind::kRightStick) continue;
    const float cx = f.x0 * w, cy = f.y0 * h, radius = kStickRadius * u;
    Circle(r, cx, cy, radius, idle, true);
    Circle(r, cx, cy, radius, ring, false);
    float dx = f.x * w - cx, dy = f.y * h - cy;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > radius) dx *= radius / len, dy *= radius / len;
    Circle(r, cx + dx, cy + dy, 0.5f * u, held, true);
  }
  SDL_SetRenderLogicalPresentation(r, lw, lh, mode);
}

}  // namespace touch
