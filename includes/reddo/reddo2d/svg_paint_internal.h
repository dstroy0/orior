// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_paint_internal.h: what the sources of the SVG paint share. They share the gradients, the pixels in lanes and the
// room of a paint. They share the paint itself, its layers, its patterns and its images. The sources of the paint alone
// include this
#ifndef REDDO2D_SVG_PAINT_INTERNAL_H
#define REDDO2D_SVG_PAINT_INTERNAL_H
#include "svg_internal.h"

// the kinds of a gradient: none, which paints nothing, one color, a line, and a pair of circles
#define SVG_GRADIENT_NONE 0u
#define SVG_GRADIENT_SOLID 1u
#define SVG_GRADIENT_LINEAR 2u
#define SVG_GRADIENT_RADIAL 3u

// the spreads of a gradient past its ends
#define SVG_SPREAD_PAD 0u
#define SVG_SPREAD_REFLECT 1u
#define SVG_SPREAD_REPEAT 2u

// the colors of a gradient from its start to its end, multiplied by their alpha
#define SVG_GRADIENT_COLORS 256u

// A gradient ready to paint. It holds its kind and its spread, and the transform from the pixels of the raster to its
// units. It holds x1, y1, x2 and y2 of a line, or cx, cy, r, fx, fy and fr of a pair of circles. Last come its colors
typedef struct
{
    unsigned int kind;
    unsigned int spread;
    VectorTransform inverse;
    float numbers[6];
    embed_u32 colors[SVG_GRADIENT_COLORS];
} SvgGradient;

// A gradient to make. It holds the document, the shape, and the id that its paint names. It holds the box of the shape
// in its units, and the transform from those units to the pixels of the raster. Last come the gradient that the call
// makes, and the byte that a refusal names
typedef struct
{
    const Reddo2dSvgDocument *document;
    const Reddo2dSvgShape *shape;
    Reddo2dXmlPiece url;
    const float *box;
    VectorTransform to_pixels;
    SvgGradient *gradient;
    unsigned int refused_at;
} SvgGradientCtx;

// The gradient that the url names, made for the shape (svg_gradient.c). The answer is REDDO2D_READ,
// REDDO2D_NAME_UNKNOWN where the url names no gradient, or the refusal of a value with `refused_at` at it
unsigned int svg_gradient_made(SvgGradientCtx *args);
// the color of the gradient at the middle of the pixel x, y of the raster, multiplied by its alpha
embed_u32 svg_gradient_color(const SvgGradient *gradient, float x, float y);

// the lanes of a pixel: blue at bit 0, red at 16, green at 32 and alpha at 48, a byte each, and the half of each lane
#define SVG_LANES 0x00ff00ff00ff00ffULL
#define SVG_LANE_HALF 0x0080008000800080ULL

EMBED_INLINE unsigned long long svg_lanes(embed_u32 pixel)
{
    return (unsigned long long)(pixel & 0x00ff00ffu) | ((unsigned long long)(pixel & 0xff00ff00u) << 24u);
}

EMBED_INLINE embed_u32 svg_lanes_packed(unsigned long long lanes)
{
    // the lanes hold a byte each, which the pixel's bytes take whole
    return (embed_u32)(lanes & 0x00ff00ffULL) | (embed_u32)((lanes >> 24u) & 0xff00ff00ULL);
}

// The lanes multiplied by `share`, 0 to 255, each rounded. Each lane holds 255 times 255 at most, and the round keeps
// it inside its 16 bits
EMBED_INLINE unsigned long long svg_lanes_scaled(unsigned long long lanes, embed_u32 share)
{
    const unsigned long long lifted = (lanes * share) + SVG_LANE_HALF;
    return ((lifted + ((lifted >> 8u) & SVG_LANES)) >> 8u) & SVG_LANES;
}

// a pixel multiplied by `share`, 0 to 255, in each channel, rounded
EMBED_INLINE embed_u32 svg_pixel_scaled(embed_u32 pixel, embed_u32 share)
{
    return svg_lanes_packed(svg_lanes_scaled(svg_lanes(pixel), share));
}

// a color of 0xAARRGGBB multiplied by its alpha
EMBED_INLINE embed_u32 svg_premultiplied(embed_u32 color)
{
    return (svg_pixel_scaled(color | 0xff000000u, color >> 24u) & 0x00ffffffu) | (color & 0xff000000u);
}

// The room of a paint: the outline of one shape and that of its stroke, the work of a fill, and a gradient. A
// contour of an outline has a point at least. The tables come after the record, at the counts of the document
typedef struct
{
    VectorPoint *points;
    VectorPoint *stroke_points;
    VectorFillWork *fill;
    VectorFillWork *scratch;
    unsigned int *ends;
    unsigned int *stroke_ends;
    unsigned int *vertices;
    unsigned char *closed;
    unsigned char *stroke_closed;
    unsigned int points_room;
    unsigned int stroke_points_room;
    unsigned int stroke_contours_room;
    SvgGradient gradient;
} SvgPaintWork;

// the contours of a stroke of the document at most
EMBED_INLINE unsigned int svg_stroke_contours(const Reddo2dSvgDocument *document)
{
    return (document->stroke_points_most != 0u) ? REDDO2D_SVG_CONTOURS : 0u;
}

// the lines of a fill at most, those of the longer outline
EMBED_INLINE unsigned int svg_lines_most(const Reddo2dSvgDocument *document)
{
    return (document->stroke_points_most > document->points_most) ? document->stroke_points_most
                                                                  : document->points_most;
}

// the bytes of the record with its tables, whole words of 8 bytes
EMBED_INLINE unsigned long long svg_work_bytes(const Reddo2dSvgDocument *document)
{
    const unsigned long long points = document->points_most;
    const unsigned long long contours = svg_stroke_contours(document);
    const unsigned long long bytes =
        EMBED_SIZEOF(SvgPaintWork) +
        (points * (EMBED_SIZEOF(VectorPoint) + (2ULL * EMBED_SIZEOF(unsigned int)) + 1ULL)) +
        (document->stroke_points_most * (unsigned long long)EMBED_SIZEOF(VectorPoint)) +
        (contours * (EMBED_SIZEOF(unsigned int) + 1ULL)) +
        (2ULL * svg_lines_most(document) * EMBED_SIZEOF(VectorFillWork));
    return (bytes + 7ULL) & ~7ULL;
}

// The record laid at `room`, with its tables after it, the widest first. The room has svg_work_bytes bytes [BORROWS]
EMBED_INLINE SvgPaintWork *svg_work_laid(const Reddo2dSvgDocument *document, void *room)
{
    const unsigned int points = document->points_most;
    const unsigned int contours = svg_stroke_contours(document);
    // Explicit casts take the start of the room as the record, and the place after each table as the next one
    SvgPaintWork *const work = (SvgPaintWork *)room;
    work->points_room = points;
    work->stroke_points_room = document->stroke_points_most;
    work->stroke_contours_room = contours;
    work->points = (VectorPoint *)(void *)(work + 1u);
    work->stroke_points = work->points + points;
    work->fill = (VectorFillWork *)(void *)(work->stroke_points + document->stroke_points_most);
    work->scratch = work->fill + svg_lines_most(document);
    work->ends = (unsigned int *)(void *)(work->scratch + svg_lines_most(document));
    work->vertices = work->ends + points;
    work->stroke_ends = work->vertices + points;
    work->closed = (unsigned char *)(work->stroke_ends + contours);
    work->stroke_closed = work->closed + points;
    return work;
}

// the empty outline of a shape, or of its stroke where `stroke` is 1, over the room of the work
EMBED_INLINE VectorOutline svg_work_outline(SvgPaintWork *work, unsigned int stroke)
{
    return (stroke == 1u) ? (VectorOutline){.points = work->stroke_points,
                                            .points_room = work->stroke_points_room,
                                            .ends = work->stroke_ends,
                                            .closed = work->stroke_closed,
                                            .contours_room = work->stroke_contours_room}
                          : (VectorOutline){.points = work->points,
                                            .points_room = work->points_room,
                                            .ends = work->ends,
                                            .closed = work->closed,
                                            .contours_room = work->points_room};
}

// A paint of a run of shapes into a stack of layers. It holds the document and the owner of its cells. It holds the
// room that each paint inside it shares: the work, the cover, a row and its counts.
//
// It holds the transform from the units of the run to its pixels. Then come the run of shapes and the first layer that
// the run can open. `clip` is 1 where the run gives the cover of a clip alone, and `nesting` counts the paints round
// it. Then come the size of its pixels, the part that it writes, and the stack of layers with their records.
//
// Then come the shape of a refusal, the rasters of the images and the word of their mix. Then come the fonts and the
// places of the text. Last is the box that the paint reached: its left, top, right and bottom, EMBED_NULL where no
// caller asks for it
typedef struct
{
    const Reddo2dSvgDocument *document;
    const CellOwner *owner;
    SvgPaintWork *work;
    float *cover;
    embed_u32 *row;
    unsigned char *counts;
    VectorTransform transform;
    unsigned int first_shape;
    unsigned int end_shape;
    unsigned int first_layer;
    unsigned int clip;
    unsigned int nesting;
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    int right;
    int bottom;
    embed_u32 *stack[REDDO2D_SVG_LAYERS + 1u];
    unsigned int stack_layers[REDDO2D_SVG_LAYERS + 1u];
    unsigned int depth;
    unsigned int refused_shape;
    const Raster *const *images;
    unsigned int smoothing;
    SvgText text;
    unsigned int *reach;
} SvgPaint;

// What a clip or a mask applies to. It holds the transform from the units of the element to the pixels of the paint.
// Then come the box of the element in those units, and the size of the viewport round the element
typedef struct
{
    VectorTransform to_pixels;
    float box[4];
    float viewport_width;
    float viewport_height;
} SvgTarget;

// The run of the paint drawn over the clear layer at the bottom of its stack, which the caller holds (svg_paint.c).
// Each layer of the run opens at its first shape and closes past its last. The answer is REDDO2D_READ, or a refusal at
// `refused_shape`
unsigned int svg_paint_run(SvgPaint *paint);
// a paint inside `outer` into `inner`, which shares the room of `outer`, with an empty stack
void svg_paint_nested(const SvgPaint *outer, SvgPaint *inner);
// The cover of `outline`, in the pixels of the paint, by `rule`, into the cover of the paint at its box. The box goes
// into `box`, left, top, width and height, inside the part that the paint writes. The answer is 0 for an empty box
unsigned int svg_paint_cover_made(SvgPaint *paint, VectorOutline *outline, unsigned int rule, int *box);

// a clear cell of the pixels of a layer of the paint, EMBED_NULL where the pool has none (svg_layer.c)
embed_u32 *svg_layer_cell(const SvgPaint *paint);
// The layer `layer` opened over the stack of the paint. The answer is REDDO2D_READ, REDDO2D_RANGE past
// REDDO2D_SVG_LAYERS, or REDDO2D_NO_CELL
unsigned int svg_paint_layer_opened(SvgPaint *paint, unsigned int layer);
// The layer at the top of the stack put through its clip, its mask and its viewport. Then it goes over the layer under
// it at its opacity, and its cell goes back to the pool. The answer is REDDO2D_READ, or the refusal of its clip or mask
unsigned int svg_paint_layer_closed(SvgPaint *paint);
// each pixel of `pixels` outside the box x, y, width and height, through `to_pixels`, cleared, and each at its edge cut
void svg_box_clipped(SvgPaint *paint, embed_u32 *pixels, const float *box, VectorTransform to_pixels);
// each row of `pixels` that the paint writes, times `share` of 0 to 255, put over the same row of `under`
void svg_layer_over(const SvgPaint *paint, const embed_u32 *pixels, embed_u32 *under, embed_u32 share);

// The filter that the url names applied to `pixels`, the layer of the target (svg_filter.c). A url that names no filter
// applies nothing. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a primitive or a value
unsigned int svg_filter_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url, embed_u32 *pixels);

// The markers of the shape at its vertices, over the layer at the top of the stack, through `to_pixels` (svg_marker.c).
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a value or of a paint inside
unsigned int svg_markers_painted(SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels);

// A pattern ready to paint. Its tile of pixels, multiplied by their alpha, is in a cell of the temporary tier,
// EMBED_NULL where the pattern paints nothing. Then come the size of the tile, and the transform from the pixels of the
// paint to the tile. `smooth` is 1 for an image, which mixes the pixels round each place and does not repeat.
// `smoothing` is the word of its mix (raster_smooth.h), 0 for the four nearest pixels
typedef struct
{
    embed_u32 *tile;
    unsigned int width;
    unsigned int height;
    VectorTransform inverse;
    unsigned int smooth;
    unsigned int smoothing;
} SvgPattern;

// The lanes of a share from 0 to 256 of `second` and the rest of `first`. A lane holds 255 times 256 and the half at
// most, and no lane carries into the next
EMBED_INLINE unsigned long long svg_lanes_mixed(unsigned long long first, unsigned long long second, embed_u32 share)
{
    return (((first * (256u - share)) + (second * share) + SVG_LANE_HALF) >> 8u) & SVG_LANES;
}

// the pixel of a share from 0 to 256 of `second` and the rest of `first`
EMBED_INLINE embed_u32 svg_pixels_mixed(embed_u32 first, embed_u32 second, embed_u32 share)
{
    return svg_lanes_packed(svg_lanes_mixed(svg_lanes(first), svg_lanes(second), share));
}

// the whole part of `place`, rounded down, of a place far inside the range of an int
EMBED_INLINE int svg_floor(float place)
{
    const int whole = (int)place;
    return whole - ((place < (float)whole) ? 1 : 0);
}

// the column or the row `whole` of a tile whose last one is `last`: a place past an edge takes the pixel at the edge
EMBED_INLINE embed_word svg_tile_kept(int whole, int last)
{
    const int above = (whole < 0) ? 0 : whole;
    // the place is 0 or more after the first bound
    return (embed_word)((above < last) ? above : last);
}

// The lanes of a tile at the place x, y of the tile, which mixes the four pixels round it. A place past an edge takes
// the pixel at the edge
EMBED_INLINE unsigned long long svg_tile_mixed(const SvgPattern *pattern, float across, float down)
{
    // the place lies on the tile or a step past it, far inside the range of an int
    const float place_x = arith_min_f32(arith_max_f32(across - 0.5f, -1.0f), (float)pattern->width);
    const float place_y = arith_min_f32(arith_max_f32(down - 0.5f, -1.0f), (float)pattern->height);
    const int column = svg_floor(place_x);
    const int row = svg_floor(place_y);
    const int last_x = (int)pattern->width - 1;
    const int last_y = (int)pattern->height - 1;
    // a part of a pixel is a share from 0 to 256
    const embed_u32 share_x = (embed_u32)(((place_x - (float)column) * 256.0f) + 0.5f);
    const embed_u32 share_y = (embed_u32)(((place_y - (float)row) * 256.0f) + 0.5f);
    const embed_u32 *const upper = pattern->tile + (svg_tile_kept(row, last_y) * pattern->width);
    const embed_u32 *const lower = pattern->tile + (svg_tile_kept(row + 1, last_y) * pattern->width);
    const embed_word left = svg_tile_kept(column, last_x);
    const embed_word right = svg_tile_kept(column + 1, last_x);
    const unsigned long long above = svg_lanes_mixed(svg_lanes(upper[left]), svg_lanes(upper[right]), share_x);
    const unsigned long long below = svg_lanes_mixed(svg_lanes(lower[left]), svg_lanes(lower[right]), share_x);
    return svg_lanes_mixed(above, below, share_y);
}

// A pattern to make. It holds the paint, the shape, the id that its paint names, and the box of the shape in its units.
// Then come the transform from those units to the pixels of the paint, and the pattern that the call makes
typedef struct
{
    SvgPaint *paint;
    const Reddo2dSvgShape *shape;
    Reddo2dXmlPiece url;
    const float *box;
    VectorTransform to_pixels;
    SvgPattern *pattern;
} SvgPatternCtx;

// The image of the shape as a smooth pattern through `to_pixels`, and the box that it fills in the units of the shape
// (svg_image.c). The caller gives the cell of the tile back, and a tile of EMBED_NULL draws nothing. The answer is
// REDDO2D_READ, or a refusal of the image as reddo2d_svg_painted gives it
unsigned int svg_image_made(const SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels,
                            SvgPattern *pattern, float *box);
// The pattern that the url names, with its tile painted, for the shape (svg_pattern.c). The caller gives the cell of
// the tile back. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN where the url names no pattern, or a refusal
unsigned int svg_pattern_made(const SvgPatternCtx *args);
// the pixel of the tile under the middle of the pixel x, y of the paint
EMBED_INLINE embed_u32 svg_pattern_color(const SvgPattern *pattern, float x, float y)
{
    const VectorTransform *const inverse = &pattern->inverse;
    const float pixel_x = x + 0.5f;
    const float pixel_y = y + 0.5f;
    const float across = (inverse->scale_x * pixel_x) + (inverse->skew_x * pixel_y) + inverse->move_x;
    const float down = (inverse->skew_y * pixel_x) + (inverse->scale_y * pixel_y) + inverse->move_y;
    if (pattern->smooth == 1u)
    {
        return svg_lanes_packed(svg_tile_mixed(pattern, across, down));
    }
    const float width = (float)pattern->width;
    const float height = (float)pattern->height;
    const float tile_x = across - (width * arith_floor_f32(across / width));
    const float tile_y = down - (height * arith_floor_f32(down / height));
    // a place inside the tile, a whole step past its last pixel at most
    const unsigned int column = (unsigned int)tile_x;
    const unsigned int row = (unsigned int)tile_y;
    const unsigned int place_x = (column < pattern->width) ? column : (pattern->width - 1u);
    const unsigned int place_y = (row < pattern->height) ? row : (pattern->height - 1u);
    return pattern->tile[(place_y * pattern->width) + place_x];
}

#endif
