#include "app.h"

#include "config.h"
#include "platform.h"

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

// Import the save files of the first version, kept in the game folder
static void import_legacy_saves(App *app) {
    char *legacy = platform_find_game_file(LEGACY_PROGRESS_FILE);
    if (legacy != NULL && progress_import(legacy, app->progressPath, MAX_LEVELS)) {
        SDL_Log("Imported %s into %s", legacy, app->progressPath);
    }
    SDL_free(legacy);
    legacy = platform_find_game_file(LEGACY_RECORDS_FILE);
    if (legacy != NULL && records_import(legacy, app->recordsPath)) {
        SDL_Log("Imported %s into %s", legacy, app->recordsPath);
    }
    SDL_free(legacy);
}

bool app_open_saves(App *app) {
    char *dir = platform_save_dir();
    if (dir == NULL) {
        // Saving still works if the working directory is writable
        SDL_Log("No save folder (%s), saving in the working directory", SDL_GetError());
    }
    const char *prefix = dir != NULL ? dir : "";
    bool ok = SDL_asprintf(&app->progressPath, "%s%s", prefix, PROGRESS_FILE) >= 0 &&
              SDL_asprintf(&app->recordsPath, "%s%s", prefix, RECORDS_FILE) >= 0;
    SDL_free(dir);
    if (!ok) {
        return false;
    }

    if (SDL_getenv(SAVE_DIR_ENV) == NULL) {
        import_legacy_saves(app);
    }
    switch (progress_load(&app->progress, app->progressPath, MAX_LEVELS)) {
        case SAVE_OK:
            break;
        case SAVE_MISSING:
            SDL_Log("No saved progress in %s, starting fresh", app->progressPath);
            break;
        case SAVE_INVALID:
            SDL_Log("The saved progress in %s is damaged or was edited, starting fresh", app->progressPath);
            break;
    }
    return true;
}

void app_close_saves(App *app) {
    SDL_free(app->progressPath);
    SDL_free(app->recordsPath);
    app->progressPath = NULL;
    app->recordsPath = NULL;
}

void app_save_progress(const App *app) {
    if (app->progressPath != NULL && !progress_save(&app->progress, app->progressPath)) {
        SDL_Log("Cannot save progress to %s", app->progressPath);
    }
}
