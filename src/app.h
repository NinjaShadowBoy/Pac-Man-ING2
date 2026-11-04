#ifndef PACMAN_APP_H
#define PACMAN_APP_H

#include <SDL.h>
#include <stdbool.h>

#include "assets.h"
#include "button.h"
#include "save.h"

// State shared by every screen of the game
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Assets assets;
    DigitSet digits; // Score digits of the level screen
    Progress progress;
    bool quit; // The window was closed: every loop must end
} App;

// Milliseconds since a time taken with SDL_GetTicks64(). Signed, so it can
// be compared with durations that a formula made negative.
static inline Sint64 ms_since(Uint64 since) {
    return (Sint64)(SDL_GetTicks64() - since);
}

// Handle pending events for screens that only care about closing the window
void app_pump_events(App *app);
// Wait while keeping the window responsive. Returns early if the app quits
void app_wait(App *app, Uint32 ms);

#endif
