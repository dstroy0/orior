// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_plot.c: the edits of the keys in the plot of the Graph, as Spine does them. A press on a key of a curve
// on show selects it, and Ctrl adds it to the selection or takes it out. A press without Ctrl also holds the selected
// keys for a drag. A drag moves them in time and in value with the pointer, and Shift frees the time from whole frames.
// A press in empty room of the plot begins a box, and Ctrl keeps the selection that it adds to. A drag of a handle of a
// bezier moves the handle, and its key takes a bezier of its own
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// whether the square of `reach` pixels each side of the frame and the value `at` of the plot holds the place of `work`
static int plot_square_holds(const SkeletonviewCtx *args, const float *at, int reach)
{
    const GuiWorkCfg *const work = args->work;
    const int x =
        EMBED_CALL(skeletonview_plot_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = at[0]);
    const int y =
        EMBED_CALL(skeletonview_plot_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = at[1]);
    const int across = (work->x > x) ? (work->x - x) : (x - work->x);
    const int down = (work->y > y) ? (work->y - y) : (y - work->y);
    return (across <= reach) && (down <= reach);
}

// The key of a curve on show whose square holds the place x, y of `work`, into its `index_out`. Else the handle of a
// bezier whose square holds it. Where squares overlap, the last one drawn wins. 1, or 0 where no square holds the place
int skeletonview_plot_hit(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY);
    const int reach = (side / 2) + 1;
    const unsigned int none = 0u;
    unsigned int found = none;
    unsigned int handle = none;
    for (unsigned int row = 0u; row < shown->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &shown->graph[row];
        const int drawn = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int at = 0u; drawn && (at < curve->keys); at += 1u)
        {
            const unsigned int key = curve->first_key + at;
            const CliSkeletonGraphKey *const held = &shown->graph_keys[key];
            const float place[2] = {held->frame, held->value};
            const int handled = held->handled != 0u;
            const unsigned int handles = GUI_SKELETONVIEW_PLOT_HANDLES + (2u * key);
            handle = (handled && plot_square_holds(args, &held->handles[0], reach / 2)) ? handles : handle;
            handle = (handled && plot_square_holds(args, &held->handles[2], reach / 2)) ? (handles + 1u) : handle;
            found = plot_square_holds(args, place, reach) ? (GUI_SKELETONVIEW_PLOT_KEYS + key) : found;
        }
    }
    found = (found != none) ? found : handle;
    if (found == none)
    {
        return 0;
    }
    *work->index_out = found;
    return 1;
}

unsigned int skeletonview_plot_press(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const unsigned int index = work->index;
    const int control = (work->mods & GUI_MOD_CONTROL) != 0u;
    const SkeletonviewPlotPlace place = EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = shown,
                                                   .laid = args->laid, .x = work->x, .y = work->y);
    if ((index >= GUI_SKELETONVIEW_PLOT_KEYS) && (index < GUI_SKELETONVIEW_PLOT_KEYS + shown->graph_key_count))
    {
        (void)EMBED_CALL(cli_skeleton_graph.keyed, CliSkeletonEditorCfg, .at = index - GUI_SKELETONVIEW_PLOT_KEYS,
                         .adds = control);
        if (!control)
        {
            (void)EMBED_CALL(cli_skeleton_graph.grabbed, CliSkeletonEditorCfg, .x = place.frame, .y = place.value);
        }
        return GUI_WORK_TAKEN;
    }
    if ((index >= GUI_SKELETONVIEW_PLOT_HANDLES) &&
        (index < GUI_SKELETONVIEW_PLOT_HANDLES + (2u * shown->graph_key_count)))
    {
        (void)EMBED_CALL(cli_skeleton_graph.handled, CliSkeletonEditorCfg,
                         .at = (index - GUI_SKELETONVIEW_PLOT_HANDLES) / 2u,
                         .handle = (index - GUI_SKELETONVIEW_PLOT_HANDLES) % 2u, .x = place.frame, .y = place.value);
        return GUI_WORK_TAKEN;
    }
    if (index != GUI_SKELETONVIEW_PLOT)
    {
        return GUI_WORK_PASSED;
    }
    EMBED_CALL(cli_skeleton_graph.boxed, CliSkeletonEditorCfg, .x = place.frame, .y = place.value, .adds = control);
    return GUI_WORK_TAKEN;
}

unsigned int skeletonview_plot_moved(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewPlotPlace place = EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = shown,
                                                   .laid = args->laid, .x = work->x, .y = work->y);
    const int written = EMBED_CALL(cli_skeleton_graph.moved, CliSkeletonEditorCfg, .x = place.frame, .y = place.value,
                                   .free = (work->mods & GUI_MOD_SHIFT) != 0u);
    // the window takes the view anew after a move of a box. Thus it draws the box again
    return written ? GUI_WORK_EDITED : (shown->plot_boxing ? GUI_WORK_CURSOR : GUI_WORK_PASSED);
}

void skeletonview_plot_box_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    const float *const box = shown->plot_box;
    const int one_x = EMBED_CALL(skeletonview_plot_x, SkeletonviewCtx, .shown = shown, .laid = laid, .place = box[0]);
    const int other_x = EMBED_CALL(skeletonview_plot_x, SkeletonviewCtx, .shown = shown, .laid = laid, .place = box[2]);
    const int one_y = EMBED_CALL(skeletonview_plot_y, SkeletonviewCtx, .shown = shown, .laid = laid, .place = box[1]);
    const int other_y = EMBED_CALL(skeletonview_plot_y, SkeletonviewCtx, .shown = shown, .laid = laid, .place = box[3]);
    const int left = (one_x < other_x) ? one_x : other_x;
    const int top = (one_y < other_y) ? one_y : other_y;
    const int width = ((one_x < other_x) ? (other_x - one_x) : (one_x - other_x)) + 1;
    const int height = ((one_y < other_y) ? (other_y - one_y) : (one_y - other_y)) + 1;
    const GuiRect sides[4] = {{left, top, width, 1},
                              {left, top + height - 1, width, 1},
                              {left, top, 1, height},
                              {left + width - 1, top, 1, height}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(
            gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = work->raster,
            .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = sides[at], .other = laid->keys),
            .color = work->palette->link);
    }
}
