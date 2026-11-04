#ifndef PACMAN_GHOST_H
#define PACMAN_GHOST_H

#include <SDL.h>
#include <stdbool.h>

#include "assets.h"
#include "maze.h"
#include "pac.h"

typedef enum { GHOST_SCATTER, GHOST_CHASE, GHOST_FRIGHTENED, GHOST_EATEN } GhostState;

// Each type picks its chase target differently
typedef enum { GHOST_BLINKY, GHOST_PINKY, GHOST_INKY, GHOST_CLYDE } GhostType;

typedef struct {
    Uint64 lastUpdate; // Performance counter of the last movement update
    Uint64 lastFrameSwap;
    Uint64 lastTimeHit; // Last time this ghost bit Pac Man
    Uint64 startOfFright;
    Uint64 startOfScatter;
    Uint64 startOfChase;

    int scatterTime; // Milliseconds. Can be negative on high levels
    int chaseTime;
    int frightTime;

    int frame;
    GhostState state;
    GhostType type;
    SDL_Texture *const *frames; // GHOST_FRAMES textures, owned by Assets
    SDL_Texture *const *frightFrames;
    SDL_Texture *eye;

    float size;
    float normalSize;
    float eatenSize;

    bool moving;
    Direction heading;

    double speed;
    double frightSpeed;
    double normalSpeed;
    double eatenSpeed;
    double x;
    double y;

    SDL_FRect rect; // Where it was last drawn. Used for collisions
    Coord pos;      // Cell it is in
    Coord target;   // Cell it is heading for
    Coord immediateDest; // Neighbour cell it is walking to
} Ghost;

void ghost_init(Ghost *g, int index, double size, int level, double pacSpeed, const Assets *assets);
// Put a ghost back in the ghost house. index is its position in the array
void ghost_place_home(Ghost *g, int index, const Plane *plan);
// Turn around, used when the ghost changes state
void ghost_reverse(Ghost *g, const Plane *plan);
void ghost_frighten(Ghost *g, const Plane *plan);
// Choose where each ghost goes next once it reaches the center of a cell
void ghosts_update_destinations(Ghost *ghosts, int numGhosts, Plane *plan, const Pac *pac);
void ghost_move(Ghost *g, const Plane *plan);
void ghost_draw(Ghost *g, SDL_Renderer *renderer);

#endif
