#include "game.h"

#include <stdlib.h>

#include "audio.h"
#include "config.h"
#include "ghost.h"
#include "maze_draw.h"
#include "pac.h"

#define MAX_GHOSTS (4 + (MAX_LEVELS - 1) / 4)
#define WIN_DELAY_MS 2000      // The level keeps running this long after the last food
#define WIN_PAC_MOVES_MS 1000  // Pac Man can still move this long after the last food
#define DEATH_TIMEOUT_MS 8000  // Longest death pause, even if the death sound misbehaves
#define END_SOUND_TIMEOUT_MS 10000
#define MIN_MAZE_CHANGE_MS 2000 // Crazy mode never reshuffles faster than this
#define GHOST_POINTS 200
#define HIT_PENALTY 50
#define HEALTH_BAR_SCALE 10
#define POINTS_POPUP_FRAMES 100
#define POINTS_POPUP_PAUSE_FRAME 10

static const SDL_Color WALL_COLOR = {0, 0, 200, 255};
static const SDL_Color WHITE = {255, 255, 255, 255};
static const SDL_Color YELLOW = {255, 255, 0, 255};

typedef struct {
    Button level;
    Button highScore;
    Button score;
    Button points; // The "200" shown when a ghost is eaten
    Button lives;
    Button pause[2][2]; // [option][highlighted]
    Pac lifeIcons[PAC_START_LIVES];
    SDL_FRect frameBar; // Health bar: frame, red background, green health
    SDL_FRect redBar;
    SDL_FRect greenBar;
} Hud;

typedef struct {
    App *app;
    GameMode mode;
    int level;
    Plane plan;
    Pac pac;
    Ghost ghosts[MAX_GHOSTS];
    int numGhosts;
    int score;
    int high;
    Sound stageMusic;

    bool playing;   // False once out of lives or left from the pause menu
    bool abandoned; // Left to the main menu or closed the window
    bool paused;
    int pauseOption; // 0 Continue, 1 Main Menu
    bool startJingle; // Play the start jingle on the next frame
    bool dying;       // Death sound playing: everything is frozen
    Uint64 dyingSince;
    bool won;
    Uint64 wonAt;
    Uint64 lastMazeChange;
    Sint64 mazeChangeMs;

    Hud hud;
} Level;

/// Setup

static bool show_generation(const Plane *plan, Coord previous, Coord current, void *ctx) {
    Level *L = ctx;
    SDL_Renderer *r = L->app->renderer;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            L->app->quit = true;
            return false;
        }
        if (event.type == SDL_KEYDOWN) {
            return false; // Any key skips the animation
        }
    }

    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    FRect prev = plane_cell_const(plan, previous)->rect;
    FRect cur = plane_cell_const(plan, current)->rect;
    SDL_SetRenderDrawColor(r, 85, 85, 85, 255);
    SDL_RenderFillRectF(r, &(SDL_FRect){prev.x, prev.y, prev.w, prev.h});
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_RenderFillRectF(r, &(SDL_FRect){cur.x, cur.y, cur.w, cur.h});
    plane_draw(plan, r, &L->app->assets, WALL_COLOR, false);
    SDL_RenderPresent(r);
    SDL_Delay(20);
    return true;
}

static void hud_create(Hud *h, SDL_Renderer *r, const Level *L) {
    const Plane *plan = &L->plan;
    const Pac *p = &L->pac;
    int right = (int)plan->right;

    char text[32];
    SDL_snprintf(text, sizeof text, "%s lvl %d", game_mode_name(L->mode), L->level + 1);
    h->level = button_create(r, FONT_HUD, 50, WHITE, text);
    h->level.rect.x = right;
    h->level.rect.y = (int)plan->top;

    h->redBar.x = (float)plan->right;
    h->redBar.y = (float)(h->level.rect.y + h->level.rect.h * 1.2);
    h->redBar.w = (float)((p->size - p->minSize) * HEALTH_BAR_SCALE);
    h->redBar.h = (float)(p->size - p->minSize);
    h->greenBar = h->redBar;
    h->frameBar = (SDL_FRect){h->redBar.x - 5, h->redBar.y - 5, h->redBar.w + 10, h->redBar.h + 10};

    h->highScore = button_create(r, FONT_HUD, 35, (SDL_Color){255, 255, 200, 255}, "High score");
    h->highScore.rect.x = right;
    h->highScore.rect.y = (int)(h->frameBar.y + h->frameBar.h + 20);

    h->score = button_create(r, FONT_HUD, 30, WHITE, "Score");
    h->score.rect.x = h->highScore.rect.x;
    h->score.rect.y = h->highScore.rect.y + h->highScore.rect.h + 90;

    h->points = button_create(r, FONT_HUD, 15, (SDL_Color){0, 255, 255, 255}, "200");

    // Pac Man heads, one per life
    for (int i = 0; i < PAC_START_LIVES; i++) {
        pac_init(&h->lifeIcons[i], 50, 0, L->app->assets.pacFrames);
        h->lifeIcons[i].x = plan->right + i * (h->lifeIcons[i].size + 10);
        h->lifeIcons[i].y = h->score.rect.y + h->score.rect.w * 2.3;
    }
    h->lives = button_create(r, FONT_HUD, 30, WHITE, "Lives:");
    h->lives.rect.x = right;
    h->lives.rect.y = (int)(h->lifeIcons[0].y - h->lifeIcons[0].size);

    // Pause menu: [option][0] idle, [option][1] highlighted
    const char *labels[2][2] = {{"Continue", ">>Continue"}, {"Main Menu", ">>Main Menu"}};
    int y = h->score.rect.y + h->score.rect.h + 100;
    for (int o = 0; o < 2; o++) {
        h->pause[o][0] = button_create(r, FONT_MENU_IDLE, 25, WHITE, labels[o][0]);
        h->pause[o][1] = button_create(r, FONT_MENU, 30, YELLOW, labels[o][1]);
        for (int s = 0; s < 2; s++) {
            h->pause[o][s].rect.x = right + 10;
            h->pause[o][s].rect.y = y;
        }
        y += h->pause[o][0].rect.h + 10;
    }
}

static void hud_destroy(Hud *h) {
    button_destroy(&h->level);
    button_destroy(&h->highScore);
    button_destroy(&h->score);
    button_destroy(&h->points);
    button_destroy(&h->lives);
    for (int o = 0; o < 2; o++) {
        button_destroy(&h->pause[o][0]);
        button_destroy(&h->pause[o][1]);
    }
}

static bool level_setup(Level *L, App *app, GameMode mode, int level, int score) {
    SDL_zerop(L);
    L->app = app;
    L->mode = mode;
    L->level = level;
    L->score = score;
    L->high = app->progress.highScore[mode];
    L->playing = true;
    L->startJingle = true;
    L->stageMusic = (Sound)(SOUND_TRACK_0 + level % NUM_LEVEL_TRACKS);
    audio_play(L->stageMusic, -1);

    const Assets *assets = &app->assets;
    Pac *p = &L->pac;
    if (mode == MODE_CLASSIC) {
        pac_init(p, 60 * 3.2 / 4, level, assets->pacFrames);
        p->deltaSize *= 4;
        L->numGhosts = 4;
        if (!plane_init(&L->plan, 10, 11, p->size, p->size, p->size * 1.1, p->size * 0.5)) {
            return false;
        }
        plane_make_classic(&L->plan);
    } else {
        pac_init(p, 1400 / ((18 + level / 2) * 1.6), level, assets->pacFrames);
        p->deltaSize *= 3;
        L->numGhosts = 4 + level / 4;
        if (!plane_init(&L->plan, 10 + level / 2, 11 + level / 2, p->size, p->size, p->size * 1.1, p->size * 0.5)) {
            return false;
        }
        plane_make_random(&L->plan, show_generation, L);
    }
    if (L->numGhosts > MAX_GHOSTS) {
        L->numGhosts = MAX_GHOSTS;
    }

    for (int i = 0; i < L->numGhosts; i++) {
        ghost_init(&L->ghosts[i], i, (0.95 + level * 0.01) * p->size / 1.15, level, p->speed, assets);
        ghost_place_home(&L->ghosts[i], i, &L->plan);
    }
    pac_place_at_start(p, &L->plan);
    audio_play(SOUND_BACKGROUND, -1);

    L->lastMazeChange = SDL_GetTicks64();
    L->mazeChangeMs = 10000 - 500 * level;
    if (L->mazeChangeMs < MIN_MAZE_CHANGE_MS) {
        L->mazeChangeMs = MIN_MAZE_CHANGE_MS;
    }
    hud_create(&L->hud, app->renderer, L);
    return true;
}

/// Rules

static void add_score(Level *L, int points) {
    L->score += points;
    if (L->score < 0) {
        L->score = 0;
    }
}

static void eat_food(Level *L, Cell *cell, int k) {
    Pac *p = &L->pac;
    int value = cell->foods[k];
    cell->foods[k] = FOOD_NONE;
    L->plan.numFoods--;
    add_score(L, value * 10);
    if (p->size < p->maxSize) {
        p->size += value * (p->deltaSize / 10);
    }

    if (value == FOOD_NORMAL) {
        audio_play(SOUND_EAT, 0);
    } else if (value == FOOD_BONUS) {
        // Power up: Pac Man grows and can eat the ghosts
        audio_play(SOUND_SPECIAL_FOOD, 0);
        p->powered = true;
        p->startOfPower = SDL_GetTicks64();
        double range = p->maxSize - p->minSize;
        p->size += range / 1.75;
        p->x -= range / 2;
        p->y -= range / 2;
        if (p->size > p->maxSize * 1.5) {
            p->size = p->maxSize * 1.5;
        }
        L->plan.isColorful = true;
        for (int i = 0; i < L->numGhosts; i++) {
            ghost_frighten(&L->ghosts[i], &L->plan);
        }
    }
}

// Eat food, end the power up, and update the cell Pac Man is in
static void pac_maze_interactions(Level *L) {
    Pac *p = &L->pac;
    Plane *plan = &L->plan;
    FRect posRect = plane_cell_const(plan, p->pos)->rect;
    SDL_FRect currentOverlap;
    SDL_IntersectFRect(&p->rect, &(SDL_FRect){posRect.x, posRect.y, posRect.w, posRect.h}, &currentOverlap);

    // Only the cells around Pac Man matter
    for (int i = p->pos.i - 1; i <= p->pos.i + 1; i++) {
        for (int j = p->pos.j - 1; j <= p->pos.j + 1; j++) {
            if (!plane_contains(plan, i, j)) {
                continue;
            }
            Cell *cell = plane_cell(plan, (Coord){i, j});
            for (int k = 0; k < FOODS_PER_CELL; k++) {
                FRect f = cell->foodRects[k];
                if (cell->foods[k] != FOOD_NONE && SDL_HasIntersectionF(&p->rect, &(SDL_FRect){f.x, f.y, f.w, f.h})) {
                    eat_food(L, cell, k);
                }
            }

            // Shrink back slowly after a power up
            if (!p->powered && p->size > p->maxSize) {
                p->size -= 0.01;
                p->x += 0.01 / 2;
                p->y += 0.01 / 2;
            }
            // The walls stop flashing a second before the ghosts recover
            if (p->powered && ms_since(p->startOfPower) > L->ghosts[0].frightTime - 1000) {
                plan->isColorful = false;
                p->powered = false;
                audio_halt(SOUND_SPECIAL_FOOD);
            }

            // Pac Man's cell is the one he overlaps most
            SDL_FRect overlap;
            FRect r = cell->rect;
            if (SDL_IntersectFRect(&p->rect, &(SDL_FRect){r.x, r.y, r.w, r.h}, &overlap) &&
                overlap.w * overlap.h > currentOverlap.w * currentOverlap.h) {
                p->pos = (Coord){i, j};
                return;
            }
        }
    }
}

static void ghost_pac_collisions(Level *L) {
    Pac *p = &L->pac;
    bool stopAlarm = true; // The alarm plays while a ghost is eaten
    for (int i = 0; i < L->numGhosts; i++) {
        Ghost *g = &L->ghosts[i];
        SDL_FRect overlap;
        if (!L->dying && SDL_IntersectFRect(&p->rect, &g->rect, &overlap)) {
            if (g->state == GHOST_FRIGHTENED) {
                audio_play(SOUND_GHOST_EATEN, 0);
                g->state = GHOST_EATEN;
                g->speed = g->eatenSpeed;
                add_score(L, GHOST_POINTS);
                p->hasEatenGhost = 1;
                continue;
            }
            // A bite needs enough overlap, and a ghost cannot bite twice in a row
            bool bites = (g->state == GHOST_SCATTER || g->state == GHOST_CHASE) &&
                         overlap.w * overlap.h > p->rect.w * p->rect.h / 3 &&
                         ms_since(g->lastTimeHit) > (g->size / g->speed) * 500;
            if (bites) {
                p->size -= p->deltaSize / 2;
                p->x += p->deltaSize / 2;
                p->y += p->deltaSize / 2;
                add_score(L, -HIT_PENALTY);
                audio_play(SOUND_HURT, 0);
                if (p->size < p->minSize) {
                    p->lives--;
                    audio_play(SOUND_DIE, 0);
                    L->dying = true;
                    L->dyingSince = SDL_GetTicks64();
                }
                if (p->lives <= 0) {
                    L->playing = false;
                }
                g->lastTimeHit = SDL_GetTicks64();
            }
        }
        if (g->state == GHOST_EATEN) {
            stopAlarm = false;
        }
    }
    if (stopAlarm) {
        audio_halt(SOUND_ALARM);
    }
}

// Once the death sound is over, start again from the start positions
static void finish_death(Level *L) {
    if (!L->dying || (audio_is_playing(SOUND_DIE) && ms_since(L->dyingSince) < DEATH_TIMEOUT_MS)) {
        return;
    }
    L->dying = false;
    L->startJingle = true;
    if (L->pac.lives > 0) {
        pac_place_at_start(&L->pac, &L->plan);
        L->pac.size = L->pac.maxSize;
    } else {
        audio_play(SOUND_FAIL_LEVEL, 0);
        app_wait(L->app, 1000);
    }
    for (int i = 0; i < L->numGhosts; i++) {
        ghost_place_home(&L->ghosts[i], i, &L->plan);
    }
}

static void handle_events(Level *L) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            L->app->quit = true;
            L->abandoned = true;
            return;
        }
        if (event.type != SDL_KEYDOWN) {
            continue;
        }
        switch (event.key.keysym.sym) {
            case SDLK_LEFT:
                pac_set_heading(&L->pac, DIR_LEFT);
                break;
            case SDLK_RIGHT:
                pac_set_heading(&L->pac, DIR_RIGHT);
                break;
            case SDLK_UP:
                pac_set_heading(&L->pac, DIR_UP);
                break;
            case SDLK_DOWN:
                pac_set_heading(&L->pac, DIR_DOWN);
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (L->paused) {
                    if (L->pauseOption == 0) {
                        L->paused = false;
                    } else {
                        L->playing = false;
                        L->abandoned = true;
                    }
                }
                break;
            case SDLK_SPACE:
                L->paused = !L->paused;
                L->pauseOption = 0;
                break;
            default:
                break;
        }
        SDL_Keycode key = event.key.keysym.sym;
        if (L->paused && (key == SDLK_UP || key == SDLK_DOWN)) {
            L->pauseOption = 1 - L->pauseOption;
        }
    }
}

/// Drawing

static void draw_hud(Level *L) {
    App *app = L->app;
    SDL_Renderer *r = app->renderer;
    Hud *h = &L->hud;
    const Pac *p = &L->pac;

    // The green bar eases towards Pac Man's size
    float health = (float)((p->size - p->minSize) * HEALTH_BAR_SCALE);
    if (h->greenBar.w > health) {
        h->greenBar.w -= (h->greenBar.w - health) / 40;
        if (p->size - p->minSize < 1) {
            h->greenBar.w = 0;
        }
    } else if (h->greenBar.w < health) {
        h->greenBar.w += (health - h->greenBar.w) / 80;
    }

    button_draw(&h->level);
    button_draw(&h->highScore);
    if (L->score > L->high) {
        L->high = L->score;
    }
    digits_draw(&app->digits, L->high, h->highScore.rect.x, h->highScore.rect.y + h->highScore.rect.h + 10);
    button_draw(&h->score);
    digits_draw(&app->digits, L->score, h->score.rect.x, h->score.rect.y + h->score.rect.h + 10);

    double redness = (p->maxSize - p->size) / (p->maxSize - p->minSize) * 255;
    redness = redness < 0 ? 0 : (redness > 255 ? 255 : redness);
    SDL_SetRenderDrawColor(r, 255, 255, 200, 255);
    SDL_RenderFillRectF(r, &h->frameBar);
    SDL_SetRenderDrawColor(r, 200, 0, 0, 255);
    SDL_RenderFillRectF(r, &h->redBar);
    SDL_SetRenderDrawColor(r, (Uint8)redness, 250, 0, 255);
    SDL_RenderFillRectF(r, &h->greenBar);
}

static void draw_lives(Level *L) {
    SDL_Renderer *r = L->app->renderer;
    Hud *h = &L->hud;
    button_draw(&h->lives);
    int lives = L->pac.lives < PAC_START_LIVES ? L->pac.lives : PAC_START_LIVES;
    for (int i = 0; i < lives; i++) {
        pac_draw(&h->lifeIcons[i], r);
        if (i == lives - 1) { // The life at stake flashes
            SDL_SetRenderDrawColor(r, (Uint8)(rand() % 255), (Uint8)(rand() % 255), (Uint8)(rand() % 255), 255);
            SDL_RenderDrawRectF(r, &h->lifeIcons[i].rect);
        }
    }
}

static bool someone_in(const Level *L, Coord cell) {
    if (coord_equal(L->pac.pos, cell)) {
        return true;
    }
    for (int i = 0; i < L->numGhosts; i++) {
        if (coord_equal(L->ghosts[i].pos, cell)) {
            return true;
        }
    }
    return false;
}

// A portal shows while someone stands in front of it
static void draw_portals(const Level *L) {
    SDL_Renderer *r = L->app->renderer;
    const Plane *plan = &L->plan;
    int midj = plan->sizeY / 2;
    if (someone_in(L, (Coord){0, midj})) {
        FRect f = plane_portal_rect(plan, true);
        SDL_SetRenderDrawColor(r, 255, 140, 255, 255);
        SDL_RenderFillRectF(r, &(SDL_FRect){f.x, f.y, f.w, f.h});
    }
    if (someone_in(L, (Coord){plan->sizeX - 1, midj})) {
        FRect f = plane_portal_rect(plan, false);
        SDL_SetRenderDrawColor(r, 140, 255, 255, 255);
        SDL_RenderFillRectF(r, &(SDL_FRect){f.x, f.y, f.w, f.h});
    }
}

static void draw_points_popup(Level *L) {
    Pac *p = &L->pac;
    Button *points = &L->hud.points;
    if (p->hasEatenGhost == POINTS_POPUP_FRAMES) {
        button_draw(points);
        p->hasEatenGhost = 0;
    } else if (p->hasEatenGhost != 0) {
        points->rect.x = (int)(p->rect.x + p->rect.w / 2 - points->rect.w / 2.0f);
        points->rect.y = (int)(p->rect.y - points->rect.h);
        button_draw(points);
        if (p->hasEatenGhost == POINTS_POPUP_PAUSE_FRAME) {
            SDL_Delay(300); // Short freeze, then the alarm while the eyes go home
            audio_play(SOUND_ALARM, -1);
        }
        p->hasEatenGhost++;
    }
    if (audio_is_playing(SOUND_GHOST_EATEN)) {
        points->rect.x = (int)(p->rect.x + p->rect.w / 2 - points->rect.w / 2.0f);
        points->rect.y = (int)(p->rect.y - points->rect.h);
        button_draw(points);
    }
}

/// Main loop

static void play_frame(Level *L) {
    App *app = L->app;
    SDL_Renderer *r = app->renderer;
    Plane *plan = &L->plan;

    finish_death(L);
    handle_events(L);
    if (!L->paused) {
        pac_maze_interactions(L);
        ghost_pac_collisions(L);
    }
    if (L->mode == MODE_CRAZY && ms_since(L->lastMazeChange) > L->mazeChangeMs) {
        plane_reshuffle(plan);
        L->lastMazeChange = SDL_GetTicks64();
    }

    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    draw_hud(L);
    plane_advance_color_wave(plan);
    plane_draw(plan, r, &app->assets, WALL_COLOR, true);
    pac_draw(&L->pac, r);
    draw_lives(L);
    for (int i = 0; i < L->numGhosts; i++) {
        ghost_draw(&L->ghosts[i], r);
    }

    bool frozen = L->paused || L->dying || audio_is_playing(SOUND_BEGIN);
    if (!frozen) {
        if (!L->won || ms_since(L->wonAt) < WIN_PAC_MOVES_MS) {
            pac_update(&L->pac, plan);
        }
        if (!L->won) {
            ghosts_update_destinations(L->ghosts, L->numGhosts, plan, &L->pac);
            for (int i = 0; i < L->numGhosts; i++) {
                ghost_move(&L->ghosts[i], plan);
            }
        }
        draw_portals(L);
    } else if (L->paused) {
        for (int o = 0; o < 2; o++) {
            button_draw(&L->hud.pause[o][L->pauseOption == o ? 1 : 0]);
        }
    }
    draw_points_popup(L);

    if (plan->numFoods <= 0 && !L->won) {
        audio_play(SOUND_STAGE_CLEAR, 0);
        audio_fade_out(SOUND_BACKGROUND, 2000);
        audio_fade_out(L->stageMusic, 2000);
        L->won = true;
        L->wonAt = SDL_GetTicks64();
    }
    SDL_RenderPresent(r);

    // Start jingle first, then the stage music
    if (L->startJingle && L->pac.lives > 0) {
        audio_fade_out(L->stageMusic, 1500);
        audio_play(SOUND_BEGIN, 0);
        L->startJingle = false;
    } else if (!audio_is_playing(SOUND_BEGIN) && !audio_is_playing(L->stageMusic) && L->pac.lives > 0) {
        audio_fade_in(L->stageMusic, -1, 1500);
    }

    SDL_Delay(1); // Do not spin a CPU core at 100%
}

static bool level_running(const Level *L) {
    bool winDelayOver = L->won && ms_since(L->wonAt) >= WIN_DELAY_MS;
    return !L->app->quit && !winDelayOver && (L->playing || L->dying);
}

LevelResult game_play_level(App *app, GameMode mode, int level, int *score) {
    Level *L = calloc(1, sizeof *L);
    if (L == NULL) {
        SDL_Log("Out of memory starting level %d", level + 1);
        return LEVEL_ABANDONED;
    }
    if (!level_setup(L, app, mode, level, *score)) {
        SDL_Log("Cannot create the maze for level %d", level + 1);
        plane_free(&L->plan);
        free(L);
        return LEVEL_ABANDONED;
    }

    while (level_running(L)) {
        play_frame(L);
    }

    for (int s = 0; s < SOUND_COUNT; s++) {
        if (s != SOUND_DIE) {
            audio_fade_out((Sound)s, 1500);
        }
    }
    // Let the stage clear or death sound finish
    Uint64 waitStart = SDL_GetTicks64();
    while (!app->quit && (audio_is_playing(SOUND_STAGE_CLEAR) || audio_is_playing(SOUND_DIE)) &&
           ms_since(waitStart) < END_SOUND_TIMEOUT_MS) {
        app_wait(app, 10);
    }

    if (L->score > L->high) {
        L->high = L->score;
    }
    app->progress.highScore[mode] = L->high;
    *score = L->score;

    LevelResult result = LEVEL_LOST;
    if (L->abandoned || app->quit) {
        result = LEVEL_ABANDONED;
    } else if (L->plan.numFoods <= 0) {
        result = LEVEL_WON;
    }

    hud_destroy(&L->hud);
    plane_free(&L->plan);
    free(L);
    return result;
}
