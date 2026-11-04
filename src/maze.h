#ifndef PACMAN_MAZE_H
#define PACMAN_MAZE_H

// Maze logic: the plane (grid of cells), the links between cells, the food,
// maze generation and path finding.
//
// This module does not depend on SDL so it can be unit tested on its own.

#include <stdbool.h>

#define FOODS_PER_CELL 5
#define FOOD_CENTER 4 // Index of the center food. 0..3 follow the Direction order

#define PLANE_MIN_X 10
#define PLANE_MIN_Y 11
#define PLANE_MAX_SIZE 64

typedef enum { FOOD_NONE = 0, FOOD_NORMAL = 1, FOOD_BONUS = 2 } Food;

typedef enum { DIR_UP = 0, DIR_RIGHT = 1, DIR_DOWN = 2, DIR_LEFT = 3, DIR_COUNT = 4 } Direction;

typedef struct {
    int i;
    int j;
} Coord;

typedef struct {
    float x, y, w, h;
} FRect;

typedef struct {
    int x; // Top left corner on screen (whole pixels)
    int y;
    FRect rect;
    FRect foodRects[FOODS_PER_CELL];
    int foods[FOODS_PER_CELL]; // Food values, see Food
    bool isColorful;
} Cell;

typedef struct {
    int sizeX; // Number of cells horizontally
    int sizeY; // Number of cells vertically

    // Edges of the plane on screen
    double top;
    double left;
    double right;
    double bottom;

    double cellSize;
    double cellSpacing;
    int numFoods;    // Food left in the whole plane
    bool isColorful; // Power up active: the walls flash

    Cell *cells; // sizeX * sizeY cells, see plane_cell()

    // A link is an open passage between two cells. Each link is stored once,
    // so the right link of a cell is the left link of its neighbour.
    // The outer border has its own links too.
    unsigned char *hLinks; // (sizeX + 1) * sizeY vertical walls
    unsigned char *vLinks; // sizeX * (sizeY + 1) horizontal walls

    // Scratch memory for path finding and maze generation
    int *scratchDist;
    Coord *scratchCoords;
} Plane;

// Called after each step of the random maze generation. Return false to stop
// receiving calls (the generation itself always completes).
typedef bool (*PlaneProgressFn)(const Plane *p, Coord previous, Coord current, void *ctx);

bool plane_init(Plane *p, int sizeX, int sizeY, double top, double left, double cellSize, double cellSpacing);
void plane_free(Plane *p);

bool plane_contains(const Plane *p, int i, int j);
Cell *plane_cell(Plane *p, Coord c);
const Cell *plane_cell_const(const Plane *p, Coord c);

Coord coord_step(Coord c, Direction d);
bool coord_equal(Coord a, Coord b);

bool plane_linked(const Plane *p, Coord c, Direction d);
void plane_set_link(Plane *p, Coord c, Direction d, bool open);
// Linked and the neighbour is inside the plane
bool plane_can_move(const Plane *p, Coord c, Direction d);

bool plane_is_isolated(const Plane *p, Coord c);
int plane_num_links(const Plane *p, Coord c);
// The closed corridors beside the portals. Nothing can reach them
bool plane_is_side_block(const Plane *p, Coord c);
bool plane_is_portal(const Plane *p, Coord c);
// Inside the plane and reachable in principle: not isolated, not a side block
bool plane_is_open_cell(const Plane *p, Coord c);

// The portal rect beside the left (or right) portal cell
FRect plane_portal_rect(const Plane *p, bool leftPortal);

// Link the plane as the classic Pac Man maze. Needs a 10 x 11 plane
bool plane_make_classic(Plane *p);
// Link the plane as a random maze and remove unreachable food.
// progress may be NULL
void plane_make_random(Plane *p, PlaneProgressFn progress, void *ctx);
// Generate new random links but keep the food (Crazy mode)
void plane_reshuffle(Plane *p);

// First cell on a shortest path from start to end.
// Returns {-1, -1} if start == end or end cannot be reached.
Coord plane_first_step(Plane *p, Coord start, Coord end);

// Straight line distance between two cells on screen
double plane_distance(const Plane *p, Coord a, Coord b);

// Spread the plane's isColorful state one cell further
void plane_advance_color_wave(Plane *p);

#endif
