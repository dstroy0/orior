// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_tint.c: the floating Slot Color pane of the skeleton view (skeletonview_panes.c), as the Slot Color view
// of Spine. It has a bar of the alpha, an area of colors, a bar of one channel, and the numbers at the right.
//
// The radio buttons pick the channel of the bar. For the brightness the area is a wheel of the hue and the saturation.
// The button in the title hides the numbers, as a small view of Spine has none.
//
// The area is a picture of its own, and it changes only with the channel, the number of the bar or the size
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of a bar and of a field at the scale 1
#define TINT_BAR 20
#define TINT_FIELD 72
// the rows at the right: the sample, the seven numbers and the hex digits
#define TINT_ROWS 9
// the most pixels of a side of the picture of the area, and the reach of a mark
#define TINT_SIDE 256
#define TINT_REACH 4

static const char *const s_tint_words[R2D_SKELETON_TINT_ALPHA + 1u] = {"H", "S", "B", "R", "G", "B", "A"};

// The picture of the area: its side, its channel, the number of the bar, and its pixels with the colors multiplied by
// their alpha
typedef struct
{
    int side;
    unsigned int channel;
    float bar;
    Color pixels[TINT_SIDE * TINT_SIDE];
} TintArea;
static TintArea s_tint_area;

// a row of the picture for the draw of an image
static int tint_area_row(const WindowImageRowCfg *args)
{
    if ((args->y >= TINT_SIDE) || ((args->x + args->width) > TINT_SIDE))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out, .src = &s_tint_area.pixels[(args->y * TINT_SIDE) + args->x],
               .bytes = (embed_word)args->width * EMBED_SIZEOF(Color));
    return 1;
}

// the picture of the area for `side` pixels, the channel `channel` and the number `bar`
static void tint_area_followed(int side, unsigned int channel, float bar)
{
    TintArea *const area = &s_tint_area;
    if ((area->side == side) && (area->channel == channel) && (area->bar == bar))
    {
        return;
    }
    area->side = side;
    area->channel = channel;
    area->bar = bar;
    const float last = (float)((side > 1) ? (side - 1) : 1);
    for (int y = 0; y < side; y += 1)
    {
        for (int x = 0; x < side; x += 1)
        {
            const float across = (float)x / last;
            const float down = (float)y / last;
            const Color color = EMBED_CALL(r2d_skeleton_color.area, R2dSkeletonColorCfg, .field = channel, .x = across,
                                           .y = down, .number = bar);
            // the pixel at the edge of the wheel has a part of the color
            const float reach = arith_hypot_f32((2.0f * across) - 1.0f, (2.0f * down) - 1.0f);
            const float inside = arith_clamp_f32(((1.0f - reach) * last * 0.5f) + 0.5f, 0.0f, 1.0f);
            const float cover = (channel == R2D_SKELETON_TINT_BRIGHTNESS) ? inside : 1.0f;
            // a share from 0 to 1 gives a byte
            const unsigned int alpha = (unsigned int)arith_round_f32(cover * 255.0f);
            Color made = alpha << 24u;
            for (unsigned int shift = 0u; shift < 24u; shift += 8u)
            {
                made |= (((((color >> shift) & 0xffu) * alpha) + 127u) / 255u) << shift;
            }
            area->pixels[(y * TINT_SIDE) + x] = made;
        }
    }
}

void skeletonview_tint_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int small = args->shown->tint.small;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_SLOT_COLOR];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int thick = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TINT_BAR);
    const int field = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TINT_FIELD);
    const int high = bar - (2 * gap);
    const int side = TINT_ROWS * high;
    const int radio = 2 * high;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int picker = side + (2 * (thick + (2 * gap)));
    // the width of a pane has its content and a pad on each side
    const int width = picker + (small ? 0 : ((2 * gap) + radio + field)) + (2 * pad);
    const Rect content =
        EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                   .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_SLOT_COLOR, .rect = {0, 0, width, side});
    parts[R2D_SKELETONVIEW_TINT_SIZE] = (Rect){parts[2].x - high, parts[2].y, high, high};
    const int area = content.x + thick + (2 * gap);
    parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA] = (Rect){content.x, content.y, thick, side};
    parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA] = (Rect){area, content.y, side, side};
    parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR] =
        (Rect){area + side + (2 * gap), content.y, thick, side};
    if (small)
    {
        return;
    }
    const int left = content.x + picker + (2 * gap);
    parts[R2D_SKELETONVIEW_TINT_SAMPLE] = (Rect){left, content.y, radio + field, high - gap};
    for (unsigned int at = 0u; at < R2D_SKELETON_TINT_FIELDS; at += 1u)
    {
        const int y = content.y + (((int)at + 1) * high);
        const int hex = at == R2D_SKELETON_TINT_HEX;
        // the hex digits have the whole width
        parts[R2D_SKELETONVIEW_TINT_FIELD + at] =
            (Rect){left + (hex ? 0 : radio), y, field + (hex ? radio : 0), high - gap};
        if (at < R2D_SKELETON_TINT_CHANNELS)
        {
            parts[R2D_SKELETONVIEW_TINT_RADIO + at] = (Rect){left, y, radio, high - gap};
        }
    }
}

// the color of the place of the pointer in the part that the press holds
static unsigned int tint_dragged(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_SLOT_COLOR][R2D_SKELETONVIEW_TINT_BAR + args->at];
    // a place in the window and a side are far inside a float. The last pixel of a side is the end of its range
    const float x = (float)(args->work->x - rect.x) / (float)((rect.width > 1) ? (rect.width - 1) : 1);
    const float y = (float)(args->work->y - rect.y) / (float)((rect.height > 1) ? (rect.height - 1) : 1);
    return EMBED_CALL(r2d_skeleton_tint.dragged, R2dSkeletonEditorCfg, .x = x, .y = y) ? WORK_EDITED : WORK_TAKEN;
}

unsigned int skeletonview_tint_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->at;
    if (part == R2D_SKELETONVIEW_TINT_SIZE)
    {
        EMBED_CALL(r2d_skeleton_tint.sized, R2dSkeletonEditorCfg, .at = 0u);
        return WORK_TAKEN;
    }
    if (!args->shown->tint.offered || (part == R2D_SKELETONVIEW_TINT_SAMPLE))
    {
        return WORK_TAKEN;
    }
    if (part >= R2D_SKELETONVIEW_TINT_FIELD)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg,
                   .at = R2D_SKELETON_FIELD_TINT + (part - R2D_SKELETONVIEW_TINT_FIELD));
        return WORK_TAKEN;
    }
    if (part >= R2D_SKELETONVIEW_TINT_RADIO)
    {
        EMBED_CALL(r2d_skeleton_tint.channeled, R2dSkeletonEditorCfg, .at = part - R2D_SKELETONVIEW_TINT_RADIO);
        return WORK_TAKEN;
    }
    const unsigned int held = part - R2D_SKELETONVIEW_TINT_BAR;
    EMBED_CALL(r2d_skeleton_tint.pressed, R2dSkeletonEditorCfg, .at = held);
    return EMBED_CALL(tint_dragged, SkeletonviewCtx, .work = args->work, .laid = args->laid, .at = held);
}

unsigned int skeletonview_tint_moved(const SkeletonviewCtx *args)
{
    const unsigned int held = EMBED_CALL(r2d_skeleton_tint.held, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    return (held == REDDO2D_NONE)
               ? WORK_PASSED
               : EMBED_CALL(tint_dragged, SkeletonviewCtx, .work = args->work, .laid = args->laid, .at = held);
}

// a round mark at the share `across`, `down` of the rectangle of `args`, a light ring in a dark one, over each color
static void tint_mark_draw(const SkeletonviewCtx *args, float across, float down)
{
    const Rect rect = args->rect;
    // a share of a side is inside the side, far inside an int
    const int x = rect.x + (int)(across * (float)(rect.width - 1));
    const int y = rect.y + (int)(down * (float)(rect.height - 1));
    const int reach = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = TINT_REACH);
    const Color rings[3] = {0xff000000u, 0xffffffffu, args->color | 0xff000000u};
    for (int ring = 0; ring < 3; ring += 1)
    {
        // the reach of a mark is 4 at least at the scale 1, and the radius is not negative
        const int radius = reach + 1 - ring;
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = args->work->raster,
                   .rect = {x - radius, y - radius, (2 * radius) + 1, (2 * radius) + 1}, .radius = (unsigned int)radius,
                   .color = rings[ring]);
    }
}

// the bar of the channel of the view, or of the alpha with `alphas` at 1, in the rectangle of `args`, with its mark
static void tint_bar_draw(const SkeletonviewCtx *args, int alphas)
{
    const R2dSkeletonTintShown *const tint = &args->shown->tint;
    const Rect rect = args->rect;
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 4);
    for (int y = 0; y < rect.height; y += side)
    {
        const int high = ((y + side) < rect.height) ? side : (rect.height - y);
        const float down = (float)y / (float)((rect.height > side) ? (rect.height - side) : 1);
        const Rect cell = {rect.x, rect.y + y, rect.width, high};
        // the bar of the hue goes down from red, and each other bar goes up from 0
        const float number = arith_max_f32((tint->channel == R2D_SKELETON_TINT_HUE) ? down : (1.0f - down), 0.0f);
        if (alphas)
        {
            // a share from 0 to 1 gives a byte
            EMBED_CALL(skeletonview_clear_draw, SkeletonviewCtx, .work = args->work, .rect = cell,
                       .color = tint->color >> 8u, .at = (unsigned int)(arith_max_f32(1.0f - down, 0.0f) * 255.0f));
            continue;
        }
        const Color color = EMBED_CALL(r2d_skeleton_color.area, R2dSkeletonColorCfg, .field = tint->channel,
                                       .x = tint->mark[0], .y = tint->mark[1], .number = number);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work, .rect = cell, .color = color | 0xff000000u);
    }
    // a byte fits a float
    const float alpha = (float)(tint->color & 0xffu) / 255.0f;
    const float own = (tint->channel == R2D_SKELETON_TINT_HUE) ? tint->bar : (1.0f - tint->bar);
    tint_mark_draw(args, 0.5f, alphas ? (1.0f - alpha) : own);
}

// the radio button of the channel `at` with its word. The one of the bar has a light dot
static void tint_radio_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_SLOT_COLOR][R2D_SKELETONVIEW_TINT_RADIO + args->at];
    const int radius = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 5);
    const int x = rect.x + radius;
    const int y = rect.y + (rect.height / 2);
    // the radius is a few pixels and not negative
    const int dot = radius / 2;
    // a ring round the ground of a field
    const Color grounds[2] = {palette->text_2, palette->well};
    for (int ring = 0; ring < 2; ring += 1)
    {
        const int reach = radius - ring;
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = work->raster,
                   .rect = {x - reach, y - reach, (2 * reach) + 1, (2 * reach) + 1}, .radius = (unsigned int)reach,
                   .color = grounds[ring]);
    }
    if (args->shown->tint.channel == args->at)
    {
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = work->raster,
                   .rect = {x - dot, y - dot, (2 * dot) + 1, (2 * dot) + 1}, .radius = (unsigned int)dot,
                   .color = palette->text);
    }
}

void skeletonview_tint_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonTintShown *const tint = &shown->tint;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_SLOT_COLOR];
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_TINT_SIZE],
               .text = "chevron", .lit = 0ULL);
    const Rect area = parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA];
    if (!tint->offered)
    {
        static const char s_none[] = "No slot selected";
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = area, .x = area.x, .text = s_none,
                   .length = EMBED_SIZEOF(s_none) - 1ULL, .color = palette->text_2);
        return;
    }
    const int side = (area.width < TINT_SIDE) ? area.width : TINT_SIDE;
    tint_area_followed(side, tint->channel, tint->bar);
    // the side of the area is a few hundred pixels
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = work->raster, .place = area, .clip = work->rect,
               .source = (WindowImage){0u, 0u, 0u, (unsigned int)side, (unsigned int)side}, .row = tint_area_row);
    const Color color = tint->color >> 8u;
    tint_mark_draw(&(SkeletonviewCtx){.work = work, .rect = area, .color = color}, tint->mark[0], tint->mark[1]);
    const SkeletonviewCtx alphas = {.work = work,
                                    .shown = shown,
                                    .color = color,
                                    .rect = parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA]};
    tint_bar_draw(&alphas, 1);
    const SkeletonviewCtx channel = {.work = work,
                                     .shown = shown,
                                     .color = color,
                                     .rect = parts[R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR]};
    tint_bar_draw(&channel, 0);
    if (tint->small)
    {
        return;
    }
    EMBED_CALL(skeletonview_clear_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_TINT_SAMPLE],
               .color = tint->color >> 8u, .at = tint->color & 0xffu);
    for (unsigned int at = 0u; at < R2D_SKELETON_TINT_FIELDS; at += 1u)
    {
        const int open = shown->field_open && (shown->field == (R2D_SKELETON_FIELD_TINT + at));
        const char *const text = open ? shown->field_text : tint->texts[at];
        const unsigned long long length =
            open ? (unsigned long long)shown->field_length
                 : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
        const Rect rect = parts[R2D_SKELETONVIEW_TINT_FIELD + at];
        // an open field is 1 or 0
        EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = rect, .text = text,
                   .length = length, .lit = (unsigned long long)open);
        if (at < R2D_SKELETON_TINT_CHANNELS)
        {
            EMBED_CALL(tint_radio_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid, .at = at);
        }
        if (at != R2D_SKELETON_TINT_HEX)
        {
            // the word stands before its field, after the radio button
            const Rect word = {rect.x - rect.height, rect.y, rect.height, rect.height};
            EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = word, .x = word.x,
                       .text = s_tint_words[at], .length = 1ULL, .color = palette->text_2);
        }
    }
}
