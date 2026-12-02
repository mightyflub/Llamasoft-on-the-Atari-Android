// inprocess.h - Defender 2000 inside the app (Android, and Linux with LLAMATRON_D2K; owner 2026-12-02): d2k's main
// runs as a function on the app's own window and renderer instead of as d2k.exe. Plain C names: d2k's files rename
// their crt / menu / settings namespaces (CMakeLists.txt), so nothing C++ crosses here.
#pragma once
#include <SDL3/SDL.h>

extern "C" {

// d2k.exe's command line (argv[0] is skipped), run until the player leaves; the window and renderer stay the app's.
// Extra arguments in-process: --art=<folder> (the high-res art pack's folder). An SDL quit is put back for the app.
int d2k_run(int argc, char** argv, SDL_Window* window, SDL_Renderer* renderer);

// From the app (main.cpp), for d2k_run:
void llama_d2k_present(SDL_Renderer* r);                              // touch controls, the second screen, present
bool llama_d2k_second_screen(int* w, int* h);                         // a second screen, and its size
void llama_d2k_set_second_content(void (*draw)(SDL_Renderer*, int, int));  // what it shows (null: the app's panel)
bool llama_d2k_pop_touch(float* x, float* y, int* phase);             // its touches (phase 0 down, 1 move, 2 up)

}
