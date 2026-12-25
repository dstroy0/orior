// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_inverse.h: the inverse-mapped matrix rasterizer of the fonts. Each curve keeps its Bezier form and its matrix.
// For each pixel, the draw maps the pixel's center back through the inverse of the matrix into the curve's units.
// There it finds the curve's nearest point and the winding of the outline, and gives the pixel its share.
//
// A fill draws closed outlines of lines and quadratic curves by the nonzero rule (font_outline.c). A stroke draws
// the path of a pen of a width along lines, quadratic curves and cubic curves (font_bake.c). The draw cuts no curve
// into lines (font_inverse.c)
#ifndef FONT_INVERSE_H
#define FONT_INVERSE_H
#include "embed_dispatch_layout.h"

typedef struct FontInverseCfg FontInverseCfg;

// the matrices of one draw at most
#define FONT_INVERSE_MATRICES 64u

// One curve in the units of its source. `degree` is 1 for a line, 2 for a quadratic curve and 3 for a cubic curve.
// The curve uses the first degree + 1 points. `matrix` names the matrix that puts the curve into pixels.
//
// A stroke gives the half width of its pen at the start and at the end, in the units of the curve. The pen draws the
// path from its start to `end`, a share from 0 to 1. Where `sweep` is 1, the width goes down to nothing over the last
// quarter of the path. A fill uses none of these four.
//
// Where `outline` is 1, the curve is an edge of a closed outline in a draw of strokes. A run of edges with one matrix
// is one shape, and each shape fills by the nonzero rule on its own. The cover is the greatest of the shapes and of the
// strokes.
//
// The draw puts the pixel box of the curve in `box` and the extremum of its pixel y in `split`. It puts a second box
// in `frame` and `span`. That box lies along the line from the curve's first point to its last point. `frame` holds
// the first point in pixels and the unit way of that line. `span` holds the bounds of the box along the way and
// across it
typedef struct
{
    float x[4];
    float y[4];
    unsigned int degree;
    unsigned int matrix;
    float half_from;
    float half_to;
    float end;
    unsigned int sweep;
    unsigned int outline;
    float split;
    float box[4];
    float frame[4];
    float span[4];
} FontInverseCurve;

// The `count` curves in `curves`, and the `matrices` matrices of `matrix`. Each matrix is [a, b, c, d, e, f].
// It gives x' = a x + c y + e and y' = b x + d y + f, in pixels with y up. A curve whose matrix has no inverse draws
// nothing.
//
// The pixel (c, r) of the cover has its center at (origin_x + c + 0.5, origin_y - r - 0.5). `cover` takes `width` by
// `height` shares, row after row, each from 0 to 1.
//
// Where `fill` is 1, the curves close outlines, and the nonzero rule gives the inside of each shape. Where it is 0,
// each curve is a
// stroke, and the cover is the union of the strokes. `reach` moves each edge away from the ink, in pixels
typedef struct
{
    void (*draw)(const FontInverseCfg *args);
} FontInverseNs;

struct FontInverseCfg
{
    FontInverseCurve *curves;
    unsigned int count;
    const float (*matrix)[6];
    unsigned int matrices;
    int fill;
    float reach;
    float origin_x;
    float origin_y;
    float *cover;
    unsigned long long width;
    unsigned long long height;
};

void font_inverse_draw(const FontInverseCfg *args);

EMBED_TABLE_LAYOUT(FontInverseNs, draw);
EMBED_TABLE_STORAGE FontInverseNs font_inverse EMBED_UNUSED = {
    .draw = font_inverse_draw,
};

#endif
