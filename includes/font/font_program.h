// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_program.h: the font program of a written language, read and checked (font_program.c), and baked into a sheet of
// glyph cells (font_bake.c). The format document is font_format.md.
//
// The read counts the statements of each kind first. Then it takes one cell from the caller's owner at those counts,
// and fills fixed records with their text inline. A text past its bound, a number past its range and a broken rule
// each refuse the font with a reason and the line. No part of a refused font stays.
//
// The bake runs the program once for a size, a locale and a pen. It counts the glyphs and takes one cell for the sheet,
// then fills it. The sheet holds a fixed cell of coverage for each glyph, and a fixed record for each glyph sorted by
// its character. The kern pairs go after the records in the order of the read. The caller then gives back the
// program's cell, and the sheet stays
#ifndef FONT_PROGRAM_H
#define FONT_PROGRAM_H
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct FontProgramCfg FontProgramCfg;
typedef struct FontBakeCfg FontBakeCfg;
typedef struct FontSheetCfg FontSheetCfg;

// The bounds of a program. The bytes of a file, of a statement, of a name, of a locale tag and of a source. Then the
// words of a statement, the strokes of one glyph after its components, and the depth of components inside components.
// Last, the edges of the outline of one stroke
#define FONT_PROGRAM_BYTES (1ULL << 26u)
#define FONT_PROGRAM_STATEMENT 1024u
#define FONT_PROGRAM_NAME 32u
#define FONT_PROGRAM_TAG 16u
#define FONT_PROGRAM_SOURCE 128u
#define FONT_PROGRAM_WORDS 24u
#define FONT_PROGRAM_STROKES 64u
#define FONT_PROGRAM_DEPTH 8u
#define FONT_PROGRAM_EDGES 32u

// The bounds of an input. The bytes of the keys of a key statement with their end, and the characters that it gives.
// Then the bytes of the name of a dictionary file with its end
#define FONT_PROGRAM_KEYS 8u
#define FONT_PROGRAM_KEY_CODES 4u
#define FONT_PROGRAM_FILE 64u

// the bounds of the em in design units, and of the cell height of a bake in pixels
#define FONT_PROGRAM_EM_MIN 16
#define FONT_PROGRAM_EM_MAX 4096
#define FONT_PROGRAM_PIXELS_MIN 4u
#define FONT_PROGRAM_PIXELS_MAX 256u
// the pixels of one column of a cell `pixels_` high, half the height rounded up. A cell of width 1 is one column
#define FONT_PROGRAM_COLUMN(pixels_) (((pixels_) + 1u) / 2u)
// the bounds of the pen of a frame in percent of its width
#define FONT_PROGRAM_PEN_MIN 1u
#define FONT_PROGRAM_PEN_MAX 400u

// The kinds of stroke: a line, a quadratic curve, a cubic curve, and a dot. Then the tips of a stroke: a stop, a hook
// and a sweep
#define FONT_STROKE_LINE 0u
#define FONT_STROKE_QUAD 1u
#define FONT_STROKE_CUBIC 2u
#define FONT_STROKE_DOT 3u
#define FONT_TIP_STOP 0u
#define FONT_TIP_HOOK 1u
#define FONT_TIP_SWEEP 2u

// The 8 neighbors of a cell of the grid, clockwise from the cell above it, and the mark of no direction. A step, a
// join and the cell of a mark each name one of them. The bit of a neighbor in a mask of joins is 1 at its number
#define FONT_DIRECTION_N 0u
#define FONT_DIRECTION_NE 1u
#define FONT_DIRECTION_E 2u
#define FONT_DIRECTION_SE 3u
#define FONT_DIRECTION_S 4u
#define FONT_DIRECTION_SW 5u
#define FONT_DIRECTION_W 6u
#define FONT_DIRECTION_NW 7u
#define FONT_DIRECTIONS 8u
#define FONT_DIRECTION_NONE 8u

// the width of a category where no category in its chain gives one
#define FONT_WIDTH_NONE 0u

// The rule forms: the strokes of a component come last in the order of each glyph that uses it
#define FONT_RULE_LAST 0u

// The answers of a read and a bake. The first is a font read whole. The rest are the reasons of a refusal, each with
// the line where it is, 0 where it names no line
#define FONT_READ 0u
#define FONT_NO_CELL 1u
#define FONT_TOO_LARGE 2u
#define FONT_NOT_TEXT 3u
#define FONT_NO_HEAD 4u
#define FONT_UNKNOWN 5u
#define FONT_WORDS 6u
#define FONT_NUMBER 7u
#define FONT_RANGE 8u
#define FONT_TEXT_LONG 9u
#define FONT_TWICE 11u
#define FONT_NAME_UNKNOWN 12u
#define FONT_LATER 13u
#define FONT_DEEP 14u
#define FONT_STROKES_MANY 15u
#define FONT_ORDER 16u
#define FONT_LAYER_ONLY 17u
#define FONT_BLOCK 18u
#define FONT_BUDGET 19u
#define FONT_PIXELS 20u
#define FONT_EDGE_ALONE 21u

// One stroke: its kind, and its points in design units, from its start through its controls to its end. Then the pen's
// width at its start and at its end, and its tip. Last, its outline: its first edge in the program's edges, and the
// count of its edges. A stroke with no edges draws with its pen
typedef struct
{
    unsigned int kind;
    int x[4];
    int y[4];
    int width_from;
    int width_to;
    unsigned int tip;
    unsigned int edge_first;
    unsigned int edges;
} FontStroke;

// One edge of the outline of a stroke: its kind, a line, a quadratic curve or a cubic curve, and its points in design
// units
typedef struct
{
    unsigned int kind;
    int x[4];
    int y[4];
} FontEdge;

// A component in a glyph: the glyph that it places, and its place among the glyph's strokes. Then its move in design
// units, and its scale across and its scale down, each in percent
typedef struct
{
    unsigned int component;
    unsigned int at;
    int dx;
    int dy;
    int scale_x;
    int scale_y;
} FontUse;

// A glyph: its name and its character, 0 for none. Then its own strokes from `stroke_first`, its components from
// `use_first`, its strokes after its components, and the depth of its components. A form of a locale layer has the
// layer's place in `layer` and its base glyph in `base`. A glyph of the base has FONT_BASE in both. Last, its line
#define FONT_BASE 0xffffffffu
typedef struct
{
    char name[FONT_PROGRAM_NAME];
    unsigned int code;
    unsigned int stroke_first;
    unsigned int stroke_count;
    unsigned int use_first;
    unsigned int use_count;
    unsigned int strokes;
    unsigned int depth;
    unsigned int layer;
    unsigned int base;
    unsigned int line;
} FontGlyph;

// An order array of a glyph: the glyph, and the layer, FONT_BASE for the base. Then the pieces as stroke numbers from
// 1, each with 1 in `joined` where it joins the piece before it into one stroke. Last, where the order comes from
typedef struct
{
    unsigned int glyph;
    unsigned int layer;
    unsigned int count;
    unsigned char piece[FONT_PROGRAM_STROKES];
    unsigned char joined[FONT_PROGRAM_STROKES];
    char source[FONT_PROGRAM_SOURCE];
} FontOrder;

// a range of characters and the place of their category
typedef struct
{
    unsigned int first;
    unsigned int last;
    unsigned int category;
} FontRange;

// A category of characters: its name, a dot chain such as `mark.above`. Then its facts: its width in cells and the
// step of the cursor after it. Then the mask of the neighbors that it joins, and the neighbor that a mark draws onto. A
// fact that the category leaves out comes from the category of the chain before its last dot, then the one before
// that. Last, its line
typedef struct
{
    char name[FONT_PROGRAM_NAME];
    unsigned int width;
    unsigned int step;
    unsigned int joins;
    unsigned int onto;
    unsigned int line;
} FontCategory;

// the space between two neighbor characters, in design units
typedef struct
{
    unsigned int left;
    unsigned int right;
    int units;
} FontKern;

// a letter that joins and its four forms: alone, at a word's end, at its start and in its middle, 0 for none
typedef struct
{
    unsigned int code;
    unsigned int form[4];
} FontForms;

// A locale layer: its BCP 47 tag, and the step of its cursor from cell to cell and from line to line. Then where its
// entries come from. A layer that gives no step has FONT_DIRECTION_NONE in both
typedef struct
{
    char tag[FONT_PROGRAM_TAG];
    unsigned int step;
    unsigned int line;
    char source[FONT_PROGRAM_SOURCE];
} FontLayer;

// a rule: its form and the component that it names
typedef struct
{
    unsigned int form;
    unsigned int component;
} FontRule;

// An input of the font: its name, its BCP 47 tag, empty for none, and where it comes from. Then the name of its
// dictionary file, empty for none, and 1 in `hangul` where its signs compose into Hangul syllables. Last, its keys
// from `key_first` in the program's keys, and its pairs from `pair_first` in the program's pairs
typedef struct
{
    char name[FONT_PROGRAM_NAME];
    char tag[FONT_PROGRAM_TAG];
    char source[FONT_PROGRAM_SOURCE];
    char dictionary[FONT_PROGRAM_FILE];
    int hangul;
    unsigned int key_first;
    unsigned int keys;
    unsigned int pair_first;
    unsigned int pairs;
} FontInput;

// A key statement of an input: the place of its input, the keys typed with their end, and the characters that they
// give, `codes` of them. The keys of one input go in the order of their bytes
typedef struct
{
    unsigned int input;
    char keys[FONT_PROGRAM_KEYS];
    unsigned int code[FONT_PROGRAM_KEY_CODES];
    unsigned int codes;
} FontKey;

// two signs of an input that join into one, as two Hangul vowels join into a third
typedef struct
{
    unsigned int input;
    unsigned int first;
    unsigned int second;
    unsigned int joined;
} FontPair;

// a glyph of the base found by its name, and one found by its character, each a key and the glyph's place
typedef struct
{
    char name[FONT_PROGRAM_NAME];
    unsigned int glyph;
} FontNameKey;
typedef struct
{
    unsigned int code;
    unsigned int glyph;
} FontCodeKey;

// The program as the read gives it. The head: the font's name, its em, its baseline and its pen. Then the step of its
// cursor from cell to cell and from line to line, and whether Hangul jamo compose. Then each table with its count, all
// in one cell of the temporary tier. The glyphs of the base go by name and by character in two tables, and the
// categories by name in a third, each sorted once. Last, the cell and its owner
typedef struct
{
    char name[FONT_PROGRAM_NAME];
    int em;
    int baseline;
    int pen;
    unsigned int step;
    unsigned int line;
    int hangul;
    FontCategory *category;
    unsigned int categories;
    FontNameKey *by_category;
    FontGlyph *glyph;
    unsigned int glyphs;
    FontStroke *stroke;
    unsigned int strokes;
    FontEdge *edge;
    unsigned int edges;
    FontUse *use;
    unsigned int uses;
    FontOrder *order;
    unsigned int orders;
    FontRange *range;
    unsigned int ranges;
    FontKern *kern;
    unsigned int kerns;
    FontForms *forms;
    unsigned int forms_count;
    FontLayer *layer;
    unsigned int layers;
    FontRule *rule;
    unsigned int rules;
    FontInput *input;
    unsigned int inputs;
    FontKey *key;
    unsigned int keys;
    FontPair *pair;
    unsigned int pairs;
    FontNameKey *by_name;
    unsigned int named;
    FontCodeKey *by_code;
    unsigned int coded;
    void *cell;
    const CellOwner *owner;
} FontProgram;

// The `size` bytes of a font program at `text` read into `program_out`, its cell taken from `owner`. The byte past the
// last is 0. The answer is FONT_READ, or the reason of the refusal, with its line in `line_out`. A refusal takes no
// cell. The caller gives the program back with font_program_release after its bakes. A `kept` program takes its cell
// on the persistent tier, for a caller that reads it for as long as the process runs
unsigned int font_program_read(const FontProgramCfg *args);
void font_program_release(const FontProgramCfg *args);
// the place of the glyph of the base whose character is `code`, FONT_BASE where none has it
unsigned int font_program_coded(const FontProgram *program, unsigned int code);
// the category whose range holds the character `code`, NULL where no range holds it
const FontCategory *font_program_category(const FontProgram *program, unsigned int code);

struct FontProgramCfg
{
    const char *text;
    unsigned long long size;
    const CellOwner *owner;
    FontProgram *program_out;
    FontProgram *program;
    unsigned int *line_out;
    int kept;
};

// The record of a glyph of a sheet: its character, and the facts of its category. Those are its width in cells and the
// step after it. Then the mask of the neighbors that it joins, and the neighbor whose cell it draws onto. Last, its
// order array as the locale gives it
typedef struct
{
    unsigned int code;
    unsigned int width;
    unsigned int step;
    unsigned int joins;
    unsigned int onto;
    unsigned int pieces;
    unsigned char piece[FONT_PROGRAM_STROKES];
    unsigned char joined[FONT_PROGRAM_STROKES];
} FontSheetGlyph;

// The cell's height and the width of one column in pixels come first in a sheet. The step of the cursor from cell to
// cell and from line to line follows. Then come the font's baseline in pixels and the counts of the glyphs and the kern
// pairs.
//
// A movable cell of the caller's owner holds the glyph records in the order of their characters. The kern pairs follow
// in the order of their two characters. The sheet holds no coverage. The window's glyph cache keeps the masks that a
// frame draws
typedef struct
{
    unsigned int height;
    unsigned int column;
    unsigned int step;
    unsigned int line;
    unsigned int baseline;
    unsigned int glyphs;
    unsigned int kerns;
    unsigned long long kern_at;
    const CarcerMovableEntry *cell;
    const CellOwner *owner;
} FontSheet;

// The program baked at `pixels` a cell's height, for the locale `tag`, empty for the base, into its records and its
// kern pairs. The sheet goes in `sheet_out`, its cell taken from `owner`. A sheet whose bytes pass `budget` is a
// refusal before the bake takes a cell. The answer is FONT_READ, or the reason of the refusal
unsigned int font_bake(const FontBakeCfg *args);
// the bytes a bake of `program` at `pixels` takes, known before it
unsigned long long font_bake_bytes(const FontBakeCfg *args);
// One frame of the glyph of `code` for the locale `tag`, as its order array teaches it, with the pen at `pen` percent
// of its width. The strokes before the stroke `stroke` of the order are whole, that stroke goes `share` thousandths of
// its length, and the frame draws no stroke after it. Pieces that the order joins go as one stroke. A frame with
// `stroke` past the last stroke draws the whole glyph.
//
// The cell goes into `cover_out`, a byte a pixel, `pixels` rows of the glyph's width in columns. The glyph's record
// goes into `glyph_out`. The draw works in `room`, `room_bytes` of it, and the second call gives the bytes it needs.
// The answer is FONT_READ, or FONT_NAME_UNKNOWN where no glyph has the character. Else it is the reason of the refusal
unsigned int font_bake_frame(const FontBakeCfg *args);
unsigned long long font_bake_frame_bytes(const FontBakeCfg *args);
struct FontBakeCfg
{
    const FontProgram *program;
    unsigned int pixels;
    const char *tag;
    unsigned int pen;
    unsigned long long budget;
    const CellOwner *owner;
    FontSheet *sheet_out;
    unsigned int code;
    unsigned int stroke;
    unsigned int share;
    FontSheetGlyph *glyph_out;
    unsigned char *cover_out;
    unsigned char *room;
    unsigned long long room_bytes;
};

// The record of `code` read from the sheet into `glyph`: 1, or 0 where the sheet has none. Then the kern between two
// characters in pixels, 0 where the pair has none. Then the sheet's cell given back. Last, the move of one step to
// the neighbor `direction` into `across_out` and `down_out`, each -1, 0 or 1 in cells, with y down.
// FONT_DIRECTION_NONE moves 0 and 0, and the answer is 0 there
int font_sheet_glyph(const FontSheetCfg *args);
int font_sheet_kern(const FontSheetCfg *args);
void font_sheet_release(const FontSheetCfg *args);
int font_sheet_move(const FontSheetCfg *args);
struct FontSheetCfg
{
    const FontSheet *sheet;
    unsigned int code;
    unsigned int right;
    FontSheetGlyph *glyph;
    FontSheet *sheet_out;
    unsigned int direction;
    int *across_out;
    int *down_out;
};

typedef struct
{
    unsigned int (*read)(const FontProgramCfg *args);
    void (*release)(const FontProgramCfg *args);
} FontProgramNs;
EMBED_TABLE_LAYOUT(FontProgramNs, read, release);
EMBED_TABLE_STORAGE FontProgramNs font_program EMBED_UNUSED = {
    .read = font_program_read,
    .release = font_program_release,
};

typedef struct
{
    unsigned int (*bake)(const FontBakeCfg *args);
    unsigned long long (*bytes)(const FontBakeCfg *args);
    unsigned int (*frame)(const FontBakeCfg *args);
    unsigned long long (*frame_bytes)(const FontBakeCfg *args);
} FontBakeNs;
EMBED_TABLE_LAYOUT(FontBakeNs, bake, bytes, frame, frame_bytes);
EMBED_TABLE_STORAGE FontBakeNs font_bake_table EMBED_UNUSED = {
    .bake = font_bake,
    .bytes = font_bake_bytes,
    .frame = font_bake_frame,
    .frame_bytes = font_bake_frame_bytes,
};

typedef struct
{
    int (*glyph)(const FontSheetCfg *args);
    int (*kern)(const FontSheetCfg *args);
    void (*release)(const FontSheetCfg *args);
    int (*move)(const FontSheetCfg *args);
} FontSheetNs;
EMBED_TABLE_LAYOUT(FontSheetNs, glyph, kern, release, move);
EMBED_TABLE_STORAGE FontSheetNs font_sheet EMBED_UNUSED = {
    .glyph = font_sheet_glyph,
    .kern = font_sheet_kern,
    .release = font_sheet_release,
    .move = font_sheet_move,
};

#endif
