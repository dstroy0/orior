// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// glyphs.h: the text of the window. Its faces come through the tree's own TrueType reader from the files of the
// caller's system. They are the code face in its four styles, the sans of the interface and the reading serif. A glyph
// draws once at a pixel size, and a cache of coverage masks keeps it by face, glyph and size. Also the width of a text
// and its draw on a raster. Also the cell of the code face, the advance of its glyphs (glyphs.c)
#ifndef GUI_GLYPHS_H
#define GUI_GLYPHS_H
#include "../compositor/compositor.h"
#include "../font/font.h"
#include "../font/font_program.h"
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

typedef struct GuiGlyphsFaceSizeCfg GuiGlyphsFaceSizeCfg;
typedef struct GuiGlyphsFaceLetterCfg GuiGlyphsFaceLetterCfg;
typedef struct GuiGlyphsRasterCfg GuiGlyphsRasterCfg;
typedef struct GuiGlyphsFaceCfg GuiGlyphsFaceCfg;
typedef struct GuiGlyphsCfg GuiGlyphsCfg;
typedef struct GuiGlyphsBakeCfg GuiGlyphsBakeCfg;
typedef struct GuiGlyphsPenCfg GuiGlyphsPenCfg;

// the faces. They are the code face regular, bold, italic and bold italic, and the interface face. Then come the
// reading face, the bold interface face and the face of the large name. Then the symbol face, which draws a
// character that its own face does not hold. Then the math face of the tree, which the LaTeX preview draws in. Then
// the italic and the bold italic interface faces. The last are the faces of the preview's pages: its serif, its sans
// and its monospace, each regular, bold, italic and bold italic
#define GUI_FACE_CODE 0u
#define GUI_FACE_CODE_BOLD 1u
#define GUI_FACE_CODE_ITALIC 2u
#define GUI_FACE_CODE_BOLD_ITALIC 3u
#define GUI_FACE_HEAD 4u
#define GUI_FACE_TEXT 5u
#define GUI_FACE_HEAD_BOLD 6u
#define GUI_FACE_SYMBOL 7u
#define GUI_FACE_MATH 8u
#define GUI_FACE_HEAD_ITALIC 9u
#define GUI_FACE_HEAD_BOLD_ITALIC 10u
#define GUI_FACE_SERIF 11u
#define GUI_FACE_SERIF_BOLD 12u
#define GUI_FACE_SERIF_ITALIC 13u
#define GUI_FACE_SERIF_BOLD_ITALIC 14u
#define GUI_FACE_PAGE_SANS 15u
#define GUI_FACE_PAGE_CODE 19u
#define GUI_FACES 23u
// The faces of font programs come after the faces of the system's files. They are a chain of at most GUI_PEN_FACES
// programs. The face of each is GUI_FACE_PEN on from its place in the chain. The pen face asked for draws a character
// from the first program that holds it. The code face draws it where no program holds it, or the chain is empty. The
// chain also draws a character that no face of the system holds
#define GUI_FACE_PEN GUI_FACES
#define GUI_PEN_FACES 8u
// the drawn glyphs that the cache keeps at once. Past three quarters of them, the cache lets each go and draws it again
// when a caller asks for it
#define GUI_GLYPH_CACHE_ENTRIES 4096u
// the stem dark: how far the code pushes out the side of a stroke, in pixels. It is max at the small sizes and least at
// the large sizes. The gamma lifts the coverage when the code positions a glyph for the blend
#define GUI_DARKEN_MAX 0.2f
#define GUI_DARKEN_MIN 0.06f
#define GUI_DARKEN_SMALL 12u
#define GUI_DARKEN_LARGE 32u
#define GUI_TEXT_GAMMA 1.4f

// A cache entry. It holds whether it is in use, and its key: the face, the glyph and the pixel size. It holds the
// advance of the glyph in pixels. It holds the coverage mask in a cell of its own, NULL where the glyph has no pixels
typedef struct
{
    int used;
    unsigned int face;
    unsigned int glyph;
    unsigned int size;
    float advance;
    GuiMask mask_bits;
} GuiCachedGlyph;

// the glyph cells that the cache keeps at once, a glyph in one color each. Past three quarters of them, the cache lets
// each go and makes it again when a caller asks for it
#define GUI_CELL_CACHE_ENTRIES 4096u

// A glyph cell. It holds whether it is in use, and its key: the face, the character, the pixel size and the color.
// It holds the advance of the glyph in pixels. It holds its box: the size, and the top left from the pen on the
// baseline.
//
// It holds its lanes. Each pixel of the box has the red, blue and green lanes of the ink. Each lane is by the share of
// the color of the pixel, with half of 255 in. The rest of 255 is the part of the ground that
// stays. Each is a word, row after row. The three are in one cell of the cellblock, NULL where the glyph has no
// pixels
typedef struct
{
    int used;
    unsigned int face;
    unsigned int character;
    unsigned int size;
    GuiColor color;
    float advance;
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    unsigned int *red_blue;
    unsigned int *green;
    unsigned int *rest;
} GuiGlyphCell;

// the printable ASCII characters a table holds, from the space on, and the tables saved at once, one a face, size and
// color
#define GUI_ASCII_FIRST 32u
#define GUI_ASCII_COUNT 95u
#define GUI_ASCII_TABLES 32u

// An ASCII table. It holds whether it is in use and its key. For each printable character it holds the glyph cell and
// the advance. The cell is NULL until a caller first asks for the character in the key. A character of the table is
// one index, and the code positions its cell straight from there
typedef struct
{
    int used;
    unsigned int face;
    unsigned int size;
    GuiColor color;
    const GuiGlyphCell *cell[GUI_ASCII_COUNT];
    float advance[GUI_ASCII_COUNT];
} GuiAsciiTable;

// A place of the order of a cache. It holds the key of an entry or a cell, with the face first and 0 for a part that
// the key does not have. Then the place of the entry or the cell
typedef struct
{
    unsigned int key[4];
    unsigned int place;
} GuiGlyphPlace;

// the places of the run of the newest keys of a cache, and no place
#define GUI_GLYPH_RUN 256u
#define GUI_GLYPH_NONE 0xffffffffu

// The keys of a cache: a sorted order of them, `ordered` of them, and a run of the newest, `run_count` of them. Then
// the room that the sort of a full run writes. Each is in the tables part of the block
typedef struct
{
    GuiGlyphPlace *order;
    unsigned int ordered;
    GuiGlyphPlace *run;
    unsigned int run_count;
    GuiGlyphPlace *room;
} GuiGlyphOrder;

// The faces as the caller's system holds them: face `face`'s file measured. The call gives 1 with its bytes into
// `size`, or 0 where the system has no such face. And that file's `size` bytes read whole into `at`, 1 or 0
typedef struct
{
    int (*size)(unsigned int face, unsigned long long *size);
    int (*read)(unsigned int face, unsigned char *at, unsigned long long size);
} GuiGlyphsFaces;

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
    const GuiGlyphsFaces *faces;
    Font face[GUI_FACES];
    int has[GUI_FACES];
    const unsigned char *data[GUI_FACES];
    unsigned long long data_size[GUI_FACES];
    const FontProgram *pen[GUI_PEN_FACES];
    FontSheet pen_sheet[GUI_PEN_FACES];
    unsigned int pen_sheet_size;
    unsigned int pens;
    char pen_tag[FONT_PROGRAM_TAG];
    unsigned int pen_width;
    int symbol_looked;
    int math_looked;
    int styled_looked[GUI_FACES];
    FontContours *contours;
    GuiCachedGlyph *entry;
    unsigned int cached;
    GuiGlyphOrder entry_order;
    GuiGlyphCell *cell;
    unsigned int celled;
    GuiGlyphOrder cell_order;
    GuiAsciiTable ascii[GUI_ASCII_TABLES];
    unsigned int ascii_last;
    unsigned int ascii_next;
    unsigned long long cells_used;
    unsigned long long masks_used;
} GuiGlyphs;

// the faces, read through `faces`, the code face first: 1, or 0 with the reason. The window cannot work without the
// code face. A second call gives back each of their cells
int gui_glyphs_init(const GuiGlyphsCfg *args);
void gui_glyphs_free(const GuiGlyphsCfg *args);
// The face that draws `face`. That is `face` itself where the read of it succeeded. A bold italic interface face that
// the code does not hold draws in the bold one where the code holds it. A bold or an italic interface face that the
// code does not hold draws in the interface face. Else the code face draws it
unsigned int gui_face_had(const GuiGlyphsFaceCfg *args);
// the bold interface face, read for as long as the code draws from it, and at no other time. The call gives 1 where
// it reads the face now, and 0 where the code read the face before or the system has none. A second call gives it back
// with the masks of its characters
int gui_glyphs_head_bold_read(const GuiGlyphsCfg *args);
void gui_glyphs_head_bold_free(const GuiGlyphsCfg *args);
// the math face, read the first time a caller asks for it and kept. The call looks for it once. The result is 1 where
// the code holds the face
int gui_glyphs_math_read(const GuiGlyphsCfg *args);
// The bold, the italic or the bold italic interface face `face`, or a face of the pages. The call reads it the first
// time a caller asks for it, and keeps it. It looks for each once. The result is 1 where the code holds the face
int gui_glyphs_styled_read(const GuiGlyphsCfg *args);
// The face `face` let go, with the masks and the cells of every face. The next read of the face looks for its file
// again, and the code draws each glyph again when a caller asks for it
void gui_glyphs_face_free(const GuiGlyphsCfg *args);
// The `count` font programs of `programs` put as the chain of pen faces, in their order, for the locale `tag`. The pen
// is at `pen` percent of its width. A count of 0 takes the chain away. The masks and the cells go, and the code draws
// each again when a caller asks for it. The result is 1. It is 0 with no change where the count passes GUI_PEN_FACES,
// the pen is past its range or the tag passes its bound.
//
// The second call gives the kern in pixels at `size` in `face` between the characters `left` and `right`. That is the
// move of the right glyph toward the left one. It is 0 where one pen face does not draw both. The kern pairs come from
// the sheet of each program. The call bakes the sheets at `size` the first time it gets a pair at that size. The
// sheets go with the chain
int gui_glyphs_pen_put(const GuiGlyphsPenCfg *args);
int gui_glyphs_pen_kern(const GuiGlyphsPenCfg *args);
// the glyph of `character` in `face` at `size` pixels an em, drawn and kept. Where `face` does not hold the character
// and the symbol face does, the glyph comes from the symbol face. The code reads that face from the fonts of the system
// the first time a character needs it.
// The result is its mask, with no pixels where the character draws none, or NULL where the code cannot draw it. Its
// advance in pixels goes into `advance`
const GuiMask *gui_glyph(const GuiGlyphsFaceLetterCfg *args);
// the cell of `character` in `face` at `size` pixels an em in `color`, made from the mask of the glyph and kept. The
// result holds its lanes, positioned for the blend over any ground. It has no pixels where the character draws none.
// It is NULL where the code cannot draw the glyph or cannot take the lanes of the cell. Its advance in pixels goes into
// `advance`.
//
// The second call positions a cell on `raster`, with the pen at x on the baseline y, no further than `clip`. Each pixel
// of its box takes one blend, straight along
const GuiGlyphCell *gui_glyph_cell(const GuiGlyphsFaceLetterCfg *args);
void gui_glyph_cell_layout(const GuiGlyphsRasterCfg *args);
// a face's ascent above the baseline and its descent below it, in pixels at `size`. Then the code face's cell, the
// advance of its glyphs at `size`
float gui_glyphs_ascent(const GuiGlyphsFaceCfg *args);
float gui_glyphs_descent(const GuiGlyphsFaceCfg *args);
// the baseline of text in `face` at `size` centered in a box `pixel_height` pixels high from `top`. It is the box's
// height less the face's, halved, then the ascent down, rounded
int gui_glyphs_baseline(const GuiGlyphsFaceCfg *args);
float gui_glyphs_cell(const GuiGlyphsFaceLetterCfg *args);
// `length` bytes of the UTF-8 `text` drawn in `face` at `size` from `x` on the baseline `y`. The ink is `color`, no
// further than `clip`, and the call gives the x after it. Then the width the text takes. Where `pitch` is more than
// 0, each glyph draws at `pitch` pixels an em, at its place to a quarter of a pixel. The pen then moves by its exact
// advance
float gui_text_draw(const GuiGlyphsFaceSizeCfg *args);
// The glyph of `character` in `face` at `size` pixels an em, put into the atlas of the compositor at the place `phase`
// across a pixel. The code moves its outline right by a quarter of a pixel for each place, and draws it as `gui_glyph`
// draws it.
// The atlas gets its coverage without the lift. The atlas keys it by the requested face and the character, which keeps
// the printable ASCII in one range. The result is the entry, which the atlas finds where it holds the glyph already.
// It is GUI_COMPOSITOR_NO_GLYPH where the code cannot draw the glyph or the atlas has no room
embed_u32 gui_glyph_bake(const GuiGlyphsBakeCfg *args);
float gui_text_width(const GuiGlyphsFaceSizeCfg *args);
struct GuiGlyphsFaceSizeCfg
{
    GuiGlyphs *glyphs;
    unsigned int face;
    unsigned int size;
    GuiColor color;
    GuiRaster *raster;
    int y;
    GuiRect clip;
    float x_f32;
    const char *text;
    unsigned long long length;
    float pitch;
};

// A glyph at an exact size. Where `pitch` is more than 0, the glyph draws at `pitch` pixels an em in place of `size`.
// It moves right by `phase` quarters of a pixel. The caches key it by its size in 64ths of a pixel and its phase, apart
// from the whole sizes
struct GuiGlyphsFaceLetterCfg
{
    GuiGlyphs *glyphs;
    unsigned int face;
    unsigned int character;
    unsigned int size;
    float *advance;
    GuiColor color;
    float pitch;
    unsigned int phase;
};

struct GuiGlyphsBakeCfg
{
    GuiGlyphs *glyphs;
    GuiCompositor *compositor;
    unsigned int face;
    unsigned int character;
    unsigned int size;
    unsigned int phase;
};

struct GuiGlyphsRasterCfg
{
    GuiRaster *raster;
    const GuiGlyphCell *cell;
    int x;
    int y;
    GuiRect clip;
};

struct GuiGlyphsFaceCfg
{
    const GuiGlyphs *glyphs_read;
    unsigned int face;
    unsigned int size;
    int top;
    int pixel_height;
};

struct GuiGlyphsCfg
{
    GuiGlyphs *glyphs;
    const GuiGlyphsFaces *faces;
    VerbaLinea *err_msg;
    unsigned int face;
};

struct GuiGlyphsPenCfg
{
    GuiGlyphs *glyphs;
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
    int (*init)(const GuiGlyphsCfg *args);
    void (*free)(const GuiGlyphsCfg *args);
    int (*head_bold_read)(const GuiGlyphsCfg *args);
    void (*head_bold_free)(const GuiGlyphsCfg *args);
    int (*math_read)(const GuiGlyphsCfg *args);
    int (*styled_read)(const GuiGlyphsCfg *args);
    void (*face_free)(const GuiGlyphsCfg *args);
} GuiGlyphsNs;
EMBED_TABLE_LAYOUT(GuiGlyphsNs, init, free, head_bold_read, head_bold_free, math_read, styled_read, face_free);
EMBED_TABLE_STORAGE GuiGlyphsNs gui_glyphs EMBED_UNUSED = {
    .init = gui_glyphs_init,
    .free = gui_glyphs_free,
    .head_bold_read = gui_glyphs_head_bold_read,
    .head_bold_free = gui_glyphs_head_bold_free,
    .math_read = gui_glyphs_math_read,
    .styled_read = gui_glyphs_styled_read,
    .face_free = gui_glyphs_face_free,
};

typedef struct
{
    int (*put)(const GuiGlyphsPenCfg *args);
    int (*kern)(const GuiGlyphsPenCfg *args);
} GuiGlyphsPenNs;
EMBED_TABLE_LAYOUT(GuiGlyphsPenNs, put, kern);
EMBED_TABLE_STORAGE GuiGlyphsPenNs gui_glyphs_pen EMBED_UNUSED = {
    .put = gui_glyphs_pen_put,
    .kern = gui_glyphs_pen_kern,
};

typedef struct
{
    unsigned int (*face_had)(const GuiGlyphsFaceCfg *args);
    float (*ascent)(const GuiGlyphsFaceCfg *args);
    float (*descent)(const GuiGlyphsFaceCfg *args);
    int (*baseline)(const GuiGlyphsFaceCfg *args);
} GuiGlyphsFaceNs;
EMBED_TABLE_LAYOUT(GuiGlyphsFaceNs, face_had, ascent, descent, baseline);
EMBED_TABLE_STORAGE GuiGlyphsFaceNs gui_glyphs_face EMBED_UNUSED = {
    .face_had = gui_face_had,
    .ascent = gui_glyphs_ascent,
    .descent = gui_glyphs_descent,
    .baseline = gui_glyphs_baseline,
};

typedef struct
{
    const GuiMask *(*glyph)(const GuiGlyphsFaceLetterCfg *args);
    const GuiGlyphCell *(*glyph_cell)(const GuiGlyphsFaceLetterCfg *args);
    float (*cell)(const GuiGlyphsFaceLetterCfg *args);
} GuiGlyphsFaceLetterNs;
EMBED_TABLE_LAYOUT(GuiGlyphsFaceLetterNs, glyph, glyph_cell, cell);
EMBED_TABLE_STORAGE GuiGlyphsFaceLetterNs gui_glyphs_face_character EMBED_UNUSED = {
    .glyph = gui_glyph,
    .glyph_cell = gui_glyph_cell,
    .cell = gui_glyphs_cell,
};

typedef struct
{
    void (*glyph_cell_layout)(const GuiGlyphsRasterCfg *args);
} GuiGlyphsRasterNs;
EMBED_TABLE_LAYOUT(GuiGlyphsRasterNs, glyph_cell_layout);
EMBED_TABLE_STORAGE GuiGlyphsRasterNs gui_glyphs_raster EMBED_UNUSED = {
    .glyph_cell_layout = gui_glyph_cell_layout,
};

typedef struct
{
    float (*text_draw)(const GuiGlyphsFaceSizeCfg *args);
    float (*text_width)(const GuiGlyphsFaceSizeCfg *args);
} GuiGlyphsFaceSizeNs;
EMBED_TABLE_LAYOUT(GuiGlyphsFaceSizeNs, text_draw, text_width);
EMBED_TABLE_STORAGE GuiGlyphsFaceSizeNs gui_glyphs_face_size EMBED_UNUSED = {
    .text_draw = gui_text_draw,
    .text_width = gui_text_width,
};

typedef struct
{
    embed_u32 (*bake)(const GuiGlyphsBakeCfg *args);
} GuiGlyphsBakeNs;
EMBED_TABLE_LAYOUT(GuiGlyphsBakeNs, bake);
EMBED_TABLE_STORAGE GuiGlyphsBakeNs gui_glyphs_atlas EMBED_UNUSED = {
    .bake = gui_glyph_bake,
};

#endif
