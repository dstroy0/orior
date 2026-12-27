// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// glyphs.h: the text of the window. Its faces come through the tree's own TrueType reader from the files of the
// caller's system. They are the code face in its four styles, the sans of the interface and the reading serif. A glyph
// draws once at a pixel size, and a cache of coverage masks keeps it by face, glyph and size. Also the width of a text
// and its draw on a raster. Also the cell of the code face, the advance of its glyphs (glyphs.c)
#ifndef GLYPHS_H
#define GLYPHS_H
#include "../graphics/compositor/compositor.h"
#include "../graphics/font/font.h"
#include "../graphics/font/font_program.h"
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

typedef struct GlyphsFaceSizeCfg GlyphsFaceSizeCfg;
typedef struct GlyphsFaceLetterCfg GlyphsFaceLetterCfg;
typedef struct GlyphsRasterCfg GlyphsRasterCfg;
typedef struct GlyphsFaceCfg GlyphsFaceCfg;
typedef struct GlyphsCfg GlyphsCfg;
typedef struct GlyphsBakeCfg GlyphsBakeCfg;
typedef struct GlyphsPenCfg GlyphsPenCfg;

// the faces. They are the code face regular, bold, italic and bold italic, and the interface face. Then come the
// reading face, the bold interface face and the face of the large name. Then the symbol face, which draws a
// character that its own face does not hold. Then the math face of the tree, which the LaTeX preview draws in, and
// the italic and the bold italic interface faces. The last are the faces of the preview's pages: its serif, its sans
// and its monospace, each regular, bold, italic and bold italic
#define FACE_CODE 0u
#define FACE_CODE_BOLD 1u
#define FACE_CODE_ITALIC 2u
#define FACE_CODE_BOLD_ITALIC 3u
#define FACE_HEAD 4u
#define FACE_TEXT 5u
#define FACE_HEAD_BOLD 6u
#define FACE_SYMBOL 7u
#define FACE_MATH 8u
#define FACE_HEAD_ITALIC 9u
#define FACE_HEAD_BOLD_ITALIC 10u
#define FACE_SERIF 11u
#define FACE_SERIF_BOLD 12u
#define FACE_SERIF_ITALIC 13u
#define FACE_SERIF_BOLD_ITALIC 14u
#define FACE_PAGE_SANS 15u
#define FACE_PAGE_CODE 19u
#define WINDOW_FACES 23u
// The faces of font programs come after the faces of the system's files. They are a chain of at most PEN_FACES
// programs. The face of each is FACE_PEN on from its place in the chain. The pen face asked for draws a character
// from the first program that holds it. The code face draws it where no program holds it, or the chain is empty. The
// chain also draws a character that no face of the system holds
#define FACE_PEN WINDOW_FACES
#define PEN_FACES 8u
// the drawn glyphs that the cache keeps at once. Past three quarters of them, the cache lets each go and draws it again
// when a caller asks for it
#define GLYPH_CACHE_ENTRIES 4096u
// the stem dark: how far the code pushes out the side of a stroke, in pixels. It is max at the small sizes and least at
// the large sizes. The gamma lifts the coverage when the code positions a glyph for the blend
#define DARKEN_MAX 0.2f
#define DARKEN_MIN 0.06f
#define DARKEN_SMALL 12u
#define DARKEN_LARGE 32u
#define TEXT_GAMMA 1.4f

// A cache entry. It holds whether it is in use, and its key: the face, the glyph and the pixel size. It holds the
// advance of the glyph in pixels. It holds the coverage mask in a cell of its own, EMBED_NULL where the glyph has no
// pixels
typedef struct
{
    int used;
    unsigned int face;
    unsigned int glyph;
    unsigned int size;
    float advance;
    RasterMask mask_bits;
} CachedGlyph;

// the glyph cells that the cache keeps at once, a glyph in one color each. Past three quarters of them, the cache lets
// each go and makes it again when a caller asks for it
#define CELL_CACHE_ENTRIES 4096u

// A glyph cell. It holds whether it is in use, and its key: the face, the character, the pixel size and the color.
// It holds the advance of the glyph in pixels. It holds its box: the size, and the top left from the pen on the
// baseline.
//
// It holds its lanes. Each pixel of the box has the red, blue and green lanes of the ink. Each lane is by the share of
// the color of the pixel, with half of 255 in. The rest of 255 is the part of the ground that
// stays. Each is a word, row after row. The three are in one cell of the cellblock, EMBED_NULL where the glyph has no
// pixels
typedef struct
{
    int used;
    unsigned int face;
    unsigned int character;
    unsigned int size;
    Color color;
    float advance;
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    unsigned int *red_blue;
    unsigned int *green;
    unsigned int *rest;
} GlyphCell;

// the printable ASCII characters a table holds, from the space on, and the tables saved at once, one a face, size and
// color
#define ASCII_FIRST 32u
#define ASCII_COUNT 95u
#define ASCII_TABLES 32u

// An ASCII table. It holds whether it is in use and its key. For each printable character it holds the glyph cell and
// the advance. The cell is EMBED_NULL until a caller first asks for the character in the key. A character of the table
// is one index, and the code positions its cell straight from there
typedef struct
{
    int used;
    unsigned int face;
    unsigned int size;
    Color color;
    const GlyphCell *cell[ASCII_COUNT];
    float advance[ASCII_COUNT];
} AsciiTable;

// A place of the order of a cache. It holds the key of an entry or a cell, with the face first and 0 for a part that
// the key does not have. Then the place of the entry or the cell
typedef struct
{
    unsigned int key[4];
    unsigned int place;
} WindowGlyphPlace;

// the places of the run of the newest keys of a cache, and no place
#define GLYPH_RUN 256u
#define GLYPH_NONE 0xffffffffu

// The keys of a cache: a sorted order of them, `ordered` of them, and a run of the newest, `run_count` of them. Then
// the room that the sort of a full run writes. Each is in the tables part of the block
typedef struct
{
    WindowGlyphPlace *order;
    unsigned int ordered;
    WindowGlyphPlace *run;
    unsigned int run_count;
    WindowGlyphPlace *room;
} GlyphOrder;

// The faces as the caller's system holds them: face `face`'s file measured. The call gives 1 with its bytes into
// `size`, or 0 where the system has no such face. And that file's `size` bytes read whole into `at`, 1 or 0
typedef struct
{
    int (*size)(unsigned int face, unsigned long long *size);
    int (*read)(unsigned int face, unsigned char *at, unsigned long long size);
} GlyphsFaces;

// The glyphs. They hold the files of the faces as the system of the caller holds them. For each face, they hold the
// read face, whether the read succeeded, and the file of the read. They hold whether the code looked for the symbol
// face, and for the math face.
//
// They hold the outline that draws a glyph. They hold the entries of the cache, one rasterized glyph each, how many
// are in use and the order of their keys. They hold the cells, one glyph in one color each, how many are in use and
// the order of their keys. The entries and the cells are in use from the first place on. They hold the ASCII tables,
// the last table found and the next table to take. They hold how far the lanes of the cells and the masks of the
// entries took their rings of the block.
//
// They hold the chain of font programs of the pen faces and its count, 0 where the caller puts none. The caller owns
// each program. They hold the locale tag of the chain and its pen in percent of its width
typedef struct
{
    const GlyphsFaces *faces;
    Font face[WINDOW_FACES];
    int has[WINDOW_FACES];
    const unsigned char *data[WINDOW_FACES];
    unsigned long long data_size[WINDOW_FACES];
    const FontProgram *pen[PEN_FACES];
    FontSheet pen_sheet[PEN_FACES];
    unsigned int pen_sheet_size;
    unsigned int pens;
    char pen_tag[FONT_PROGRAM_TAG];
    unsigned int pen_width;
    int symbol_looked;
    int math_looked;
    int styled_looked[WINDOW_FACES];
    FontContours *contours;
    CachedGlyph *entry;
    unsigned int cached;
    GlyphOrder entry_order;
    GlyphCell *cell;
    unsigned int celled;
    GlyphOrder cell_order;
    AsciiTable ascii[ASCII_TABLES];
    unsigned int ascii_last;
    unsigned int ascii_next;
    unsigned long long cells_used;
    unsigned long long masks_used;
} Glyphs;

// the faces, read through `faces`, the code face first: 1, or 0 with the reason. The window cannot work without the
// code face. A second call gives back each of their cells
int glyphs_init(const GlyphsCfg *args);
// 1 where the glyph cache holds its tables, from the init to the free. A check with no cache measures no text
int glyphs_ready(const GlyphsCfg *args);
// The glyph cache, to read. A check reads its tables through it, and no call writes through it
const Glyphs *glyphs_cache_read(const GlyphsCfg *args);
void glyphs_free(const GlyphsCfg *args);
// The face that draws `face`. That is `face` itself where the read of it succeeded. A bold italic interface face that
// the code does not hold draws in the bold one where the code holds it. A bold or an italic interface face that the
// code does not hold draws in the interface face. Else the code face draws it
unsigned int window_face_had(const GlyphsFaceCfg *args);
// the bold interface face, read for as long as the code draws from it, and at no other time. The call gives 1 where
// it reads the face now, and 0 where the code read the face before or the system has none. A second call gives it back
// with the masks of its characters
int glyphs_head_bold_read(const GlyphsCfg *args);
void glyphs_head_bold_free(const GlyphsCfg *args);
// the math face, read the first time a caller asks for it and kept. The call looks for it once. The result is 1 where
// the code holds the face
int glyphs_math_read(const GlyphsCfg *args);
// the symbol face read, where the caller draws a run in it by its name. 1 where the system holds it
int glyphs_symbol_had(const GlyphsCfg *args);
// The bold, the italic or the bold italic interface face `face`, or a face of the pages. The call reads it the first
// time a caller asks for it, and keeps it. It looks for each once. The result is 1 where the code holds the face
int glyphs_styled_read(const GlyphsCfg *args);
// The face `face` let go, with the masks and the cells of every face. The next read of the face looks for its file
// again, and the code draws each glyph again when a caller asks for it
void glyphs_face_free(const GlyphsCfg *args);
// The `count` font programs of `programs` put as the chain of pen faces, in their order, for the locale `tag`. The pen
// is at `pen` percent of its width. A count of 0 takes the chain away. The masks and the cells go, and the code draws
// each again when a caller asks for it. The result is 1. It is 0 with no change where the count passes PEN_FACES,
// the pen is past its range or the tag passes its bound.
//
// The second call gives the kern in pixels at `size` in `face` between the characters `left` and `right`. That is the
// move of the right glyph toward the left one. It is 0 where one pen face does not draw both. The kern pairs come from
// the sheet of each program. The call bakes the sheets at `size` the first time it gets a pair at that size. The
// sheets go with the chain
int glyphs_pen_put(const GlyphsPenCfg *args);
int glyphs_pen_kern(const GlyphsPenCfg *args);
// the glyph of `character` in `face` at `size` pixels an em, drawn and kept. Where `face` does not hold the character
// and the symbol face does, the glyph comes from the symbol face. The code reads that face from the fonts of the system
// the first time a character needs it.
// The result is its mask, with no pixels where the character draws none, or EMBED_NULL where the code cannot draw it.
// Its advance in pixels goes into `advance`
const RasterMask *window_glyph(const GlyphsFaceLetterCfg *args);
// the cell of `character` in `face` at `size` pixels an em in `color`, made from the mask of the glyph and kept. The
// result holds its lanes, positioned for the blend over any ground. It has no pixels where the character draws none.
// It is EMBED_NULL where the code cannot draw the glyph or cannot take the lanes of the cell. Its advance in pixels
// goes into `advance`.
//
// The second call positions a cell on `raster`, with the pen at x on the baseline y, no further than `clip`. Each pixel
// of its box takes one blend, straight along
const GlyphCell *window_glyph_cell(const GlyphsFaceLetterCfg *args);
void window_glyph_cell_layout(const GlyphsRasterCfg *args);
// a face's ascent above the baseline and its descent below it, in pixels at `size`. Then the code face's cell, the
// advance of its glyphs at `size`
float glyphs_ascent(const GlyphsFaceCfg *args);
float glyphs_descent(const GlyphsFaceCfg *args);
// the baseline of text in `face` at `size` centered in a box `pixel_height` pixels high from `top`. It is the box's
// height less the face's, halved, then the ascent down, rounded
int glyphs_baseline(const GlyphsFaceCfg *args);
float glyphs_cell(const GlyphsFaceLetterCfg *args);
// `length` bytes of the UTF-8 `text` drawn in `face` at `size` from `x` on the baseline `y`. The ink is `color`, no
// further than `clip`, and the call gives the x after it. Then the width the text takes. Where `pitch` is more than
// 0, each glyph draws at `pitch` pixels an em, at its place to a quarter of a pixel. The pen then moves by its exact
// advance
float window_text_draw(const GlyphsFaceSizeCfg *args);
// The glyph of `character` in `face` at `size` pixels an em, put into the atlas of the compositor at the place `phase`
// across a pixel. The code moves its outline right by a quarter of a pixel for each place, and draws it as
// `window_glyph` draws it. The atlas gets its coverage without the lift. The atlas keys it by the requested face and
// the character, which keeps the printable ASCII in one range. The result is the entry, which the atlas finds where it
// holds the glyph already. It is COMPOSITOR_NO_GLYPH where the code cannot draw the glyph or the atlas has no room
embed_u32 glyph_bake(const GlyphsBakeCfg *args);
float window_text_width(const GlyphsFaceSizeCfg *args);
struct GlyphsFaceSizeCfg
{
    unsigned int face;
    unsigned int size;
    Color color;
    Raster *raster;
    int y;
    Rect clip;
    float x_f32;
    const char *text;
    unsigned long long length;
    float pitch;
};

// A glyph at an exact size. Where `pitch` is more than 0, the glyph draws at `pitch` pixels an em in place of `size`.
// It moves right by `phase` quarters of a pixel. The caches key it by its size in 64ths of a pixel and its phase, apart
// from the whole sizes
struct GlyphsFaceLetterCfg
{
    unsigned int face;
    unsigned int character;
    unsigned int size;
    float *advance;
    Color color;
    float pitch;
    unsigned int phase;
};

struct GlyphsBakeCfg
{
    Compositor *compositor;
    unsigned int face;
    unsigned int character;
    unsigned int size;
    unsigned int phase;
};

struct GlyphsRasterCfg
{
    Raster *raster;
    const GlyphCell *cell;
    int x;
    int y;
    Rect clip;
};

struct GlyphsFaceCfg
{
    unsigned int face;
    unsigned int size;
    int top;
    int pixel_height;
};

struct GlyphsCfg
{
    const GlyphsFaces *faces;
    VerbaLinea *err_msg;
    unsigned int face;
};

struct GlyphsPenCfg
{
    const FontProgram *const *programs;
    unsigned int count;
    const char *tag;
    unsigned int pen;
    unsigned int face;
    unsigned int size;
    unsigned int left;
    unsigned int right;
};

typedef struct
{
    int (*init)(const GlyphsCfg *args);
    int (*ready)(const GlyphsCfg *args);
    const Glyphs *(*cache_read)(const GlyphsCfg *args);
    void (*free)(const GlyphsCfg *args);
    int (*head_bold_read)(const GlyphsCfg *args);
    void (*head_bold_free)(const GlyphsCfg *args);
    int (*math_read)(const GlyphsCfg *args);
    int (*symbol_read)(const GlyphsCfg *args);
    int (*styled_read)(const GlyphsCfg *args);
    void (*face_free)(const GlyphsCfg *args);
} GlyphsNs;
EMBED_TABLE_LAYOUT(GlyphsNs, init, ready, cache_read, free, head_bold_read, head_bold_free, math_read, symbol_read,
                   styled_read, face_free);
EMBED_TABLE_STORAGE GlyphsNs window_glyphs EMBED_UNUSED = {
    .init = glyphs_init,
    .ready = glyphs_ready,
    .cache_read = glyphs_cache_read,
    .free = glyphs_free,
    .head_bold_read = glyphs_head_bold_read,
    .head_bold_free = glyphs_head_bold_free,
    .math_read = glyphs_math_read,
    .symbol_read = glyphs_symbol_had,
    .styled_read = glyphs_styled_read,
    .face_free = glyphs_face_free,
};

typedef struct
{
    int (*put)(const GlyphsPenCfg *args);
    int (*kern)(const GlyphsPenCfg *args);
} GlyphsPenNs;
EMBED_TABLE_LAYOUT(GlyphsPenNs, put, kern);
EMBED_TABLE_STORAGE GlyphsPenNs glyphs_pen EMBED_UNUSED = {
    .put = glyphs_pen_put,
    .kern = glyphs_pen_kern,
};

typedef struct
{
    unsigned int (*face_had)(const GlyphsFaceCfg *args);
    float (*ascent)(const GlyphsFaceCfg *args);
    float (*descent)(const GlyphsFaceCfg *args);
    int (*baseline)(const GlyphsFaceCfg *args);
} GlyphsFaceNs;
EMBED_TABLE_LAYOUT(GlyphsFaceNs, face_had, ascent, descent, baseline);
EMBED_TABLE_STORAGE GlyphsFaceNs glyphs_face EMBED_UNUSED = {
    .face_had = window_face_had,
    .ascent = glyphs_ascent,
    .descent = glyphs_descent,
    .baseline = glyphs_baseline,
};

typedef struct
{
    const RasterMask *(*glyph)(const GlyphsFaceLetterCfg *args);
    const GlyphCell *(*glyph_cell)(const GlyphsFaceLetterCfg *args);
    float (*cell)(const GlyphsFaceLetterCfg *args);
} GlyphsFaceLetterNs;
EMBED_TABLE_LAYOUT(GlyphsFaceLetterNs, glyph, glyph_cell, cell);
EMBED_TABLE_STORAGE GlyphsFaceLetterNs glyphs_face_character EMBED_UNUSED = {
    .glyph = window_glyph,
    .glyph_cell = window_glyph_cell,
    .cell = glyphs_cell,
};

typedef struct
{
    void (*glyph_cell_layout)(const GlyphsRasterCfg *args);
} GlyphsRasterNs;
EMBED_TABLE_LAYOUT(GlyphsRasterNs, glyph_cell_layout);
EMBED_TABLE_STORAGE GlyphsRasterNs glyphs_raster EMBED_UNUSED = {
    .glyph_cell_layout = window_glyph_cell_layout,
};

typedef struct
{
    float (*text_draw)(const GlyphsFaceSizeCfg *args);
    float (*text_width)(const GlyphsFaceSizeCfg *args);
} GlyphsFaceSizeNs;
EMBED_TABLE_LAYOUT(GlyphsFaceSizeNs, text_draw, text_width);
EMBED_TABLE_STORAGE GlyphsFaceSizeNs glyphs_face_size EMBED_UNUSED = {
    .text_draw = window_text_draw,
    .text_width = window_text_width,
};

typedef struct
{
    embed_u32 (*bake)(const GlyphsBakeCfg *args);
} GlyphsBakeNs;
EMBED_TABLE_LAYOUT(GlyphsBakeNs, bake);
EMBED_TABLE_STORAGE GlyphsBakeNs glyphs_atlas EMBED_UNUSED = {
    .bake = glyph_bake,
};

#endif
