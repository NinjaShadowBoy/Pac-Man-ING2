// Unit tests for the SDL-free modules (maze and save data).
// Build with the "pacman_tests" CMake target, or directly:
//   cc -std=c11 -Isrc tests/tests.c src/maze.c src/save.c src/siphash.c -lm
// Run from any directory: the tests write their files to the temp folder.

#include "maze.h"
#include "save.h"
#include "siphash.h"

#include <stdbool.h>
#include <stdint.h>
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

static bool file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f != NULL) {
        fclose(f);
    }
    return f != NULL;
}

static void write_text(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

// Read a whole small file. Returns its size, or -1
static long read_bytes(const char *path, unsigned char *out, size_t max) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    size_t size = fread(out, 1, max, f);
    fclose(f);
    return (long)size;
}

static void write_bytes(const char *path, const unsigned char *data, size_t size) {
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        fwrite(data, 1, size, f);
        fclose(f);
    }
}

static bool contains(const unsigned char *data, size_t size, const void *bytes, size_t len) {
    for (size_t k = 0; k + len <= size; k++) {
        if (memcmp(data + k, bytes, len) == 0) {
            return true;
        }
    }
    return false;
}

static void test_siphash(void) {
    // Reference vectors: key 00 01 .. 0f, message 00 01 .. (n - 1)
    uint8_t key[SIPHASH_KEY_SIZE];
    uint8_t message[15];
    for (int k = 0; k < SIPHASH_KEY_SIZE; k++) {
        key[k] = (uint8_t)k;
    }
    for (int k = 0; k < 15; k++) {
        message[k] = (uint8_t)k;
    }
    CHECK(siphash24(key, message, 0) == 0x726fdb47dd0e0e31ULL);
    CHECK(siphash24(key, message, 1) == 0x74f839c593dc67fdULL);
    CHECK(siphash24(key, message, 15) == 0xa129ca6149be45e5ULL);
}

static void test_records_text(void) {
    char path[512];
    temp_path(path, sizeof path, "pacman_test_records.dat");
    remove(path);

    Record out[8];
    CHECK(records_load_text(path, out, 8) == 0); // Missing file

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
    fputs("Same,Crazy,2,10\n", f);
    fclose(f);

    int n = records_load_text(path, out, 8);
    CHECK(n == 3);
    if (n == 3) {
        CHECK(out[0].score == 5000 && strcmp(out[0].name, "High") == 0);
        CHECK(strcmp(out[1].name, "Low") == 0 && strcmp(out[2].name, "Same") == 0); // Ties keep file order
    }
    CHECK(records_load_text(path, out, 1) == 1 && out[0].score == 5000);
    remove(path);
}

static void test_progress_text(void) {
    char path[512];
    temp_path(path, sizeof path, "pacman_test_high.dat");
    remove(path);

    Progress progress;
    CHECK(!progress_load_text(&progress, path, 30));
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 1 && progress.highScore[MODE_CRAZY] == 0);

    write_text(path, "10520\n32260\n-5\n99\n0\n"); // Negative score, too many levels, missing line
    CHECK(progress_load_text(&progress, path, 30));
    CHECK(progress.highScore[MODE_CLASSIC] == 10520);
    CHECK(progress.highScore[MODE_CRAZY] == 0);
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 30);
    CHECK(progress.unlockedLevels[MODE_RANDOM] == 1);
    CHECK(progress.unlockedLevels[MODE_CRAZY] == 1);
    remove(path);
}

static SaveStatus load_any(const char *path, bool isProgress) {
    Progress progress;
    Record records[RECORDS_MAX];
    int count;
    return isProgress ? progress_load(&progress, path, 30) : records_load(path, records, RECORDS_MAX, &count);
}

// Every change to a save file must make it invalid
static void check_tampering_detected(const char *path, bool isProgress) {
    unsigned char good[8192];
    long size = read_bytes(path, good, sizeof good);
    CHECK(size > 20 && load_any(path, isProgress) == SAVE_OK);
    if (size <= 20) {
        return;
    }
    unsigned char bad[sizeof good + 1];
    int undetected = 0;
    for (long k = 0; k < size; k++) {
        for (int bit = 0; bit < 8; bit++) {
            memcpy(bad, good, (size_t)size);
            bad[k] ^= (unsigned char)(1 << bit);
            write_bytes(path, bad, (size_t)size);
            undetected += load_any(path, isProgress) != SAVE_INVALID;
        }
    }
    CHECK(undetected == 0);

    // Truncated, or one byte too many
    memcpy(bad, good, (size_t)size);
    bad[size] = 0;
    for (long newSize = 0; newSize <= size + 1; newSize++) {
        if (newSize != size) {
            write_bytes(path, bad, (size_t)newSize);
            CHECK(load_any(path, isProgress) == SAVE_INVALID);
        }
    }
    write_bytes(path, good, (size_t)size);
}

static void test_progress_file(void) {
    char path[512];
    char tempPath[600];
    temp_path(path, sizeof path, "pacman_test_progress.sav");
    snprintf(tempPath, sizeof tempPath, "%s.tmp", path);
    remove(path);

    Progress progress;
    progress.highScore[MODE_CLASSIC] = 7;
    CHECK(progress_load(&progress, path, 30) == SAVE_MISSING);
    CHECK(progress.highScore[MODE_CLASSIC] == 0 && progress.unlockedLevels[MODE_CRAZY] == 1);

    Progress saved = {.highScore = {10520, 32260, -5}, .unlockedLevels = {21, 99, 0}};
    CHECK(progress_save(&saved, path));
    CHECK(!file_exists(tempPath));
    CHECK(progress_load(&progress, path, 30) == SAVE_OK);
    CHECK(progress.highScore[MODE_CLASSIC] == 10520 && progress.highScore[MODE_RANDOM] == 32260);
    CHECK(progress.highScore[MODE_CRAZY] == 0);
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 21);
    CHECK(progress.unlockedLevels[MODE_RANDOM] == 30); // Clamped to maxLevels
    CHECK(progress.unlockedLevels[MODE_CRAZY] == 1);

    // Saving again replaces the file
    saved.highScore[MODE_CRAZY] = 10540;
    CHECK(progress_save(&saved, path));
    CHECK(progress_load(&progress, path, 30) == SAVE_OK && progress.highScore[MODE_CRAZY] == 10540);

    // The values are not readable in the file
    unsigned char bytes[256];
    long size = read_bytes(path, bytes, sizeof bytes);
    CHECK(size == 12 + 24 + 8);
    const unsigned char score[4] = {0x18, 0x29, 0, 0}; // 10520, little endian
    CHECK(size > 0 && !contains(bytes, (size_t)size, "10520", 5));
    CHECK(size > 0 && !contains(bytes, (size_t)size, score, sizeof score));

    check_tampering_detected(path, true);

    // A text file is not a save file
    write_text(path, "10520\n32260\n10540\n21\n11\n11\n");
    progress.highScore[MODE_CLASSIC] = 7;
    CHECK(progress_load(&progress, path, 30) == SAVE_INVALID);
    CHECK(progress.highScore[MODE_CLASSIC] == 0);
    remove(path);
}

static Record make_record(const char *name, const char *mode, int level, int score) {
    Record r = {.level = level, .score = score};
    snprintf(r.name, sizeof r.name, "%s", name);
    snprintf(r.mode, sizeof r.mode, "%s", mode);
    return r;
}

static void test_records_file(void) {
    char path[512];
    char progressPath[512];
    temp_path(path, sizeof path, "pacman_test_records.sav");
    temp_path(progressPath, sizeof progressPath, "pacman_test_progress2.sav");
    remove(path);

    Record out[RECORDS_MAX];
    int count = 5;
    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_MISSING && count == 0);

    Record r = make_record("Low", "Classic", 0, 10);
    CHECK(records_add(path, &r));
    r = make_record("Me, myself", "Crazy", 4, 7000);
    CHECK(records_add(path, &r));
    r = make_record("Zo\xC3\xAB\n", "Random", 2, 10); // Same score as Low: goes after it
    CHECK(records_add(path, &r));

    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_OK && count == 3);
    if (count == 3) {
        CHECK(out[0].score == 7000 && strcmp(out[0].name, "Me  myself") == 0 && out[0].level == 4);
        CHECK(strcmp(out[0].mode, "Crazy") == 0);
        CHECK(strcmp(out[1].name, "Low") == 0 && strcmp(out[2].name, "Zo\xC3\xAB") == 0);
    }
    CHECK(records_load(path, out, 1, &count) == SAVE_OK && count == 1 && out[0].score == 7000);

    unsigned char bytes[8192];
    long size = read_bytes(path, bytes, sizeof bytes);
    CHECK(size > 0 && !contains(bytes, (size_t)size, "myself", 6) && !contains(bytes, (size_t)size, "Classic", 7));

    check_tampering_detected(path, false);

    // A progress file is not a records file, even with a valid signature
    Progress progress;
    progress_defaults(&progress);
    CHECK(progress_save(&progress, progressPath));
    CHECK(records_load(progressPath, out, RECORDS_MAX, &count) == SAVE_INVALID && count == 0);
    remove(progressPath);

    // The file keeps the best RECORDS_MAX
    remove(path);
    for (int k = 0; k < RECORDS_MAX + 5; k++) {
        r = make_record("Player", "Classic", k, 1000 + k);
        records_add(path, &r);
    }
    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_OK && count == RECORDS_MAX);
    CHECK(out[0].score == 1000 + RECORDS_MAX + 4 && out[RECORDS_MAX - 1].score == 1005);
    r = make_record("Too low", "Classic", 0, 1);
    CHECK(records_add(path, &r));
    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_OK && out[RECORDS_MAX - 1].score == 1005);

    // An edited leader board is replaced by a new one
    write_text(path, "Cheater,Classic,29,999999\n");
    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_INVALID && count == 0);
    r = make_record("Honest", "Random", 1, 50);
    CHECK(records_add(path, &r));
    CHECK(records_load(path, out, RECORDS_MAX, &count) == SAVE_OK && count == 1);
    CHECK(count == 1 && strcmp(out[0].name, "Honest") == 0);
    remove(path);
}

static void test_import(void) {
    char textProgress[512], textRecords[512], progressPath[512], recordsPath[512];
    char importedProgress[600], importedRecords[600];
    temp_path(textProgress, sizeof textProgress, "pacman_test_import_high.dat");
    temp_path(textRecords, sizeof textRecords, "pacman_test_import_records.dat");
    temp_path(progressPath, sizeof progressPath, "pacman_test_import_progress.sav");
    temp_path(recordsPath, sizeof recordsPath, "pacman_test_import_records.sav");
    snprintf(importedProgress, sizeof importedProgress, "%s.imported", textProgress);
    snprintf(importedRecords, sizeof importedRecords, "%s.imported", textRecords);
    remove(progressPath);
    remove(recordsPath);
    remove(importedProgress);
    remove(importedRecords);

    // Nothing to import
    remove(textProgress);
    remove(textRecords);
    CHECK(!progress_import(textProgress, progressPath, 30));
    CHECK(!records_import(textRecords, recordsPath));
    CHECK(!file_exists(progressPath) && !file_exists(recordsPath));

    write_text(textProgress, "10520\n32260\n10540\n21\n11\n11\n");
    write_text(textRecords, " Alex,Classic,0,1080\nNelson B tester,Random,2,8520\nbad line\n,\xEF\xBF\xBD,1,5\n");
    CHECK(progress_import(textProgress, progressPath, 30));
    CHECK(records_import(textRecords, recordsPath));
    CHECK(!file_exists(textProgress) && file_exists(importedProgress));
    CHECK(!file_exists(textRecords) && file_exists(importedRecords));

    Progress progress;
    CHECK(progress_load(&progress, progressPath, 30) == SAVE_OK);
    CHECK(progress.highScore[MODE_CLASSIC] == 10520 && progress.highScore[MODE_RANDOM] == 32260);
    CHECK(progress.highScore[MODE_CRAZY] == 10540);
    CHECK(progress.unlockedLevels[MODE_CLASSIC] == 21 && progress.unlockedLevels[MODE_RANDOM] == 11);
    CHECK(progress.unlockedLevels[MODE_CRAZY] == 11);

    Record out[RECORDS_MAX];
    int count;
    CHECK(records_load(recordsPath, out, RECORDS_MAX, &count) == SAVE_OK && count == 3);
    if (count == 3) {
        CHECK(strcmp(out[0].name, "Nelson B tester") == 0 && out[0].score == 8520 && out[0].level == 2);
        CHECK(strcmp(out[1].name, "Alex") == 0 && strcmp(out[1].mode, "Classic") == 0);
        CHECK(strcmp(out[2].name, "Anonymous") == 0 && strcmp(out[2].mode, "\xEF\xBF\xBD") == 0);
    }

    // Only once: an edited text file does not replace existing saves
    write_text(textProgress, "999999\n999999\n999999\n30\n30\n30\n");
    write_text(textRecords, "Cheater,Classic,29,999999\n");
    CHECK(!progress_import(textProgress, progressPath, 30));
    CHECK(!records_import(textRecords, recordsPath));
    CHECK(progress_load(&progress, progressPath, 30) == SAVE_OK && progress.highScore[MODE_CLASSIC] == 10520);
    CHECK(records_load(recordsPath, out, RECORDS_MAX, &count) == SAVE_OK && count == 3);

    remove(textProgress);
    remove(textRecords);
    remove(progressPath);
    remove(recordsPath);
    remove(importedProgress);
    remove(importedRecords);
}

int main(void) {
    test_links_are_shared_and_bounded();
    test_classic_maze();
    test_random_mazes();
    test_first_step();
    test_color_wave();
    test_sanitize_name();
    test_parse_record();
    test_siphash();
    test_records_text();
    test_progress_text();
    test_progress_file();
    test_records_file();
    test_import();
    if (failures > 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}
