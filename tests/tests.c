// Unit tests for the SDL-free modules (maze and save data).
// Build with the "pacman_tests" CMake target, or directly:
//   cc -std=c11 -Isrc tests/tests.c src/maze.c src/save.c -lm
// Run from any directory: the tests write their files to the temp folder.

#include "maze.h"
#include "save.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static int count_foods(const Plane *p) {
    int total = 0;
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            for (int k = 0; k < FOODS_PER_CELL; k++) {
                total += plane_cell_const(p, (Coord){i, j})->foods[k] != FOOD_NONE;
            }
        }
    }
    return total;
}

// Number of steps along plane_first_step from a to b, or -1 if it fails
static int walk_length(Plane *p, Coord a, Coord b) {
    int steps = 0;
    while (!coord_equal(a, b)) {
        Coord next = plane_first_step(p, a, b);
        if (next.i < 0) {
            return -1;
        }
        // Each step must follow an open link to a neighbour
        bool adjacent = false;
        for (int d = 0; d < DIR_COUNT; d++) {
            if (plane_can_move(p, a, (Direction)d) && coord_equal(coord_step(a, (Direction)d), next)) {
                adjacent = true;
            }
        }
        if (!adjacent) {
            return -1;
        }
        a = next;
        if (++steps > p->sizeX * p->sizeY) {
            return -1;
        }
    }
    return steps;
}

static void check_maze_invariants(Plane *p) {
    // Food counter matches the food actually present
    CHECK(p->numFoods == count_foods(p));

    // Every cell but the side blocks is reachable from Pac Man's start.
    // Independent flood fill, so a bug in the path finding cannot hide it
    Coord start = {p->sizeX / 2 - 1, p->sizeY - 3};
    int numCells = p->sizeX * p->sizeY;
    bool *seen = calloc((size_t)numCells, sizeof *seen);
    Coord *todo = malloc((size_t)numCells * sizeof *todo);
    if (seen == NULL || todo == NULL) {
        free(seen);
        free(todo);
        CHECK(!"out of memory");
        return;
    }
    int numTodo = 0;
    todo[numTodo++] = start;
    seen[start.i * p->sizeY + start.j] = true;
    while (numTodo > 0) {
        Coord c = todo[--numTodo];
        for (int d = 0; d < DIR_COUNT; d++) {
            if (!plane_can_move(p, c, (Direction)d)) {
                continue;
            }
            Coord n = coord_step(c, (Direction)d);
            if (!seen[n.i * p->sizeY + n.j]) {
                seen[n.i * p->sizeY + n.j] = true;
                todo[numTodo++] = n;
            }
        }
    }
    for (int i = 0; i < p->sizeX; i++) {
        for (int j = 0; j < p->sizeY; j++) {
            Coord c = {i, j};
            const Cell *cell = plane_cell_const(p, c);
            bool hasFood = false;
            for (int k = 0; k < FOODS_PER_CELL; k++) {
                hasFood = hasFood || cell->foods[k] != FOOD_NONE;
            }
            // Food Pac Man cannot reach would make the level impossible
            if (hasFood && !seen[i * p->sizeY + j]) {
                fprintf(stderr, "  unreachable food (%d, %d) in %dx%d maze\n", i, j, p->sizeX, p->sizeY);
                CHECK(!"food unreachable");
            }
            // Solid blocks and side blocks never hold food
            if (plane_is_isolated(p, c) || plane_is_side_block(p, c)) {
                CHECK(!hasFood);
            }
        }
    }
    free(seen);
    free(todo);

    // Path finding reaches a few cells with valid steps
    for (int k = 0; k < 5; k++) {
        Coord c = {rand() % p->sizeX, rand() % p->sizeY};
        if (!plane_is_side_block(p, c)) {
            CHECK(walk_length(p, start, c) >= 0);
        }
    }

    // Ghost house cells used by the game are open
    CHECK(plane_is_open_cell(p, (Coord){p->sizeX / 2, p->sizeY / 2}));
    CHECK(plane_is_open_cell(p, (Coord){p->sizeX / 2 - 1, p->sizeY / 2}));
    CHECK(plane_is_open_cell(p, (Coord){(p->sizeX - 1) / 2, (p->sizeY - 1) / 2}));
}

static void test_links_are_shared_and_bounded(void) {
    Plane p;
    CHECK(plane_init(&p, 10, 11, 0, 0, 40, 20));
    plane_set_link(&p, (Coord){3, 4}, DIR_RIGHT, true);
    CHECK(plane_linked(&p, (Coord){4, 4}, DIR_LEFT));
    plane_set_link(&p, (Coord){3, 4}, DIR_DOWN, true);
    CHECK(plane_linked(&p, (Coord){3, 5}, DIR_UP));

    // Border links exist but do not lead anywhere
    plane_set_link(&p, (Coord){0, 0}, DIR_LEFT, true);
    CHECK(plane_linked(&p, (Coord){0, 0}, DIR_LEFT));
    CHECK(!plane_can_move(&p, (Coord){0, 0}, DIR_LEFT));

    // Outside the plane: never linked, writes are ignored
    CHECK(!plane_linked(&p, (Coord){-1, 0}, DIR_RIGHT));
    CHECK(!plane_linked(&p, (Coord){10, 0}, DIR_LEFT));
    plane_set_link(&p, (Coord){99, 99}, DIR_UP, true);

    CHECK(!plane_init(&(Plane){0}, 3, 3, 0, 0, 1, 1));
    plane_free(&p);
}

static void test_classic_maze(void) {
    Plane p;
    CHECK(plane_init(&p, 10, 11, 48, 48, 48, 24));
    CHECK(plane_make_classic(&p));
    check_maze_invariants(&p);
    // Spot checks against the original hand written layout
    CHECK(plane_linked(&p, (Coord){0, 0}, DIR_DOWN));
    CHECK(plane_linked(&p, (Coord){0, 0}, DIR_RIGHT));
    CHECK(!plane_linked(&p, (Coord){0, 0}, DIR_UP));
    CHECK(plane_linked(&p, (Coord){0, 4}, DIR_LEFT)); // Side block opens to the border
    CHECK(!plane_linked(&p, (Coord){0, 5}, DIR_LEFT)); // Portal goes through the special case
    CHECK(plane_cell_const(&p, (Coord){0, 2})->foods[FOOD_CENTER] == FOOD_BONUS);
    plane_free(&p);

    Plane wrongSize;
    CHECK(plane_init(&wrongSize, 12, 13, 0, 0, 10, 5));
    CHECK(!plane_make_classic(&wrongSize));
    plane_free(&wrongSize);
}

static int progressCalls;
static bool count_progress(const Plane *p, Coord previous, Coord current, void *ctx) {
    (void)ctx;
    CHECK(plane_contains(p, previous.i, previous.j));
    CHECK(plane_contains(p, current.i, current.j));
    return ++progressCalls < 50; // Stop after 50 calls like a key press would
}

static void test_random_mazes(void) {
    for (int level = 0; level < 30; level++) {
        for (int seed = 0; seed < 40; seed++) {
            srand((unsigned)(level * 1000 + seed));
            Plane p;
            CHECK(plane_init(&p, 10 + level / 2, 11 + level / 2, 30, 30, 30, 15));
            progressCalls = 0;
            plane_make_random(&p, count_progress, NULL);
            CHECK(progressCalls == 50);
            check_maze_invariants(&p);

            // Crazy mode: new links, same food
            int foodsBefore = p.numFoods;
            plane_reshuffle(&p);
            CHECK(p.numFoods == foodsBefore);
            CHECK(p.numFoods == count_foods(&p));
            plane_free(&p);
        }
    }
}

static void test_first_step(void) {
    Plane p;
    CHECK(plane_init(&p, 10, 11, 0, 0, 40, 20));
    // No links at all: nothing is reachable, and that must not hang
    CHECK(plane_first_step(&p, (Coord){0, 0}, (Coord){5, 5}).i == -1);
    CHECK(plane_first_step(&p, (Coord){2, 2}, (Coord){2, 2}).i == -1);
    CHECK(plane_first_step(&p, (Coord){-1, 0}, (Coord){2, 2}).i == -1);
    CHECK(plane_first_step(&p, (Coord){0, 0}, (Coord){2, 99}).i == -1);

    // A straight corridor along the top row
    for (int i = 0; i < 9; i++) {
        plane_set_link(&p, (Coord){i, 0}, DIR_RIGHT, true);
    }
    Coord step = plane_first_step(&p, (Coord){0, 0}, (Coord){9, 0});
    CHECK(step.i == 1 && step.j == 0);
    CHECK(walk_length(&p, (Coord){0, 0}, (Coord){9, 0}) == 9);
    CHECK(walk_length(&p, (Coord){9, 0}, (Coord){0, 0}) == 9);
    plane_free(&p);
}

static void test_color_wave(void) {
    Plane p;
    CHECK(plane_init(&p, 10, 11, 0, 0, 40, 20));
    p.isColorful = true;
    for (int k = 0; k < 10 * 11 + 5; k++) {
        plane_advance_color_wave(&p);
    }
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 11; j++) {
            Coord c = {i, j};
            if (!plane_is_portal(&p, c)) {
                CHECK(plane_cell_const(&p, c)->isColorful);
            }
        }
    }
    plane_free(&p);
}

static void test_sanitize_name(void) {
    char name[RECORD_NAME_SIZE];
    record_sanitize_name(name, sizeof name, "  Alex, %s%n\n ");
    CHECK(strcmp(name, "Alex  %s%n") == 0);
    record_sanitize_name(name, sizeof name, "");
    CHECK(strcmp(name, "Anonymous") == 0);
    record_sanitize_name(name, sizeof name, " , ");
    CHECK(strcmp(name, "Anonymous") == 0);
    record_sanitize_name(name, sizeof name, "A very long player name that does not fit");
    CHECK(strcmp(name, "A very long player") == 0); // Cut at 19 bytes, then trimmed
    // 18 ASCII bytes then a 2 byte character: it must not be cut in half
    record_sanitize_name(name, sizeof name, "abcdefghijklmnopqr\xC3\xA9xyz");
    CHECK(strcmp(name, "abcdefghijklmnopqr") == 0);
}

static void test_parse_record(void) {
    Record r;
    CHECK(record_parse_line(" Alex,Classic,0,1080\r\n", &r));
    CHECK(strcmp(r.name, "Alex") == 0 && strcmp(r.mode, "Classic") == 0);
    CHECK(r.level == 0 && r.score == 1080);
    CHECK(record_parse_line(",Random,2,10\n", &r));
    CHECK(strcmp(r.name, "Anonymous") == 0);
    CHECK(!record_parse_line("garbage\n", &r));
    CHECK(!record_parse_line("a,b,c,d\n", &r));
    CHECK(!record_parse_line("a,b,1\n", &r));
    CHECK(!record_parse_line("a,b,1,2,3\n", &r));
    CHECK(!record_parse_line("a,b,1,99999999999999\n", &r));
    CHECK(!record_parse_line("a,b,-1,5\n", &r));
}

static void temp_path(char *out, size_t size, const char *name) {
    const char *dir = getenv("TMPDIR");
    if (dir == NULL) {
        dir = getenv("TEMP");
    }
    if (dir == NULL) {
        dir = ".";
    }
    snprintf(out, size, "%s/%s", dir, name);
}

static void test_records_file(void) {
    char path[512];
    temp_path(path, sizeof path, "pacman_test_records.dat");
    remove(path);

    Record out[8];
    CHECK(records_load(path, out, 8) == 0); // Missing file

    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    fputs("Low,Classic,0,10\r\n", f);
    fputs("not a record\n", f);
    for (int k = 0; k < 300; k++) {
        fputc('x', f); // Over-long line
    }
    fputs(",x,1,1\n", f);
    fputs("High,Random,3,5000\n", f);
    fclose(f);

    Record r = {.level = 4, .score = 7000};
    snprintf(r.name, sizeof r.name, "%s", "Me, myself");
    snprintf(r.mode, sizeof r.mode, "%s", "Crazy");
    CHECK(records_append(path, &r));

    int n = records_load(path, out, 8);
    CHECK(n == 3);
    if (n == 3) {
        CHECK(out[0].score == 7000 && strcmp(out[0].name, "Me  myself") == 0);
        CHECK(out[1].score == 5000);
        CHECK(out[2].score == 10);
    }
    CHECK(records_load(path, out, 1) == 1 && out[0].score == 7000);
    remove(path);
}

static void test_progress_file(void) {
    char path[512];
    temp_path(path, sizeof path, "pacman_test_high.dat");
    remove(path);

    Progress progress;
    CHECK(!progress_load(&progress, path, 30));
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 1 && progress.highScore[MODE_CRAZY] == 0);

    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    fputs("10520\n32260\n-5\n99\n0\n", f); // Negative score, too many levels, missing line
    fclose(f);
    CHECK(progress_load(&progress, path, 30));
    CHECK(progress.highScore[MODE_CLASSIC] == 10520);
    CHECK(progress.highScore[MODE_CRAZY] == 0);
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 30);
    CHECK(progress.unlockedLevels[MODE_RANDOM] == 1);
    CHECK(progress.unlockedLevels[MODE_CRAZY] == 1);

    progress.unlockedLevels[MODE_CRAZY] = 7;
    CHECK(progress_save(&progress, path));
    Progress again;
    CHECK(progress_load(&again, path, 30));
    CHECK(memcmp(&again, &progress, sizeof again) == 0);
    remove(path);
}

int main(void) {
    test_links_are_shared_and_bounded();
    test_classic_maze();
    test_random_mazes();
    test_first_step();
    test_color_wave();
    test_sanitize_name();
    test_parse_record();
    test_records_file();
    test_progress_file();
    if (failures > 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}
