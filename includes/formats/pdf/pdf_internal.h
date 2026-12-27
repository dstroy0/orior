// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_internal.h: the parts of the PDF reader. A value of the file is a range of its text, and no part builds a tree.
//
// The values are in pdf_values.c, the objects and the pages in pdf_places.c, and the streams in pdf_filters.c and
// pdf_fax.c. The paths are in pdf_scan.c, and the colors and the functions in pdf_colors.c. A compact font is in
// pdf_cff.c, and a font of Type 1 in pdf_type1.c. The names of the glyphs are in pdf_names.c, and the glyph of each
// code in pdf_fonts.c. The images are in pdf_images.c, the shadings in pdf_patterns.c and pdf_mesh.c, and the content
// of a page in pdf_page.c. The paint of its paths is in pdf_paint.c, and the copy of a page for another PDF in
// pdf_form.c.
//
// One document lives for one call. Its cells stand in the order of their takes, and go back from the last to the first
#ifndef PDF_INTERNAL_H
#define PDF_INTERNAL_H
#include "pdf.h"

#include "../../graphics/font/font.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// ---- the values ----

// A value of the file: the text that holds it, and its range there. `bytes` is EMBED_NULL for no value
typedef struct
{
    const unsigned char *bytes;
    unsigned long long at;
    unsigned long long end;
} PdfValue;

// The kinds of a token. A word is an operator, or true, false and null
#define PDF_TOKEN_END 0u
#define PDF_TOKEN_NUMBER 1u
#define PDF_TOKEN_NAME 2u
#define PDF_TOKEN_STRING 3u
#define PDF_TOKEN_HEX 4u
#define PDF_TOKEN_ARRAY 5u
#define PDF_TOKEN_ARRAY_END 6u
#define PDF_TOKEN_DICTIONARY 7u
#define PDF_TOKEN_DICTIONARY_END 8u
#define PDF_TOKEN_WORD 9u
#define PDF_TOKEN_REFERENCE 10u

// The token at the start of `cursor`, whose range goes into `token`. The cursor goes past it. A reference takes its
// three words where `references` is 1, as the text of an object has them and a content does not
unsigned int pdf_token(PdfValue *cursor, int references, PdfValue *token);
// The next value of `cursor` into `value`, a whole array or dictionary among them. The cursor goes past it. The result
// is the kind of its first token
unsigned int pdf_value_next(PdfValue *cursor, int references, PdfValue *value);
// the kind of the first token of `value`
unsigned int pdf_kind(PdfValue value);
// whether `value` is the name `name`, and whether it is the word `word`
int pdf_named(PdfValue value, const char *name);
int pdf_worded(PdfValue value, const char *word);
// the number of `value`, or `otherwise` where it is none
float pdf_number(PdfValue value, float otherwise);
long long pdf_whole(PdfValue value, long long otherwise);
// The bytes of a string or of a hex string into `out`, at most `capacity`. The result is their count
unsigned long long pdf_string(PdfValue value, unsigned char *out, unsigned long long capacity);
// The first place from `at` to before `size` of `bytes` where the bytes of `text` stand. The result is `size` where
// they stand nowhere
unsigned long long pdf_found(const unsigned char *bytes, unsigned long long at, unsigned long long size,
                             const char *text);

// ---- the document ----

// the cells of one document at most
#define PDF_CELLS 8192u
// the deepest chain of references, of pages and of forms
#define PDF_DEPTH 24u

// Where the object of one number is. It is free, at `offset` of the file, or the entry `entry` of the object stream
// `stream`. An object stream that the document read keeps its text here, at its size
#define PDF_PLACE_FREE 0u
#define PDF_PLACE_FILE 1u
#define PDF_PLACE_PACKED 2u
typedef struct
{
    unsigned long long offset;
    const unsigned char *packed;
    unsigned long long packed_size;
    unsigned int stream;
    unsigned int entry;
    unsigned int kind;
} PdfPlace;

// One document. It holds the bytes of its file, its objects' places and its trailer. Then its cells and their count,
// and how many of them stay to its end. `short_of_cells` is 1 where a take did not meet its cell. `face` is that of
// its call
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    const CellOwner *owner;
    PdfPlace *place;
    unsigned int places;
    PdfValue trailer;
    void **cell;
    unsigned int cells;
    unsigned int kept;
    int short_of_cells;
    unsigned int resolving;
    const unsigned char *(*face)(unsigned int style, unsigned long long *size);
} PdfDocument;

// A cell of `bytes` bytes that the document gives back. EMBED_NULL where the pool cannot meet it
void *pdf_taken(PdfDocument *document, unsigned long long bytes);
// The cells taken since the document had `cells` of them given back, but those that stay
void pdf_let(PdfDocument *document, unsigned int cells);
// each cell taken so far stays to the end of the document
void pdf_stays(PdfDocument *document);

// The file `bytes` opened: its cross references, else a scan of its objects. The answer is PDF_READ, or why not
unsigned int pdf_opened(PdfDocument *document, const PdfCfg *args);
void pdf_closed(PdfDocument *document);
// the object `number`, no value where the document has none
PdfValue pdf_object(PdfDocument *document, unsigned int number);
// `value` where it is no reference, else the object that it names
PdfValue pdf_resolved(PdfDocument *document, PdfValue value);
// The value of the key `key` in the dictionary `dictionary`, resolved, or as it stands. No value where it has none
PdfValue pdf_key(PdfDocument *document, PdfValue dictionary, const char *key);
PdfValue pdf_key_raw(PdfDocument *document, PdfValue dictionary, const char *key);
// The next key of the dictionary that `cursor` walks into `key`, and its value into `value`. 1, or 0 at its end. The
// cursor starts as pdf_walk gives it
PdfValue pdf_walk(PdfValue list);
int pdf_pair_next(PdfValue *cursor, PdfValue *key, PdfValue *value);
// The items of the array `array`, resolved, as numbers into `out`. The result is their count, at most `capacity`
unsigned int pdf_numbers(PdfDocument *document, PdfValue array, float *out, unsigned int capacity);
// the item `at` of `array`, resolved
PdfValue pdf_item(PdfDocument *document, PdfValue array, unsigned int at);
unsigned int pdf_count(PdfValue array);

// A page: its dictionary, its resources, its crop box as left, bottom, right and top, and its turn in quarters
typedef struct
{
    PdfValue dictionary;
    PdfValue resources;
    float box[4];
    unsigned int turn;
} PdfPage;
unsigned int pdf_pages(PdfDocument *document);
int pdf_page_found(PdfDocument *document, unsigned int at, PdfPage *page);

// ---- the streams ----

// what the last filter of a stream leaves: bytes, or an image that a filter of its own decodes
#define PDF_STREAM_NONE 0u
#define PDF_STREAM_BYTES 1u
#define PDF_STREAM_JPEG 2u
#define PDF_STREAM_OTHER 3u
// The stream of the dictionary `value` decoded. Its bytes go into `out` and their count into `size`. They stand in a
// cell of the document, or in the file where no filter applies. The result is what they are
unsigned int pdf_stream(PdfDocument *document, PdfValue value, const unsigned char **out, unsigned long long *size);
// The bytes of that stream as they stand in the file. 1, or 0 where `value` has no stream
int pdf_stream_found(PdfDocument *document, PdfValue value, const unsigned char **out, unsigned long long *size);
// The content of the page decoded, with a blank between two streams. 1, or 0 where it does not read
int pdf_page_content(PdfDocument *document, const PdfPage *page, const unsigned char **bytes, unsigned long long *size);
// The `size` bytes of `bytes` through the filters of `dictionary`, as pdf_stream gives them. An image inside a content
// names its keys short
unsigned int pdf_decoded(PdfDocument *document, PdfValue dictionary, const unsigned char *bytes,
                         unsigned long long size, const unsigned char **out, unsigned long long *out_size);

// The data of the filter CCITTFaxDecode with the options `options` decoded into rows of one bit a pixel, in a cell of
// the document. EMBED_NULL where the options or the pool do not give it (pdf_fax.c)
const unsigned char *pdf_fax(PdfDocument *document, PdfValue options, const unsigned char *bytes,
                             unsigned long long size, unsigned long long *out_size);

// ---- the colors ----

#define PDF_COMPONENTS 32u
#define PDF_SPACE_GRAY 0u
#define PDF_SPACE_RGB 1u
#define PDF_SPACE_CMYK 2u
#define PDF_SPACE_LAB 3u
#define PDF_SPACE_INDEXED 4u
#define PDF_SPACE_TINT 5u
#define PDF_SPACE_PATTERN 6u

// A color space: its kind and the count of its components. An indexed space and a tint have the space `base` under
// them, as its kind and its count. An indexed space has `table` of `table_size` bytes, and a tint its function. The
// space of a pattern has the value of the space under it there
typedef struct
{
    unsigned int kind;
    unsigned int components;
    unsigned int base;
    unsigned int base_components;
    const unsigned char *table;
    unsigned long long table_size;
    unsigned int high;
    PdfValue function;
    float range[4];
    float white[3];
} PdfSpace;

// the space of the value `value`, a name among the resources or an array. Gray where it does not read
PdfSpace pdf_space(PdfDocument *document, PdfValue resources, PdfValue value);
// the first color of `space` into `value`
void pdf_space_begun(const PdfSpace *space, float *value);
// the opaque color that the components `value` have in `space`
Color pdf_color(PdfDocument *document, const PdfSpace *space, const float *value);
// The function `function` of the `inputs` numbers of `in`, into `out`, at most `capacity` of them. Each function of an
// array gives one number. The result is their count
unsigned int pdf_function(PdfDocument *document, PdfValue function, const float *in, unsigned int inputs, float *out,
                          unsigned int capacity);

// ---- the paths ----

// The steps of a path: a move, a line, a cubic curve with its two controls before its end, and a close
#define PDF_MOVE 0u
#define PDF_LINE 1u
#define PDF_CURVE 2u
#define PDF_CLOSE 3u

// A path in pixels, with y down. Its steps and its points each have a bound that the taker counts first
typedef struct
{
    unsigned char *step;
    float (*point)[2];
    unsigned int steps;
    unsigned int points;
    unsigned int steps_max;
    unsigned int points_max;
} PdfPath;

int pdf_path_taken(PdfDocument *document, PdfPath *path, unsigned long long steps, unsigned long long points);
void pdf_path_step(PdfPath *path, unsigned int step, const float *points);

// The part of the raster that a draw can write. It is a box in pixels, and the mask of the clips by its place counted
// from 1, 0 for none
typedef struct
{
    int left;
    int top;
    int right;
    int bottom;
    unsigned int mask;
} PdfClip;

// The most masks at once. Each has a byte for each pixel of the raster
#define PDF_MASKS 32u

// What a path fills with. It is `color` where `at` is EMBED_NULL. Else `at` gives the color of the pixel at `x` and
// `y`, with its alpha, from `source`. `alpha` goes over either
typedef struct PdfPaint PdfPaint;
struct PdfPaint
{
    Color color;
    float alpha;
    unsigned int blend;
    Color (*at)(const void *source, int x, int y);
    const void *source;
};

// The pen of a stroke: its width, its ends, its joins, its miter's bound and its dashes in the units of the user. Then
// the matrix from those units to pixels
#define PDF_DASHES 16u
typedef struct
{
    float width;
    unsigned int cap;
    unsigned int join;
    float miter;
    float dash[PDF_DASHES];
    unsigned int dashes;
    float phase;
    float matrix[6];
} PdfPen;

// The page's raster and the masks of its clips
typedef struct
{
    PdfDocument *document;
    Raster *raster;
    unsigned char *mask[PDF_MASKS];
} PdfCanvas;

// `path` filled in `clip` by the nonzero rule, or by the even and odd one where `even` is 1
void pdf_path_filled(PdfCanvas *canvas, const PdfPath *path, int even, const PdfClip *clip, const PdfPaint *paint);
// `path` drawn with `pen`
void pdf_path_stroked(PdfCanvas *canvas, const PdfPath *path, const PdfPen *pen, const PdfClip *clip,
                      const PdfPaint *paint);
// `clip` cut to the inside of `path`, and to what a stroke of it with `pen` covers
void pdf_path_clipped(PdfCanvas *canvas, const PdfPath *path, int even, PdfClip *clip);
void pdf_path_stroke_clipped(PdfCanvas *canvas, const PdfPath *path, const PdfPen *pen, PdfClip *clip);

// the matrix that takes a point through `first` and then through `second`, into `out`
void pdf_matrix_joined(const float *first, const float *second, float *out);
void pdf_matrix_point(const float *matrix, float x, float y, float *out);
// the matrix back from `matrix` into `out`. 1, or 0 where it has none
int pdf_matrix_back(const float *matrix, float *out);

// ---- the shadings ----

// The kinds of a shading: a function of the place, colors along an axis, and colors between two circles. The four kinds
// of the file that have a mesh are one here
#define PDF_SHADING_PLACE 1u
#define PDF_SHADING_AXIS 2u
#define PDF_SHADING_CIRCLES 3u
#define PDF_SHADING_MESH 4u

// A shading (pdf_patterns.c). It holds its space and its function, and the table of its colors. `back` takes a pixel to
// the units of the shading. `place` has the axis, or the two circles, or the matrix from those units to the inputs of a
// function of the place.
//
// `domain` bounds the inputs of the function, and `box` the shading where `boxed` is 1. `extends` says whether the
// first color and the last one go on past their ends. `ground` is the color of a place with none, 0 for no color. A
// mesh has `pixels` of its own over the box of `pixels_box`, 0 where it has no color
typedef struct
{
    unsigned int kind;
    PdfSpace space;
    PdfValue function;
    float place[6];
    float domain[4];
    int extends[2];
    int boxed;
    float box[4];
    float back[6];
    Color ground;
    const Color *table;
    const Color *pixels;
    PdfClip pixels_box;
} PdfShading;

// The shading of `dictionary` read, with `matrix` from its units to pixels, for a paint inside `clip`. 1, or 0 where
// it does not read. Its table and its pixels are cells of the document
int pdf_shading_read(PdfDocument *document, PdfValue resources, PdfValue dictionary, const float *matrix,
                     const PdfClip *clip, PdfShading *shading);
// the color of the table of `shading` at the part `part` of its way, 0 to 1
Color pdf_shading_table_color(const PdfShading *shading, float part);
// The mesh of `dictionary` drawn into pixels of `shading`, which has its space, its table and its box. 1, or 0
// where it does not read (pdf_mesh.c)
int pdf_mesh_read(PdfDocument *document, PdfValue dictionary, const float *matrix, PdfShading *shading);
// the color of the shading `source` at the pixel at `x` and `y`, as a PdfPaint asks for it
Color pdf_shading_color(const void *source, int x, int y);

// ---- the fonts ----

// A compact font of CFF: its bytes, the places of its indexes, and its count of glyphs. A font of CIDs has one private
// dictionary for each of its parts, and any other has one. Then the matrix of its glyphs
#define PDF_CFF_PARTS 256u
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long glyphs_index;
    unsigned long long global_index;
    unsigned long long names_index;
    unsigned long long charset;
    unsigned long long encoding;
    unsigned long long select;
    unsigned int glyphs;
    int by_cid;
    unsigned int parts;
    unsigned long long local_index[PDF_CFF_PARTS];
    float matrix[6];
} PdfCff;

int pdf_cff_read(const unsigned char *bytes, unsigned long long size, PdfCff *cff);
// the outline of the glyph `glyph` put into `path` through `matrix`, from the units of the glyph to pixels
void pdf_cff_outline(const PdfCff *cff, unsigned int glyph, const float *matrix, PdfPath *path);
// the glyph of the CID `cid`, and the glyph with the name `name` of `length` bytes, 0 where there is none
unsigned int pdf_cff_cid(const PdfCff *cff, unsigned int cid);
unsigned int pdf_cff_named(const PdfCff *cff, const char *name, unsigned int length);
// the glyph that the font's own encoding gives the code `code`
unsigned int pdf_cff_code(const PdfCff *cff, unsigned int code);

// A program of a font of Type 1: its place in the plain part of the font, and its count of bytes. The program of a
// glyph has the place of its name too
typedef struct
{
    unsigned long long at;
    unsigned long long length;
    unsigned long long name;
    unsigned int name_length;
} PdfType1Part;

// A font of Type 1 (pdf_type1.c): its private part out of its cipher, and its programs. The subroutines come first, and
// then the glyphs. `lead` is the count of bytes before each program that say nothing, below 0 for programs with no
// cipher. Then the matrix of its glyphs, and the glyph that its own encoding gives each code
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    PdfType1Part *part;
    unsigned int subrs;
    unsigned int glyphs;
    int lead;
    float matrix[6];
    unsigned short code[256];
} PdfType1;

// The font file `bytes` read. 1, or 0 where it is no font of Type 1. Its cells are cells of the document
int pdf_type1_read(PdfDocument *document, const unsigned char *bytes, unsigned long long size, PdfType1 *font);
// the glyph with the name `name` of `length` bytes, counted from 1, 0 where there is none
unsigned int pdf_type1_named(const PdfType1 *font, const char *name, unsigned int length);
// the outline of that glyph put into `path` through `matrix`, from the units of the glyph to pixels
void pdf_type1_outline(const PdfType1 *font, unsigned int glyph, const float *matrix, PdfPath *path);

// The names of the glyphs (pdf_names.c). The name of the code `code` in the encoding `encoding`, EMBED_NULL where it
// has none
#define PDF_ENCODING_STANDARD 0u
#define PDF_ENCODING_WIN 1u
#define PDF_ENCODING_MAC 2u
const char *pdf_code_name(unsigned int encoding, unsigned int code);
// the name of the standard string `string` of CFF, EMBED_NULL past the names of the Latin glyphs
const char *pdf_standard_string(unsigned int string);
// The character of the code `code` in the font Symbol or in ZapfDingbats, which have encodings of their own. The result
// is 0 where the font has none
#define PDF_SYMBOLS_GREEK 1u
#define PDF_SYMBOLS_DINGBATS 2u
unsigned int pdf_symbol_character(unsigned int symbols, unsigned int code);
// the character of the glyph `name` of `length` bytes, 0 where the name gives none
unsigned int pdf_name_character(const char *name, unsigned int length);

// The kinds of a font: none that reads, a compact font, and a TrueType font. Then a font whose glyphs are contents, and
// a font of Type 1
#define PDF_FONT_NONE 0u
#define PDF_FONT_CFF 1u
#define PDF_FONT_TRUETYPE 2u
#define PDF_FONT_CONTENT 3u
#define PDF_FONT_TYPE1 4u

// One font of the page. It holds its dictionary, which names it, and its kind. `wide` is 1 where a code has two bytes.
// `advance` holds the width of each code or CID in thousandths, `advances` of them, and `otherwise` that of any other.
//
// `glyph` gives the glyph of each code of a font of one byte. `code_cid` gives the CID of a code of two bytes,
// EMBED_NULL where the code is the CID. `cid_glyph` gives the glyph of a CID, two bytes each.
//
// `faced` is 1 for a font that the file does not hold, whose glyphs are those of a face of the caller. `narrowed`
// then gives the part of its width that the glyph of each code keeps, thus no glyph is wider than its place. `disc` is
// 1 where the face stands for ZapfDingbats, whose disc keeps its own size
typedef struct
{
    PdfValue dictionary;
    unsigned int kind;
    int wide;
    float *advance;
    unsigned int advances;
    float otherwise;
    unsigned short glyph[256];
    int faced;
    float narrowed[256];
    int disc;
    PdfValue content[256];
    PdfValue resources;
    const unsigned short *code_cid;
    const unsigned char *cid_glyph;
    unsigned long long cid_glyphs;
    PdfCff cff;
    PdfType1 type1;
    Font truetype;
    float matrix[6];
} PdfFont;

// The font of the dictionary `dictionary`, read once for the document. EMBED_NULL where the pool cannot meet its cell
#define PDF_FONTS 512u
typedef struct
{
    PdfFont *font[PDF_FONTS];
    unsigned int fonts;
    FontContours *contours;
    unsigned int (*ranges)[3];
} PdfFonts;
PdfFont *pdf_font(PdfDocument *document, PdfFonts *fonts, PdfValue dictionary);
// the glyph of the code `code`, and its CID, which names its width, into `cid`
unsigned int pdf_font_glyph(const PdfFont *font, unsigned int code, unsigned int *cid);
// the outline of `glyph` of `font`, which `code` gave, put into `path` through `matrix`, from the font's own units over
// its em to pixels
void pdf_font_outline(PdfFonts *fonts, const PdfFont *font, unsigned int glyph, unsigned int code, const float *matrix,
                      PdfPath *path);

// ---- the images ----

// An image as pixels of its own size, each with its alpha. A stencil has the alpha alone, and takes the color of the
// fill
typedef struct
{
    unsigned int width;
    unsigned int height;
    Color *pixels;
    int stencil;
} PdfImage;
// the image `image` drawn over the unit square that `matrix` takes to pixels, with the color, the alpha and the blend
// mode of `ink`
void pdf_image_drawn(PdfCanvas *canvas, const PdfImage *image, const float *matrix, const PdfClip *clip,
                     const PdfPaint *ink);
// The image of the dictionary `dictionary` and the decoded bytes `bytes` read into `image`. 1, or 0 where it does not
// read
int pdf_image(PdfDocument *document, PdfValue resources, PdfValue dictionary, const unsigned char *bytes,
              unsigned long long size, unsigned int type, PdfImage *image);

#endif
