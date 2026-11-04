#ifndef PACMAN_MAZE_DRAW_H
#define PACMAN_MAZE_DRAW_H

#include <SDL.h>
#include <stdbool.h>

#include "assets.h"
#include "maze.h"

// Draw the walls of the plane, and its food if showFood
void plane_draw(const Plane *p, SDL_Renderer *renderer, const Assets *assets, SDL_Color wallColor, bool showFood);

#endif
