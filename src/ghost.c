#include "ghost.h"

#include <stdlib.h>

#include "app.h"

#define FRAME_MS 100
#define MAX_STEP_SECONDS 0.008
#define CENTER_PRECISION 6 // Pixels from a cell center that count as "at the center"
#define HEIGHT_RATIO 1.15f // Ghosts are taller than wide
#define RANDOM_TARGET_TRIES 1000

void ghost_init(Ghost *g, int index, double size, int level, double pacSpeed, const Assets *assets) {
    SDL_zerop(g);
    Uint64 now = SDL_GetTicks64();
    g->lastUpdate = SDL_GetPerformanceCounter();
    g->lastFrameSwap = now;
    g->lastTimeHit = now;
    g->startOfFright = now;
    g->startOfScatter = now;
    g->startOfChase = now;
    g->scatterTime = 15000 - 1000 * level;
    g->chaseTime = 30000;
    g->frightTime = 9000 - 250 * level;

    g->type = (GhostType)(index % 4);
    g->state = GHOST_CHASE;
    int skin = index > 3 ? index % GHOST_SKINS : index % 4;
    g->frames = assets->ghostFrames[skin];
    g->frightFrames = assets->ghostFrames[GHOST_FRIGHT_SKIN];
    g->eye = assets->ghostEye;

    // Only the first ghost starts moving (up, out of the ghost house)
    g->moving = index == 0;
    g->heading = DIR_UP;

    g->size = (float)size;
    g->normalSize = g->size;
    g->eatenSize = g->size / 2;
    g->x = 10;
    g->y = 10;
    g->rect = (SDL_FRect){(float)g->x, (float)g->y, g->size, g->size * HEIGHT_RATIO};

    g->speed = level > 8 ? pacSpeed * 0.90 : (0.7 + level * 0.03) * pacSpeed;
    g->eatenSpeed = g->speed * 3;
    g->frightSpeed = g->speed * 0.8;
    g->normalSpeed = g->speed;
}

void ghost_place_home(Ghost *g, int index, const Plane *plan) {
    g->pos = (Coord){plan->sizeX / 2 - (index % 4) % 2, plan->sizeY / 2};
    FRect cell = plane_cell_const(plan, g->pos)->rect;
    g->x = cell.x + cell.w / 2 - g->rect.w / 2 + (index % 4 - 1) * g->size;
    g->y = cell.y + cell.h / 2 - g->rect.h / 2;
    g->immediateDest = (Coord){g->pos.i + (index % 2 ? 1 : -1), g->pos.j};
}

static bool heading(const Ghost *g, Direction d) {
    return g->moving && g->heading == d;
}

static int clamp_index(int value, int max) {
    return value < 0 ? 0 : (value > max ? max : value);
}

void ghost_reverse(Ghost *g, const Plane *plan) {
    if (heading(g, DIR_LEFT) && plane_linked(plan, g->pos, DIR_RIGHT)) {
        g->immediateDest.i = clamp_index(g->immediateDest.i + 2, plan->sizeX - 1);
    } else if (heading(g, DIR_RIGHT) && plane_linked(plan, g->pos, DIR_LEFT)) {
        g->immediateDest.i = clamp_index(g->immediateDest.i - 2, plan->sizeX - 1);
    } else if (heading(g, DIR_DOWN) && plane_linked(plan, g->pos, DIR_UP)) {
        g->immediateDest.j = clamp_index(g->immediateDest.j - 2, plan->sizeY - 1);
    } else if (heading(g, DIR_UP) && plane_linked(plan, g->pos, DIR_DOWN)) {
        g->immediateDest.j = clamp_index(g->immediateDest.j + 2, plan->sizeY - 1);
    }
}

void ghost_frighten(Ghost *g, const Plane *plan) {
    if (g->state == GHOST_EATEN) {
        return;
    }
    g->state = GHOST_FRIGHTENED;
    g->startOfFright = SDL_GetTicks64();
    g->speed = g->frightSpeed;
    ghost_reverse(g, plan);
}

/// Targets

// A cell a ghost can actually walk to
static bool is_valid_target(const Plane *plan, Coord c) {
    return plane_is_open_cell(plan, c);
}

static Coord random_target(const Plane *plan, Coord fallback) {
    for (int k = 0; k < RANDOM_TARGET_TRIES; k++) {
        Coord c = {rand() % plan->sizeX, rand() % plan->sizeY};
        if (is_valid_target(plan, c)) {
            return c;
        }
    }
    return fallback;
}

// Nudge a computed target off walls, as the original game did, and fall
// back to Pac Man's cell if it is still not a cell a ghost can reach
static Coord fix_target(const Plane *plan, Coord t, Coord pacPos) {
    if (plane_contains(plan, t.i, t.j) && plane_is_isolated(plan, t)) {
        t.j -= 1;
    }
    if (!is_valid_target(plan, t)) {
        t.j += 1;
    }
    return is_valid_target(plan, t) ? t : pacPos;
}

static Coord choose_target(Ghost *g, const Ghost *blinky, const Plane *plan, const Pac *pac) {
    Coord t = pac->pos;
    int lastI = plan->sizeX - 1;
    int lastJ = plan->sizeY - 1;

    if (g->state == GHOST_FRIGHTENED) {
        return random_target(plan, pac->pos);
    }
    if (g->state == GHOST_EATEN) {
        Coord home = {lastI / 2, lastJ / 2};
        if (coord_equal(g->pos, home)) {
            // Back in the ghost house: revive
            const Cell *cell = plane_cell_const(plan, g->pos);
            g->state = GHOST_CHASE;
            g->size = g->normalSize;
            g->speed = g->normalSpeed;
            g->y = cell->y + cell->rect.h / 2 - HEIGHT_RATIO * g->size / 2;
            g->x = cell->x + cell->rect.w / 2 - g->size / 2;
        }
        return home;
    }

    switch (g->type) {
        case GHOST_BLINKY: // Red: straight at Pac Man
            if (g->state == GHOST_SCATTER) {
                return (Coord){lastI, 0};
            }
            return t;
        case GHOST_PINKY: // Pink: two cells ahead of Pac Man
            if (g->state == GHOST_SCATTER) {
                return (Coord){0, 0};
            }
        {
            Coord ahead = coord_step(coord_step(t, pac->heading), pac->heading);
            if (plane_contains(plan, ahead.i, ahead.j)) {
                t = ahead;
            }
            return fix_target(plan, t, pac->pos);
        }
        case GHOST_INKY: { // Blue: the cell ahead of Pac Man, mirrored around Blinky
            if (g->state == GHOST_SCATTER) {
                return (Coord){lastI, lastJ};
            }
            Coord ahead = coord_step(t, pac->heading);
            t.i = clamp_index(2 * ahead.i - blinky->pos.i, lastI);
            t.j = clamp_index(2 * ahead.j - blinky->pos.j, lastJ);
            return fix_target(plan, t, pac->pos);
        }
        case GHOST_CLYDE: // Yellow: chases from afar, flees when close
            if (g->state == GHOST_SCATTER ||
                plane_distance(plan, pac->pos, g->pos) < 4 * (plan->cellSize + plan->cellSpacing)) {
                return (Coord){0, lastJ};
            }
            return t;
        default:
            return t;
    }
}

/// Destinations

static void update_state(Ghost *g, const Plane *plan) {
    Uint64 now = SDL_GetTicks64();
    if (g->state == GHOST_CHASE && ms_since(g->startOfChase) > g->chaseTime) {
        g->state = GHOST_SCATTER;
        g->startOfScatter = now;
        ghost_reverse(g, plan);
    }
    if (g->state == GHOST_SCATTER && ms_since(g->startOfScatter) > g->scatterTime) {
        g->state = GHOST_CHASE;
        g->startOfChase = now;
        g->speed = g->normalSpeed;
        ghost_reverse(g, plan);
    }
    if (g->state == GHOST_FRIGHTENED && ms_since(g->startOfFright) > g->frightTime) {
        g->state = GHOST_CHASE;
        g->speed = g->normalSpeed;
        g->startOfChase = now;
        ghost_reverse(g, plan);
    }
}

// The new cell whose center the ghost reached, if any
static bool reached_new_cell(const Ghost *g, const Plane *plan, Coord *reached) {
    int cx = (int)(g->rect.x + g->rect.w / 2);
    int cy = (int)(g->rect.y + g->rect.h / 2);
    for (int i = 0; i < plan->sizeX; i++) {
        for (int j = 0; j < plan->sizeY; j++) {
            Coord c = {i, j};
            if (coord_equal(c, g->pos)) {
                continue;
            }
            FRect r = plane_cell_const(plan, c)->rect;
            int destX = (int)(r.x + r.w / 2);
            int destY = (int)(r.y + r.h / 2);
            if (abs(cx - destX) < CENTER_PRECISION && abs(cy - destY) < CENTER_PRECISION) {
                *reached = c;
                return true;
            }
        }
    }
    return false;
}

static void choose_destination(Ghost *g, Plane *plan) {
    // Greedy choice: the neighbour closest to the target, never turning back
    static const Direction order[] = {DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN};
    static const Direction opposite[] = {[DIR_LEFT] = DIR_RIGHT, [DIR_RIGHT] = DIR_LEFT,
                                         [DIR_UP] = DIR_DOWN, [DIR_DOWN] = DIR_UP};
    double minDistance = 1e11;
    for (int k = 0; k < DIR_COUNT; k++) {
        Direction d = order[k];
        if (heading(g, opposite[d]) || !plane_can_move(plan, g->pos, d)) {
            continue;
        }
        Coord n = coord_step(g->pos, d);
        double dist = plane_distance(plan, g->target, n);
        if (dist < minDistance) {
            minDistance = dist;
            g->immediateDest = n;
        }
    }

    // Better: the first step of a shortest path, unless it means turning back
    Coord best = plane_first_step(plan, g->pos, g->target);
    if (best.i < 0) {
        return;
    }
    if ((g->pos.i < best.i && !heading(g, DIR_LEFT)) || (g->pos.i > best.i && !heading(g, DIR_RIGHT)) ||
        (g->pos.j > best.j && !heading(g, DIR_DOWN)) || (g->pos.j < best.j && !heading(g, DIR_UP))) {
        g->immediateDest = best;
    }
}

void ghosts_update_destinations(Ghost *ghosts, int numGhosts, Plane *plan, const Pac *pac) {
    for (int n = 0; n < numGhosts; n++) {
        Ghost *g = &ghosts[n];
        Coord reached;
        if (!reached_new_cell(g, plan, &reached)) {
            continue;
        }
        g->pos = reached;
        update_state(g, plan);
        g->target = choose_target(g, &ghosts[0], plan, pac);
        choose_destination(g, plan);
    }
}

/// Movement and drawing

static void update_frame(Ghost *g) {
    if (ms_since(g->lastFrameSwap) > FRAME_MS) {
        g->frame++;
        g->lastFrameSwap = SDL_GetTicks64();
    }
    if (g->frame >= GHOST_FRAMES) {
        g->frame = 0;
    }
}

static bool touches(const SDL_FRect *rect, FRect r) {
    SDL_FRect other = {r.x, r.y, r.w, r.h};
    return SDL_HasIntersectionF(rect, &other);
}

void ghost_move(Ghost *g, const Plane *plan) {
    Uint64 now = SDL_GetPerformanceCounter();
    double dt = (double)(now - g->lastUpdate) / (double)SDL_GetPerformanceFrequency();
    g->lastUpdate = now;
    if (dt > MAX_STEP_SECONDS) {
        dt = MAX_STEP_SECONDS;
    }

    // Head for the destination cell. Ghosts trust their destination to be
    // linked, so they do not check walls
    Coord dest = g->immediateDest;
    if (g->pos.i > dest.i) {
        g->moving = true;
        g->heading = DIR_LEFT;
    } else if (g->pos.j < dest.j) {
        g->moving = true;
        g->heading = DIR_DOWN;
    } else if (g->pos.i < dest.i) {
        g->moving = true;
        g->heading = DIR_RIGHT;
    } else if (g->pos.j > dest.j) {
        g->moving = true;
        g->heading = DIR_UP;
    }

    double step = dt * g->speed;
    if (heading(g, DIR_LEFT)) {
        g->x -= step;
    } else if (heading(g, DIR_RIGHT)) {
        g->x += step;
    } else if (heading(g, DIR_UP)) {
        g->y -= step;
    } else if (heading(g, DIR_DOWN)) {
        g->y += step;
    }

    // Walk through the portals like Pac Man
    int midj = plan->sizeY / 2;
    if (g->pos.i == 0 && g->pos.j == midj && touches(&g->rect, plane_portal_rect(plan, true))) {
        g->pos = (Coord){plan->sizeX - 1, midj};
        const Cell *cell = plane_cell_const(plan, g->pos);
        g->x = cell->rect.x + cell->rect.w - g->size + plan->cellSpacing / 2 - 2;
        g->y = cell->y + cell->rect.h / 2 - HEIGHT_RATIO * g->size / 2;
    }
    if (g->pos.i == plan->sizeX - 1 && g->pos.j == midj && touches(&g->rect, plane_portal_rect(plan, false))) {
        g->pos = (Coord){0, midj};
        const Cell *cell = plane_cell_const(plan, g->pos);
        g->x = cell->x - plan->cellSpacing / 2 + 2;
        g->y = cell->y + cell->rect.h / 2 - HEIGHT_RATIO * g->size / 2;
    }

    update_frame(g);
}

static void draw_eye(const Ghost *g, SDL_Renderer *renderer, float x, float y, float size, double angle) {
    SDL_FRect r = {x, y, size, size};
    SDL_RenderCopyExF(renderer, g->eye, NULL, &r, angle, NULL, SDL_FLIP_NONE);
}

void ghost_draw(Ghost *g, SDL_Renderer *renderer) {
    g->rect = (SDL_FRect){(float)g->x, (float)g->y, g->size, g->size * HEIGHT_RATIO};
    if (g->state != GHOST_EATEN) { // Eaten ghosts are just eyes
        SDL_Texture *const *frames = g->state == GHOST_FRIGHTENED ? g->frightFrames : g->frames;
        SDL_RenderCopyF(renderer, frames[g->frame], NULL, &g->rect);
    }

    // Two eyes looking where the ghost goes
    float eyeSize = g->size / 2.5f;
    float x = (float)(g->x + g->size / 4.0 - eyeSize / 2 + g->size / 60.0);
    float y = (float)(g->y + HEIGHT_RATIO * g->size / 3.0 - eyeSize / 2);
    float eyeGap = g->size / 2.0f - g->size / 60.0f;
    if (heading(g, DIR_RIGHT)) {
        x += g->size / 20.0f;
        draw_eye(g, renderer, x, y, eyeSize, 0);
        draw_eye(g, renderer, x + eyeGap, y, eyeSize, 0);
    } else if (heading(g, DIR_LEFT)) {
        x -= g->size / 30.0f;
        draw_eye(g, renderer, x, y, eyeSize, 180);
        draw_eye(g, renderer, x + eyeGap, y, eyeSize, 180);
    } else if (heading(g, DIR_UP)) {
        y -= HEIGHT_RATIO * g->size / 20.0f;
        draw_eye(g, renderer, x, y, eyeSize, -90);
        draw_eye(g, renderer, x + eyeGap, y, eyeSize, -90);
    } else if (heading(g, DIR_DOWN)) {
        y += HEIGHT_RATIO * g->size / 20.0f;
        draw_eye(g, renderer, x, y, eyeSize, 90);
        draw_eye(g, renderer, x + eyeGap, y, eyeSize, 90);
    }
}
