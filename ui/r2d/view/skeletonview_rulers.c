// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_rulers.c: the rulers of the viewport, as in Spine. One stands along its top and one along its left side.
// They count in the units of the world. A red line with its number on each ruler shows the place of the pointer
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the pixels of the ruler at the top from side to side, and those of the ruler at the left, at the scale 100
#define RULERS_HIGH 20
#define RULERS_WIDE 38

// the units between two numbers of a ruler, and the parts that its short marks make of them
typedef struct
{
    float units;
    int parts;
} RulersStep;

static const RulersStep s_steps[] = {{1.0f, 1},   {2.0f, 2},   {5.0f, 5},   {10.0f, 5},   {20.0f, 4},   {50.0f, 5},
                                     {100.0f, 5}, {200.0f, 4}, {500.0f, 5}, {1000.0f, 5}, {2000.0f, 4}, {5000.0f, 5}};
#define RULERS_STEPS ((unsigned int)(EMBED_SIZEOF(s_steps) / EMBED_SIZEOF(s_steps[0])))

// the bytes of a number of a ruler
#define RULERS_NUMBER 24

void skeletonview_rulers_laid(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect view = laid->viewport;
    const int high = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = RULERS_HIGH);
    const int wide = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = RULERS_WIDE);
    // a viewport no larger than its rulers shows none
    const int shows = args->shown->camera.rulers && (view.width > (2 * wide)) && (view.height > (2 * high));
    const Rect none = {0, 0, 0, 0};
    laid->rulers[0] = shows ? (Rect){view.x + wide, view.y, view.width - wide, high} : none;
    laid->rulers[1] = shows ? (Rect){view.x, view.y + high, wide, view.height - high} : none;
    laid->viewport = shows ? (Rect){view.x + wide, view.y + high, view.width - wide, view.height - high} : view;
}

// the whole number nearest to `value` as a text into `number`
static void rulers_number(float value, char number[RULERS_NUMBER])
{
    VerbaLinea line = {number, RULERS_NUMBER, 0u, EMBED_NULL, EMBED_NULL, 0u};
    // a place of the world is far inside a long long
    mmgr_line_decimal_signed(&line, (long long)arith_round_f32(value));
}

// The mark of the ruler `axis` at the pixel `place`, `length` pixels long, with the text `number` where it is not
// EMBED_NULL. The mark stands at the edge of the ruler on the viewport
static void rulers_mark(const SkeletonviewCtx *args, unsigned int axis, int place, int length, const char *number)
{
    const WorkCfg *const work = args->work;
    const Rect ruler = args->laid->rulers[axis];
    const int high = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = RULERS_HIGH);
    const Rect across = {place, ruler.y + ruler.height - length, 1, length};
    const Rect down = {ruler.x + ruler.width - length, place, length, 1};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (axis == 0u) ? across : down,
               .color = args->color);
    if (number == EMBED_NULL)
    {
        return;
    }
    // the number stands at the right of a mark of the top, and under a mark of the left
    const Rect right = {place, ruler.y, ruler.width, high - (high / 4)};
    const Rect under = {ruler.x, place, ruler.width, high - (high / 4)};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = (axis == 0u) ? right : under,
               .x = ((axis == 0u) ? place : ruler.x) + 3, .text = number,
               .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = number), .color = args->color);
}

// The marks and the numbers of the ruler `axis`, 0 for the top and 1 for the left. `world` is the place of the world at
// the start of the frame, and `start` is its pixel
static void rulers_marks(const SkeletonviewCtx *args, unsigned int axis, float world, int start)
{
    const WorkCfg *const work = args->work;
    const Rect ruler = args->laid->rulers[axis];
    const float units = args->laid->units;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_TICKS);
    RulersStep step = s_steps[RULERS_STEPS - 1u];
    for (unsigned int at = RULERS_STEPS; at > 0u; at -= 1u)
    {
        // the room of a number is a few dozen pixels
        step = ((s_steps[at - 1u].units * units) >= (float)apart) ? s_steps[at - 1u] : step;
    }
    const float part = step.units / (float)step.parts;
    const int from = (axis == 0u) ? ruler.x : ruler.y;
    const int end = from + ((axis == 0u) ? ruler.width : ruler.height);
    const int thick = (axis == 0u)
                          ? ruler.height
                          : EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = RULERS_HIGH);
    // the first mark with its number on show is one step before the start of the ruler
    const float first = arith_floor_f32((world + ((float)(from - start) / units)) / step.units) * (float)step.parts;
    // the count of the marks of a ruler is a few hundred, and the number of a mark is far inside an int
    for (int mark = (int)first;; mark += 1)
    {
        const float place = (float)mark * part;
        const int pixel = start + (int)arith_round_f32((place - world) * units);
        if (pixel >= end)
        {
            return;
        }
        const int numbered = (mark % step.parts) == 0;
        char number[RULERS_NUMBER] = {0};
        rulers_number(place, number);
        rulers_mark(args, axis, pixel, numbered ? thick : (thick / 4), numbered ? number : EMBED_NULL);
    }
}

// the red line of the pointer on the ruler `axis`, with the place of the pointer in the world as its number
static void rulers_pointed(const SkeletonviewCtx *args, unsigned int axis, float world, int start)
{
    const WorkCfg *const work = args->work;
    const Rect ruler = args->laid->rulers[axis];
    const SkeletonviewPointer pointer = skeletonview_camera_pointer();
    const int place = (axis == 0u) ? pointer.x : pointer.y;
    const int from = (axis == 0u) ? ruler.x : ruler.y;
    const int end = from + ((axis == 0u) ? ruler.width : ruler.height);
    if (!pointer.inside || (place < from) || (place >= end))
    {
        return;
    }
    char number[RULERS_NUMBER] = {0};
    // a place in the view is a few thousand pixels, far inside a float
    rulers_number(world + ((float)(place - start) / args->laid->units), number);
    const int high = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = RULERS_HIGH);
    const int wide = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = number);
    // the number stands clear of the numbers of the ruler under it
    const Rect across = {place, ruler.y, wide, ruler.height};
    const Rect down = {ruler.x, place, ruler.width, high - (high / 4)};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (axis == 0u) ? across : down,
               .color = work->palette->surface);
    rulers_mark(args, axis, place, (axis == 0u) ? ruler.height : ruler.width, number);
}

void skeletonview_rulers_draw(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const Palette *const palette = args->work->palette;
    const Rect top = laid->rulers[0];
    const Rect left = laid->rulers[1];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = top))
    {
        return;
    }
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work,
               .rect = (Rect){left.x, top.y, left.width + top.width, top.height}, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work, .rect = left, .color = palette->surface);
    const R2dSkeletonCamera *const camera = &args->shown->camera;
    for (unsigned int axis = 0u;
         (axis < 2u) && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box); axis += 1u)
    {
        const float world = (axis == 0u) ? camera->left : camera->top;
        const int start = (axis == 0u) ? laid->box.x : laid->box.y;
        // a mark that the end of a ruler cuts stays inside it
        WorkCfg inside = *args->work;
        inside.rect = laid->rulers[axis];
        rulers_marks(&(SkeletonviewCtx){.work = &inside, .laid = laid, .color = palette->text_2}, axis, world, start);
        rulers_pointed(&(SkeletonviewCtx){.work = &inside, .laid = laid, .color = palette->dot_failed}, axis, world,
                       start);
    }
}
