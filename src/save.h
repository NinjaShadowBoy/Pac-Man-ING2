#ifndef PACMAN_SAVE_H
#define PACMAN_SAVE_H

// Saved data: high scores and unlocked levels per game mode, and the
// leader board records. This module does not depend on SDL.
//
// The save files are binary and signed with a key built into the game, so
// editing them by hand makes the game reject them. Paths are UTF-8.

#include <stdbool.h>
#include <stddef.h>

typedef enum { MODE_CLASSIC = 0, MODE_RANDOM = 1, MODE_CRAZY = 2, MODE_COUNT = 3 } GameMode;

typedef struct {
    int highScore[MODE_COUNT];
    int unlockedLevels[MODE_COUNT]; // Between 1 and maxLevels
} Progress;

#define RECORD_NAME_SIZE 20
#define RECORD_MODE_SIZE 20
#define RECORDS_MAX 100 // The leader board file keeps the best records only

typedef struct {
    char name[RECORD_NAME_SIZE];
    char mode[RECORD_MODE_SIZE];
    int level; // Last level reached, 0 based
    int score;
} Record;

typedef enum {
    SAVE_OK,
    SAVE_MISSING, // No file, or it cannot be opened
    SAVE_INVALID, // Damaged, edited, or from a newer version of the game
} SaveStatus;

const char *game_mode_name(GameMode mode);

void progress_defaults(Progress *progress);
// Values out of range are clamped. On any error progress gets the defaults
SaveStatus progress_load(Progress *progress, const char *path, int maxLevels);
bool progress_save(const Progress *progress, const char *path);

// Copy a player name into dst so it is safe to store: no separators or
// control characters, trimmed, truncated on a UTF-8 boundary, never empty.
void record_sanitize_name(char *dst, size_t dstSize, const char *src);
// Load up to max records, best score first. *count is 0 unless SAVE_OK
SaveStatus records_load(const char *path, Record *out, int max, int *count);
// Add a record to the leader board, keeping the best RECORDS_MAX. A missing
// or invalid file is replaced by a new leader board.
bool records_add(const char *path, const Record *record);

// Text files of the first version of the game, kept to import them.
// "high.dat": one integer per line, the three high scores, then the three
// numbers of unlocked levels, in GameMode order. "records.dat": one
// "name,mode,level,score" line per record.

// Missing or damaged values fall back to the defaults. Returns false if the
// file could not be read at all.
bool progress_load_text(Progress *progress, const char *path, int maxLevels);
// Parse one "name,mode,level,score" line. Returns false if malformed
bool record_parse_line(const char *line, Record *out);
// Load up to max records, best score first. Returns the number loaded
int records_load_text(const char *path, Record *out, int max);

// Import a text file into a save file, once: only when the save file does
// not exist yet. The text file is then renamed to "<textPath>.imported", so
// editing it and deleting the save file does not import it again.
// Returns true if the file was imported.
bool progress_import(const char *textPath, const char *path, int maxLevels);
bool records_import(const char *textPath, const char *path);

#endif
