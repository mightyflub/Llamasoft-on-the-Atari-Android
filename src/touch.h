// Touch controls for phones (Android): an on-screen pad drawn over the picture, fed to the rest of the program as
// an SDL virtual gamepad - so every game's pad mapping, the remap and the panel work unchanged. It appears when the
// screen is touched with no real pad connected and goes when one connects (handhelds' own controls are a pad).
//
// Layout (owner's games are twin-stick first): left half a floating stick (where the thumb lands), right half a
// floating right stick, A / B / X / Y bottom right, LB / LT top left, RB / RT top right, BACK (the settings
// panel) and START top middle.
#pragma once

#include <SDL3/SDL.h>

namespace touch {

// Watches the finger events (any thread). enabled: false = never shown (desktop).
void Init(bool enabled);
void Shutdown();
// Once per presented frame, on the main thread: attaches / detaches the virtual pad, then draws it over what is
// drawn (at the output's resolution).
void Draw(SDL_Renderer* r);
// The on-screen pad is in use (pad 1).
bool Active();

}  // namespace touch
