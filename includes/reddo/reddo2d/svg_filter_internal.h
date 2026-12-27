// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_internal.h: what the sources of the filters of SVG share. A filter works on the pixels of its region, a
// box of the pixels of the paint. Each result of a primitive is a cell of the pixels of that box. Each pixel holds its
// colors times its alpha, and is clear outside the subregion of the primitive. A result holds the colors of sRGB or
// linear colors. A primitive takes its inputs in the colors that its color-interpolation-filters names
#ifndef REDDO2D_SVG_FILTER_INTERNAL_H
#define REDDO2D_SVG_FILTER_INTERNAL_H

#include "svg_paint_internal.h"

// the places of the results of the inputs that SVG names, before the results of the primitives
#define SVG_FILTER_SOURCE 0u
#define SVG_FILTER_ALPHA 1u
#define SVG_FILTER_CLEAR 2u
#define SVG_FILTER_NAMED 3u
#define SVG_FILTER_RESULTS (SVG_FILTER_NAMED + REDDO2D_SVG_PRIMITIVES)

// The planes of a filter at most. There is one for each result, and two for the inputs in other colors. The last is for
// the pixels of a shadow
#define SVG_FILTER_PLANES (SVG_FILTER_RESULTS + 3u)

// A result: its pixels, EMBED_NULL until a primitive asks for it, and its subregion. The subregion is the left, the
// top, the right and the bottom in the pixels of the paint. Then the name that its `result` gives, and 1 for linear
// colors. Last comes the place of the last result that reads it. That is 0 where none does, and SVG_FILTER_RESULTS for
// the layer
typedef struct
{
    embed_u32 *pixels;
    int box[4];
    Reddo2dXmlPiece name;
    unsigned int linear;
    unsigned int last;
} SvgFilterResult;

// A filter at work. It holds the paint, the filter, and the transform from the units of its primitives to the pixels.
// Then it holds whether those units are the box, and the box of the shapes in user units. The region is the left, the
// top, the right and the bottom in the pixels of the paint. It is also x, y, width and height in user units, and a
// size in pixels.
//
// Then come the viewport and the results. Then come the planes, with 1 for each that is in use, and their count. A
// plane holds the pixels of the region. Last comes the work of a blur and its bytes
typedef struct
{
    SvgPaint *paint;
    const Reddo2dSvgResource *resource;
    VectorTransform units;
    unsigned int units_in_box;
    float box[4];
    int region[4];
    float region_user[4];
    unsigned int width;
    unsigned int height;
    float viewport_width;
    float viewport_height;
    SvgFilterResult results[SVG_FILTER_RESULTS];
    unsigned int count;
    embed_u32 *planes[SVG_FILTER_PLANES];
    unsigned char used[SVG_FILTER_PLANES];
    unsigned int planes_count;
    embed_u32 *work;
    embed_u64 work_bytes;
} SvgFilter;

// A primitive at work: the filter, the element, and its style. Then its inputs in its colors, the pixels of its
// result, and 1 where it works on linear colors
typedef struct
{
    SvgFilter *filter;
    unsigned int node;
    const Reddo2dSvgStyle *style;
    const embed_u32 *in;
    const embed_u32 *in2;
    embed_u32 *out;
    unsigned int linear;
} SvgPrimitive;

// the count of the pixels of a result of the filter
EMBED_INLINE embed_word svg_filter_pixels(const SvgFilter *filter)
{
    return (embed_word)filter->width * filter->height;
}

// The region of the filter and the units of its primitives, from the target (svg_filter_region.c). A region with no
// size leaves the width 0. The answer is REDDO2D_READ, or the refusal of a value
unsigned int svg_filter_region_read(SvgFilter *filter, const SvgTarget *target);
// The subregion of the primitive `node` with the inputs `inputs`, `count` of them, into `box`. The answer is the
// refusal of a value of x, y, width or height
unsigned int svg_filter_subregion(const SvgFilter *filter, unsigned int node, const unsigned int *inputs,
                                  unsigned int count, int *box);
// The colors of `count` pixels of `from`, each multiplied by its alpha, into `to`: the linear colors of each where
// `linear` is 1, else the colors of sRGB (svg_filter_color.c). `from` and `to` can be the same pixels
void svg_filter_colors_moved(const embed_u32 *from, embed_u32 *to, embed_word count, unsigned int linear);
// The numbers of the attribute `name` of the primitive into `numbers`, `room` at most, and their count into `count`.
// An attribute that is not there gives no numbers. The answer is REDDO2D_READ, REDDO2D_NUMBER, or REDDO2D_WORD_COUNT
// past the room
unsigned int svg_primitive_numbers(const SvgPrimitive *primitive, const char *name, float *numbers, unsigned int room,
                                   unsigned int *count);
// A plane of the filter that is not in use, else a new cell of the pool. Its pixels are not clear. The answer is
// EMBED_NULL where the pool has none
embed_u32 *svg_filter_plane(SvgFilter *filter);
// The cell of the work of a blur of the region, taken once for the filter. The answer is EMBED_NULL where the pool has
// none
embed_u32 *svg_filter_work(SvgFilter *filter);
// The plane at `pixels` is not in use from here on. Pixels that are no plane of the filter, and EMBED_NULL, do nothing
void svg_filter_plane_left(SvgFilter *filter, const embed_u32 *pixels);

// The work of each primitive into its result (svg_filter_effect.c, svg_filter_blend.c). Each writes every pixel of it.
// The result of a blur can be the plane of its input, and no other result is. The answer is REDDO2D_READ,
// or the refusal of a value. A blur past the widest box of the compositor is REDDO2D_RANGE, and REDDO2D_NO_CELL is
// where the pool has no cell for its work
unsigned int svg_filter_blurred(const SvgPrimitive *primitive);
unsigned int svg_filter_moved(const SvgPrimitive *primitive);
unsigned int svg_filter_flooded(const SvgPrimitive *primitive);
unsigned int svg_filter_matrixed(const SvgPrimitive *primitive);
unsigned int svg_filter_shadowed(const SvgPrimitive *primitive);
unsigned int svg_filter_composited(const SvgPrimitive *primitive);
unsigned int svg_filter_blended(const SvgPrimitive *primitive);

#endif
