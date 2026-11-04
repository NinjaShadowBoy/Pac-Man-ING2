// Smoke test: drives the real game with scripted input on SDL's dummy video
// and audio drivers, so it runs without a screen. Meant to be built with
// AddressSanitizer to catch memory errors in the SDL code paths.
//
// It saves into a folder of its own (PACMAN_SAVE_DIR, by default
// pacman_smoke_saves in the temp folder), so real saves are left alone.
// See the "pacman_smoke" target in CMakeLists.txt.

#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "audio.h"
#include "config.h"
#include "game.h"
#include "menu.h"
#include "platform.h"
#include "resources.h"
#include "screens.h"

int pacman_main(int argc, char *argv[]); // main.c, renamed for this build

typedef enum { STEP_KEY, STEP_TEXT, STEP_ARROWS, STEP_MOUSE_MOVE, STEP_MOUSE_CLICK, STEP_QUIT, STEP_END } StepType;

typedef struct {
    Uint32 delayMs; // Wait before the step
    StepType type;
    SDL_Keycode key;
    const char *text;
    int x, y;
    Uint32 durationMs; // STEP_ARROWS: random arrow keys for this long
} Step;

static SDL_atomic_t phaseDone;
static int failures = 0;

static void push_key(SDL_Keycode key) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_KEYDOWN;
    e.key.state = SDL_PRESSED;
    e.key.keysym.sym = key;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    SDL_PushEvent(&e);
    e.type = SDL_KEYUP;
    e.key.state = SDL_RELEASED;
    SDL_PushEvent(&e);
}

// Sleep, but give up as soon as the phase is over
static bool sleep_unless_done(Uint32 ms) {
    for (Uint32 waited = 0; waited < ms; waited += 10) {
        if (SDL_AtomicGet(&phaseDone)) {
            return false;
        }
        SDL_Delay(10);
    }
    return !SDL_AtomicGet(&phaseDone);
}

static int run_script(void *data) {
    const Step *step = data;
    for (; step->type != STEP_END; step++) {
        if (!sleep_unless_done(step->delayMs)) {
            return 0;
        }
        SDL_Event e;
        SDL_zero(e);
        switch (step->type) {
            case STEP_KEY:
                push_key(step->key);
                break;
            case STEP_TEXT:
                e.type = SDL_TEXTINPUT;
                SDL_strlcpy(e.text.text, step->text, sizeof e.text.text);
                SDL_PushEvent(&e);
                break;
            case STEP_ARROWS: {
                static const SDL_Keycode arrows[] = {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN};
                for (Uint32 t = 0; t < step->durationMs; t += 150) {
                    push_key(arrows[rand() % 4]);
                    if (!sleep_unless_done(150)) {
                        return 0;
                    }
                }
                break;
            }
            case STEP_MOUSE_MOVE:
                e.type = SDL_MOUSEMOTION;
                e.motion.x = step->x;
                e.motion.y = step->y;
                SDL_PushEvent(&e);
                break;
            case STEP_MOUSE_CLICK:
                e.type = SDL_MOUSEBUTTONDOWN;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.state = SDL_PRESSED;
                e.button.x = step->x;
                e.button.y = step->y;
                SDL_PushEvent(&e);
                break;
            case STEP_QUIT:
                e.type = SDL_QUIT;
                SDL_PushEvent(&e);
                break;
            default:
                break;
        }
    }
    return 0;
}

// Run one phase on this thread while its script plays on another
#define RUN_PHASE(name, script, call)                                          \
    do {                                                                       \
        printf("phase: %s\n", name);                                           \
        fflush(stdout);                                                        \
        SDL_AtomicSet(&phaseDone, 0);                                          \
        Uint64 phaseStart = SDL_GetPerformanceCounter();                       \
        SDL_Thread *thread = SDL_CreateThread(run_script, name, (void *)(script)); \
        call;                                                                  \
        SDL_AtomicSet(&phaseDone, 1);                                          \
        SDL_WaitThread(thread, NULL);                                          \
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);                        \
        printf("  took %.1f s\n", (double)(SDL_GetPerformanceCounter() - phaseStart) / \
                                     (double)SDL_GetPerformanceFrequency());   \
    } while (0)

#define EXPECT(cond)                                                     \
    do {                                                                 \
        if (!(cond)) {                                                   \
            fprintf(stderr, "%s:%d: EXPECT failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                  \
        }                                                                \
    } while (0)

// Step constructors
#define KEY(ms, k) {.delayMs = (ms), .type = STEP_KEY, .key = (k)}
#define TEXT(ms, t) {.delayMs = (ms), .type = STEP_TEXT, .text = (t)}
#define ARROWS(ms, duration) {.delayMs = (ms), .type = STEP_ARROWS, .durationMs = (duration)}
#define MOUSE_MOVE(ms, px, py) {.delayMs = (ms), .type = STEP_MOUSE_MOVE, .x = (px), .y = (py)}
#define MOUSE_CLICK(ms, px, py) {.delayMs = (ms), .type = STEP_MOUSE_CLICK, .x = (px), .y = (py)}
#define QUIT(ms) {.delayMs = (ms), .type = STEP_QUIT}
#define END {.type = STEP_END}

static const Step NO_INPUT_THEN_QUIT[] = {QUIT(240000), END};

static const Step SCORE_SCREEN[] = {
    // Key presses speed the count up. Seven used to freeze the game
    KEY(300, SDLK_a), KEY(50, SDLK_a), KEY(50, SDLK_a), KEY(50, SDLK_a), KEY(50, SDLK_a), KEY(50, SDLK_a),
    KEY(50, SDLK_a),
    KEY(6000, SDLK_SPACE), KEY(2000, SDLK_SPACE), KEY(2000, SDLK_SPACE),
    QUIT(20000), END,
};

static const Step NAME_ENTRY[] = {
    TEXT(200, "Zo\xC3\xAB"),
    TEXT(50, ", the %s%n"),
    TEXT(50, "0123456789012345678901234567890"), // Too long, must be ignored
    TEXT(50, "\xF0\x9F\x98\x80"),               // 4 byte character
    KEY(50, SDLK_BACKSPACE),
    KEY(50, SDLK_BACKSPACE),
    TEXT(50, "!"),
    KEY(200, SDLK_RETURN),
    QUIT(20000), END,
};

static const Step PLAY_THEN_LEAVE[] = {
    KEY(1500, SDLK_a), // Skip the maze animation
    ARROWS(0, 15000),
    KEY(200, SDLK_SPACE),  // Pause
    KEY(200, SDLK_DOWN),   // "Main Menu"
    KEY(200, SDLK_RETURN),
    QUIT(30000), END,
};

static const Step BIG_MENU[] = {
    KEY(300, SDLK_UP), // Wraps to "Back"
    KEY(200, SDLK_DOWN),
    MOUSE_MOVE(200, 200, 300),
    MOUSE_MOVE(200, 900, 300), // Second column
    MOUSE_CLICK(200, 5, 5),    // Not on an option
    KEY(200, SDLK_RETURN),
    QUIT(10000), END,
};

static const Step ANY_KEY[] = {KEY(1000, SDLK_x), QUIT(20000), END};

static const Step FULL_GAME[] = {
    KEY(10000, SDLK_DOWN), KEY(200, SDLK_DOWN), KEY(200, SDLK_DOWN), // After the sounds load
    KEY(200, SDLK_RETURN), // Leader Boards
    KEY(1500, SDLK_x),     // Back
    KEY(4000, SDLK_RETURN), // Classic
    KEY(1500, SDLK_RETURN), // Level 1
    ARROWS(0, 5000),
    KEY(200, SDLK_SPACE), KEY(200, SDLK_UP), KEY(200, SDLK_RETURN), // Pause, Main Menu
    KEY(6000, SDLK_UP),     // Quit
    KEY(300, SDLK_RETURN),
    QUIT(30000), END,
};

static bool init(App *app) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        return false;
    }
    if (!resources_embedded() && !platform_enter_game_dir(ASSET_PROBE_FILE)) {
        return false;
    }
    if (!app_open_saves(app)) {
        return false;
    }
    app->window = SDL_CreateWindow("smoke", 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0);
    app->renderer = app->window ? SDL_CreateRenderer(app->window, -1, SDL_RENDERER_SOFTWARE) : NULL;
    if (app->renderer == NULL || TTF_Init() != 0 || IMG_Init(IMG_INIT_PNG) == 0) {
        return false;
    }
    SDL_RenderSetLogicalSize(app->renderer, LOGICAL_WIDTH, LOGICAL_HEIGHT);
    audio_init();
    if (!assets_load(&app->assets, app->renderer)) {
        return false;
    }
    digits_create(&app->digits, app->renderer, 40, (SDL_Color){255, 255, 25, 255});
    return true;
}

static void shutdown(App *app) {
    digits_destroy(&app->digits);
    assets_free(&app->assets);
    audio_quit();
    SDL_DestroyRenderer(app->renderer);
    SDL_DestroyWindow(app->window);
    app_close_saves(app);
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
}

// Use an empty save folder of our own
static void use_test_saves(void) {
    if (SDL_getenv(SAVE_DIR_ENV) == NULL) {
        const char *temp = SDL_getenv("TMPDIR");
        temp = temp != NULL ? temp : SDL_getenv("TEMP");
        char dir[1024];
        SDL_snprintf(dir, sizeof dir, "%s/pacman_smoke_saves", temp != NULL ? temp : ".");
        SDL_setenv(SAVE_DIR_ENV, dir, 1);
    }
    char *dir = platform_save_dir();
    if (dir != NULL) {
        char path[1100];
        SDL_snprintf(path, sizeof path, "%s%s", dir, PROGRESS_FILE);
        remove(path);
        SDL_snprintf(path, sizeof path, "%s%s", dir, RECORDS_FILE);
        remove(path);
        printf("saves in %s\n", dir);
        SDL_free(dir);
    }
}

int main(int argc, char *argv[]) {
    (void)argc;
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    use_test_saves();
    srand(1234);

    App app;
    SDL_zero(app);
    if (!init(&app)) {
        fprintf(stderr, "init failed: %s\n", SDL_GetError());
        return 1;
    }

    int score = 0;
    LevelResult result = LEVEL_ABANDONED;
    RUN_PHASE("classic level, no input until game over", NO_INPUT_THEN_QUIT,
              result = game_play_level(&app, MODE_CLASSIC, 0, &score));
    printf("  result %d, score %d, high %d\n", result, score, app.progress.highScore[MODE_CLASSIC]);
    EXPECT(result == LEVEL_LOST);
    EXPECT(app.progress.highScore[MODE_CLASSIC] > 0); // Ate the food under the start position
    EXPECT(!app.quit);
    app.quit = false;

    RUN_PHASE("score animation", SCORE_SCREEN, screen_score_animation(&app, 1230, 1.5f));
    EXPECT(!app.quit);
    app.quit = false;

    char name[RECORD_NAME_SIZE];
    RUN_PHASE("name entry", NAME_ENTRY, screen_name_entry(&app, name, sizeof name));
    printf("  name \"%s\"\n", name);
    EXPECT(strlen(name) < sizeof name);
    EXPECT(!app.quit);
    app.quit = false;

    score = 0;
    RUN_PHASE("random level 30", PLAY_THEN_LEAVE, result = game_play_level(&app, MODE_RANDOM, MAX_LEVELS - 1, &score));
    printf("  result %d, score %d\n", result, score);
    EXPECT(result == LEVEL_ABANDONED && !app.quit);
    app.quit = false;

    RUN_PHASE("crazy level 22", PLAY_THEN_LEAVE, result = game_play_level(&app, MODE_CRAZY, 21, &score));
    printf("  result %d, score %d\n", result, score);
    EXPECT(result == LEVEL_ABANDONED && !app.quit);
    app.quit = false;

    const char *options[MAX_LEVELS + 1];
    for (int i = 0; i <= MAX_LEVELS; i++) {
        options[i] = i == MAX_LEVELS ? "Back" : "Level";
    }
    MenuSpec spec = {"Big", options, MAX_LEVELS + 1, 35, 20, 140, 50, {255, 240, 0, 255}, {50, 50, 100, 255},
                     SOUND_STAGE_SELECT, SOUND_CLICK};
    int choice = -2;
    RUN_PHASE("menu with every level", BIG_MENU, choice = menu_run(&app, &spec));
    printf("  choice %d\n", choice);
    EXPECT(choice >= 0 && choice < MAX_LEVELS);
    app.quit = false;

    RUN_PHASE("leader board", ANY_KEY, screen_leaderboard(&app));
    RUN_PHASE("credits", ANY_KEY, screen_credits(&app));
    EXPECT(!app.quit);
    shutdown(&app);

    int status = 1;
    RUN_PHASE("full game through main()", FULL_GAME, status = pacman_main(1, argv));
    EXPECT(status == 0);

    // main() saved the progress when it quit
    char *dir = platform_save_dir();
    char *path = NULL;
    Progress saved;
    EXPECT(dir != NULL && SDL_asprintf(&path, "%s%s", dir, PROGRESS_FILE) > 0);
    EXPECT(path != NULL && progress_load(&saved, path, MAX_LEVELS) == SAVE_OK);
    SDL_free(path);
    SDL_free(dir);

    if (failures > 0) {
        fprintf(stderr, "%d expectation(s) failed\n", failures);
        return 1;
    }
    printf("Smoke test passed\n");
    return 0;
}
