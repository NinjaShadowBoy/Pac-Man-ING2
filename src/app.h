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
    char *progressPath; // Save files, in the save folder
    char *recordsPath;
    bool quit; // The window was closed: every loop must end
} App;

// Find the save files, import the legacy text files once, and load the
// progress. Returns false if out of memory.
bool app_open_saves(App *app);
void app_close_saves(App *app);
void app_save_progress(const App *app);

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
