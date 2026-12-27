/* Bakes the game's text into one binary atlas: hinted FreeType coverage bitmaps plus HarfBuzz
 * advances, pair kerning and two-letter ligatures, i.e. exactly what SDL_ttf's blended text path
 * drew from. The model is then checked against HarfBuzz on random strings, so a font that needs
 * more than pairs fails the bake instead of drawing wrongly.
 *
 *   cc -O2 bake_fonts.c $(pkg-config --cflags --libs freetype2 harfbuzz) -o bake_fonts
 *   ./bake_fonts <fonts dir> <output file>
 *
 * Little-endian layout:
 *   u32 magic 'PMF1', u32 font_count
 *   per font: u32 px_size, u32 height, u32 glyph_count, u32 ligature_count, u32 kern_count
 *     per glyph (ascending id): u32 id, i32 advance (26.6), i32 left, i32 top, u32 w, u32 h, w*h coverage bytes
 *     per ligature (ascending pair): u32 first<<16|second, u32 id
 *     per kern (ascending pair):     u32 left_id<<16|right_id, i32 delta (26.6)
 * A glyph id is its Latin-1 code; 0 is the "missing" box; ligatures are numbered from 256.
 * `top` is the first bitmap row, measured down from the top of the line. */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>
#include <hb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Order is the `Face` enum in game/fonts.blood. Players' names are written in two of the faces, which
 * therefore have all of Latin-1; the others only need ASCII. */
static const struct { const char *file; int size; int all; } FACES[] = {
    {"joystix monospace.otf", 15, 0}, {"joystix monospace.otf", 30, 1}, {"joystix monospace.otf", 35, 0},
    {"joystix monospace.otf", 40, 0}, {"joystix monospace.otf", 50, 0}, {"joystix monospace.otf", 60, 0},
    {"Crackman.otf", 30, 0}, {"Crackman.otf", 35, 0}, {"Crackman.otf", 50, 0}, {"Crackman.otf", 60, 0},
    {"Crackman.otf", 70, 0}, {"Crackman.otf", 100, 0},
    {"Crackman Back.otf", 25, 0}, {"Crackman Back.otf", 35, 0}, {"Crackman Back.otf", 50, 0},
    {"consolab.ttf", 50, 0}, {"pricedown bl.otf", 55, 1},
};
enum { CODES = 256, MAX_IDS = 1024, MAX_KERNS = 1 << 18 };

typedef struct { uint32_t text[2]; int length; FT_UInt glyph; int advance; } Entry;
static Entry entry[MAX_IDS];
static int ids, ligature[CODES][CODES];
static struct { uint32_t key; int delta; } kern[MAX_KERNS];
static int kerns;

static void die(const char *what) { fprintf(stderr, "bake_fonts: %s\n", what); exit(1); }
static void u32(FILE *f, uint32_t v) {
    for (int i = 0; i < 4; i++) if (fputc((int)(v >> (8 * i)) & 0xff, f) == EOF) die("write failed");
}
/* Whether the current face has all of Latin-1. */
static int latin;
/* ASCII or Latin-1 without control codes or the soft hyphen, which fonts treat as invisible. */
static int printable(int c) { return (c >= 32 && c < 127) || (latin && c >= 160 && c < CODES && c != 173); }
static int used(int id) { return id == 0 || id >= CODES || printable(id); }

/* Shapes `text`; returns the glyph count and fills glyph ids and pen advances. */
static int shape(hb_font_t *hb, const uint32_t *text, int n, FT_UInt *glyph, int *advance) {
    hb_buffer_t *b = hb_buffer_create();
    hb_buffer_set_direction(b, HB_DIRECTION_LTR);
    hb_buffer_add_utf32(b, text, n, 0, n);
    hb_shape(hb, b, NULL, 0);
    unsigned count;
    const hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(b, &count);
    const hb_glyph_info_t *info = hb_buffer_get_glyph_infos(b, &count);
    if ((int)count > n) die("one character became several glyphs");
    for (unsigned i = 0; i < count; i++) {
        if (pos[i].x_offset || pos[i].y_offset || pos[i].y_advance) die("a glyph needs an offset");
        glyph[i] = info[i].codepoint;
        advance[i] = pos[i].x_advance;
    }
    hb_buffer_destroy(b);
    return (int)count;
}
static int kern_between(int a, int b) {
    const uint32_t key = (uint32_t)a << 16 | (uint32_t)b;
    int lo = 0, hi = kerns;
    while (lo < hi) { int mid = (lo + hi) / 2; if (kern[mid].key < key) lo = mid + 1; else hi = mid; }
    return lo < kerns && kern[lo].key == key ? kern[lo].delta : 0;
}
/* The rule game/fonts.blood follows: left to right, take a ligature when the next pair has one. */
static void verify(hb_font_t *hb, const char *file) {
    uint32_t seed = 1;
    for (int round = 0; round < 200000; round++) {
        uint32_t text[8];
        FT_UInt glyph[8];
        int advance[8], id[8], n = 0;
        for (int i = 0; i < 8; i++) {
            do { seed = seed * 1664525u + 1013904223u; text[i] = seed >> 24; if (round & 1) text[i] &= 127; } while (!printable((int)text[i]));
        }
        const int count = shape(hb, text, 8, glyph, advance);
        for (int i = 0; i < 8; n++) {
            const int joined = i + 1 < 8 ? ligature[text[i]][text[i + 1]] : 0;
            id[n] = joined ? joined : (int)text[i];
            i += joined ? 2 : 1;
        }
        int ok = n == count;
        for (int i = 0; ok && i < n; i++)
            ok = glyph[i] == entry[id[i]].glyph && advance[i] == entry[id[i]].advance + (i + 1 < n ? kern_between(id[i], id[i + 1]) : 0);
        if (!ok) { fprintf(stderr, "%s: ", file); for (int i = 0; i < 8; i++) fprintf(stderr, "%c", (int)text[i]); fputc('\n', stderr); die("pairs do not describe this font"); }
    }
}

int main(int argc, char **argv) {
    if (argc != 3) die("usage: bake_fonts <fonts dir> <output>");
    FT_Library lib;
    if (FT_Init_FreeType(&lib)) die("FreeType failed to start");
    FILE *out = fopen(argv[2], "wb");
    if (!out) die("cannot open the output");
    const int faces = sizeof FACES / sizeof *FACES;
    u32(out, 0x31464d50);
    u32(out, (uint32_t)faces);
    for (int n = 0; n < faces; n++) {
        char path[1024];
        latin = FACES[n].all;
        if (snprintf(path, sizeof path, "%s/%s", argv[1], FACES[n].file) >= (int)sizeof path) die("path too long");
        FT_Face face;
        if (FT_New_Face(lib, path, 0, &face)) die(path);
        if (FT_Set_Char_Size(face, 0, FACES[n].size * 64, 0, 0)) die("cannot size the face");
        hb_font_t *hb = hb_ft_font_create(face, NULL);
        hb_ft_font_set_load_flags(hb, FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL);
        const FT_Fixed scale = face->size->metrics.y_scale;
        const int ascent = (int)((FT_MulFix(face->ascender, scale) + 63) >> 6);
        const int height = (int)((FT_MulFix(face->ascender - face->descender, scale) + 63) >> 6);
        memset(ligature, 0, sizeof ligature);
        ids = CODES;
        kerns = 0;
        FT_UInt glyph[4];
        int advance[4];
        for (int c = 0; c < CODES; c++) if (used(c)) {
            entry[c].text[0] = c ? (uint32_t)c : 0xE000; /* private use: no font here has it */
            entry[c].length = 1;
            shape(hb, entry[c].text, 1, glyph, advance);
            entry[c].glyph = glyph[0];
            entry[c].advance = advance[0];
        }
        for (int a = 32; a < CODES; a++) for (int b = 32; b < CODES; b++) if (printable(a) && printable(b)) {
            const uint32_t pair[2] = {(uint32_t)a, (uint32_t)b};
            if (shape(hb, pair, 2, glyph, advance) == 2) continue;
            if (ids == MAX_IDS) die("too many ligatures");
            entry[ids] = (Entry){{pair[0], pair[1]}, 2, glyph[0], advance[0]};
            ligature[a][b] = ids++;
        }
        for (int a = 0; a < ids; a++) for (int b = 0; b < ids; b++) if (used(a) && used(b)) {
            uint32_t text[4];
            int n = 0;
            for (int i = 0; i < entry[a].length; i++) text[n++] = entry[a].text[i];
            for (int i = 0; i < entry[b].length; i++) text[n++] = entry[b].text[i];
            if (shape(hb, text, n, glyph, advance) != 2 || glyph[0] != entry[a].glyph || glyph[1] != entry[b].glyph) continue;
            const int delta = advance[0] - entry[a].advance;
            if (!delta) continue;
            if (kerns == MAX_KERNS) die("too many kerning pairs");
            kern[kerns].key = (uint32_t)a << 16 | (uint32_t)b;
            kern[kerns++].delta = delta;
        }
        verify(hb, FACES[n].file);
        int glyphs = 0;
        for (int id = 0; id < ids; id++) glyphs += used(id);
        u32(out, (uint32_t)FACES[n].size); u32(out, (uint32_t)height); u32(out, (uint32_t)glyphs);
        u32(out, (uint32_t)(ids - CODES)); u32(out, (uint32_t)kerns);
        for (int id = 0; id < ids; id++) if (used(id)) {
            if (FT_Load_Glyph(face, entry[id].glyph, FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL)
                || FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL)) die("cannot render a glyph");
            const FT_GlyphSlot g = face->glyph;
            u32(out, (uint32_t)id); u32(out, (uint32_t)entry[id].advance); u32(out, (uint32_t)g->bitmap_left);
            u32(out, (uint32_t)(ascent - g->bitmap_top)); u32(out, g->bitmap.width); u32(out, g->bitmap.rows);
            for (unsigned y = 0; y < g->bitmap.rows; y++)
                if (fwrite(g->bitmap.buffer + (long)y * g->bitmap.pitch, 1, g->bitmap.width, out) != g->bitmap.width) die("write failed");
        }
        for (int id = CODES; id < ids; id++) { u32(out, entry[id].text[0] << 16 | entry[id].text[1]); u32(out, (uint32_t)id); }
        for (int i = 0; i < kerns; i++) { u32(out, kern[i].key); u32(out, (uint32_t)kern[i].delta); }
        printf("%-24s %3d  height %3d  glyphs %4d  ligatures %3d  kerning pairs %5d\n", FACES[n].file, FACES[n].size, height, glyphs, ids - CODES, kerns);
        hb_font_destroy(hb);
        FT_Done_Face(face);
    }
    if (fclose(out)) die("write failed");
    FT_Done_FreeType(lib);
    return 0;
}
