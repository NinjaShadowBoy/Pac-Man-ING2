#ifndef PACMAN_PAC_H
#define PACMAN_PAC_H

#include <SDL.h>
#include <stdbool.h>

#include "maze.h"

#define PAC_START_LIVES 3

typedef struct {
    Uint64 lastUpdate; // Performance counter of the last movement update
    Uint64 lastFrameSwap;
    int frame; // Animation frame
    SDL_Texture *const *frames; // PAC_FRAMES textures, owned by Assets

    bool powered; // Ate a bonus: can eat ghosts
    Uint64 startOfPower;
    int lives;
    int level;
    int hasEatenGhost; // Frame counter of the "200" popup, 0 when hidden

    // Pac Man shrinks when hit and grows when eating. Below minSize he dies
    double size;
    double minSize;
    double maxSize;
    double deltaSize;

    bool moving;
    Direction heading;
    double angle; // Degrees, eases towards targetAngle
    double targetAngle;
    double speed; // Pixels per second
    double x;
    double y;

    SDL_FRect rect; // Where he was last drawn. Used for collisions
    Coord pos;      // Cell he is in
} Pac;

void pac_init(Pac *p, double size, int level, SDL_Texture *const *frames);
void pac_set_heading(Pac *p, Direction heading);
// Put Pac Man back on his start cell
void pac_place_at_start(Pac *p, const Plane *plan);
void pac_update(Pac *p, Plane *plan);
void pac_draw(Pac *p, SDL_Renderer *renderer);

#endif
