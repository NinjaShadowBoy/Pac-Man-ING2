#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <stdlib.h>
#include <time.h>

#include "app.h"
#include "audio.h"
#include "config.h"
#include "game.h"
#include "menu.h"
#include "platform.h"
#include "save.h"
#include "screens.h"

static const SDL_Color MENU_SELECTED = {255, 240, 0, 255};
static const SDL_Color MENU_IDLE = {50, 50, 100, 255};

static void fatal(const char *message) {
    SDL_Log("%s", message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, WINDOW_TITLE, message, NULL);
}

static bool app_init(App *app) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fatal(SDL_GetError());
        return false;
    }
    if (!platform_enter_game_dir(ASSET_PROBE_FILE)) {
        fatal("Cannot find the game files (images, fonts, sounds).\n"
              "Run the game from its folder.");
        return false;
    }
    if (!progress_load(&app->progress, PROGRESS_FILE, MAX_LEVELS)) {
        SDL_Log("No saved progress in %s, starting fresh", PROGRESS_FILE);
    }

    app->window = SDL_CreateWindow(WINDOW_TITLE, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, WINDOW_WIDTH,
                                   WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE);
    if (app->window == NULL) {
        fatal(SDL_GetError());
        return false;
    }
    app->renderer = SDL_CreateRenderer(app->window, -1, SDL_RENDERER_ACCELERATED);
    if (app->renderer == NULL) {
        SDL_Log("No accelerated renderer (%s), using software", SDL_GetError());
        app->renderer = SDL_CreateRenderer(app->window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (app->renderer == NULL) {
        fatal(SDL_GetError());
        return false;
    }
    SDL_RenderSetLogicalSize(app->renderer, LOGICAL_WIDTH, LOGICAL_HEIGHT);

    if (TTF_Init() != 0) {
        fatal(TTF_GetError());
        return false;
    }
    if ((IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG) == 0) {
        fatal(IMG_GetError());
        return false;
    }
    audio_init(); // The game runs silently if this fails

    if (!assets_load(&app->assets, app->renderer)) {
        fatal("Some images are missing from the images folder.");
        return false;
    }
    digits_create(&app->digits, app->renderer, 40, (SDL_Color){255, 255, 25, 255});

    SDL_SetRenderDrawColor(app->renderer, 0, 0, 0, 255);
    SDL_RenderClear(app->renderer);
    SDL_RenderPresent(app->renderer);
    return true;
}

static void app_shutdown(App *app) {
    digits_destroy(&app->digits);
    assets_free(&app->assets);
    audio_quit();
    if (app->renderer != NULL) {
        SDL_DestroyRenderer(app->renderer);
    }
    if (app->window != NULL) {
        SDL_DestroyWindow(app->window);
    }
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
}

static void save_progress(const App *app) {
    if (!progress_save(&app->progress, PROGRESS_FILE)) {
        SDL_Log("Cannot save progress to %s", PROGRESS_FILE);
    }
}

// Level menu for a mode. Returns the level (0 based) or -1 for Back
static int choose_level(App *app, GameMode mode) {
    static const char *const titles[MODE_COUNT] = {"Classic", "Random Maze", "CRaZyNeSs"};
    char labels[MAX_LEVELS][16];
    const char *options[MAX_LEVELS + 1];

    int numLevels = app->progress.unlockedLevels[mode];
    numLevels = numLevels < 1 ? 1 : (numLevels > MAX_LEVELS ? MAX_LEVELS : numLevels);
    for (int i = 0; i < numLevels; i++) {
        SDL_snprintf(labels[i], sizeof labels[i], "Level %d", i + 1);
        options[i] = labels[i];
    }
    options[numLevels] = "Back";

    MenuSpec spec = {
        .title = titles[mode],
        .options = options,
        .numOptions = numLevels + 1,
        .fontSize = 35,
        .indent = 20,
        .x = 140,
        .y = 50,
        .selectedColor = MENU_SELECTED,
        .idleColor = MENU_IDLE,
        .music = SOUND_STAGE_SELECT,
        .click = SOUND_CLICK,
    };
    return menu_run(app, &spec);
}

// Ask the player's name and store the game on the leader board
static void record_game(App *app, GameMode mode, int levelReached, int score) {
    float multiplier = 1 + levelReached * 0.1f;
    audio_fade_in(SOUND_NAME_ENTRY, -1, 2000);
    screen_score_animation(app, score, multiplier);

    char name[RECORD_NAME_SIZE] = "";
    if (!app->quit) {
        screen_name_entry(app, name, sizeof name);
    }
    Record record = {.level = levelReached, .score = score};
    record_sanitize_name(record.name, sizeof record.name, name);
    SDL_strlcpy(record.mode, game_mode_name(mode), sizeof record.mode);
    if (!records_append(RECORDS_FILE, &record)) {
        SDL_Log("Cannot save the record to %s", RECORDS_FILE);
    }
    audio_fade_out(SOUND_NAME_ENTRY, 1000);
}

// Play levels from startLevel until the player loses or leaves
static void play_game(App *app, GameMode mode, int startLevel) {
    int score = 0;
    int level = startLevel;
    LevelResult result;
    for (;;) {
        result = game_play_level(app, mode, level, &score);
        if (result != LEVEL_WON || level + 1 >= MAX_LEVELS) {
            break;
        }
        level++;
    }
    // The level being played when the game ended. After a win this is the
    // last level, the loop above stops there
    int levelReached = level;

    if (result != LEVEL_ABANDONED) {
        // Unlock every level reached, never lock one again
        int *unlocked = &app->progress.unlockedLevels[mode];
        int reachable = levelReached + 1 < MAX_LEVELS ? levelReached + 1 : MAX_LEVELS;
        if (*unlocked < reachable) {
            *unlocked = reachable;
        }
        record_game(app, mode, levelReached, score);
    }
    save_progress(app);
    if (!app->quit) {
        screen_wipe(app, 0, 2000);
    }
}

static void run_main_menu(App *app) {
    static const char *const options[] = {"Classic", "Random Maze", "Crazy Maze!?", "Leader Boards", "Credits", "Quit"};
    enum { CHOICE_CLASSIC, CHOICE_RANDOM, CHOICE_CRAZY, CHOICE_LEADERBOARDS, CHOICE_CREDITS };
    MenuSpec spec = {
        .title = "!? PAC MAN ?!",
        .options = options,
        .numOptions = (int)SDL_arraysize(options),
        .fontSize = 50,
        .indent = 100,
        .x = 20,
        .y = 25,
        .selectedColor = MENU_SELECTED,
        .idleColor = MENU_IDLE,
        .music = SOUND_MAIN_MENU,
        .click = SOUND_CLICK,
    };

    while (!app->quit) {
        int choice = menu_run(app, &spec);
        switch (choice) {
            case CHOICE_CLASSIC:
            case CHOICE_RANDOM:
            case CHOICE_CRAZY: {
                GameMode mode = (GameMode)choice; // The first options follow GameMode
                int level = choose_level(app, mode);
                if (level >= 0) {
                    play_game(app, mode, level);
                }
                break;
            }
            case CHOICE_LEADERBOARDS:
                screen_leaderboard(app);
                break;
            case CHOICE_CREDITS:
                screen_credits(app);
                break;
            default: // Quit
                app->quit = true;
                break;
        }
    }
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;
    srand((unsigned)time(NULL));

    App app;
    SDL_zero(app);
    bool started = app_init(&app);
    if (started) {
        run_main_menu(&app);
        save_progress(&app);
    }
    app_shutdown(&app);
    return started ? EXIT_SUCCESS : EXIT_FAILURE;
}
