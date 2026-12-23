// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// includes_raster.c: the pixels that the window draws, and all that the code draws into them. Each blend mixes bytes
// in the colors' own space. The share is from 0 to 255 of the color over what is there, as the page blends its colors.
// A blend works on two channels at a time in one word, and a pixel that it draws stays opaque.
//
// A dot goes down as the page's shader puts down the lattice's dots. Each pixel's share comes in one step from the
// distance of the pixel's middle to the dot's edge. A 4 by 4 ordered threshold below one level of 255 dithers the
// result. Thus a share between two levels goes down as both
#include "raster.h"

#include "../arith/arith.h"
#include "memoria_operor/memoria_operor.h"

int raster_rect_empty(const RasterRectCfg *args)
{
    return (args->rect.width <= 0) || (args->rect.height <= 0);
}

int raster_rect_holds(const RasterRectCfg *args)
{
    return (args->x >= args->rect.x) && (args->y >= args->rect.y) && (args->x < args->rect.x + args->rect.width) &&
           (args->y < args->rect.y + args->rect.height);
}

Rect platform_rect_intersect(const RasterOneCfg *args)
{
    const int left = (args->one.x > args->other.x) ? args->one.x : args->other.x;
    const int top = (args->one.y > args->other.y) ? args->one.y : args->other.y;
    const int one_right = args->one.x + args->one.width;
    const int other_right = args->other.x + args->other.width;
    const int one_bottom = args->one.y + args->one.height;
    const int other_bottom = args->other.y + args->other.height;
    const int right = (one_right < other_right) ? one_right : other_right;
    const int bottom = (one_bottom < other_bottom) ? one_bottom : other_bottom;
    const Rect met = {left, top, right - left, bottom - top};
    return met;
}

// A notch as the raster reads it. It holds the hole that the notch cuts in the work, and the radius that rounds its
// turns. The radius is half of the shorter side at max. Each of its four corners has a point and the edges of the
// work that it is on. Each corner also has the way into the hole from it
typedef struct
{
    Rect hole;
    unsigned int reach;
    int corner_x[4];
    int corner_y[4];
    int on_x[4];
    int on_y[4];
    int into_x[4];
    int into_y[4];
} RasterNotch;

typedef struct
{
    const Raster *raster_read;
    Color background_color;
    Color color;
    unsigned int share;
    Raster *raster;
    int x;
    int y;
    unsigned int reach;
    unsigned int across;
    unsigned int down;
    int at;
    int centre;
    int centre_x_value;
    int centre_y_value;
    int column;
    int row;
    Rect rect;
    unsigned int radius;
    Under background_fill;
    Color text_color;
    unsigned int alpha;
    int toward_x;
    int toward_y;
    Rect work;
    Rect notch_rect;
    RasterNotch *read;
    const RasterNotch *notch;
    unsigned int corner;
    int *centre_x;
    int *centre_y;
    int cover;
    const RasterOutline *lines;
    int *pixel_width;
    Rect inside;
    Under table;
    Under clear;
    int across_i32;
    int width_value;
    int from;
    int to;
    const Rect *holes;
    unsigned int count;
    unsigned int background_u32;
    unsigned int color_u32;
    float share_f32;
    float threshold;
    Rect *on_out;
} RasterRasterCtx;
// The part of the raster a frame writes: its own rectangle, cut to its clip where the clip is not empty. Every
// primitive cuts what it draws to this rectangle
EMBED_INLINE Rect raster_rect(const RasterRasterCtx *args)
{
    // a raster's sides are far inside what an int represents
    const Rect rect = {0, 0, (int)args->raster_read->width, (int)args->raster_read->height};
    const Rect clip = args->raster_read->clip;
    if ((clip.width <= 0) || (clip.height <= 0))
    {
        return rect;
    }
    return EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = clip);
}

// `rect` cut to the raster, into `on_out`, and whether `color` draws anything there. It draws nothing where the cut
// is empty or the color has no alpha
EMBED_INLINE int raster_drawn(const RasterRasterCtx *args)
{
    *args->on_out = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect,
                               .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster_read));
    return !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = *args->on_out) &&
           (ALPHA_OF(args->color) != 0u);
}

unsigned int raster_pitch(const RasterWidthCfg *args)
{
    return (args->width + (RASTER_PITCH - 1u)) & ~(RASTER_PITCH - 1u);
}

int raster_init(const RasterWidthXCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    const unsigned long long bytes = (unsigned long long)width * height * sizeof(Color);
    args->raster->width = width;
    args->raster->height = height;
    args->raster->pages = NULL;
    args->raster->pages_bytes = 0ULL;
    args->raster->positioned = 0ULL;
    // an empty clip lets every write reach the whole raster
    args->raster->clip = (Rect){0, 0, 0, 0};
    args->raster->pixels = args->pixels;
    if ((bytes == 0ULL) || (args->raster->pixels == NULL))
    {
        args->raster->pixels = NULL;
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = args->raster->pixels, .val = 0, .bytes = bytes});
    return 1;
}

// `color` over `background_fill` by `share` of 255, and the pixel stays opaque. One word holds red and blue, each in
// its own sixteen bits, and another word holds green. That is two multiplies a pixel.
// The sum of each lane is the share of the color, plus the rest of the ground, plus half of 255. The sum is below
// 65536. The lane divides by 255 exactly when it adds its own high byte before the shift. The check of the raster
// holds this over each ground, color and share
EMBED_INLINE Color raster_blend(const RasterRasterCtx *args)
{
    if (args->share >= 255u)
    {
        return args->color | 0xff000000u;
    }
    const unsigned int rest = 255u - args->share;
    const unsigned int red_blue =
        ((args->color & 0x00ff00ffu) * args->share) + ((args->background_color & 0x00ff00ffu) * rest) + 0x00800080u;
    const unsigned int green =
        (((args->color >> 8u) & 0xffu) * args->share) + (((args->background_color >> 8u) & 0xffu) * rest) + 0x80u;
    const unsigned int red_blue_out = ((red_blue + ((red_blue >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu;
    const unsigned int green_out = ((green + (green >> 8u)) >> 8u) & 0xffu;
    return 0xff000000u | red_blue_out | (green_out << 8u);
}

// the pixel at x, y of a rectangle known to lie on the raster blended with `color` by `share` of 255
EMBED_INLINE void raster_append(const RasterRasterCtx *args)
{
    // the pixel lies on the raster: its coordinates are not negative
    Color *const at = &args->raster->pixels[((unsigned int)args->y * args->raster->width) + (unsigned int)args->x];
    *at =
        EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = *at, .color = args->color, .share = args->share);
}

void raster_fill(const RasterRectColorCfg *args)
{
    Rect on;
    if (!EMBED_CALL(raster_drawn, RasterRasterCtx, .raster_read = args->raster, .rect = args->rect,
                    .color = args->color, .on_out = &on))
    {
        return;
    }
    const unsigned int alpha = ALPHA_OF(args->color);
    // the rectangle lies on the raster: its coordinates are not negative
    Color *row = &args->raster->pixels[((unsigned int)on.y * args->raster->width) + (unsigned int)on.x];
    if (alpha >= 255u)
    {
        const Color whole = args->color | 0xff000000u;
        for (int y = 0; y < on.height; y += 1)
        {
            for (int x = 0; x < on.width; x += 1)
            {
                row[x] = whole;
            }
            row += args->raster->width;
        }
        return;
    }
    // the lanes of the color by its share, with half of 255 in each, as raster_blend positions them. The fill reads
    // them once. Each pixel adds the lanes of the ground by the rest
    const unsigned int rest = 255u - alpha;
    const unsigned int color_red_blue = ((args->color & 0x00ff00ffu) * alpha) + 0x00800080u;
    const unsigned int color_green = (((args->color >> 8u) & 0xffu) * alpha) + 0x80u;
    for (int y = 0; y < on.height; y += 1)
    {
        for (int x = 0; x < on.width; x += 1)
        {
            const Color background_fill = row[x];
            const unsigned int red_blue = color_red_blue + ((background_fill & 0x00ff00ffu) * rest);
            const unsigned int green = color_green + (((background_fill >> 8u) & 0xffu) * rest);
            const unsigned int red_blue_out = ((red_blue + ((red_blue >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu;
            const unsigned int green_out = ((green + (green >> 8u)) >> 8u) & 0xffu;
            row[x] = 0xff000000u | red_blue_out | (green_out << 8u);
        }
        row += args->raster->width;
    }
}

// the reaches that the arc tables keep, past each corner that a frame rounds at any scale, and the tables. The raster
// makes each table once. The rows and columns of a table are the whole pixels from the center of the arc. Each entry
// is the share of 255 of the pixel inside the arc
#define RASTER_ARC_MAX 47u
static unsigned char s_arc[RASTER_ARC_MAX + 1u][RASTER_ARC_MAX + 1u][RASTER_ARC_MAX + 1u];
static unsigned char s_arc_created[RASTER_ARC_MAX + 1u];

// the share of 255 inside an arc of `reach` of the pixel `across` and `down` whole pixels from its center. It is the
// distance from the middle of the pixel to the arc, clamped, times 255, rounded
EMBED_INLINE unsigned int raster_arc_work(const RasterRasterCtx *args)
{
    const float inside =
        (float)args->reach + 0.5f - arith_hypot_f32((float)args->across + 0.5f, (float)args->down + 0.5f);
    float saved;
    if (inside < 0.0f)
    {
        saved = 0.0f;
    }
    else if (inside > 1.0f)
    {
        saved = 1.0f;
    }
    else
    {
        saved = inside;
    }
    // a share of 255 by a factor from 0 to 1, rounded, is a byte
    return (unsigned int)((255.0f * saved) + 0.5f);
}

unsigned int raster_arc_cover(const RasterReachCfg *args)
{
    if (args->reach > RASTER_ARC_MAX)
    {
        return EMBED_CALL(raster_arc_work, RasterRasterCtx, .reach = args->reach, .across = args->across,
                          .down = args->down);
    }
    if ((args->across > args->reach) || (args->down > args->reach))
    {
        return 0u;
    }
    if (!s_arc_created[args->reach])
    {
        for (unsigned int row = 0u; row <= args->reach; row += 1u)
        {
            for (unsigned int column = 0u; column <= args->reach; column += 1u)
            {
                // a share of 255 is a byte
                s_arc[args->reach][row][column] = (unsigned char)EMBED_CALL(
                    raster_arc_work, RasterRasterCtx, .reach = args->reach, .across = column, .down = row);
            }
        }
        s_arc_created[args->reach] = 1u;
    }
    return s_arc[args->reach][args->down][args->across];
}

// the whole pixels from `centre` to the pixel `at` along one side, on either side of it
EMBED_INLINE unsigned int raster_arc_off(const RasterRasterCtx *args)
{
    // the difference is not negative on the side that the code takes it for
    return (args->at >= args->centre) ? (unsigned int)(args->at - args->centre)
                                      : (unsigned int)(args->centre - args->at - 1);
}

// the share of 255 of the pixel at `column`, `row` inside the arc of `reach` about the pixel corner `centre_x`,
// `centre_y`
EMBED_INLINE unsigned int raster_arc_at(const RasterRasterCtx *args)
{
    unsigned int reach = args->reach;
    return EMBED_CALL(
        raster_reach.arc_cover, RasterReachCfg, .reach = reach,
        .across = EMBED_CALL(raster_arc_off, RasterRasterCtx, .at = args->column, .centre = args->centre_x_value),
        .down = EMBED_CALL(raster_arc_off, RasterRasterCtx, .at = args->row, .centre = args->centre_y_value));
}

// how much of the pixel at x, y of `rect` lies inside the arcs of `radius` at its corners, a share of 255. Away from
// the corners the pixel is whole. In the square of a corner, the table of the arc gives the share
EMBED_INLINE unsigned int raster_corner_cover(const RasterRasterCtx *args)
{
    // the corners' squares are radius by radius, which an int holds
    const int side = (int)args->radius;
    const int left = args->rect.x + side;
    const int right = args->rect.x + args->rect.width - side;
    const int top = args->rect.y + side;
    const int bottom = args->rect.y + args->rect.height - side;
    const int in_left = args->x < left;
    const int in_top = args->y < top;
    if ((!in_left && (args->x < right)) || (!in_top && (args->y < bottom)))
    {
        return 255u;
    }
    return EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = in_left ? left : right,
                      .centre_y_value = in_top ? top : bottom, .reach = args->radius, .column = args->x,
                      .row = args->y);
}

// The line that a rounded fill with a stroke draws. Each edge that meets a rounded corner gets a fill as wide as the
// stroke. The square of each rounded corner gets the share of a pixel inside the outer arc, less the share inside the
// inner arc. The inner arc is one stroke in from the outer arc. It sits on the rectangle one stroke in from each edge
// that the line runs along
static void raster_ring(const RasterRectColorCfg *args)
{
    const unsigned int corners = (args->corners != 0u) ? args->corners : 15u;
    const Rect rect = args->rect;
    // the corners' squares are radius by radius, which an int holds
    const int side = (int)args->radius;
    const int stroke = args->stroke;
    const int top = (corners & (RASTER_CORNER_TOP_LEFT | RASTER_CORNER_TOP_RIGHT)) != 0u;
    const int bottom = (corners & (RASTER_CORNER_BOTTOM_LEFT | RASTER_CORNER_BOTTOM_RIGHT)) != 0u;
    const int left = (corners & (RASTER_CORNER_TOP_LEFT | RASTER_CORNER_BOTTOM_LEFT)) != 0u;
    const int right = (corners & (RASTER_CORNER_TOP_RIGHT | RASTER_CORNER_BOTTOM_RIGHT)) != 0u;
    // each edge runs between the squares of its corners, and on through a corner without a round
    const int from_x = rect.x + (((corners & RASTER_CORNER_TOP_LEFT) != 0u) ? side : 0);
    const int to_x = rect.x + rect.width - (((corners & RASTER_CORNER_TOP_RIGHT) != 0u) ? side : 0);
    const int foot_from_x = rect.x + (((corners & RASTER_CORNER_BOTTOM_LEFT) != 0u) ? side : 0);
    const int foot_to_x = rect.x + rect.width - (((corners & RASTER_CORNER_BOTTOM_RIGHT) != 0u) ? side : 0);
    const int left_from_y = rect.y + (((corners & RASTER_CORNER_TOP_LEFT) != 0u) ? side : 0);
    const int left_to_y = rect.y + rect.height - (((corners & RASTER_CORNER_BOTTOM_LEFT) != 0u) ? side : 0);
    const int right_from_y = rect.y + (((corners & RASTER_CORNER_TOP_RIGHT) != 0u) ? side : 0);
    const int right_to_y = rect.y + rect.height - (((corners & RASTER_CORNER_BOTTOM_RIGHT) != 0u) ? side : 0);
    const Rect edges[4] = {
        {from_x, rect.y, top ? to_x - from_x : 0, stroke},
        {foot_from_x, rect.y + rect.height - stroke, bottom ? foot_to_x - foot_from_x : 0, stroke},
        {rect.x, left_from_y, left ? stroke : 0, left_to_y - left_from_y},
        {rect.x + rect.width - stroke, right_from_y, right ? stroke : 0, right_to_y - right_from_y}};
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = edges[edge],
                   .color = args->color);
    }
    // the inner rectangle: the stroke in from each edge the line runs along
    const Rect inner = {rect.x + (left ? stroke : 0), rect.y + (top ? stroke : 0),
                           rect.width - (left ? stroke : 0) - (right ? stroke : 0),
                           rect.height - (top ? stroke : 0) - (bottom ? stroke : 0)};
    const unsigned int inner_radius = (side > stroke) ? (unsigned int)(side - stroke) : 0u;
    const unsigned int alpha = ALPHA_OF(args->color);
    const unsigned int bits[4] = {RASTER_CORNER_TOP_LEFT, RASTER_CORNER_TOP_RIGHT,
                                  RASTER_CORNER_BOTTOM_LEFT, RASTER_CORNER_BOTTOM_RIGHT};
    const int square_x[4] = {rect.x, rect.x + rect.width - side, rect.x, rect.x + rect.width - side};
    const int square_y[4] = {rect.y, rect.y, rect.y + rect.height - side, rect.y + rect.height - side};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        if ((corners & bits[corner]) == 0u)
        {
            continue;
        }
        const Rect square = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                       .one = (Rect){square_x[corner], square_y[corner], side, side},
                                       .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
        for (int y = square.y; y < square.y + square.height; y += 1)
        {
            for (int x = square.x; x < square.x + square.width; x += 1)
            {
                const unsigned int outer_cover = EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = rect,
                                                            .radius = args->radius, .x = x, .y = y);
                const int within =
                    (x >= inner.x) && (x < inner.x + inner.width) && (y >= inner.y) && (y < inner.y + inner.height);
                const unsigned int inner_cover = within
                                                     ? EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = inner,
                                                                  .radius = inner_radius, .x = x, .y = y)
                                                     : 0u;
                const unsigned int cover = (outer_cover > inner_cover) ? outer_cover - inner_cover : 0u;
                if (cover != 0u)
                {
                    // two shares of 255 multiplied are a share of 255 once divided by 255
                    EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y,
                               .color = args->color, .share = ((alpha * cover) + 127u) / 255u);
                }
            }
        }
    }
}

void raster_round(const RasterRectColorCfg *args)
{
    Rect on;
    if (!EMBED_CALL(raster_drawn, RasterRasterCtx, .raster_read = args->raster, .rect = args->rect,
                    .color = args->color, .on_out = &on))
    {
        return;
    }
    if ((args->stroke > 0) && (args->radius != 0u))
    {
        raster_ring(args);
        return;
    }
    const unsigned int alpha = ALPHA_OF(args->color);
    if (args->radius == 0u)
    {
        raster_rect_color.fill(args);
        return;
    }
    // the loop of the fill fills the rows between the squares of the corners whole. It fills the rows through the
    // squares pixel by pixel, each by its share inside the arcs
    const int side = (int)args->radius;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = (Rect){args->rect.x, args->rect.y + side, args->rect.width, args->rect.height - (2 * side)},
               .color = args->color);
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        if ((y >= args->rect.y + side) && (y < args->rect.y + args->rect.height - side))
        {
            continue;
        }
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            // the fill covers the whole of a pixel in the square of a corner that it does not round
            const int left = x < args->rect.x + side;
            const int right = x >= args->rect.x + args->rect.width - side;
            const int top = y < args->rect.y + side;
            const unsigned int corner = top ? (left ? RASTER_CORNER_TOP_LEFT : RASTER_CORNER_TOP_RIGHT)
                                            : (left ? RASTER_CORNER_BOTTOM_LEFT : RASTER_CORNER_BOTTOM_RIGHT);
            const int square = left || right;
            const int square_retained = square && (args->corners != 0u) && ((args->corners & corner) == 0u);
            const unsigned int cover = square_retained
                                           ? 255u
                                           : EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->rect,
                                                        .radius = args->radius, .x = x, .y = y);
            if (cover != 0u)
            {
                // two shares of 255 multiplied are a share of 255 once divided by 255
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y, .color = args->color,
                           .share = ((alpha * cover) + 127u) / 255u);
            }
        }
    }
}

Color color_over(const RasterCfg *args)
{
    return EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = args->background_color, .color = args->color,
                      .share = ALPHA_OF(args->color));
}

// the pixel of the ground at x, y. That is the pixel of the ground raster where the caller gives one that holds the
// pixel, else the color of the ground
EMBED_INLINE Color raster_under_at(const RasterRasterCtx *args)
{
    int x = args->x;
    int y = args->y;
    if ((args->background_fill.raster == NULL) || (args->background_fill.raster->pixels == NULL) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                    .rect = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->background_fill.raster),
                    .x = x, .y = y))
    {
        return args->background_fill.color;
    }
    // the pixel lies on the ground raster: its coordinates are not negative
    return args->background_fill.raster
        ->pixels[((unsigned int)y * args->background_fill.raster->width) + (unsigned int)x];
}

// the alpha that the grain of the ground gives the pixel at x, y, or 0 where the ground has no grain. The coordinates
// are not negative. The share of the grain at x, y is the byte of the tile there, at the alpha of the grain
// color. It is a rounded share of a byte
EMBED_INLINE unsigned int raster_grain_at(const RasterRasterCtx *args)
{
    if ((args->background_fill.grain == NULL) || (args->background_fill.tile == 0u))
    {
        return 0u;
    }
    const unsigned int positioned =
        args->background_fill
            .grain[(((unsigned int)args->y % args->background_fill.tile) * args->background_fill.tile) +
                   ((unsigned int)args->x % args->background_fill.tile)];
    return ((positioned * ALPHA_OF(args->background_fill.grain_color)) + 127u) / 255u;
}

// the color of the ground at x, y, a pixel on the raster. It is the pixel of the ground with the color over it. Where
// the ground has a grain, the color of the grain goes over that
EMBED_INLINE Color raster_background_at(const RasterRasterCtx *args)
{
    const Color tinted =
        EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = raster_under_at(args),
                   .color = args->background_fill.over, .share = ALPHA_OF(args->background_fill.over));
    const unsigned int grain = raster_grain_at(args);
    return (grain == 0u) ? tinted
                         : EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = tinted,
                                      .color = args->background_fill.grain_color, .share = grain);
}

// a pixel of a pane on the table `background_fill` at x, y: the ground's own pixel with the ink at `alpha`, and the
// grain's color over that
EMBED_INLINE Color raster_pane_at(const RasterRasterCtx *args)
{
    const Color tinted = EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = raster_under_at(args),
                                       .color = args->text_color, .share = args->alpha);
    const unsigned int grain = raster_grain_at(args);
    return (grain == 0u) ? tinted
                         : EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = tinted,
                                      .color = args->background_fill.grain_color, .share = grain);
}

void raster_pane(const RasterRectRadiusBackgroundCfg *args)
{
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on))
    {
        return;
    }
    const int outer_alpha = (int)ALPHA_OF(args->background_fill.over);
    const int alpha_span = (int)ALPHA_OF(args->inner) - outer_alpha;
    // the corners' squares are radius by radius, which an int holds
    const int side = (int)args->radius;
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        const int through_corners = (y < args->rect.y + side) || (y >= args->rect.y + args->rect.height - side);
        if (args->corners_only && !through_corners)
        {
            continue;
        }
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            const int in_corner =
                through_corners && ((x < args->rect.x + side) || (x >= args->rect.x + args->rect.width - side));
            if (args->corners_only && !in_corner)
            {
                continue;
            }
            // the cover is a share of 255 and a byte's span by it, rounded, comes back between the two bytes
            const int cover = in_corner ? (int)EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->rect,
                                                          .radius = args->radius, .x = x, .y = y)
                                        : 255;
            const unsigned int alpha =
                (unsigned int)(outer_alpha + (((alpha_span * cover) + ((alpha_span < 0) ? -127 : 127)) / 255));
            // the pixel lies on the raster: its coordinates are not negative
            args->raster->pixels[((unsigned int)y * args->raster->width) + (unsigned int)x] =
                EMBED_CALL(raster_pane_at, RasterRasterCtx, .background_fill = args->background_fill, .x = x, .y = y,
                           .text_color = args->inner, .alpha = alpha);
        }
    }
}

// the square `work` at a corner of `rect`, rounded by `radius`. The ground goes over the pixels outside the arc
EMBED_INLINE void raster_corner_cut(const RasterRasterCtx *args)
{
    const Rect square = args->work;
    for (int y = square.y; y < square.y + square.height; y += 1)
    {
        for (int x = square.x; x < square.x + square.width; x += 1)
        {
            const unsigned int outside = 255u - EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->rect,
                                                           .radius = args->radius, .x = x, .y = y);
            if (outside != 0u)
            {
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y,
                           .color = EMBED_CALL(raster_background_at, RasterRasterCtx,
                                               .background_fill = args->background_fill, .x = x, .y = y),
                           .share = outside);
            }
        }
    }
}

void raster_corners_cut(const RasterRectRadiusBackgroundCfg *args)
{
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on) || (args->radius == 0u))
    {
        return;
    }
    // the corners' squares, each radius by radius, are where the arcs run
    const int reach = (int)args->radius;
    const Rect squares[4] = {
        {args->rect.x, args->rect.y, reach, reach},
        {args->rect.x + args->rect.width - reach, args->rect.y, reach, reach},
        {args->rect.x, args->rect.y + args->rect.height - reach, reach, reach},
        {args->rect.x + args->rect.width - reach, args->rect.y + args->rect.height - reach, reach, reach}};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        EMBED_CALL(raster_corner_cut, RasterRasterCtx, .raster = args->raster, .rect = args->rect,
                   .radius = args->radius,
                   .work = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = squares[corner], .other = on),
                   .background_fill = args->background_fill);
    }
}

// `notch` read as a hole in `work`, its turns rounded by `radius`: 1, or 0 where nothing of it lies on the work
EMBED_INLINE int raster_notch_read(const RasterRasterCtx *args)
{
    const Rect hole =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->notch_rect, .other = args->work);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = hole))
    {
        return 0;
    }
    // the radius is no more than half the hole's sides, where the turns would meet
    const unsigned int max = (unsigned int)(((hole.width < hole.height) ? hole.width : hole.height) / 2);
    args->read->hole = hole;
    args->read->reach = (args->radius > max) ? max : args->radius;
    const int left_edge = hole.x <= args->work.x;
    const int right_edge = hole.x + hole.width >= args->work.x + args->work.width;
    const int top_edge = hole.y <= args->work.y;
    const int bottom_edge = hole.y + hole.height >= args->work.y + args->work.height;
    const int corner_x[4] = {hole.x, hole.x + hole.width, hole.x, hole.x + hole.width};
    const int corner_y[4] = {hole.y, hole.y, hole.y + hole.height, hole.y + hole.height};
    const int on_x[4] = {left_edge, right_edge, left_edge, right_edge};
    const int on_y[4] = {top_edge, top_edge, bottom_edge, bottom_edge};
    const int into_x[4] = {1, -1, 1, -1};
    const int into_y[4] = {1, 1, -1, -1};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        args->read->corner_x[corner] = corner_x[corner];
        args->read->corner_y[corner] = corner_y[corner];
        args->read->on_x[corner] = on_x[corner];
        args->read->on_y[corner] = on_y[corner];
        args->read->into_x[corner] = into_x[corner];
        args->read->into_y[corner] = into_y[corner];
    }
    return 1;
}

// the square of the fillet at the notch's `corner`, inside the hole at the corner, and the arc's center, the far
// corner of the square
EMBED_INLINE Rect raster_fillet_square(const RasterRasterCtx *args)
{
    int *centre_x = args->centre_x;
    int *centre_y = args->centre_y;
    // the square's side is the radius, which an int holds
    const int side = (int)args->notch->reach;
    const Rect square = {(args->notch->into_x[args->corner] < 0) ? args->notch->corner_x[args->corner] - side
                                                                    : args->notch->corner_x[args->corner],
                            (args->notch->into_y[args->corner] < 0) ? args->notch->corner_y[args->corner] - side
                                                                    : args->notch->corner_y[args->corner],
                            side, side};
    *centre_x = args->notch->corner_x[args->corner] + (args->notch->into_x[args->corner] * side);
    *centre_y = args->notch->corner_y[args->corner] + (args->notch->into_y[args->corner] * side);
    return square;
}

// the square of the turn out at the `corner` of the notch, on one of the edges of the work. The square goes from the
// corner into the work, along the edge away from the hole and in from the edge. The center of the arc is the far
// corner of the square
EMBED_INLINE Rect raster_turn_square(const RasterRasterCtx *args)
{
    int *centre_x = args->centre_x;
    int *centre_y = args->centre_y;
    const int toward_x =
        args->notch->on_y[args->corner] ? -args->notch->into_x[args->corner] : args->notch->into_x[args->corner];
    const int toward_y =
        args->notch->on_x[args->corner] ? -args->notch->into_y[args->corner] : args->notch->into_y[args->corner];
    // the square's side is the radius, which an int holds
    const int side = (int)args->notch->reach;
    const int x = args->notch->corner_x[args->corner];
    const int y = args->notch->corner_y[args->corner];
    const Rect square = {(toward_x < 0) ? x - side : x, (toward_y < 0) ? y - side : y, side, side};
    *centre_x = x + (toward_x * side);
    *centre_y = y + (toward_y * side);
    return square;
}

unsigned int raster_notch_fillets(const RasterRadiusCfg *args)
{
    RasterNotch read;
    if (!EMBED_CALL(raster_notch_read, RasterRasterCtx, .work = args->work, .notch_rect = args->notch,
                    .radius = args->radius, .read = &read) ||
        (read.reach == 0u))
    {
        return 0u;
    }
    unsigned int count = 0u;
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        if (!read.on_x[corner] && !read.on_y[corner])
        {
            int centre_x = 0;
            int centre_y = 0;
            args->squares[count] = EMBED_CALL(raster_fillet_square, RasterRasterCtx, .notch = &read, .corner = corner,
                                              .centre_x = &centre_x, .centre_y = &centre_y);
            count += 1u;
        }
    }
    return count;
}

// the share of the ground that the hole takes at `column`, `row`. It takes all of it, except where a pixel is in one
// of the `count` fillet squares `holes`. There it takes the part inside the arc alone. Each arc of `reach` is about
// its center in `centre_x` and `centre_y`
EMBED_INLINE unsigned int raster_hole_share(const RasterRasterCtx *args)
{
    unsigned int share = 255u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->holes[at], .x = args->column,
                       .y = args->row))
        {
            share = EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = args->centre_x[at],
                               .centre_y_value = args->centre_y[at], .reach = args->reach, .column = args->column,
                               .row = args->row);
        }
    }
    return share;
}

// the turn out at the `corner` of the notch. The ground outside its arc goes over the pixels there
EMBED_INLINE void raster_turn_cut(const RasterRasterCtx *args)
{
    int turn_x = 0;
    int turn_y = 0;
    const Rect square = EMBED_CALL(raster_turn_square, RasterRasterCtx, .notch = args->notch, .corner = args->corner,
                                      .centre_x = &turn_x, .centre_y = &turn_y);
    const Rect turn_on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = square,
                                       .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    for (int row = turn_on.y; row < turn_on.y + turn_on.height; row += 1)
    {
        for (int column = turn_on.x; column < turn_on.x + turn_on.width; column += 1)
        {
            const unsigned int outside =
                255u - EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = turn_x, .centre_y_value = turn_y,
                                  .reach = args->notch->reach, .column = column, .row = row);
            if (outside != 0u)
            {
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = column, .y = row,
                           .color = EMBED_CALL(raster_background_at, RasterRasterCtx,
                                               .background_fill = args->background_fill, .x = column, .y = row),
                           .share = outside);
            }
        }
    }
}

void raster_notch(const RasterRadiusBackgroundCfg *args)
{
    RasterNotch read;
    if (!EMBED_CALL(raster_notch_read, RasterRasterCtx, .work = args->work, .notch_rect = args->notch,
                    .radius = args->radius, .read = &read))
    {
        return;
    }
    // the fillets. At a corner inside the work, the outline turns in round the hole. The square of the radius inside
    // the hole at the corner takes the ground inside the arc alone. The pixels outside the arc stay
    Rect fillet[4];
    int centre_x[4];
    int centre_y[4];
    unsigned int fillets = 0u;
    for (unsigned int corner = 0u; (read.reach > 0u) && (corner < 4u); corner += 1u)
    {
        if (!read.on_x[corner] && !read.on_y[corner])
        {
            fillet[fillets] = EMBED_CALL(raster_fillet_square, RasterRasterCtx, .notch = &read, .corner = corner,
                                         .centre_x = &centre_x[fillets], .centre_y = &centre_y[fillets]);
            fillets += 1u;
        }
    }
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = read.hole,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        for (int column = on.x; column < on.x + on.width; column += 1)
        {
            const unsigned int share =
                EMBED_CALL(raster_hole_share, RasterRasterCtx, .holes = fillet, .count = fillets, .centre_x = centre_x,
                           .centre_y = centre_y, .reach = read.reach, .column = column, .row = row);
            if (share != 0u)
            {
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = column, .y = row,
                           .color = EMBED_CALL(raster_background_at, RasterRasterCtx,
                                               .background_fill = args->background_fill, .x = column, .y = row),
                           .share = share);
            }
        }
    }
    // at a corner on one of the edges of the work, the outline turns out. The square goes into the work along the
    // edge, away from the hole and in from the edge. A corner on two edges is a corner of the work, and the hole takes
    // it whole
    for (unsigned int corner = 0u; (read.reach > 0u) && (corner < 4u); corner += 1u)
    {
        if (read.on_x[corner] != read.on_y[corner])
        {
            EMBED_CALL(raster_turn_cut, RasterRasterCtx, .raster = args->raster, .notch = &read, .corner = corner,
                       .background_fill = args->background_fill);
        }
    }
}

// a line's `color` put at x, y by `cover`, a share of 255, of the color's alpha; a cover below none puts nothing
EMBED_INLINE void raster_line_append(const RasterRasterCtx *args)
{
    // the cover is not negative past the test, and two shares of 255 multiplied are a share of 255 once divided by 255
    const unsigned int share =
        (args->cover <= 0) ? 0u : ((ALPHA_OF(args->color) * (unsigned int)args->cover) + 127u) / 255u;
    if (share != 0u)
    {
        EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = args->x, .y = args->y,
                   .color = args->color, .share = share);
    }
}

// the color and the width of the line of the edge `notch` reaches, the head's before the foot's before the left's
// before the right's. The right's where it reaches none
EMBED_INLINE Color raster_notch_line(const RasterRasterCtx *args)
{
    int *pixel_width = args->pixel_width;
    if (args->notch->on_y[0])
    {
        *pixel_width = args->lines->top_width;
        return args->lines->top;
    }
    if (args->notch->on_y[2])
    {
        *pixel_width = args->lines->bottom_width;
        return args->lines->bottom;
    }
    if (args->notch->on_x[0])
    {
        *pixel_width = args->lines->left_width;
        return args->lines->left;
    }
    *pixel_width = args->lines->right_width;
    return args->lines->right;
}

// the corner `corner` of the work, top left, top right, bottom left or bottom right. The square of the radius at it
// gets each pixel cut to the `clear` ground outside the arc of `inside`. That arc has a radius one pixel less than the
// radius. The line of the nearer edge goes between that arc and the arc of the work. Outside the arc of the work, the
// pixels get the `table`
EMBED_INLINE void raster_corner_outline(const RasterRasterCtx *args)
{
    // the square's side is the radius, which an int holds
    const int side = (int)args->radius;
    const int at_right = (args->corner & 1u) != 0u;
    const int at_bottom = args->corner >= 2u;
    const Rect square = {at_right ? args->work.x + args->work.width - side : args->work.x,
                            at_bottom ? args->work.y + args->work.height - side : args->work.y, side, side};
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = square,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    const unsigned int inner_radius = (args->radius > 0u) ? args->radius - 1u : 0u;
    const Color across = at_bottom ? args->lines->bottom : args->lines->top;
    const Color down = at_right ? args->lines->right : args->lines->left;
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            const unsigned int outer = EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->work,
                                                  .radius = args->radius, .x = x, .y = y);
            const unsigned int inner =
                EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->inside, .x = x, .y = y)
                    ? EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->inside, .radius = inner_radius,
                                 .x = x, .y = y)
                    : 0u;
            EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y,
                       .color = EMBED_CALL(raster_background_at, RasterRasterCtx, .background_fill = args->clear,
                                           .x = x, .y = y),
                       .share = 255u - inner);
            // the nearer edge's line: how far the pixel's middle is in from the edge across and the edge down, in
            // half pixels
            const int from_across =
                at_bottom ? (2 * (args->work.y + args->work.height - y)) - 1 : (2 * (y - args->work.y)) + 1;
            const int from_down =
                at_right ? (2 * (args->work.x + args->work.width - x)) - 1 : (2 * (x - args->work.x)) + 1;
            // the shares are bytes
            EMBED_CALL(raster_line_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y,
                       .color = (from_across <= from_down) ? across : down, .cover = (int)outer - (int)inner);
            EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y,
                       .color = EMBED_CALL(raster_background_at, RasterRasterCtx, .background_fill = args->table,
                                           .x = x, .y = y),
                       .share = 255u - outer);
        }
    }
}

// whether the hole `rect` reaches the work's edge at `at`, its head or its foot where `across_i32`, else its left or
// its right
EMBED_INLINE int raster_hole_reaches(const RasterRasterCtx *args)
{
    const Rect hole = args->rect;
    const Rect work = args->work;
    if (args->across_i32)
    {
        return (args->at == work.y) ? (hole.y <= work.y) : ((hole.y + hole.height) >= (work.y + work.height));
    }
    return (args->at == work.x) ? (hole.x <= work.x) : ((hole.x + hole.width) >= (work.x + work.width));
}

// the line of an edge, between the corners of the work, `from` to `to` along the edge. The line leaves out the span of
// each of the `count` holes that reach the edge, grown by the radius on each side. There the line turns out round
// them
static void raster_edge_line(const RasterRasterCtx *args)
{
    Raster *raster = args->raster;
    Color color = args->color;
    // the holes' spans along the edge, each grown by the radius, which an int holds
    const int side = (int)args->radius;
    int low[4];
    int high[4];
    unsigned int spans = 0u;
    for (unsigned int hole = 0u; (hole < args->count) && (spans < 4u); hole += 1u)
    {
        if (!EMBED_CALL(raster_hole_reaches, RasterRasterCtx, .rect = args->holes[hole], .work = args->work,
                        .at = args->at, .across_i32 = args->across_i32))
        {
            continue;
        }
        low[spans] = (args->across_i32 ? args->holes[hole].x : args->holes[hole].y) - side;
        high[spans] = (args->across_i32 ? args->holes[hole].x + args->holes[hole].width
                                        : args->holes[hole].y + args->holes[hole].height) +
                      side;
        spans += 1u;
    }
    // the line positioned piece by piece: from each point along the edge to the next hole's span, then from that span's end
    int begin = args->from;
    while (begin < args->to)
    {
        int end = args->to;
        int next = args->to;
        for (unsigned int span = 0u; span < spans; span += 1u)
        {
            if ((high[span] > begin) && (low[span] < end))
            {
                end = (low[span] > begin) ? low[span] : begin;
                next = (high[span] < next) ? high[span] : next;
            }
        }
        if (end > begin)
        {
            const Rect piece = args->across_i32 ? (Rect){begin, args->at, end - begin, args->width_value}
                                                   : (Rect){args->at, begin, args->width_value, end - begin};
            EMBED_CALL(
                raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = piece, .other = args->work),
                .color = color);
        }
        begin = (next > begin) ? next : begin + 1;
    }
}

// the fillet at the `corner` of the notch. The `table` goes inside its arc, and the line of `color`, `width_value`
// pixels wide, goes outside it. The square grows by the width of the line on its sides at the corner
EMBED_INLINE void raster_fillet_outline(const RasterRasterCtx *args)
{
    Raster *raster = args->raster;
    const int pixel_width = args->width_value;
    const unsigned int corner = args->corner;
    int centre_x = 0;
    int centre_y = 0;
    const Rect square = EMBED_CALL(raster_fillet_square, RasterRasterCtx, .notch = args->notch, .corner = corner,
                                      .centre_x = &centre_x, .centre_y = &centre_y);
    const Rect grown = {(args->notch->into_x[corner] > 0) ? square.x - pixel_width : square.x,
                           (args->notch->into_y[corner] > 0) ? square.y - pixel_width : square.y,
                           square.width + pixel_width, square.height + pixel_width};
    const Rect on =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = grown, .other = args->work),
                   .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = raster));
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            const unsigned int inside =
                EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = centre_x, .centre_y_value = centre_y,
                           .reach = args->notch->reach, .column = x, .row = y);
            if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = square, .x = x, .y = y))
            {
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = raster, .x = x, .y = y,
                           .color = EMBED_CALL(raster_background_at, RasterRasterCtx, .background_fill = args->table,
                                               .x = x, .y = y),
                           .share = inside);
            }
            // the line's width is far inside what an unsigned int represents, and the shares are bytes
            EMBED_CALL(raster_line_append, RasterRasterCtx, .raster = raster, .x = x, .y = y, .color = args->color,
                       .cover = (int)EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = centre_x,
                                                .centre_y_value = centre_y,
                                                .reach = args->notch->reach + (unsigned int)pixel_width, .column = x,
                                                .row = y) -
                                (int)inside);
        }
    }
}

// the turn out at the notch's `corner` positioned: the `table` outside its arc, and the line of `color` inside it, within
// its width, `width_value` pixels, of it
EMBED_INLINE void raster_turn_outline(const RasterRasterCtx *args)
{
    Raster *raster = args->raster;
    const int pixel_width = args->width_value;
    int centre_x = 0;
    int centre_y = 0;
    const Rect square = EMBED_CALL(raster_turn_square, RasterRasterCtx, .notch = args->notch, .corner = args->corner,
                                      .centre_x = &centre_x, .centre_y = &centre_y);
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = square,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = raster));
    const unsigned int inner =
        (args->notch->reach > (unsigned int)pixel_width) ? args->notch->reach - (unsigned int)pixel_width : 0u;
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            const unsigned int inside =
                EMBED_CALL(raster_arc_at, RasterRasterCtx, .centre_x_value = centre_x, .centre_y_value = centre_y,
                           .reach = args->notch->reach, .column = x, .row = y);
            EMBED_CALL(raster_append, RasterRasterCtx, .raster = raster, .x = x, .y = y,
                       .color = EMBED_CALL(raster_background_at, RasterRasterCtx, .background_fill = args->table,
                                           .x = x, .y = y),
                       .share = 255u - inside);
            // the shares are bytes
            EMBED_CALL(raster_line_append, RasterRasterCtx, .raster = raster, .x = x, .y = y, .color = args->color,
                       .cover = (int)inside - (int)EMBED_CALL(raster_arc_at, RasterRasterCtx,
                                                              .centre_x_value = centre_x, .centre_y_value = centre_y,
                                                              .reach = inner, .column = x, .row = y));
        }
    }
}

// the lines that bend round the hole of `notch`. The table goes inside the arc of each fillet and outside the arc of
// each turn. The line of the edge that the hole reaches goes along the sides of the hole inside the work, round the
// fillets and the turns
EMBED_INLINE void raster_notch_outline(const RasterRasterCtx *args)
{
    Raster *raster = args->raster;
    int pixel_width = 0;
    const Color color = EMBED_CALL(raster_notch_line, RasterRasterCtx, .notch = args->notch, .lines = args->lines,
                                      .pixel_width = &pixel_width);
    // the square's side is the radius, which an int holds
    const int side = (int)args->notch->reach;
    const Rect hole = args->notch->hole;
    for (unsigned int corner = 0u; (args->notch->reach > 0u) && (corner < 4u); corner += 1u)
    {
        if (!args->notch->on_x[corner] && !args->notch->on_y[corner])
        {
            EMBED_CALL(raster_fillet_outline, RasterRasterCtx, .raster = raster, .notch = args->notch, .corner = corner,
                       .work = args->work, .table = args->table, .color = color, .width_value = pixel_width);
        }
        else if (args->notch->on_x[corner] != args->notch->on_y[corner])
        {
            EMBED_CALL(raster_turn_outline, RasterRasterCtx, .raster = raster, .notch = args->notch, .corner = corner,
                       .table = args->table, .color = color, .width_value = pixel_width);
        }
    }
    // the hole's sides inside the work, each a stretch of the line just outside the hole between its corners' arcs
    if (!args->notch->on_x[0])
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(
                       raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){hole.x - pixel_width, hole.y + side, pixel_width, hole.height - (2 * side)},
                       .other = args->work),
                   .color = color);
    }
    if (!args->notch->on_x[1])
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(
                       raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){hole.x + hole.width, hole.y + side, pixel_width, hole.height - (2 * side)},
                       .other = args->work),
                   .color = color);
    }
    if (!args->notch->on_y[0])
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(
                       raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){hole.x + side, hole.y - pixel_width, hole.width - (2 * side), pixel_width},
                       .other = args->work),
                   .color = color);
    }
    if (!args->notch->on_y[2])
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(
                       raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){hole.x + side, hole.y + hole.height, hole.width - (2 * side), pixel_width},
                       .other = args->work),
                   .color = color);
    }
}

void raster_outline(const RasterRadiusWorkCfg *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->work,
                                      .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster))))
    {
        return;
    }
    // the work's corners, each unless a hole takes it whole
    const int corner_x[4] = {args->work.x, args->work.x + args->work.width - 1, args->work.x,
                             args->work.x + args->work.width - 1};
    const int corner_y[4] = {args->work.y, args->work.y, args->work.y + args->work.height - 1,
                             args->work.y + args->work.height - 1};
    for (unsigned int corner = 0u; (args->radius > 0u) && (corner < 4u); corner += 1u)
    {
        int reserved = 0;
        for (unsigned int hole = 0u; hole < args->count; hole += 1u)
        {
            reserved = reserved || EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->holes[hole],
                                              .x = corner_x[corner], .y = corner_y[corner]);
        }
        if (!reserved)
        {
            EMBED_CALL(raster_corner_outline, RasterRasterCtx, .raster = args->raster, .work = args->work,
                       .inside = args->inside, .radius = args->radius, .lines = args->lines, .corner = corner,
                       .table = args->table, .clear = args->clear);
        }
    }
    // the lines along the edges between the corners
    // the radius is far inside what an int represents
    const int side = (int)args->radius;
    EMBED_CALL(raster_edge_line, RasterRasterCtx, .raster = args->raster, .work = args->work, .radius = args->radius,
               .across_i32 = 1, .at = args->work.y, .width_value = args->lines->top_width, .color = args->lines->top,
               .from = args->work.x + side, .to = args->work.x + args->work.width - side, .holes = args->holes,
               .count = args->count);
    EMBED_CALL(raster_edge_line, RasterRasterCtx, .raster = args->raster, .work = args->work, .radius = args->radius,
               .across_i32 = 1, .at = args->work.y + args->work.height - args->lines->bottom_width,
               .width_value = args->lines->bottom_width, .color = args->lines->bottom, .from = args->work.x + side,
               .to = args->work.x + args->work.width - side, .holes = args->holes, .count = args->count);
    EMBED_CALL(raster_edge_line, RasterRasterCtx, .raster = args->raster, .work = args->work, .radius = args->radius,
               .across_i32 = 0, .at = args->work.x, .width_value = args->lines->left_width, .color = args->lines->left,
               .from = args->work.y + side, .to = args->work.y + args->work.height - side, .holes = args->holes,
               .count = args->count);
    EMBED_CALL(raster_edge_line, RasterRasterCtx, .raster = args->raster, .work = args->work, .radius = args->radius,
               .across_i32 = 0, .at = args->work.x + args->work.width - args->lines->right_width,
               .width_value = args->lines->right_width, .color = args->lines->right, .from = args->work.y + side,
               .to = args->work.y + args->work.height - side, .holes = args->holes, .count = args->count);
    // each hole's turns and the line round it
    for (unsigned int hole = 0u; hole < args->count; hole += 1u)
    {
        RasterNotch read;
        if (EMBED_CALL(raster_notch_read, RasterRasterCtx, .work = args->work, .notch_rect = args->holes[hole],
                       .radius = args->radius, .read = &read))
        {
            EMBED_CALL(raster_notch_outline, RasterRasterCtx, .raster = args->raster, .work = args->work,
                       .notch = &read, .lines = args->lines, .table = args->table);
        }
    }
}

void raster_line(const RasterColorX0Cfg *args)
{
    const Rect whole = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster);
    const Rect on =
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->clip)
            ? whole
            : EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->clip, .other = whole);
    // a line with both ends past one side of the clip draws nothing
    const int misses = ((args->x0 < on.x) && (args->x1 < on.x)) || ((args->y0 < on.y) && (args->y1 < on.y)) ||
                       ((args->x0 >= on.x + on.width) && (args->x1 >= on.x + on.width)) ||
                       ((args->y0 >= on.y + on.height) && (args->y1 >= on.y + on.height));
    if (misses)
    {
        return;
    }
    const unsigned int alpha = ALPHA_OF(args->color);
    const int step_x = (args->x1 > args->x0) ? 1 : -1;
    const int step_y = (args->y1 > args->y0) ? 1 : -1;
    const int span_x = (args->x1 > args->x0) ? (args->x1 - args->x0) : (args->x0 - args->x1);
    const int span_y = (args->y1 > args->y0) ? (args->y1 - args->y0) : (args->y0 - args->y1);
    int error = span_x - span_y;
    int x = args->x0;
    int y = args->y0;
    for (;;)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = on, .x = x, .y = y))
        {
            EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = x, .y = y, .color = args->color,
                       .share = alpha);
        }
        if ((x == args->x1) && (y == args->y1))
        {
            return;
        }
        const int twice = 2 * error;
        if (twice > -span_y)
        {
            error -= span_y;
            x += step_x;
        }
        if (twice < span_x)
        {
            error += span_x;
            y += step_y;
        }
    }
}

void raster_mask(const RasterXYColorCfg *args)
{
    // a mask's sides are far inside what an int represents
    const Rect positioned = {args->x, args->y, (int)args->mask_bits->width, (int)args->mask_bits->height};
    Rect on;
    if (!EMBED_CALL(raster_drawn, RasterRasterCtx, .raster_read = args->raster,
                    .rect =
                        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = positioned, .other = args->clip),
                    .color = args->color, .on_out = &on))
    {
        return;
    }
    const unsigned int alpha = ALPHA_OF(args->color);
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        // the row and column inside the mask are not negative, because the drawn rectangle lies inside it
        const unsigned char *const cover =
            args->mask_bits->cover + ((unsigned int)(row - args->y) * args->mask_bits->width);
        for (int column = on.x; column < on.x + on.width; column += 1)
        {
            const unsigned int share = cover[(unsigned int)(column - args->x)];
            if (share != 0u)
            {
                // two shares of 255 multiplied are a share of 255 once divided by 255
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = column, .y = row,
                           .color = args->color, .share = ((share * alpha) + 127u) / 255u);
            }
        }
    }
}

void raster_lanes_layout(const RasterWidthXCfg *args)
{
    // a picture's sides are far inside what an int represents
    const Rect positioned = {args->x, args->y, (int)args->width, (int)args->height};
    const Rect on =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = positioned, .other = args->clip),
                   .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on))
    {
        return;
    }
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        // the row and column inside the picture are not negative, because the rectangle lies inside it. The pixel lies
        // on the raster, and its coordinates are not negative
        const unsigned int from = ((unsigned int)(row - args->y) * args->width) + (unsigned int)(on.x - args->x);
        const unsigned int *const text_color_red_blue = args->red_blue + from;
        const unsigned int *const text_color_green = args->green + from;
        const unsigned int *const saved = args->rest + from;
        Color *const out = &args->raster->pixels[((unsigned int)row * args->raster->width) + (unsigned int)on.x];
        // the row's width is not negative
        for (unsigned int px = 0u; px < (unsigned int)on.width; px += 1u)
        {
            const Color background_fill = out[px];
            const unsigned int lanes = text_color_red_blue[px] + ((background_fill & 0x00ff00ffu) * saved[px]);
            const unsigned int lane_at = text_color_green[px] + (((background_fill >> 8u) & 0xffu) * saved[px]);
            out[px] = 0xff000000u | (((lanes + ((lanes >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu) |
                      ((((lane_at + (lane_at >> 8u)) >> 8u) & 0xffu) << 8u);
        }
    }
}

void raster_stencil(const RasterXYColorCfg *args)
{
    const unsigned long long pixels = (unsigned long long)args->mask_bits->width * args->mask_bits->height;
    const unsigned int max = (args->raster->width * args->raster->height < pixels)
                                  ? args->raster->width * args->raster->height
                                  : (unsigned int)pixels;
    for (unsigned int at = 0u; at < max; at += 1u)
    {
        args->raster->pixels[at] = ((Color)args->mask_bits->cover[at] << 24u) | (args->color & 0x00ffffffu);
    }
}

unsigned int raster_row_cover(const RasterWidthCfg *args)
{
    int *x = args->x_pointer;
    *x = 0;
    if ((args->right <= args->left) || (args->width == 0u))
    {
        return 0u;
    }
    const long long span = (long long)args->right - (long long)args->left;
    const int first = (args->left < 0) ? 0 : (args->left >> 16);
    const int ends = (int)(((long long)args->right + 65535LL) >> 16);
    // the raster's width is far inside what an int represents
    const int end = (ends > (int)args->raster_width) ? (int)args->raster_width : ends;
    if (end <= first)
    {
        return 0u;
    }
    *x = first;
    // the count of pixels is not negative, because past is past first
    const unsigned int count = (unsigned int)(end - first);
    if (args->out == NULL)
    {
        return count;
    }
    // how much of the row a whole pixel takes, in bytes of the row with sixteen bits of fraction, and one over it with
    // forty. The code finds each once for the row. The share of a pixel is the cover of the row, summed along the part
    // of it on the pixel, times that one over. There is no division per pixel
    const long long whole = (((long long)args->width << 16) << 16) / span;
    const long long over = (1LL << 40) / whole;
    const long long stop_position = (long long)args->width << 16;
    long long place =
        (first == (args->left >> 16)) ? 0LL : ((((long long)first << 16) - (long long)args->left) * whole) >> 16;
    unsigned int at = (unsigned int)(place >> 16);
    for (unsigned int pixel = 0u; pixel < count; pixel += 1u)
    {
        const long long end_word = (((long long)first + (long long)pixel + 1LL) << 16);
        const long long worked =
            (((end_word > (long long)args->right) ? (long long)args->right : end_word) - (long long)args->left) *
                whole >>
            16;
        const long long stop = (worked > stop_position) ? stop_position : worked;
        long long area = 0LL;
        while (place < stop)
        {
            const long long next = ((long long)at + 1LL) << 16;
            const long long upto = (next < stop) ? next : stop;
            area += (long long)args->cover[at] * (upto - place);
            place = upto;
            at += (upto == next) ? 1u : 0u;
        }
        // a mean of bytes, rounded, is a share of 255
        args->out[pixel] = (unsigned char)(((area * over) + (1LL << 39)) >> 40);
    }
    return count;
}

void raster_span_layout(const RasterXYColorCountCfg *args)
{
    const unsigned int alpha = ALPHA_OF(args->color);
    // the raster's sides are far inside what an int represents, and a span made for the raster lies inside its width
    if ((args->y < 0) || (args->y >= (int)args->raster->height) || (alpha == 0u))
    {
        return;
    }
    Color *const out = &args->raster->pixels[((unsigned int)args->y * args->raster->width) + (unsigned int)args->x];
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (args->cover[at] != 0u)
        {
            out[at] = EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = out[at], .color = args->color,
                                 .share = ((args->cover[at] * alpha) + 127u) / 255u);
        }
    }
}

void raster_stenciled_over(const RasterXYCfg *args)
{
    // the mask's sides are far inside what an int represents
    Rect on;
    if (!EMBED_CALL(raster_drawn, RasterRasterCtx, .raster_read = args->picture,
                    .rect = (Rect){args->x, args->y, (int)args->mask_bits->width, (int)args->mask_bits->height},
                    .color = args->color, .on_out = &on))
    {
        return;
    }
    const unsigned int alpha = ALPHA_OF(args->color);
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        // the row and column inside the mask are not negative, because the drawn rectangle lies inside it
        const unsigned char *const cover =
            args->mask_bits->cover + ((unsigned int)(row - args->y) * args->mask_bits->width);
        for (int column = on.x; column < on.x + on.width; column += 1)
        {
            const unsigned int positioned = ((cover[(unsigned int)(column - args->x)] * alpha) + 127u) / 255u;
            if (positioned != 0u)
            {
                Color *const at =
                    &args->picture->pixels[((unsigned int)row * args->picture->width) + (unsigned int)column];
                const Color had = *at;
                const unsigned int saved = ((ALPHA_OF(had) * (255u - positioned)) + 127u) / 255u;
                const unsigned int total = positioned + saved;
                // the two shares of a channel over their sum, rounded, are a byte
                *at = RGBA(
                    ((RED_OF(args->color) * positioned) + (RED_OF(had) * saved) + (total / 2u)) / total,
                    ((GREEN_OF(args->color) * positioned) + (GREEN_OF(had) * saved) + (total / 2u)) / total,
                    ((BLUE_OF(args->color) * positioned) + (BLUE_OF(had) * saved) + (total / 2u)) / total, total);
            }
        }
    }
}

void raster_picture_layout(const RasterXCfg *args)
{
    // the picture's sides are far inside what an int represents
    const Rect on =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){args->x, args->y, (int)args->picture_read->width, (int)args->picture_read->height},
                   .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on) || (args->opacity == 0u))
    {
        return;
    }
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        // the row and column inside the picture are not negative, because the rectangle lies inside it
        const Color *const from =
            args->picture_read->pixels + ((unsigned int)(row - args->y) * args->picture_read->width);
        for (int column = on.x; column < on.x + on.width; column += 1)
        {
            const Color pixel = from[(unsigned int)(column - args->x)];
            const unsigned int share = ((ALPHA_OF(pixel) * args->opacity) + 127u) / 255u;
            if (share != 0u)
            {
                EMBED_CALL(raster_append, RasterRasterCtx, .raster = args->raster, .x = column, .y = row,
                           .color = pixel, .share = share);
            }
        }
    }
}

unsigned int raster_order(const RasterRectCfg *args)
{
    // a coordinate's low bits read the same whatever its sign
    const unsigned int across = (unsigned int)args->x;
    const unsigned int down = (unsigned int)args->y;
    return ((across & 1u) << 3u) | ((down & 1u) << 2u) | (((across >> 1u) & 1u) << 1u) | ((down >> 1u) & 1u);
}

// One pixel's square in 32.32 fixed point: 2^32
#define RASTER_DOT_ONE_SQUARED 4294967296LL
// The common denominator of the levels of a dot, 255 * 2^21. A share in 2^-16 of the cover of a pixel and of 1/255 of
// the ink holds whole over it. A dither threshold in 1/32 of a level holds whole over it too
#define RASTER_DOT_DENOMINATOR (255LL << 21)

typedef struct
{
    unsigned int color;
    unsigned int background;
    unsigned int ink;
    embed_i64 inside;
    int x;
    int y;
} RasterDotCtx;

// One channel of the pixel of a dot, from 0 to 255. It is the arithmetic of the float dot, whole over
// RASTER_DOT_DENOMINATOR. `inside` is radius + 0.5 less the distance, in 16.16, and above 0.
//
// The cover is `inside` to at max one pixel. The share is the cover by the ink over 255. The threshold is the order
// less 7.5, over 16. The level is the color by the share plus the threshold, in 0 to 255, plus the ground by what the
// share leaves of it. The level rounds once
EMBED_INLINE unsigned int raster_dot_level(const RasterDotCtx *args)
{
    const embed_i64 cover = (args->inside > 65536) ? 65536 : args->inside;
    // the share by 255 * 2^16, and the threshold by 32
    const embed_i64 share = cover * (embed_i64)args->ink;
    const embed_i64 threshold = (2 * (embed_i64)raster_order(&(RasterRectCfg){.x = args->x, .y = args->y})) - 15;
    // the share's alpha, 255 * share + threshold, and the color's part, color * share + threshold, both over the
    // denominator
    const embed_i64 alpha = (share * 32) + (threshold * 65536);
    const embed_i64 positioned = ((embed_i64)args->color * share * 32) + (threshold * 255 * 65536);
    const embed_i64 alpha_within =
        (alpha < 0) ? 0 : ((alpha > RASTER_DOT_DENOMINATOR) ? RASTER_DOT_DENOMINATOR : alpha);
    const embed_i64 within =
        (positioned < 0) ? 0 : ((positioned > 255 * RASTER_DOT_DENOMINATOR) ? 255 * RASTER_DOT_DENOMINATOR : positioned);
    const embed_i64 level = within + ((embed_i64)args->background * (RASTER_DOT_DENOMINATOR - alpha_within));
    if (level >= 255 * RASTER_DOT_DENOMINATOR)
    {
        return 255u;
    }
    // One round to the nearest level. The shift and the division by the constant 255 are two floors of the one
    // quotient. Two floors of a positive quotient give the floor of the whole
    return (unsigned int)(((level + (RASTER_DOT_DENOMINATOR / 2)) >> 21) / 255);
}

void raster_grain(const RasterRectRadiusCfg *args)
{
    const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect,
                                  .other = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on) || (args->tile == 0u))
    {
        return;
    }
    const Color grain_color = args->color;
    // the squares of the corners are radius by radius, which an int holds. A row through them reads the share of each
    // pixel inside the arcs. Each other row positions the grain whole
    const int side = (int)args->radius;
    for (int y = on.y; y < on.y + on.height; y += 1)
    {
        // the pixel lies on the raster, and its coordinates are not negative. The code reads the row of the tile and its
        // first column once a row. It then counts the column on, and wraps at the side of the tile
        const unsigned char *const tile_row = args->alpha + (((unsigned int)y % args->tile) * args->tile);
        unsigned int column = (unsigned int)on.x % args->tile;
        const int through_corners =
            (side > 0) && ((y < args->rect.y + side) || (y >= args->rect.y + args->rect.height - side));
        Color *pixel = &args->raster->pixels[((unsigned int)y * args->raster->width) + (unsigned int)on.x];
        for (int x = on.x; x < on.x + on.width; x += 1)
        {
            unsigned int grain = tile_row[column];
            column = (column + 1u == args->tile) ? 0u : column + 1u;
            if ((grain != 0u) && through_corners)
            {
                // two shares of 255 multiplied are a share of 255 once divided by 255
                grain = ((grain * EMBED_CALL(raster_corner_cover, RasterRasterCtx, .rect = args->rect,
                                             .radius = args->radius, .x = x, .y = y)) +
                         127u) /
                        255u;
            }
            if (grain != 0u)
            {
                // the grain's share at the grain color's alpha, a byte's share of a byte rounded
                *pixel = EMBED_CALL(raster_blend, RasterRasterCtx, .background_color = *pixel, .color = grain_color,
                                    .share = ((grain * ALPHA_OF(grain_color)) + 127u) / 255u);
            }
            pixel += 1;
        }
    }
}

void raster_dot(const RasterColorCfg *args)
{
    // the dot's ink is its color's alpha, from 0 to 255
    const unsigned int ink = ALPHA_OF(args->color);
    const float reach = args->radius_f32 + 1.0f;
    // the square about the dot, its sides whole pixels, is far inside what an int represents
    const int left = (int)arith_floor_f32(args->x_f32 - reach);
    const int top = (int)arith_floor_f32(args->y_f32 - reach);
    const Rect square = {left, top, (int)arith_ceil_f32(args->x_f32 + reach) - left + 1,
                            (int)arith_ceil_f32(args->y_f32 + reach) - top + 1};
    const Rect whole = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster);
    const Rect on = EMBED_CALL(
        raster_one.rect_intersect, RasterOneCfg, .one = square,
        .other = EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->clip)
                     ? whole
                     : EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->clip, .other = whole));
    if ((ink == 0u) || EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on))
    {
        return;
    }
    // The center and the edge are in 16.16 fixed point. A float position below 2^11 holds at max 13 fraction bits.
    // The scale by 2^16 is then exact. The edge is radius + 0.5, as the float dot adds it
    const embed_i64 center_x = (embed_i64)(args->x_f32 * 65536.0f);
    const embed_i64 center_y = (embed_i64)(args->y_f32 * 65536.0f);
    const embed_i64 edge = (embed_i64)((args->radius_f32 + 0.5f) * 65536.0f);
    // a squared distance in 32.32 at or past the edge's square gives no cover, and needs no root
    const embed_i64 edge_squared = edge * edge;
    for (int row = on.y; row < on.y + on.height; row += 1)
    {
        const embed_i64 down = ((embed_i64)row * 65536) + 32768 - center_y;
        const embed_i64 across = ((embed_i64)on.x * 65536) + 32768 - center_x;
        // The squared distance along the row is a quadratic in the column. Two adds step it to the next pixel: the
        // first difference is 2 * across * 2^16 + 2^32, and the second difference is 2^33
        embed_i64 distance_squared = (across * across) + (down * down);
        embed_i64 step = (2 * across * 65536) + RASTER_DOT_ONE_SQUARED;
        // the pixel lies on the raster: its coordinates are not negative
        Color *at = &args->raster->pixels[((unsigned int)row * args->raster->width) + (unsigned int)on.x];
        for (int column = on.x; column < on.x + on.width; column += 1)
        {
            if (distance_squared < edge_squared)
            {
                // The whole root of the exact 32.32 square is the distance in 16.16, down to 2^-16 of a pixel. Explicit
                // casts read the square, a sum of squares, as unsigned, and its root, below 2^32, as signed
                const embed_i64 inside = edge - (embed_i64)arith_root_whole((embed_u64)distance_squared);
                if (inside > 0)
                {
                    const Color ground = *at;
                    *at = FORMATS_RGB(EMBED_CALL(raster_dot_level, RasterDotCtx, .color = RED_OF(args->color),
                                             .background = RED_OF(ground), .ink = ink, .inside = inside,
                                             .x = column, .y = row),
                                  EMBED_CALL(raster_dot_level, RasterDotCtx, .color = GREEN_OF(args->color),
                                             .background = GREEN_OF(ground), .ink = ink, .inside = inside,
                                             .x = column, .y = row),
                                  EMBED_CALL(raster_dot_level, RasterDotCtx, .color = BLUE_OF(args->color),
                                             .background = BLUE_OF(ground), .ink = ink, .inside = inside,
                                             .x = column, .y = row));
                }
            }
            distance_squared += step;
            step += 2 * RASTER_DOT_ONE_SQUARED;
            at += 1;
        }
    }
}

unsigned int raster_stamp_made(const RasterStampCfg *args)
{
    // the square about the dot, as raster_dot takes it, about a center in the pixel at 0, 0. Its sides are a few
    // pixels, far inside an int
    const float reach = args->radius_f32 + 1.0f;
    const int left = (int)arith_floor_f32(args->x_f32 - reach);
    const int top = (int)arith_floor_f32(args->y_f32 - reach);
    const int right = (int)arith_ceil_f32(args->x_f32 + reach);
    const int bottom = (int)arith_ceil_f32(args->y_f32 + reach);
    // the center and the edge in 16.16 fixed point, as raster_dot holds them
    const embed_i64 center_x = (embed_i64)(args->x_f32 * 65536.0f);
    const embed_i64 center_y = (embed_i64)(args->y_f32 * 65536.0f);
    const embed_i64 edge = (embed_i64)((args->radius_f32 + 0.5f) * 65536.0f);
    const embed_i64 edge_squared = edge * edge;
    unsigned int count = 0u;
    for (int row = top; row <= bottom; row += 1)
    {
        const embed_i64 down = ((embed_i64)row * 65536) + 32768 - center_y;
        for (int column = left; column <= right; column += 1)
        {
            const embed_i64 across = ((embed_i64)column * 65536) + 32768 - center_x;
            const embed_i64 distance_squared = (across * across) + (down * down);
            // a pixel at or past the edge takes no cover from a dot of the radius or of any less
            if (distance_squared >= edge_squared)
            {
                continue;
            }
            if (count < args->capacity)
            {
                // The place is a few pixels from the center, inside a signed char. The whole root of the exact
                // 32.32 square is the distance in 16.16, as raster_dot takes it. It is below the edge, which 32
                // bits hold. Explicit casts read the square, a sum of squares, as unsigned, and narrow the root
                args->pixels_out[count] =
                    (RasterStampPixel){(signed char)column, (signed char)row,
                                          (unsigned int)arith_root_whole((embed_u64)distance_squared)};
            }
            count += 1u;
        }
    }
    return count;
}

void raster_stamp(const RasterStampCfg *args)
{
    const unsigned int ink = ALPHA_OF(args->color);
    const Rect whole = EMBED_CALL(raster_rect, RasterRasterCtx, .raster_read = args->raster);
    if (ink == 0u)
    {
        return;
    }
    // the edge in 16.16 fixed point, as raster_dot holds it
    const embed_i64 edge = (embed_i64)((args->radius_f32 + 0.5f) * 65536.0f);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const RasterStampPixel *const pixel = &args->pixels[at];
        const int column = args->column + pixel->across;
        const int row = args->row + pixel->down;
        if ((column < whole.x) || (row < whole.y) || (column >= whole.x + whole.width) ||
            (row >= whole.y + whole.height))
        {
            continue;
        }
        const embed_i64 inside = edge - (embed_i64)pixel->distance;
        if (inside <= 0)
        {
            continue;
        }
        // the pixel lies on the raster: its coordinates are not negative
        Color *const on = &args->raster->pixels[((unsigned int)row * args->raster->width) + (unsigned int)column];
        const Color ground = *on;
        *on =
            FORMATS_RGB(EMBED_CALL(raster_dot_level, RasterDotCtx, .color = RED_OF(args->color),
                               .background = RED_OF(ground), .ink = ink, .inside = inside, .x = column, .y = row),
                    EMBED_CALL(raster_dot_level, RasterDotCtx, .color = GREEN_OF(args->color),
                               .background = GREEN_OF(ground), .ink = ink, .inside = inside, .x = column, .y = row),
                    EMBED_CALL(raster_dot_level, RasterDotCtx, .color = BLUE_OF(args->color),
                               .background = BLUE_OF(ground), .ink = ink, .inside = inside, .x = column, .y = row));
    }
}
