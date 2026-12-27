// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_filter.c: the filter button of the Graph and its menu, with the words of Spine. The button stands
// before the lock in the bar at the top of the Graph. It shows red while a filter is on and leaves a curve out. A press
// opens the menu over the viewport, and a second press closes it. A press of the right button turns the filters on or
// off.
//
// The menu is a grid of the words of the filters, with Filter and Reset in its last row. A press on a word picks its
// filter alone, and with Ctrl or Shift it turns the filter. A word is lit while the mask holds its filter. Filter is
// lit while the filters are on. A press outside the menu closes it, and the press then goes on
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// the words of the menu, as Spine names its filters, in the order of R2D_SKELETON_FILTER_*. Filter and Reset follow
static const char *const s_filter_words[R2D_SKELETONVIEW_FILTER_WORDS] = {
    "Rotate", "Translate",    "X",    "Y",       "Scale",  "X",      "Y",      "Shear", "X",
    "Y",      "Current tool", "RGBA", "RGB",     "Alpha",  "Attach", "Deform", "Event", "Draw order",
    "IK",     "Transform",    "Path", "Physics", "Slider", "Filter", "Reset"};

_Static_assert((R2D_SKELETONVIEW_FILTER_WORDS == R2D_SKELETON_FILTERS + 2u) &&
                   (R2D_SKELETONVIEW_PLOT_HANDLES + (4u * R2D_SKELETON_GRAPH_KEYS) <= R2D_SKELETONVIEW_FILTER),
               "the menu holds each filter of the editor, then Filter and Reset, apart from the handles of the plot");

// the rows and the columns of the menu
#define FILTER_ROWS 11
#define FILTER_COLUMNS 3

// the row and the column of each word of the menu
static const unsigned char s_filter_cells[R2D_SKELETONVIEW_FILTER_WORDS][2] = {
    {0u, 0u}, {1u, 0u}, {1u, 1u}, {1u, 2u}, {2u, 0u}, {2u, 1u},  {2u, 2u}, {3u, 0u}, {3u, 1u},
    {3u, 2u}, {0u, 1u}, {4u, 0u}, {4u, 1u}, {4u, 2u}, {5u, 0u},  {6u, 0u}, {7u, 0u}, {8u, 0u},
    {5u, 1u}, {6u, 1u}, {7u, 1u}, {8u, 1u}, {9u, 1u}, {10u, 0u}, {10u, 1u}};

void skeletonview_filter_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect lock = laid->locking[0];
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    // the button is a square before the lock, and the lock and each group after it move by its room
    laid->filtering = (Rect){lock.x, lock.y, lock.height, lock.height};
    const int shift = (lock.height > 0) ? (lock.height + pad) : 0;
    laid->current.x += shift;
    for (unsigned int at = 0u; at < R2D_SKELETON_FIELDS; at += 1u)
    {
        laid->fields[at].x += shift;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOOP_WORDS; at += 1u)
    {
        laid->looping[at].x += shift;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOCK_WORDS + 1u; at += 1u)
    {
        laid->locking[at].x += shift;
    }
    laid->menu = (Rect){0, 0, 0, 0};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_FILTER_WORDS; at += 1u)
    {
        laid->filters[at] = (Rect){0, 0, 0, 0};
    }
    if (!args->shown->filter_open || (lock.height <= 0))
    {
        return;
    }
    int widest = 0;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_FILTER_WORDS; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_filter_words[at]);
        widest = (width > widest) ? width : widest;
    }
    // the menu stands over the viewport, its foot at the top of the bar, and the viewport clips it
    const int tall = lock.height;
    const int height = (FILTER_ROWS * tall) + (2 * pad);
    const int top = laid->filtering.y - pad - height;
    laid->menu = (Rect){laid->filtering.x, (top > laid->viewport.y) ? top : laid->viewport.y,
                        (FILTER_COLUMNS * widest) + (2 * pad), height};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_FILTER_WORDS; at += 1u)
    {
        laid->filters[at] = (Rect){laid->menu.x + pad + ((int)s_filter_cells[at][1] * widest),
                                   laid->menu.y + pad + ((int)s_filter_cells[at][0] * tall), widest, tall};
    }
}

int skeletonview_filter_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->menu, .x = work->x, .y = work->y))
    {
        return 0;
    }
    // a place in the menu but on no word takes the part past the last word, which does nothing
    unsigned int part = R2D_SKELETONVIEW_FILTER_WORDS;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_FILTER_WORDS; at += 1u)
    {
        part = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->filters[at], .x = work->x,
                          .y = work->y)
                   ? at
                   : part;
    }
    *work->index_out = R2D_SKELETONVIEW_FILTER + part;
    return 1;
}

unsigned int skeletonview_filter_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (work->index == R2D_SKELETONVIEW_FILTERING)
    {
        EMBED_CALL(r2d_skeleton_filter.opened, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    const unsigned int part = work->index - R2D_SKELETONVIEW_FILTER;
    if (part > R2D_SKELETONVIEW_FILTER_WORDS)
    {
        EMBED_CALL(r2d_skeleton_filter.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_PASSED;
    }
    if (part < R2D_SKELETON_FILTERS)
    {
        EMBED_CALL(r2d_skeleton_filter.picked, R2dSkeletonEditorCfg, .at = part,
                   .adds = (work->mods & (MOD_SHIFT | MOD_CONTROL)) != 0u);
    }
    if (part == R2D_SKELETON_FILTERS)
    {
        EMBED_CALL(r2d_skeleton_filter.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    if (part == R2D_SKELETON_FILTERS + 1u)
    {
        EMBED_CALL(r2d_skeleton_filter.reset, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    return WORK_TAKEN;
}

void skeletonview_filter_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    // a filter is on where the filters are on and the mask leaves a filter out
    const int on = shown->filtering && (shown->filter != R2D_SKELETON_FILTER_ALL);
    if (on)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->filtering, .color = palette->error);
    }
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = laid->filtering, .text = "filter",
               .lit = (unsigned long long)(shown->filter_open != 0));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->menu))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = laid->menu);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_FILTER_WORDS; at += 1u)
    {
        const unsigned int bits = EMBED_CALL(r2d_skeleton_filter.bits, R2dSkeletonEditorCfg, .at = at);
        const int lit = (at < R2D_SKELETON_FILTERS) ? ((shown->filter & bits) == bits)
                                                    : ((at == R2D_SKELETON_FILTERS) && shown->filtering);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->filters[at],
                   .text = s_filter_words[at], .lit = (unsigned long long)(lit != 0));
    }
}
