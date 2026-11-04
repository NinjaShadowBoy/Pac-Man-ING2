#include "maze_draw.h"

#include <stdlib.h>

// Walls are drawn as bands of lines around each cell. Open sides get two
// short bands instead, which form the corridor edges.
static void draw_cell_walls(const Plane *p, Coord c, SDL_Renderer *r, SDL_Color wallColor) {
    const Cell *cell = plane_cell_const(p, c);
    int size = (int)p->cellSize;
    int l = (int)p->cellSpacing / 2;
    int x1 = cell->x - 1;
    int y1 = cell->y - 1;
    int x2 = cell->x + size;
    int y2 = cell->y + size;
    int x11 = x1 - l;
    int x22 = x2 + l;
    int y11 = y1 - l;
    int y22 = y2 + l;

    // Portal cells always flash
    if (cell->isColorful || plane_is_portal(p, c)) {
        SDL_SetRenderDrawColor(r, (Uint8)(rand() % 200), (Uint8)(rand() % 200), (Uint8)(rand() % 200), 255);
    } else {
        SDL_SetRenderDrawColor(r, wallColor.r, wallColor.g, wallColor.b, 255);
    }

    for (int i = 0; i < l / 2; i++) {
        if (!plane_linked(p, c, DIR_DOWN)) {
            SDL_RenderDrawLine(r, x1 - l / 2 + i, y2 + i, x2 + l / 2 - i, y2 + i);
        } else {
            SDL_RenderDrawLine(r, x1 - i, y2 + l / 2 - i, x1 - i, y22);
            SDL_RenderDrawLine(r, x2 + i, y2 + l / 2 - i, x2 + i, y22);
        }
        if (!plane_linked(p, c, DIR_UP)) {
            SDL_RenderDrawLine(r, x1 - l / 2 + i, y1 - i, x2 + l / 2 - i, y1 - i);
        } else {
            SDL_RenderDrawLine(r, x1 - i, y1 - l / 2 + i, x1 - i, y11);
            SDL_RenderDrawLine(r, x2 + i, y1 - l / 2 + i, x2 + i, y11);
        }
        if (!plane_linked(p, c, DIR_RIGHT)) {
            SDL_RenderDrawLine(r, x2 + i, y1 - l / 2 + i, x2 + i, y2 + l / 2 - i);
        } else {
            SDL_RenderDrawLine(r, x2 + l / 2 - i, y1 - i, x22, y1 - i);
            SDL_RenderDrawLine(r, x2 + l / 2 - i, y2 + i, x22, y2 + i);
        }
        if (!plane_linked(p, c, DIR_LEFT)) {
            SDL_RenderDrawLine(r, x1 - i, y1 - l / 2 + i, x1 - i, y2 + l / 2 - i);
        } else {
            SDL_RenderDrawLine(r, x1 - l / 2 + i, y1 - i, x11, y1 - i);
            SDL_RenderDrawLine(r, x1 - l / 2 + i, y2 + i, x11, y2 + i);
        }
    }
}

void plane_draw(const Plane *p, SDL_Renderer *renderer, const Assets *assets, SDL_Color wallColor, bool showFood) {
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            if (!plane_is_isolated(p, c)) { // Isolated cells are solid blocks
                draw_cell_walls(p, c, renderer, wallColor);
            }
            if (!showFood) {
                continue;
            }
            const Cell *cell = plane_cell_const(p, c);
            for (int k = 0; k < FOODS_PER_CELL; k++) {
                SDL_Texture *texture = NULL;
                if (cell->foods[k] == FOOD_NORMAL) {
                    texture = assets->food;
                } else if (cell->foods[k] == FOOD_BONUS) {
                    texture = assets->bonus;
                }
                if (texture != NULL) {
                    FRect f = cell->foodRects[k];
                    SDL_FRect rect = {f.x, f.y, f.w, f.h};
                    SDL_RenderCopyF(renderer, texture, NULL, &rect);
                }
            }
        }
    }
}
