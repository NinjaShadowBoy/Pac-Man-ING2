#include "save.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SCORE 999999999
#define MAX_RECORD_LINE 256

const char *game_mode_name(GameMode mode) {
    switch (mode) {
        case MODE_CLASSIC:
            return "Classic";
        case MODE_RANDOM:
            return "Random";
        case MODE_CRAZY:
            return "Crazy";
        default:
            return "Unknown";
    }
}

static int clamp_int(int value, int min, int max) {
    return value < min ? min : (value > max ? max : value);
}

// Parse a whole decimal integer. Returns false on junk or overflow
static bool parse_int(const char *text, int *out) {
    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (*text == '\0') {
        return false;
    }
    char *end = NULL;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || value < INT_MIN || value > INT_MAX) {
        return false;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0') {
        return false;
    }
    *out = (int)value;
    return true;
}

/// Progress

void progress_defaults(Progress *progress) {
    for (int m = 0; m < MODE_COUNT; m++) {
        progress->highScore[m] = 0;
        progress->unlockedLevels[m] = 1;
    }
}

bool progress_load(Progress *progress, const char *path, int maxLevels) {
    progress_defaults(progress);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }

    // Format: one integer per line. The three high scores, then the three
    // numbers of unlocked levels, in GameMode order.
    int values[2 * MODE_COUNT];
    int numValues = 0;
    char line[64];
    while (numValues < 2 * MODE_COUNT && fgets(line, sizeof line, file) != NULL) {
        if (!parse_int(line, &values[numValues])) {
            break;
        }
        numValues++;
    }
    fclose(file);

    for (int m = 0; m < MODE_COUNT; m++) {
        if (m < numValues) {
            progress->highScore[m] = clamp_int(values[m], 0, MAX_SCORE);
        }
        if (MODE_COUNT + m < numValues) {
            progress->unlockedLevels[m] = clamp_int(values[MODE_COUNT + m], 1, maxLevels);
        }
    }
    return true;
}

bool progress_save(const Progress *progress, const char *path) {
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }
    bool ok = true;
    for (int m = 0; m < MODE_COUNT && ok; m++) {
        ok = fprintf(file, "%d\n", progress->highScore[m]) > 0;
    }
    for (int m = 0; m < MODE_COUNT && ok; m++) {
        ok = fprintf(file, "%d\n", progress->unlockedLevels[m]) > 0;
    }
    if (fclose(file) != 0) {
        ok = false;
    }
    return ok;
}

/// Records

static void trim(char *text) {
    size_t len = strlen(text);
    while (len > 0 && isspace((unsigned char)text[len - 1])) {
        text[--len] = '\0';
    }
    size_t start = 0;
    while (isspace((unsigned char)text[start])) {
        start++;
    }
    memmove(text, text + start, len - start + 1);
}

// Copy at most dstSize - 1 bytes without cutting a UTF-8 character in half
static void copy_utf8(char *dst, size_t dstSize, const char *src) {
    size_t len = strlen(src);
    if (len >= dstSize) {
        len = dstSize - 1;
        // Back up over continuation bytes (10xxxxxx) to a character start
        while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80) {
            len--;
        }
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

void record_sanitize_name(char *dst, size_t dstSize, const char *src) {
    if (dstSize == 0) {
        return;
    }
    char buffer[MAX_RECORD_LINE];
    size_t n = 0;
    for (const char *s = src; *s != '\0' && n < sizeof buffer - 1; s++) {
        unsigned char ch = (unsigned char)*s;
        // Commas separate fields and control characters break lines
        buffer[n++] = (ch == ',' || ch < 0x20 || ch == 0x7F) ? ' ' : (char)ch;
    }
    buffer[n] = '\0';
    trim(buffer);
    copy_utf8(dst, dstSize, buffer[0] != '\0' ? buffer : "Anonymous");
    trim(dst);
}

bool record_parse_line(const char *line, Record *out) {
    char buffer[MAX_RECORD_LINE];
    if (strlen(line) >= sizeof buffer) {
        return false;
    }
    strcpy(buffer, line);

    char *fields[4];
    int numFields = 0;
    char *cursor = buffer;
    fields[numFields++] = cursor;
    while ((cursor = strchr(cursor, ',')) != NULL) {
        if (numFields == 4) {
            return false; // Too many fields
        }
        *cursor++ = '\0';
        fields[numFields++] = cursor;
    }
    if (numFields != 4) {
        return false;
    }
    for (int k = 0; k < 4; k++) {
        trim(fields[k]);
    }

    Record r;
    if (!parse_int(fields[2], &r.level) || !parse_int(fields[3], &r.score)) {
        return false;
    }
    if (fields[1][0] == '\0' || r.level < 0 || r.score < 0) {
        return false;
    }
    record_sanitize_name(r.name, sizeof r.name, fields[0]);
    copy_utf8(r.mode, sizeof r.mode, fields[1]);
    *out = r;
    return true;
}

bool records_append(const char *path, const Record *record) {
    char name[RECORD_NAME_SIZE];
    char mode[RECORD_MODE_SIZE];
    record_sanitize_name(name, sizeof name, record->name);
    record_sanitize_name(mode, sizeof mode, record->mode);

    FILE *file = fopen(path, "a");
    if (file == NULL) {
        return false;
    }
    bool ok = fprintf(file, "%s,%s,%d,%d\n", name, mode, record->level, record->score) > 0;
    if (fclose(file) != 0) {
        ok = false;
    }
    return ok;
}

typedef struct {
    Record record;
    int order; // Position in the file, keeps ties in file order
} RankedRecord;

static int compare_ranked(const void *a, const void *b) {
    const RankedRecord *ra = a;
    const RankedRecord *rb = b;
    if (ra->record.score != rb->record.score) {
        return ra->record.score > rb->record.score ? -1 : 1;
    }
    return (ra->order > rb->order) - (ra->order < rb->order);
}

int records_load(const char *path, Record *out, int max) {
    if (max <= 0) {
        return 0;
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return 0;
    }

    int capacity = 64;
    int count = 0;
    RankedRecord *all = malloc((size_t)capacity * sizeof *all);
    char line[MAX_RECORD_LINE];
    while (all != NULL && fgets(line, sizeof line, file) != NULL) {
        if (strchr(line, '\n') == NULL && !feof(file)) {
            // Line too long: skip the rest of it
            int ch;
            while ((ch = fgetc(file)) != EOF && ch != '\n') {
            }
            continue;
        }
        Record r;
        if (!record_parse_line(line, &r)) {
            continue;
        }
        if (count == capacity) {
            if (capacity > INT_MAX / 2) {
                break;
            }
            RankedRecord *grown = realloc(all, (size_t)capacity * 2 * sizeof *all);
            if (grown == NULL) {
                break;
            }
            all = grown;
            capacity *= 2;
        }
        all[count].record = r;
        all[count].order = count;
        count++;
    }
    fclose(file);
    if (all == NULL) {
        return 0;
    }

    qsort(all, (size_t)count, sizeof *all, compare_ranked);
    int numOut = count < max ? count : max;
    for (int k = 0; k < numOut; k++) {
        out[k] = all[k].record;
    }
    free(all);
    return numOut;
}
