// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_sheet_view.c: the columns of the Dopesheet on show, and its ruler. The view holds the column at the
// left edge of the ruler and the step of a column in pixels. Column c holds the frame c, and a key stands in the
// middle of its column.
//
// The wheel over the ruler zooms the columns round the pointer, and the wheel over the rows scrolls them. A right drag
// pans the columns and the rows, as Spine navigates its Dopesheet
#include "skeletonview_internal.h"
#include "skeletonview_slides.h"

#include "../../../includes/base/arith/arith.h"

// the steps between two numbers of the ruler, in frames, from the least
#define SHEET_STEPS 9u
static const unsigned int s_steps[SHEET_STEPS] = {1u, 2u, 5u, 10u, 20u, 50u, 100u, 200u, 500u};

int skeletonview_sheet_place_x(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a frame's place is a few thousand pixels from the ruler at most, far inside an int
    return laid->ruler.x + (int)arith_floor_f32((args->place + 0.5f - laid->from) * laid->step);
}

int skeletonview_sheet_frame_x(const SkeletonviewCtx *args)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid, .place = (float)args->at);
}

float skeletonview_sheet_column(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a place in the view is a few thousand pixels, far inside a float
    return laid->from + ((float)(args->x - laid->ruler.x) / ((laid->step > 0.0f) ? laid->step : 1.0f));
}

int skeletonview_sheet_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->ruler, .x = work->x, .y = work->y))
    {
        EMBED_CALL(r2d_skeleton_sheet.zoomed, R2dSkeletonEditorCfg,
                   .x = EMBED_CALL(skeletonview_sheet_column, SkeletonviewCtx, .laid = laid, .x = work->x),
                   .rows = work->rows);
        return 1;
    }
    const Rect rows = {laid->names.x, laid->names.y, laid->names.width + laid->keys.width, laid->names.height};
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rows, .x = work->x, .y = work->y))
    {
        return 0;
    }
    // the rows of a Dopesheet are far fewer than an int counts
    const long long asked = (long long)args->shown->sheet_first + (long long)work->rows;
    const long long last = (args->shown->sheet_rows != 0u) ? ((long long)args->shown->sheet_rows - 1LL) : 0LL;
    const long long first = (asked < 0LL) ? 0LL : ((asked > last) ? last : asked);
    // the first row lies between 0 and the last row, inside an unsigned int
    EMBED_CALL(r2d_skeleton_sheet.scrolled, R2dSkeletonEditorCfg, .at = (unsigned int)first);
    EMBED_CALL(skeletonview_slides.moved, SkeletonviewSlidesCfg, .at = SKELETONVIEW_SLIDE_SHEET,
               .rows = first - (long long)args->shown->sheet_first, .row = laid->foot_row);
    return 1;
}

// the place x, y of `work` as a share of the ruler across from its left, and in rows down from the top of the rows
EMBED_INLINE SkeletonviewPlotPlace sheet_share(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a place in the view is a few thousand pixels, far inside a float
    const float across = (float)((laid->ruler.width > 0) ? laid->ruler.width : 1);
    const float row = (float)((laid->foot_row > 0) ? laid->foot_row : 1);
    return (SkeletonviewPlotPlace){(float)(args->work->x - laid->ruler.x) / across,
                                   (float)(args->work->y - laid->names.y) / row};
}

unsigned int skeletonview_sheet_right_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const Rect sheet = {laid->names.x, laid->ruler.y, laid->names.width + laid->keys.width,
                        laid->ruler.height + laid->keys.height};
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = sheet, .x = work->x, .y = work->y))
    {
        return WORK_PASSED;
    }
    // the call changes nothing for a row that does not expand, and the number of another part is past the rows
    EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg,
               .at = (work->index >= R2D_SKELETONVIEW_NAMES) ? (work->index - R2D_SKELETONVIEW_NAMES)
                                                             : R2D_SKELETON_EDITOR_SHEET_ROWS);
    const SkeletonviewPlotPlace share = EMBED_CALL(sheet_share, SkeletonviewCtx, .work = work, .laid = laid);
    EMBED_CALL(r2d_skeleton_sheet.pan_held, R2dSkeletonEditorCfg, .x = share.frame, .y = share.value);
    return WORK_TAKEN;
}

int skeletonview_sheet_dragged(const SkeletonviewCtx *args)
{
    const SkeletonviewPlotPlace share =
        EMBED_CALL(sheet_share, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    return ((args->work->mods & MOD_ALT) != 0u)
               ? EMBED_CALL(r2d_skeleton_sheet.stretched, R2dSkeletonEditorCfg, .x = share.frame)
               : EMBED_CALL(r2d_skeleton_sheet.panned, R2dSkeletonEditorCfg, .x = share.frame, .y = share.value);
}

unsigned int skeletonview_sheet_step(const SkeletonviewCtx *args)
{
    const int apart =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_TICKS);
    unsigned int step = s_steps[SHEET_STEPS - 1u];
    for (unsigned int at = SHEET_STEPS; at > 0u; at -= 1u)
    {
        // a step of frames is a few hundred, far inside a float
        step = (((float)s_steps[at - 1u] * args->laid->step) >= (float)apart) ? s_steps[at - 1u] : step;
    }
    return step;
}

void skeletonview_sheet_ruler_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const unsigned int step = skeletonview_sheet_step(args);
    const int ticks = laid->step >= (float)gap;
    const int foot = laid->ruler.y + laid->ruler.height;
    const int right = laid->ruler.x + laid->ruler.width;
    // the first column on show is not negative and is a few thousand at most, inside an unsigned int
    const unsigned int first = (unsigned int)arith_floor_f32(laid->from);
    // a ruler with no room for a column has no ticks
    const unsigned int last = (laid->step > 0.0f) ? R2D_SKELETON_FRAMES_MOST : 0u;
    for (unsigned int frame = first; frame <= last; frame += 1u)
    {
        const int x = EMBED_CALL(skeletonview_sheet_frame_x, SkeletonviewCtx, .laid = laid, .at = frame);
        if (x >= right)
        {
            break;
        }
        const int numbered = (frame % step) == 0u;
        if ((x < laid->ruler.x) || (!ticks && !numbered))
        {
            continue;
        }
        const int high = numbered ? (laid->ruler.height / 2) : (laid->ruler.height / 4);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, foot - high, 1, high},
                   .color = palette->line);
        if (!numbered)
        {
            continue;
        }
        char number[24];
        VerbaLinea line = {number, EMBED_SIZEOF(number), 0u, EMBED_NULL, EMBED_NULL, 0u};
        mmgr_line_decimal(&line, frame, 1u);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->ruler.x, laid->ruler.y, laid->ruler.width, laid->ruler.height / 2}, .x = x + 2,
                   .text = number, .length = line.at, .color = palette->text_2);
    }
    skeletonview_timeline_marks_draw(args, skeletonview_sheet_place_x);
}

void skeletonview_other_read(const SkeletonviewCtx *args)
{
    *args->shown_out = *args->shown;
    args->shown_out->tab =
        (args->shown->tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_DOPESHEET : R2D_SKELETON_EDITOR_GRAPH;
    EMBED_CALL(skeletonview_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown_out,
               .laid_out = args->laid_out);
}

void skeletonview_half_taken(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &shown, .laid_out = &laid);
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.other, .x = args->work->x,
                   .y = args->work->y))
    {
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg,
                   .at = (shown.tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_DOPESHEET
                                                                  : R2D_SKELETON_EDITOR_GRAPH);
    }
}
