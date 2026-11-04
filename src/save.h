#ifndef PACMAN_SAVE_H
#define PACMAN_SAVE_H

// Saved data: high scores and unlocked levels per game mode, and the
// leader board records. This module does not depend on SDL.

#include <stdbool.h>
#include <stddef.h>

typedef enum { MODE_CLASSIC = 0, MODE_RANDOM = 1, MODE_CRAZY = 2, MODE_COUNT = 3 } GameMode;

typedef struct {
    int highScore[MODE_COUNT];
    int unlockedLevels[MODE_COUNT]; // Between 1 and maxLevels
} Progress;

#define RECORD_NAME_SIZE 20
#define RECORD_MODE_SIZE 20

typedef struct {
    char name[RECORD_NAME_SIZE];
    char mode[RECORD_MODE_SIZE];
    int level; // Last level reached, 0 based
    int score;
} Record;

const char *game_mode_name(GameMode mode);

void progress_defaults(Progress *progress);
// Missing or damaged values fall back to the defaults. Returns false if the
// file could not be read at all.
bool progress_load(Progress *progress, const char *path, int maxLevels);
bool progress_save(const Progress *progress, const char *path);

// Copy a player name into dst so it is safe to store: no separators or
// control characters, trimmed, truncated on a UTF-8 boundary, never empty.
void record_sanitize_name(char *dst, size_t dstSize, const char *src);
// Parse one "name,mode,level,score" line. Returns false if malformed
bool record_parse_line(const char *line, Record *out);
bool records_append(const char *path, const Record *record);
// Load up to max records, best score first. Returns the number loaded
int records_load(const char *path, Record *out, int max);

#endif
