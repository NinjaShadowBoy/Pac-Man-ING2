#include "maze.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// The classic maze, 10 x 11 cells. Each cell is the space between four '+'.
// A ' ' between two cells is an open link, '#' is a wall.
static const char *const CLASSIC_LAYOUT[] = {
    "+#+#+#+#+#+#+#+#+#+#+",
    "#         #         #",
    "+ +#+ +#+ + +#+ +#+ +",
    "# # # # # # # # # # #",
    "+ +#+ +#+ + +#+ +#+ +",
    "#                   #",
    "+ +#+ + +#+#+ + +#+ +",
    "#     #   #   #     #",
    "+#+#+ +#+ + +#+ +#+#+",
    "    # #       # #    ",
    "+#+#+ + +#+#+ + +#+#+",
    "#                   #",
    "+#+#+ + +#+#+ + +#+#+",
    "    # #       # #    ",
    "+#+#+ + +#+#+ + +#+#+",
    "#         #         #",
    "+ +#+ +#+ + +#+ +#+ +",
    "#   #           #   #",
    "+#+ + + +#+#+ + + +#+",
    "#     #   #   #     #",
    "+ +#+#+#+ + +#+#+#+ +",
    "#                   #",
    "+#+#+#+#+#+#+#+#+#+#+",
};
#define CLASSIC_X 10
#define CLASSIC_Y 11

static const Coord NO_COORD = {-1, -1};

/// Indexing

bool plane_contains(const Plane *p, int i, int j) {
    return i >= 0 && j >= 0 && i < p->sizeX && j < p->sizeY;
}

static size_t cell_index(const Plane *p, Coord c) {
    assert(plane_contains(p, c.i, c.j));
    // Clamp as a last line of defence in release builds
    int i = c.i < 0 ? 0 : (c.i >= p->sizeX ? p->sizeX - 1 : c.i);
    int j = c.j < 0 ? 0 : (c.j >= p->sizeY ? p->sizeY - 1 : c.j);
    return (size_t)i * (size_t)p->sizeY + (size_t)j;
}

Cell *plane_cell(Plane *p, Coord c) {
    return &p->cells[cell_index(p, c)];
}

const Cell *plane_cell_const(const Plane *p, Coord c) {
    return &p->cells[cell_index(p, c)];
}

Coord coord_step(Coord c, Direction d) {
    switch (d) {
        case DIR_UP:
            c.j--;
            break;
        case DIR_RIGHT:
            c.i++;
            break;
        case DIR_DOWN:
            c.j++;
            break;
        case DIR_LEFT:
            c.i--;
            break;
        default:
            break;
    }
    return c;
}

bool coord_equal(Coord a, Coord b) {
    return a.i == b.i && a.j == b.j;
}

/// Links

// Storage of the link on side d of cell c, or NULL if c is outside the plane
static unsigned char *link_slot(const Plane *p, Coord c, Direction d) {
    if (!plane_contains(p, c.i, c.j)) {
        return NULL;
    }
    size_t i = (size_t)c.i;
    size_t j = (size_t)c.j;
    size_t sizeY = (size_t)p->sizeY;
    switch (d) {
        case DIR_LEFT:
            return &p->hLinks[i * sizeY + j];
        case DIR_RIGHT:
            return &p->hLinks[(i + 1) * sizeY + j];
        case DIR_UP:
            return &p->vLinks[i * (sizeY + 1) + j];
        case DIR_DOWN:
            return &p->vLinks[i * (sizeY + 1) + j + 1];
        default:
            return NULL;
    }
}

bool plane_linked(const Plane *p, Coord c, Direction d) {
    const unsigned char *slot = link_slot(p, c, d);
    return slot != NULL && *slot != 0;
}

void plane_set_link(Plane *p, Coord c, Direction d, bool open) {
    unsigned char *slot = link_slot(p, c, d);
    if (slot != NULL) {
        *slot = open ? 1 : 0;
    }
}

bool plane_can_move(const Plane *p, Coord c, Direction d) {
    Coord n = coord_step(c, d);
    return plane_linked(p, c, d) && plane_contains(p, n.i, n.j);
}

bool plane_is_isolated(const Plane *p, Coord c) {
    // Links to the outside of the plane do not count
    for (int d = 0; d < DIR_COUNT; d++) {
        if (plane_can_move(p, c, (Direction)d)) {
            return false;
        }
    }
    return true;
}

int plane_num_links(const Plane *p, Coord c) {
    // Links to the outside of the plane count
    int num = 0;
    for (int d = 0; d < DIR_COUNT; d++) {
        if (plane_linked(p, c, (Direction)d)) {
            num++;
        }
    }
    return num;
}

bool plane_is_side_block(const Plane *p, Coord c) {
    int midj = p->sizeY / 2;
    bool sideColumn = c.i == 0 || c.i == 1 || c.i == p->sizeX - 1 || c.i == p->sizeX - 2;
    return sideColumn && (c.j == midj - 1 || c.j == midj + 1);
}

bool plane_is_portal(const Plane *p, Coord c) {
    return c.j == p->sizeY / 2 && (c.i == 0 || c.i == p->sizeX - 1);
}

bool plane_is_open_cell(const Plane *p, Coord c) {
    return plane_contains(p, c.i, c.j) && !plane_is_side_block(p, c) && !plane_is_isolated(p, c);
}

static int num_isolated_around(const Plane *p, Coord c) {
    int num = 0;
    for (int d = 0; d < DIR_COUNT; d++) {
        Coord n = coord_step(c, (Direction)d);
        if (plane_contains(p, n.i, n.j) && plane_is_isolated(p, n)) {
            num++;
        }
    }
    return num;
}

/// Creation

static FRect food_rect(const Cell *c, double cellSize, double cellSpacing, double fx, double fy, double size) {
    double stride = cellSize + cellSpacing;
    FRect r;
    r.x = (float)((c->x - cellSpacing / 2.0 + stride * fx) - size / 2);
    r.y = (float)((c->y - cellSpacing / 2.0 + stride * fy) - size / 2);
    r.w = (float)size;
    r.h = (float)size;
    return r;
}

bool plane_init(Plane *p, int sizeX, int sizeY, double top, double left, double cellSize, double cellSpacing) {
    memset(p, 0, sizeof *p);
    if (sizeX < PLANE_MIN_X || sizeY < PLANE_MIN_Y || sizeX > PLANE_MAX_SIZE || sizeY > PLANE_MAX_SIZE) {
        return false;
    }

    size_t numCells = (size_t)sizeX * (size_t)sizeY;
    p->cells = calloc(numCells, sizeof *p->cells);
    p->hLinks = calloc((size_t)(sizeX + 1) * (size_t)sizeY, 1);
    p->vLinks = calloc((size_t)sizeX * (size_t)(sizeY + 1), 1);
    p->scratchDist = calloc(numCells, sizeof *p->scratchDist);
    p->scratchCoords = calloc(numCells, sizeof *p->scratchCoords);
    if (!p->cells || !p->hLinks || !p->vLinks || !p->scratchDist || !p->scratchCoords) {
        plane_free(p);
        return false;
    }

    p->sizeX = sizeX;
    p->sizeY = sizeY;
    p->top = top;
    p->left = left;
    p->cellSize = cellSize;
    p->cellSpacing = cellSpacing;
    p->numFoods = sizeX * sizeY * FOODS_PER_CELL;
    p->isColorful = false;

    double stride = cellSize + cellSpacing;
    for (int i = 0; i < sizeX; i++) {
        for (int j = 0; j < sizeY; j++) {
            Cell *c = plane_cell(p, (Coord){i, j});
            c->x = (int)(left + i * stride);
            c->y = (int)(top + j * stride);
            c->rect = (FRect){(float)c->x, (float)c->y, (float)cellSize, (float)cellSize};
            c->isColorful = false;
            for (int k = 0; k < FOODS_PER_CELL; k++) {
                c->foods[k] = FOOD_NORMAL;
            }

            double foodSize = cellSize / 6;
            c->foodRects[DIR_UP] = food_rect(c, cellSize, cellSpacing, 1.0 / 2, 1.0 / 6, foodSize);
            c->foodRects[DIR_RIGHT] = food_rect(c, cellSize, cellSpacing, 5.0 / 6, 1.0 / 2, foodSize);
            c->foodRects[DIR_DOWN] = food_rect(c, cellSize, cellSpacing, 1.0 / 2, 5.0 / 6, foodSize);
            c->foodRects[DIR_LEFT] = food_rect(c, cellSize, cellSpacing, 1.0 / 6, 1.0 / 2, foodSize);

            // Bonus food near the four corners
            if ((i == 0 || i == sizeX - 1) && (j == 2 || j == sizeY - 2)) {
                c->foods[FOOD_CENTER] = FOOD_BONUS;
                foodSize = cellSize / 3;
            }
            c->foodRects[FOOD_CENTER] = food_rect(c, cellSize, cellSpacing, 1.0 / 2, 1.0 / 2, foodSize);
        }
    }

    const Cell *last = plane_cell_const(p, (Coord){sizeX - 1, sizeY - 1});
    p->bottom = last->y + cellSize + cellSpacing * 2;
    p->right = last->x + cellSize + cellSpacing * 2;
    return true;
}

void plane_free(Plane *p) {
    free(p->cells);
    free(p->hLinks);
    free(p->vLinks);
    free(p->scratchDist);
    free(p->scratchCoords);
    memset(p, 0, sizeof *p);
}

/// Maze generation

// Set all four links of a cell. open lists the open sides: any of "TRBL"
static void set_cell_links(Plane *p, int i, int j, const char *open) {
    Coord c = {i, j};
    plane_set_link(p, c, DIR_UP, strchr(open, 'T') != NULL);
    plane_set_link(p, c, DIR_RIGHT, strchr(open, 'R') != NULL);
    plane_set_link(p, c, DIR_DOWN, strchr(open, 'B') != NULL);
    plane_set_link(p, c, DIR_LEFT, strchr(open, 'L') != NULL);
}

// Remove the food Pac Man cannot reach: food facing a wall, and all the food
// in side blocks and isolated cells
static void remove_unreachable_food(Plane *p) {
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            Cell *cell = plane_cell(p, c);
            if (plane_is_side_block(p, c) || plane_is_isolated(p, c)) {
                for (int k = 0; k < FOODS_PER_CELL; k++) {
                    cell->foods[k] = FOOD_NONE;
                    p->numFoods--;
                }
                continue;
            }
            for (int d = 0; d < DIR_COUNT; d++) {
                if (!plane_linked(p, c, (Direction)d)) {
                    cell->foods[d] = FOOD_NONE;
                    p->numFoods--;
                }
            }
        }
    }
}

bool plane_make_classic(Plane *p) {
    if (p->sizeX != CLASSIC_X || p->sizeY != CLASSIC_Y) {
        return false;
    }
    for (int i = 0; i < CLASSIC_X; i++) {
        for (int j = 0; j < CLASSIC_Y; j++) {
            Coord c = {i, j};
            int row = 2 * j + 1;
            int col = 2 * i + 1;
            plane_set_link(p, c, DIR_UP, CLASSIC_LAYOUT[row - 1][col] == ' ');
            plane_set_link(p, c, DIR_DOWN, CLASSIC_LAYOUT[row + 1][col] == ' ');
            plane_set_link(p, c, DIR_LEFT, CLASSIC_LAYOUT[row][col - 1] == ' ');
            plane_set_link(p, c, DIR_RIGHT, CLASSIC_LAYOUT[row][col + 1] == ' ');
        }
    }
    remove_unreachable_food(p);
    return true;
}

// Open a random closed link of cell c towards a neighbour inside the plane.
// If toIsolated, only links towards isolated neighbours are candidates.
// Returns false if there was no candidate.
static bool random_link(Plane *p, Coord c, bool toIsolated, Direction *chosen) {
    static const Direction order[] = {DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT};
    Direction options[DIR_COUNT];
    int numOptions = 0;
    for (int k = 0; k < DIR_COUNT; k++) {
        Direction d = order[k];
        Coord n = coord_step(c, d);
        if (plane_linked(p, c, d) || !plane_contains(p, n.i, n.j)) {
            continue;
        }
        if (toIsolated && !plane_is_isolated(p, n)) {
            continue;
        }
        options[numOptions++] = d;
    }
    if (numOptions == 0) {
        return false;
    }
    Direction d = options[rand() % numOptions];
    plane_set_link(p, c, d, true);
    if (chosen != NULL) {
        *chosen = d;
    }
    return true;
}

// The portal corridors and the side blocks around them
static void link_portals(Plane *p) {
    int x = p->sizeX;
    int midj = p->sizeY / 2;

    set_cell_links(p, 0, midj - 1, "LR");
    set_cell_links(p, 1, midj - 1, "L");
    set_cell_links(p, x - 2, midj - 1, "R");
    set_cell_links(p, x - 1, midj - 1, "LR");

    set_cell_links(p, 0, midj, "R");
    set_cell_links(p, 1, midj, "LR");
    set_cell_links(p, x - 2, midj, "LR");
    set_cell_links(p, x - 1, midj, "L");

    set_cell_links(p, 0, midj + 1, "LR");
    set_cell_links(p, 1, midj + 1, "L");
    set_cell_links(p, x - 2, midj + 1, "R");
    set_cell_links(p, x - 1, midj + 1, "LR");
}

// The portals again, plus the ghost house in the middle. The order matters:
// neighbouring cells share links, so later calls override earlier ones.
static void link_portals_and_ghost_house(Plane *p) {
    int x = p->sizeX;
    int midi = p->sizeX / 2;
    int midj = p->sizeY / 2;

    set_cell_links(p, 0, midj - 1, "LR");
    set_cell_links(p, 1, midj - 1, "L");
    set_cell_links(p, 2, midj - 1, "TB");
    set_cell_links(p, midi - 2, midj - 1, "BR");
    set_cell_links(p, midi - 1, midj - 1, "TLR");
    set_cell_links(p, midi, midj - 1, "TLR");
    set_cell_links(p, midi + 1, midj - 1, "BL");
    set_cell_links(p, x - 3, midj - 1, "TB");
    set_cell_links(p, x - 2, midj - 1, "R");
    set_cell_links(p, x - 1, midj - 1, "LR");

    set_cell_links(p, 0, midj, "R");
    set_cell_links(p, 1, midj, "LR");
    set_cell_links(p, 2, midj, "TRBL");
    set_cell_links(p, midi - 2, midj, "TRBL");
    set_cell_links(p, midi - 1, midj, "LR");
    set_cell_links(p, midi, midj, "LR");
    set_cell_links(p, midi + 1, midj, "TRBL");
    set_cell_links(p, x - 3, midj, "TRBL");
    set_cell_links(p, x - 2, midj, "LR");
    set_cell_links(p, x - 1, midj, "L");

    set_cell_links(p, 0, midj + 1, "LR");
    set_cell_links(p, 1, midj + 1, "L");
    set_cell_links(p, 2, midj + 1, "TB");
    set_cell_links(p, midi - 2, midj + 1, "TRB");
    set_cell_links(p, midi - 1, midj + 1, "LR");
    set_cell_links(p, midi, midj + 1, "LR");
    set_cell_links(p, midi + 1, midj + 1, "TBL");
    set_cell_links(p, x - 3, midj + 1, "TB");
    set_cell_links(p, x - 2, midj + 1, "R");
    set_cell_links(p, x - 1, midj + 1, "LR");
}

// Depth first search over the isolated cells, linking each new cell to the
// previous one. The result is a spanning tree: a maze without loops.
static void carve_paths(Plane *p, PlaneProgressFn progress, void *ctx) {
    Coord *stack = p->scratchCoords; // Each cell is pushed at most once
    int pos = 0;
    stack[0] = (Coord){rand() % (p->sizeX - 6) + 3, rand() % p->sizeY};
    bool showProgress = progress != NULL;

    while (pos >= 0) {
        Coord current = stack[pos];
        int lastPos = pos;
        Direction d;
        if (num_isolated_around(p, current) > 0 && random_link(p, current, true, &d)) {
            pos++;
            stack[pos] = coord_step(current, d);
        } else {
            pos--;
        }
        if (showProgress && pos >= 0) {
            showProgress = progress(p, stack[lastPos], stack[pos], ctx);
        }
    }
}

// Open passages so the maze has fewer dead ends and no isolated cells
static void remove_dead_ends(Plane *p) {
    int midj = p->sizeY / 2;

    // Horizontal dead ends. The middle row is left alone
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            if ((plane_num_links(p, c) == 1 || plane_is_isolated(p, c)) && !plane_is_side_block(p, c) && j != midj) {
                if (!plane_linked(p, c, DIR_LEFT) && i > 0) {
                    plane_set_link(p, c, DIR_LEFT, true);
                }
                if (!plane_linked(p, c, DIR_RIGHT) && i < p->sizeX - 1) {
                    plane_set_link(p, c, DIR_RIGHT, true);
                }
            }
        }
    }

    // Vertical dead ends. Cells above and below the middle open away from it
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            if (!(plane_num_links(p, c) == 1 || plane_is_isolated(p, c)) || plane_is_side_block(p, c)) {
                continue;
            }
            if (!plane_linked(p, c, DIR_DOWN) && j < p->sizeY - 1 && j > midj) {
                plane_set_link(p, c, DIR_DOWN, true);
            } else if (!plane_linked(p, c, DIR_UP) && j > 0 && j < midj) {
                plane_set_link(p, c, DIR_UP, true);
            } else if (!plane_linked(p, c, DIR_UP) && j > midj) {
                plane_set_link(p, c, DIR_UP, true);
            } else if (!plane_linked(p, c, DIR_DOWN) && j < midj) {
                plane_set_link(p, c, DIR_DOWN, true);
            }
        }
    }

    // Remaining dead ends and isolated cells away from the borders
    for (int i = 3; i < p->sizeX - 4; i++) {
        for (int j = 3; j < p->sizeY - 4; j++) {
            Coord c = {i, j};
            if (plane_num_links(p, c) == 1) {
                for (int d = 0; d < DIR_COUNT; d++) {
                    plane_set_link(p, c, (Direction)d, true);
                }
            }
            if (plane_is_isolated(p, c)) {
                random_link(p, c, false, NULL);
            }
        }
    }
}

// Breadth first search from start. Fills scratchDist with the distance in
// cells, -1 for cells not reached. Stops early once stop is reached.
static void distances_from(Plane *p, Coord start, Coord stop) {
    size_t numCells = (size_t)p->sizeX * (size_t)p->sizeY;
    for (size_t k = 0; k < numCells; k++) {
        p->scratchDist[k] = -1;
    }
    Coord *queue = p->scratchCoords;
    size_t head = 0;
    size_t tail = 0;
    queue[tail++] = start;
    p->scratchDist[cell_index(p, start)] = 0;
    while (head < tail) {
        Coord c = queue[head++];
        if (coord_equal(c, stop)) {
            return;
        }
        int dist = p->scratchDist[cell_index(p, c)];
        for (int d = 0; d < DIR_COUNT; d++) {
            if (!plane_can_move(p, c, (Direction)d)) {
                continue;
            }
            Coord n = coord_step(c, (Direction)d);
            int *nDist = &p->scratchDist[cell_index(p, n)];
            if (*nDist < 0) {
                *nDist = dist + 1;
                queue[tail++] = n;
            }
        }
    }
}

// Link every cell with food that cannot be reached from the rest of the maze.
// The dead end passes above can split the maze in rare cases, which would
// leave food Pac Man can never eat and make the level impossible to finish.
static void connect_unreachable_cells(Plane *p) {
    Coord start = {p->sizeX / 2 - 1, p->sizeY - 3}; // Pac Man's start cell
    // Each pass links one more cell, so this many passes always suffice
    int maxPasses = p->sizeX * p->sizeY;
    for (int pass = 0; pass < maxPasses; pass++) {
        distances_from(p, start, NO_COORD);
        bool linkedOne = false;
        for (int i = 0; i < p->sizeX && !linkedOne; i++) {
            for (int j = 0; j < p->sizeY && !linkedOne; j++) {
                Coord c = {i, j};
                // Isolated cells are solid blocks without food: leave them
                if (plane_is_side_block(p, c) || plane_is_isolated(p, c) || p->scratchDist[cell_index(p, c)] >= 0) {
                    continue;
                }
                // Unreached: open a wall towards a reached neighbour
                for (int d = 0; d < DIR_COUNT; d++) {
                    Coord n = coord_step(c, (Direction)d);
                    if (plane_contains(p, n.i, n.j) && !plane_is_side_block(p, n) &&
                        p->scratchDist[cell_index(p, n)] >= 0) {
                        plane_set_link(p, c, (Direction)d, true);
                        linkedOne = true;
                        break;
                    }
                }
            }
        }
        if (!linkedOne) {
            return;
        }
    }
}

static void generate_links(Plane *p, PlaneProgressFn progress, void *ctx) {
    // Link the portal cells first so the search below does not enter them
    link_portals(p);
    carve_paths(p, progress, ctx);
    link_portals_and_ghost_house(p);
    remove_dead_ends(p);
    connect_unreachable_cells(p);
}

void plane_make_random(Plane *p, PlaneProgressFn progress, void *ctx) {
    generate_links(p, progress, ctx);
    remove_unreachable_food(p);
}

void plane_reshuffle(Plane *p) {
    memset(p->hLinks, 0, (size_t)(p->sizeX + 1) * (size_t)p->sizeY);
    memset(p->vLinks, 0, (size_t)p->sizeX * (size_t)(p->sizeY + 1));
    generate_links(p, NULL, NULL);
}

/// Path finding

Coord plane_first_step(Plane *p, Coord start, Coord end) {
    if (!plane_contains(p, start.i, start.j) || !plane_contains(p, end.i, end.j) || coord_equal(start, end)) {
        return NO_COORD;
    }
    distances_from(p, start, end);
    if (p->scratchDist[cell_index(p, end)] < 0) {
        return NO_COORD; // Unreachable
    }

    // Walk back from the end. Ties are broken in the order up, down, left, right
    static const Direction order[] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
    Coord current = end;
    while (p->scratchDist[cell_index(p, current)] > 1) {
        int dist = p->scratchDist[cell_index(p, current)];
        bool moved = false;
        for (int k = 0; k < DIR_COUNT && !moved; k++) {
            if (!plane_can_move(p, current, order[k])) {
                continue;
            }
            Coord n = coord_step(current, order[k]);
            if (p->scratchDist[cell_index(p, n)] == dist - 1) {
                current = n;
                moved = true;
            }
        }
        if (!moved) {
            return NO_COORD;
        }
    }
    return current;
}

double plane_distance(const Plane *p, Coord a, Coord b) {
    FRect ra = plane_cell_const(p, a)->rect;
    FRect rb = plane_cell_const(p, b)->rect;
    double dx = ra.x - rb.x;
    double dy = ra.y - rb.y;
    return sqrt(dx * dx + dy * dy);
}

/// Drawing state

FRect plane_portal_rect(const Plane *p, bool leftPortal) {
    Coord c = {leftPortal ? 0 : p->sizeX - 1, p->sizeY / 2};
    FRect cell = plane_cell_const(p, c)->rect;
    FRect r;
    r.x = leftPortal ? (float)(cell.x - p->cellSpacing) : (float)(cell.x + cell.w + p->cellSpacing / 2);
    r.y = cell.y;
    r.w = (float)(p->cellSpacing / 2);
    r.h = (float)p->cellSize;
    return r;
}

void plane_advance_color_wave(Plane *p) {
    plane_cell(p, (Coord){0, 0})->isColorful = p->isColorful;
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            Cell *cell = plane_cell(p, c);
            if (cell->isColorful != p->isColorful && !plane_is_portal(p, c)) {
                cell->isColorful = p->isColorful;
                return;
            }
        }
    }
}
