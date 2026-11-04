#include "app.h"

void app_pump_events(App *app) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            app->quit = true;
        }
    }
}

void app_wait(App *app, Uint32 ms) {
    Uint64 start = SDL_GetTicks64();
    while (!app->quit && ms_since(start) < (Sint64)ms) {
        app_pump_events(app);
        SDL_Delay(10);
    }
}
