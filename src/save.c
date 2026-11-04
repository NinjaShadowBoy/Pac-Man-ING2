#include "save.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "siphash.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define MAX_SCORE 999999999
#define MAX_RECORD_LINE 256

// Save file layout, integers little endian:
//   "PMSV"   magic
//   u16      format version
//   u16      kind of file
//   u32      payload size
//   payload  scrambled with a key stream
//   u64      SipHash-2-4 of everything above
#define SAVE_MAGIC "PMSV"
#define SAVE_VERSION 1
#define SAVE_HEADER_SIZE 12
#define SAVE_TAG_SIZE 8
enum { KIND_PROGRESS = 1, KIND_RECORDS = 2 };

// Payloads. Progress: the 6 values of Progress as u32. Records: a u16 count,
// then per record: u8 name size, name, u8 mode size, mode, u16 level, u32 score
#define PROGRESS_PAYLOAD_SIZE (2 * MODE_COUNT * 4)
#define RECORD_MAX_SIZE (1 + RECORD_NAME_SIZE + 1 + RECORD_MODE_SIZE + 2 + 4)
#define SAVE_MAX_PAYLOAD (2 + RECORDS_MAX * RECORD_MAX_SIZE)
#define SAVE_MAX_FILE (SAVE_HEADER_SIZE + SAVE_MAX_PAYLOAD + SAVE_TAG_SIZE)

// The signing key is KEY_A ^ KEY_B, so its bytes are not stored in the game.
// Reading KEY_B through volatile stops the compiler from folding the two.
static const uint8_t KEY_A[SIPHASH_KEY_SIZE] = {
    0x40, 0x83, 0x2a, 0x02, 0x5c, 0x44, 0x03, 0xad, 0x8d, 0xe9, 0xac, 0xd0, 0xf0, 0xfc, 0xd8, 0xcb,
};
static const volatile uint8_t KEY_B[SIPHASH_KEY_SIZE] = {
    0x1e, 0xf2, 0x81, 0x40, 0x4c, 0x45, 0xaa, 0x0c, 0x9e, 0x75, 0x0a, 0x1e, 0x9a, 0x5e, 0xb4, 0xd5,
};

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

/// Files. Paths are UTF-8; Windows needs UTF-16 for non ASCII names, such as
/// a save folder under C:\Users\Zoë

#ifdef _WIN32
static wchar_t *widen(const char *utf8) {
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
    if (size <= 0) {
        return NULL;
    }
    wchar_t *wide = malloc((size_t)size * sizeof *wide);
    if (wide != NULL && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, wide, size) != size) {
        free(wide);
        wide = NULL;
    }
    return wide;
}

// Rename from to to, replacing to if it exists
static bool move_file(const char *from, const char *to) {
    wchar_t *wideFrom = widen(from);
    wchar_t *wideTo = widen(to);
    bool ok = wideFrom != NULL && wideTo != NULL &&
              MoveFileExW(wideFrom, wideTo, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(wideFrom);
    free(wideTo);
    return ok;
}
#else
static bool move_file(const char *from, const char *to) {
    return rename(from, to) == 0;
}
#endif

static FILE *open_file(const char *path, const char *mode) {
#ifdef _WIN32
    wchar_t *widePath = widen(path);
    wchar_t *wideMode = widen(mode);
    FILE *file = widePath != NULL && wideMode != NULL ? _wfopen(widePath, wideMode) : NULL;
    free(widePath);
    free(wideMode);
    return file;
#else
    return fopen(path, mode);
#endif
}

static bool file_exists(const char *path) {
    FILE *file = open_file(path, "rb");
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

// path with a suffix, or NULL if out of memory. Free it with free()
static char *with_suffix(const char *path, const char *suffix) {
    size_t pathLen = strlen(path);
    size_t suffixLen = strlen(suffix);
    char *result = malloc(pathLen + suffixLen + 1);
    if (result != NULL) {
        memcpy(result, path, pathLen);
        memcpy(result + pathLen, suffix, suffixLen + 1);
    }
    return result;
}

// Write a whole file through a temporary file, so a crash while saving
// leaves either the old file or the new one, never half of one
static bool write_file_atomic(const char *path, const uint8_t *data, size_t size) {
    char *tempPath = with_suffix(path, ".tmp");
    if (tempPath == NULL) {
        return false;
    }
    FILE *file = open_file(tempPath, "wb");
    bool ok = file != NULL;
    if (ok) {
        ok = fwrite(data, 1, size, file) == size;
        ok = fflush(file) == 0 && ok;
        ok = fclose(file) == 0 && ok;
    }
    ok = ok && move_file(tempPath, path);
    if (!ok) {
        remove(tempPath);
    }
    free(tempPath);
    return ok;
}

/// Signed save files

static void put_u16(uint8_t *p, unsigned value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *p, uint32_t value) {
    for (int k = 0; k < 4; k++) {
        p[k] = (uint8_t)(value >> (8 * k));
    }
}

static void put_u64(uint8_t *p, uint64_t value) {
    for (int k = 0; k < 8; k++) {
        p[k] = (uint8_t)(value >> (8 * k));
    }
}

static unsigned get_u16(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static uint32_t get_u32(const uint8_t *p) {
    uint32_t value = 0;
    for (int k = 3; k >= 0; k--) {
        value = value << 8 | p[k];
    }
    return value;
}

static uint64_t get_u64(const uint8_t *p) {
    uint64_t value = 0;
    for (int k = 7; k >= 0; k--) {
        value = value << 8 | p[k];
    }
    return value;
}

static void make_key(uint8_t key[SIPHASH_KEY_SIZE], uint8_t mask) {
    for (int k = 0; k < SIPHASH_KEY_SIZE; k++) {
        key[k] = (uint8_t)(KEY_A[k] ^ KEY_B[k] ^ mask);
    }
}

// XOR the payload with a key stream, so the values are not readable in a hex
// editor. Running it twice gives the payload back. This hides the values, the
// signature is what protects them.
static void scramble(uint8_t *data, size_t size) {
    uint8_t key[SIPHASH_KEY_SIZE];
    make_key(key, 0x36);
    for (size_t block = 0; block * 8 < size; block++) {
        uint8_t counter[8];
        put_u64(counter, block);
        uint64_t stream = siphash24(key, counter, sizeof counter);
        for (size_t k = 0; k < 8 && block * 8 + k < size; k++) {
            data[block * 8 + k] ^= (uint8_t)(stream >> (8 * k));
        }
    }
}

static uint64_t sign(const uint8_t *data, size_t size) {
    uint8_t key[SIPHASH_KEY_SIZE];
    make_key(key, 0);
    return siphash24(key, data, size);
}

static bool save_write(const char *path, int kind, const uint8_t *payload, size_t size) {
    if (size > SAVE_MAX_PAYLOAD) {
        return false;
    }
    uint8_t file[SAVE_MAX_FILE];
    memcpy(file, SAVE_MAGIC, 4);
    put_u16(file + 4, SAVE_VERSION);
    put_u16(file + 6, (unsigned)kind);
    put_u32(file + 8, (uint32_t)size);
    memcpy(file + SAVE_HEADER_SIZE, payload, size);
    scramble(file + SAVE_HEADER_SIZE, size);
    put_u64(file + SAVE_HEADER_SIZE + size, sign(file, SAVE_HEADER_SIZE + size));
    return write_file_atomic(path, file, SAVE_HEADER_SIZE + size + SAVE_TAG_SIZE);
}

// Read and check a save file. payload must hold SAVE_MAX_PAYLOAD bytes
static SaveStatus save_read(const char *path, int kind, uint8_t *payload, size_t *size) {
    *size = 0;
    FILE *in = open_file(path, "rb");
    if (in == NULL) {
        return SAVE_MISSING;
    }
    uint8_t file[SAVE_MAX_FILE + 1]; // One more byte to notice a file too big
    size_t fileSize = fread(file, 1, sizeof file, in);
    bool readError = ferror(in) != 0;
    fclose(in);

    if (readError || fileSize < SAVE_HEADER_SIZE + SAVE_TAG_SIZE || fileSize > SAVE_MAX_FILE) {
        return SAVE_INVALID;
    }
    size_t payloadSize = get_u32(file + 8);
    if (memcmp(file, SAVE_MAGIC, 4) != 0 || get_u16(file + 4) != SAVE_VERSION || get_u16(file + 6) != (unsigned)kind ||
        payloadSize != fileSize - SAVE_HEADER_SIZE - SAVE_TAG_SIZE) {
        return SAVE_INVALID;
    }
    if (get_u64(file + SAVE_HEADER_SIZE + payloadSize) != sign(file, SAVE_HEADER_SIZE + payloadSize)) {
        return SAVE_INVALID;
    }
    memcpy(payload, file + SAVE_HEADER_SIZE, payloadSize);
    scramble(payload, payloadSize);
    *size = payloadSize;
    return SAVE_OK;
}

/// Progress

void progress_defaults(Progress *progress) {
    for (int m = 0; m < MODE_COUNT; m++) {
        progress->highScore[m] = 0;
        progress->unlockedLevels[m] = 1;
    }
}

static int clamp_u32(uint32_t value, int min, int max) {
    return value > (uint32_t)max ? max : clamp_int((int)value, min, max);
}

SaveStatus progress_load(Progress *progress, const char *path, int maxLevels) {
    progress_defaults(progress);
    uint8_t payload[SAVE_MAX_PAYLOAD];
    size_t size;
    SaveStatus status = save_read(path, KIND_PROGRESS, payload, &size);
    if (status != SAVE_OK) {
        return status;
    }
    if (size != PROGRESS_PAYLOAD_SIZE) {
        return SAVE_INVALID;
    }
    for (int m = 0; m < MODE_COUNT; m++) {
        progress->highScore[m] = clamp_u32(get_u32(payload + 4 * m), 0, MAX_SCORE);
        progress->unlockedLevels[m] = clamp_u32(get_u32(payload + 4 * (MODE_COUNT + m)), 1, maxLevels);
    }
    return SAVE_OK;
}

bool progress_save(const Progress *progress, const char *path) {
    uint8_t payload[PROGRESS_PAYLOAD_SIZE];
    for (int m = 0; m < MODE_COUNT; m++) {
        put_u32(payload + 4 * m, (uint32_t)clamp_int(progress->highScore[m], 0, MAX_SCORE));
        put_u32(payload + 4 * (MODE_COUNT + m), (uint32_t)clamp_int(progress->unlockedLevels[m], 1, INT_MAX));
    }
    return save_write(path, KIND_PROGRESS, payload, sizeof payload);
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
        // Commas separated fields in the text files and control characters
        // break lines
        buffer[n++] = (ch == ',' || ch < 0x20 || ch == 0x7F) ? ' ' : (char)ch;
    }
    buffer[n] = '\0';
    trim(buffer);
    copy_utf8(dst, dstSize, buffer[0] != '\0' ? buffer : "Anonymous");
    trim(dst);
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

// Sort records best score first, keeping the order of equal scores
static bool sort_records(Record *records, int count) {
    if (count <= 1) {
        return true;
    }
    RankedRecord *ranked = malloc((size_t)count * sizeof *ranked);
    if (ranked == NULL) {
        return false;
    }
    for (int k = 0; k < count; k++) {
        ranked[k].record = records[k];
        ranked[k].order = k;
    }
    qsort(ranked, (size_t)count, sizeof *ranked, compare_ranked);
    for (int k = 0; k < count; k++) {
        records[k] = ranked[k].record;
    }
    free(ranked);
    return true;
}

// Read a string of at most maxLen bytes: u8 size, then the bytes
static bool get_string(const uint8_t *payload, size_t size, size_t *pos, char *out, size_t outSize) {
    if (*pos >= size) {
        return false;
    }
    size_t len = payload[(*pos)++];
    if (len >= outSize || len > size - *pos) {
        return false;
    }
    memcpy(out, payload + *pos, len);
    out[len] = '\0';
    *pos += len;
    return true;
}

static size_t put_string(uint8_t *p, const char *text) {
    size_t len = strlen(text);
    p[0] = (uint8_t)len;
    memcpy(p + 1, text, len);
    return 1 + len;
}

// Decode the whole leader board, at most RECORDS_MAX records, as stored
static bool decode_records(const uint8_t *payload, size_t size, Record *out, int *count) {
    if (size < 2) {
        return false;
    }
    unsigned n = get_u16(payload);
    if (n > RECORDS_MAX) {
        return false;
    }
    size_t pos = 2;
    for (unsigned k = 0; k < n; k++) {
        Record r;
        char name[RECORD_NAME_SIZE];
        if (!get_string(payload, size, &pos, name, sizeof name) ||
            !get_string(payload, size, &pos, r.mode, sizeof r.mode) || size - pos < 6) {
            return false;
        }
        record_sanitize_name(r.name, sizeof r.name, name);
        r.level = (int)get_u16(payload + pos);
        uint32_t score = get_u32(payload + pos + 2);
        pos += 6;
        if (score > INT_MAX) {
            return false;
        }
        r.score = (int)score;
        out[k] = r;
    }
    *count = (int)n;
    return pos == size;
}

// Write records, already sanitized and sorted, at most RECORDS_MAX
static bool records_write(const char *path, const Record *records, int count) {
    uint8_t payload[SAVE_MAX_PAYLOAD];
    put_u16(payload, (unsigned)count);
    size_t pos = 2;
    for (int k = 0; k < count; k++) {
        const Record *r = &records[k];
        pos += put_string(payload + pos, r->name);
        pos += put_string(payload + pos, r->mode);
        put_u16(payload + pos, (unsigned)clamp_int(r->level, 0, 0xFFFF));
        put_u32(payload + pos + 2, (uint32_t)clamp_int(r->score, 0, INT_MAX));
        pos += 6;
    }
    return save_write(path, KIND_RECORDS, payload, pos);
}

static SaveStatus records_load_all(const char *path, Record all[RECORDS_MAX], int *count) {
    *count = 0;
    uint8_t payload[SAVE_MAX_PAYLOAD];
    size_t size;
    SaveStatus status = save_read(path, KIND_RECORDS, payload, &size);
    if (status != SAVE_OK) {
        return status;
    }
    int n = 0;
    if (!decode_records(payload, size, all, &n) || !sort_records(all, n)) {
        return SAVE_INVALID;
    }
    *count = n;
    return SAVE_OK;
}

SaveStatus records_load(const char *path, Record *out, int max, int *count) {
    *count = 0;
    Record all[RECORDS_MAX];
    int n;
    SaveStatus status = records_load_all(path, all, &n);
    if (status == SAVE_OK && max > 0) {
        *count = n < max ? n : max;
        memcpy(out, all, (size_t)*count * sizeof *out);
    }
    return status;
}

bool records_add(const char *path, const Record *record) {
    Record all[RECORDS_MAX + 1];
    int count;
    records_load_all(path, all, &count);

    Record r = *record;
    record_sanitize_name(r.name, sizeof r.name, record->name);
    record_sanitize_name(r.mode, sizeof r.mode, record->mode);
    r.level = clamp_int(r.level, 0, 0xFFFF);
    r.score = r.score < 0 ? 0 : r.score;

    // After the records with the same score, like the order of a game log
    int pos = 0;
    while (pos < count && all[pos].score >= r.score) {
        pos++;
    }
    if (pos == RECORDS_MAX) {
        return true; // Not good enough for the leader board
    }
    memmove(&all[pos + 1], &all[pos], (size_t)(count - pos) * sizeof *all);
    all[pos] = r;
    count = count + 1 > RECORDS_MAX ? RECORDS_MAX : count + 1;
    return records_write(path, all, count);
}

/// Text files of the first version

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

bool progress_load_text(Progress *progress, const char *path, int maxLevels) {
    progress_defaults(progress);
    FILE *file = open_file(path, "r");
    if (file == NULL) {
        return false;
    }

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

int records_load_text(const char *path, Record *out, int max) {
    if (max <= 0) {
        return 0;
    }
    FILE *file = open_file(path, "r");
    if (file == NULL) {
        return 0;
    }

    int capacity = 64;
    int count = 0;
    Record *all = malloc((size_t)capacity * sizeof *all);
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
            Record *grown = realloc(all, (size_t)capacity * 2 * sizeof *all);
            if (grown == NULL) {
                break;
            }
            all = grown;
            capacity *= 2;
        }
        all[count++] = r;
    }
    fclose(file);
    if (all == NULL) {
        return 0;
    }

    int numOut = 0;
    if (sort_records(all, count)) {
        numOut = count < max ? count : max;
        memcpy(out, all, (size_t)numOut * sizeof *out);
    }
    free(all);
    return numOut;
}

/// Import

static void mark_imported(const char *textPath) {
    char *importedPath = with_suffix(textPath, ".imported");
    if (importedPath != NULL) {
        move_file(textPath, importedPath);
        free(importedPath);
    }
}

bool progress_import(const char *textPath, const char *path, int maxLevels) {
    Progress progress;
    if (file_exists(path) || !progress_load_text(&progress, textPath, maxLevels) || !progress_save(&progress, path)) {
        return false;
    }
    mark_imported(textPath);
    return true;
}

bool records_import(const char *textPath, const char *path) {
    if (file_exists(path) || !file_exists(textPath)) {
        return false;
    }
    Record records[RECORDS_MAX];
    int count = records_load_text(textPath, records, RECORDS_MAX);
    if (!records_write(path, records, count)) {
        return false;
    }
    mark_imported(textPath);
    return true;
}
