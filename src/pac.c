#include "pac.h"

#include "app.h"
#include "assets.h"

#define FRAME_MS 20
#define MAX_STEP_SECONDS 0.01 // Longer frames are slowed down, not skipped
#define NO_LIMIT 100000000

void pac_init(Pac *p, double size, int level, SDL_Texture *const *frames) {
    SDL_zerop(p);
    p->frames = frames;
    p->lives = PAC_START_LIVES;
    p->level = level;
    p->lastUpdate = SDL_GetPerformanceCounter();
    p->lastFrameSwap = SDL_GetTicks64();

    p->moving = false;
    p->heading = DIR_RIGHT;
    p->angle = 0;
    p->targetAngle = 0;
    p->x = 10;
    p->y = 10;
    p->speed = (3.5 + level * 0.20) * size;

    p->maxSize = size;
    p->size = p->maxSize;
    p->minSize = p->size * 0.5;
    p->deltaSize = (p->maxSize - p->minSize) / (15 - level / 3);
}

void pac_set_heading(Pac *p, Direction heading) {
    p->moving = true;
    p->heading = heading;
}

void pac_place_at_start(Pac *p, const Plane *plan) {
    p->pos = (Coord){plan->sizeX / 2 - 1, plan->sizeY - 3};
    FRect cell = plane_cell_const(plan, p->pos)->rect;
    p->x = cell.x + 5;
    p->y = cell.y + 5;
}

static bool heading(const Pac *p, Direction d) {
    return p->moving && p->heading == d;
}

static void update_frame(Pac *p) {
    if (ms_since(p->lastFrameSwap) > FRAME_MS) {
        p->frame++;
        p->lastFrameSwap = SDL_GetTicks64();
    }
    if (p->frame >= PAC_FRAMES) {
        p->frame = 0;
    }
}

static bool touches(const SDL_FRect *rect, FRect r) {
    SDL_FRect other = {r.x, r.y, r.w, r.h};
    return SDL_HasIntersectionF(rect, &other);
}

void pac_update(Pac *p, Plane *plan) {
    Uint64 now = SDL_GetPerformanceCounter();
    double dt = (double)(now - p->lastUpdate) / (double)SDL_GetPerformanceFrequency();
    p->lastUpdate = now;
    if (dt > MAX_STEP_SECONDS) {
        dt = MAX_STEP_SECONDS;
    }

    // Pac Man stays inside his cell unless the cell is linked on that side
    const Cell *cell = plane_cell_const(plan, p->pos);
    int left = (int)p->rect.x;
    int right = (int)(p->rect.x + p->rect.w);
    int top = (int)p->rect.y;
    int bottom = (int)(p->rect.y + p->rect.h);
    int leftLimit = (int)cell->rect.x;
    int rightLimit = (int)(cell->rect.x + cell->rect.w);
    int topLimit = (int)cell->rect.y;
    int bottomLimit = (int)(cell->rect.y + cell->rect.h);
    if (plane_linked(plan, p->pos, DIR_DOWN)) {
        bottomLimit = NO_LIMIT;
    }
    if (plane_linked(plan, p->pos, DIR_UP)) {
        topLimit = -1;
    }
    if (plane_linked(plan, p->pos, DIR_RIGHT)) {
        rightLimit = NO_LIMIT;
    }
    if (plane_linked(plan, p->pos, DIR_LEFT)) {
        leftLimit = -1;
    }

    // Walk through the left portal to the right side, and the other way
    int midj = plan->sizeY / 2;
    if (p->pos.i == 0 && p->pos.j == midj) {
        leftLimit -= 50;
        if (touches(&p->rect, plane_portal_rect(plan, true))) {
            p->pos = (Coord){plan->sizeX - 1, midj};
            const Cell *dest = plane_cell_const(plan, p->pos);
            p->x = dest->rect.x + dest->rect.w - p->size + plan->cellSpacing / 2 - 2;
            p->y = dest->y + dest->rect.h / 2 - p->size / 2;
        }
    }
    if (p->pos.i == plan->sizeX - 1 && p->pos.j == midj) {
        rightLimit += 50;
        if (touches(&p->rect, plane_portal_rect(plan, false))) {
            p->pos = (Coord){0, midj};
            const Cell *dest = plane_cell_const(plan, p->pos);
            p->x = dest->x - plan->cellSpacing / 2 + 2;
            p->y = dest->y + dest->rect.h / 2 - p->size / 2;
        }
    }

    double step = dt * p->speed;
    if (heading(p, DIR_LEFT) && left - step > leftLimit) {
        p->x -= step;
    } else if (heading(p, DIR_RIGHT) && right + step < rightLimit) {
        p->x += step;
    } else if (heading(p, DIR_UP) && top - step > topLimit) {
        p->y -= step;
    } else if (heading(p, DIR_DOWN) && bottom + step < bottomLimit) {
        p->y += step;
    }

    // Turn the mouth towards the heading, the short way round
    if (heading(p, DIR_LEFT)) {
        p->targetAngle = p->angle < 0 ? -180 : 180;
    } else if (heading(p, DIR_RIGHT)) {
        p->targetAngle = 0;
    } else if (heading(p, DIR_UP)) {
        if (p->targetAngle == 180) {
            p->angle = -180;
        }
        p->targetAngle = -90;
    } else if (heading(p, DIR_DOWN)) {
        if (p->targetAngle == -180) {
            p->angle = 180;
        }
        p->targetAngle = 90;
    }
    if (p->angle > p->targetAngle) {
        p->angle -= 120 * p->speed / p->size * dt;
    } else if (p->angle < p->targetAngle) {
        p->angle += 120 * p->speed / p->size * dt;
    }

    // Push back inside the cell
    if (p->x < leftLimit + 1) {
        p->x += step;
    }
    if (p->x + p->rect.w > rightLimit - 1) {
        p->x -= step;
    }
    if (p->y < topLimit + 1) {
        p->y += step;
    }
    if (p->y + p->rect.h > bottomLimit - 1) {
        p->y -= step;
    }

    update_frame(p);
}

void pac_draw(Pac *p, SDL_Renderer *renderer) {
    update_frame(p);
    p->rect = (SDL_FRect){(float)p->x, (float)p->y, (float)p->size, (float)p->size};
    SDL_RenderCopyExF(renderer, p->frames[p->frame], NULL, &p->rect, p->angle, NULL, SDL_FLIP_NONE);
}
