// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font.h: a TrueType font, read and drawn (font.c reads it, font_outline.c outlines and draws a glyph). Its tables come
// from a .ttf or the first font of a .ttc, and its cmap finds a character. The outline of a glyph comes from glyf,
// simple or made of other glyphs. Its quadratic curves and its matrices go to the inverse-mapped rasterizer
// (font_inverse.h) for the share of each pixel in the glyph. The bytes of the font and the ranges of its
// character map are the caller's. The read of a font goes over the file that the caller holds
#ifndef FONT_H
#define FONT_H
#include "embed_dispatch_layout.h"

typedef struct FontGlyphMatrixCfg FontGlyphMatrixCfg;
typedef struct FontGlyphCfg FontGlyphCfg;
typedef struct FontContoursCfg FontContoursCfg;
typedef struct FontDataCfg FontDataCfg;
typedef struct FontCfg FontCfg;
typedef struct FontAtCfg FontAtCfg;
typedef struct FontPairCfg FontPairCfg;
typedef struct FontLigatureCfg FontLigatureCfg;
typedef struct FontPartsCfg FontPartsCfg;

// the max bytes of a font file, tables of a font, character ranges of its cmap, points of a glyph's outline and
// contours of it
#define FONT_BYTES (1u << 23u)

#define FONT_TABLES 128u

#define FONT_RANGES (1u << 17u)

#define FONT_OUTLINE_POINTS (1u << 15u)

#define FONT_OUTLINE_CONTOURS (1u << 11u)

// the most subtables of one feature of a font that the font keeps
#define FONT_FEATURE_TABLES 32u

// The subtables of one feature of GPOS or GSUB, in the order of their lookups: the place of each, and the index of
// its lookup
typedef struct
{
    unsigned long long place[FONT_FEATURE_TABLES];
    unsigned int lookup[FONT_FEATURE_TABLES];
    unsigned int count;
} FontFeature;

// The tables of a font, as read: its bytes, the tag and place of each table, and its units, ascent and descent. Then
// the form of its loca, and its count of glyphs and of metrics.
//
// Then its character map as ranges. Each range holds its first and last character, and the glyph that draws the first.
// Last, four features. They are the pair adjustments of kern in GPOS and the ligatures of liga in GSUB. Then come the
// old style figures of onum and the small capitals of smcp, both in GSUB
typedef struct
{
    const unsigned char *data;
    unsigned long long size;
    unsigned char tag[FONT_TABLES][4];
    unsigned long long table[FONT_TABLES];
    unsigned int tables;
    float units;
    float ascent;
    float descent;
    int long_loca;
    unsigned int glyphs;
    unsigned int metrics;
    unsigned int (*range)[3];
    unsigned int ranges;
    FontFeature kern;
    FontFeature ligature;
    FontFeature oldstyle;
    FontFeature smallcaps;
} Font;

// the glyphs that one outline places at most, each with a matrix of its own
#define FONT_OUTLINE_MATRICES 64u

// A glyph's outline: closed contours of points in font units, each contour's last point's place after the one
// before's. A point with `control` 1 is the control of a quadratic curve between the points on each side of it. The
// other points are on the outline, and a line joins two of them that come one after the other. The last point of a
// contour goes back to its first.
//
// `placed` names the matrix of each contour, of the `matrices` in `matrix`
typedef struct
{
    float x[FONT_OUTLINE_POINTS];
    float y[FONT_OUTLINE_POINTS];
    unsigned char control[FONT_OUTLINE_POINTS];
    unsigned int points;
    unsigned int end[FONT_OUTLINE_CONTOURS];
    unsigned char placed[FONT_OUTLINE_CONTOURS];
    unsigned int contours;
    float matrix[FONT_OUTLINE_MATRICES][6];
    unsigned int matrices;
} FontContours;

// A glyph drawn as coverage: its width and height in pixels, and where its top left is from the pen on the baseline.
// Then the share of it in each pixel, from 0 to 1
typedef struct
{
    unsigned long long width;
    unsigned long long height;
    int left;
    int top;
    float *cover;
} FontMask;

// the font in `size` bytes of `data`, a TrueType font or the first of a collection. Its ranges go in `ranges`, sized
// for FONT_RANGES. The result is 1, or 0 where it reads as none
int font_read(const FontDataCfg *args);
// the glyph that draws `character`, 0 where the font has none; how far a glyph moves the pen, in font units
unsigned int font_glyph(const FontCfg *args);
float font_advance(const FontGlyphCfg *args);
// where a glyph's outline is in glyf, `from` and `to`: 1, or 0 where it has none
int font_glyph_range(const FontGlyphCfg *args);
unsigned int font_u16(const FontAtCfg *args);
int font_i16(const FontAtCfg *args);
// The kern from the glyph `left` to the glyph `right` after it, in font units. Each lookup of the kern feature adds
// the kern of its first subtable that holds the pair. The kern is 0 where none holds it (font_features.c)
int font_kern(const FontPairCfg *args);
// The ligature of the liga feature that joins the `count` glyphs of `glyphs` whole, in their order. The first
// subtable that holds it gives it. The result is 0 where none holds it (font_features.c)
unsigned int font_ligature(const FontLigatureCfg *args);
// The glyphs that the ligature glyph `glyph` of the liga feature joins, in their order, into `parts_out` of
// `capacity`. The result is their count, 0 where no ligature of the feature is that glyph (font_features.c)
unsigned int font_ligature_parts(const FontPartsCfg *args);
// The old style figure of the onum feature for the glyph `glyph`. Each lookup of the feature changes the glyph that
// its first subtable covers. A glyph that no subtable covers stays as it is (font_features.c)
unsigned int font_oldstyle(const FontGlyphCfg *args);
// The small capital of the smcp feature for the glyph `glyph`, as font_oldstyle gives a figure (font_features.c)
unsigned int font_smallcap(const FontGlyphCfg *args);
// The outline of a glyph, put after the contours of `out` in font units, with `matrix` after the matrices of `out`.
// The matrix is [a, b, c, d, e, f]. It gives x' = a x + c y + e, y' = b x + d y + f, in pixels with y up. A glyph past
// FONT_OUTLINE_MATRICES puts no contour (font_outline.c)
void font_outline(const FontGlyphMatrixCfg *args);
// `contours`, with their matrices, drawn as coverage into `mask` by the inverse-mapped rasterizer (font_inverse.h).
// `reach` moves each edge away from the ink, in pixels. The cover goes in `cover`, sized for `capacity`. The curves go
// in `scratch` of `scratch_bytes`, as `font_rasterize_bytes` counts them. A mask too large for the capacity draws as
// none.
//
// With `cover` EMBED_NULL, the call only measures the mask. It sets its size and place, and draws nothing. The caller
// can then take a cover of `width` by `height` and four more for it
void font_rasterize(const FontContoursCfg *args);
unsigned long long font_rasterize_bytes(const FontContoursCfg *args);

struct FontGlyphMatrixCfg
{
    const Font *font;
    unsigned int glyph;
    const float *matrix;
    unsigned int depth;
    FontContours *out;
};

struct FontGlyphCfg
{
    const Font *font;
    unsigned int glyph;
    unsigned long long *from;
    unsigned long long *to;
};

struct FontContoursCfg
{
    const FontContours *contours;
    float reach;
    FontMask *mask_bits;
    float *cover;
    unsigned long long capacity;
    void *scratch;
    unsigned long long scratch_bytes;
};

struct FontDataCfg
{
    Font *font_out;
    const unsigned char *data;
    unsigned long long size;
    unsigned int (*ranges)[3];
};

struct FontCfg
{
    const Font *font;
    unsigned int character;
};

struct FontAtCfg
{
    const Font *font;
    unsigned long long at;
};
struct FontPartsCfg
{
    const Font *font;
    unsigned int glyph;
    unsigned int *parts_out;
    unsigned int capacity;
};
struct FontLigatureCfg
{
    const Font *font;
    const unsigned int *glyphs;
    unsigned int count;
};
struct FontPairCfg
{
    const Font *font;
    unsigned int left;
    unsigned int right;
};

typedef struct
{
    int (*read)(const FontDataCfg *args);
} FontDataNs;
EMBED_TABLE_LAYOUT(FontDataNs, read);
EMBED_TABLE_STORAGE FontDataNs font_data EMBED_UNUSED = {
    .read = font_read,
};

typedef struct
{
    unsigned int (*glyph)(const FontCfg *args);
} FontLetterNs;
EMBED_TABLE_LAYOUT(FontLetterNs, glyph);
EMBED_TABLE_STORAGE FontLetterNs font_character EMBED_UNUSED = {
    .glyph = font_glyph,
};

typedef struct
{
    float (*advance)(const FontGlyphCfg *args);
    int (*glyph_range)(const FontGlyphCfg *args);
} FontGlyphNs;
EMBED_TABLE_LAYOUT(FontGlyphNs, advance, glyph_range);
EMBED_TABLE_STORAGE FontGlyphNs font_glyph_table EMBED_UNUSED = {
    .advance = font_advance,
    .glyph_range = font_glyph_range,
};

typedef struct
{
    unsigned int (*u16)(const FontAtCfg *args);
    int (*i16)(const FontAtCfg *args);
} FontAtNs;
EMBED_TABLE_LAYOUT(FontAtNs, u16, i16);
EMBED_TABLE_STORAGE FontAtNs font_at EMBED_UNUSED = {
    .u16 = font_u16,
    .i16 = font_i16,
};

typedef struct
{
    int (*kern)(const FontPairCfg *args);
} FontPairNs;
EMBED_TABLE_LAYOUT(FontPairNs, kern);
EMBED_TABLE_STORAGE FontPairNs font_pair EMBED_UNUSED = {
    .kern = font_kern,
};

typedef struct
{
    unsigned int (*ligature)(const FontLigatureCfg *args);
    unsigned int (*parts)(const FontPartsCfg *args);
} FontLigatureNs;
EMBED_TABLE_LAYOUT(FontLigatureNs, ligature, parts);
EMBED_TABLE_STORAGE FontLigatureNs font_join EMBED_UNUSED = {
    .ligature = font_ligature,
    .parts = font_ligature_parts,
};

typedef struct
{
    unsigned int (*oldstyle)(const FontGlyphCfg *args);
    unsigned int (*smallcap)(const FontGlyphCfg *args);
} FontFigureNs;
EMBED_TABLE_LAYOUT(FontFigureNs, oldstyle, smallcap);
EMBED_TABLE_STORAGE FontFigureNs font_figure EMBED_UNUSED = {
    .oldstyle = font_oldstyle,
    .smallcap = font_smallcap,
};

typedef struct
{
    void (*outline)(const FontGlyphMatrixCfg *args);
} FontGlyphMatrixNs;
EMBED_TABLE_LAYOUT(FontGlyphMatrixNs, outline);
EMBED_TABLE_STORAGE FontGlyphMatrixNs font_glyph_matrix EMBED_UNUSED = {
    .outline = font_outline,
};

typedef struct
{
    void (*rasterize)(const FontContoursCfg *args);
    unsigned long long (*bytes)(const FontContoursCfg *args);
} FontContoursNs;
EMBED_TABLE_LAYOUT(FontContoursNs, rasterize, bytes);
EMBED_TABLE_STORAGE FontContoursNs font_contours EMBED_UNUSED = {
    .rasterize = font_rasterize,
    .bytes = font_rasterize_bytes,
};

#endif
