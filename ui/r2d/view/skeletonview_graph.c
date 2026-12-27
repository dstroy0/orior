// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_graph.c: the Graph of the skeleton editor, in the room of the Dopesheet where its tab is on show. The
// names of its rows stand at the left, each after its dot. A property has one name for its curves, as in Spine
// (skeleton_graph_row.h). The plot stands at the right, under the ruler of its frames.
//
// The plot puts the frame across and the value up. Each curve with a set dot is a line through its points, in the
// color of its keys. Each key is a square on its curve, and the selected key stands in the signal color. A key of a
// bezier joins its handles by lines. A line of the signal color marks the frame on show. The wheel zooms the plot round
// the pointer, and scrolls the names
#include "../skeleton/skeleton_graph_row.h"
#include "../skeleton/skeleton_key_type.h"
#include "skeletonview_internal.h"
#include "skeletonview_slides.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/window/input_event.h"
#include "../r2d_text.h"

// the steps between two numbers of the ruler, in frames, from the least
#define GRAPH_STEPS 9u
static const unsigned int s_steps[GRAPH_STEPS] = {1u, 2u, 5u, 10u, 20u, 50u, 100u, 200u, 500u};
// the most lines of the grid of the values, and the most places after the point of a number of the grid
#define GRAPH_LINES 64u
#define GRAPH_PLACES 4u

// The color of the curve of the row `row`. The type of its keys gives it, as in Spine. The curves of a color key take
// the red, the green and the blue that they key, and alpha takes the second text color
static Color graph_color(const Palette *palette, const R2dSkeletonGraphRow *row)
{
    const Color colors[4] = {palette->dot_failed, palette->dot_up, palette->link, palette->text_2};
    const int colored = (row->type == R2D_SKELETON_KEY_RGBA) || (row->type == R2D_SKELETON_KEY_RGB);
    return colored ? colors[row->value % 4u] : skeletonview_key_color(palette, row->type);
}

// the row of the Graph at the place `y` of the names, from the first row on show, and the count of rows past the last
EMBED_INLINE unsigned int graph_row_at(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // the place is inside the names, and the row under it is not negative
    return EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->shown->graph,
                      .count = args->shown->graph_rows, .at = args->shown->graph_first,
                      .steps = (args->y - laid->names.y) / ((laid->foot_row > 0) ? laid->foot_row : 1));
}

int skeletonview_graph_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->ruler, .x = work->x, .y = work->y))
    {
        *work->index_out = R2D_SKELETONVIEW_PLOT_RULER;
        return 1;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        *work->index_out = R2D_SKELETONVIEW_PLOT;
        (void)EMBED_CALL(skeletonview_plot_hit, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
        return 1;
    }
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->names, .x = work->x, .y = work->y))
    {
        return 0;
    }
    const unsigned int row = EMBED_CALL(graph_row_at, SkeletonviewCtx, .shown = shown, .laid = laid, .y = work->y);
    const int dot = work->x < laid->names.x + laid->foot_row;
    *work->index_out = (row == shown->graph_rows) ? R2D_SKELETONVIEW_SHEET
                                                  : ((dot ? R2D_SKELETONVIEW_DOTS : R2D_SKELETONVIEW_CURVES) + row);
    return 1;
}

unsigned int skeletonview_graph_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int index = work->index;
    if (index == R2D_SKELETONVIEW_PLOT_RULER)
    {
        const SkeletonviewPlotPlace place = EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = shown,
                                                       .laid = args->laid, .x = work->x, .y = work->y);
        // a frame of the plot stands in the middle of its column
        (void)EMBED_CALL(r2d_skeleton_timeline.held, R2dSkeletonEditorCfg, .at = R2D_SKELETON_TIMELINE_PLOT,
                         .place = place.frame + 0.5f, .on = (work->mods & MOD_SHIFT) != 0u);
        return WORK_TAKEN;
    }
    if ((index >= R2D_SKELETONVIEW_DOTS) && (index < R2D_SKELETONVIEW_DOTS + shown->graph_rows))
    {
        EMBED_CALL(r2d_skeleton_graph.dotted, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_DOTS,
                   .adds = (work->mods & MOD_CONTROL) != 0u);
        return WORK_TAKEN;
    }
    if ((index >= R2D_SKELETONVIEW_CURVES) && (index < R2D_SKELETONVIEW_CURVES + shown->graph_rows))
    {
        const unsigned int answer = EMBED_CALL(skeletonview_item_held, SkeletonviewCtx, .work = work, .shown = shown,
                                               .laid = args->laid, .at = index - R2D_SKELETONVIEW_CURVES,
                                               .line = shown->graph[index - R2D_SKELETONVIEW_CURVES].item);
        return (answer == WORK_PASSED) ? WORK_TAKEN : answer;
    }
    const unsigned int plotted =
        EMBED_CALL(skeletonview_plot_press, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid);
    return ((plotted != WORK_PASSED) || (index != R2D_SKELETONVIEW_SHEET)) ? plotted : WORK_TAKEN;
}

// the count of the names of the Graph from the row `from` to before the row `end`
EMBED_INLINE long long graph_names(const R2dSkeletonEditorShown *shown, unsigned int from, unsigned int end)
{
    long long names = 0LL;
    for (unsigned int at = from; at < end; at += 1u)
    {
        names += (shown->graph[at].part == 0u) ? 1LL : 0LL;
    }
    return names;
}

int skeletonview_graph_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        const SkeletonviewPlotPlace place = EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = args->shown,
                                                       .laid = laid, .x = work->x, .y = work->y);
        EMBED_CALL(r2d_skeleton_graph.zoomed, R2dSkeletonEditorCfg, .x = place.frame, .y = place.value,
                   .rows = work->rows);
        return 1;
    }
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->names, .x = work->x, .y = work->y))
    {
        return 0;
    }
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int asked =
        EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = shown->graph,
                   .count = shown->graph_rows, .at = shown->graph_first, .steps = (long long)work->rows);
    // past the last name, the row of the last name stays the first one on show
    const unsigned int first =
        (asked < shown->graph_rows)
            ? asked
            : EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = shown->graph,
                         .count = shown->graph_rows, .at = asked, .steps = -1LL);
    EMBED_CALL(r2d_skeleton_graph.scrolled, R2dSkeletonEditorCfg, .at = first);
    EMBED_CALL(skeletonview_slides.moved, SkeletonviewSlidesCfg, .at = SKELETONVIEW_SLIDE_GRAPH,
               .rows = graph_names(shown, shown->graph_first, first) - graph_names(shown, first, shown->graph_first),
               .row = laid->foot_row);
    return 1;
}

// the place x, y of `work` as a share of the plot, across from its left and up from its foot
EMBED_INLINE SkeletonviewPlotPlace graph_share(const SkeletonviewCtx *args)
{
    const Rect plot = args->laid->keys;
    // a place in the view is a few thousand pixels, far inside a float
    const float across = (float)((plot.width > 0) ? plot.width : 1);
    const float down = (float)((plot.height > 0) ? plot.height : 1);
    return (SkeletonviewPlotPlace){(float)(args->work->x - plot.x) / across,
                                   (float)(plot.y + plot.height - args->work->y) / down};
}

// the place y of `work` in rows down from the top of the names
EMBED_INLINE float graph_row_place(const SkeletonviewCtx *args)
{
    // a place in the view is a few thousand pixels, far inside a float
    return (float)(args->work->y - args->laid->names.y) /
           (float)((args->laid->foot_row > 0) ? args->laid->foot_row : 1);
}

unsigned int skeletonview_graph_right_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a right press on a dot turns it, and each other dot stays, as in Spine
    if ((work->index >= R2D_SKELETONVIEW_DOTS) && (work->index < R2D_SKELETONVIEW_DOTS + args->shown->graph_rows))
    {
        EMBED_CALL(r2d_skeleton_graph.dotted, R2dSkeletonEditorCfg, .at = work->index - R2D_SKELETONVIEW_DOTS,
                   .adds = 1);
        return WORK_TAKEN;
    }
    // a right drag of the names pans the rows up and down, as in Spine
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->names, .x = work->x, .y = work->y))
    {
        EMBED_CALL(r2d_skeleton_graph.held, R2dSkeletonEditorCfg, .on = 1, .row_place = graph_row_place(args));
        return WORK_TAKEN;
    }
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->keys, .x = work->x, .y = work->y))
    {
        return WORK_PASSED;
    }
    // a right press on a key selects its item, as in Spine
    const unsigned int key = work->index - R2D_SKELETONVIEW_PLOT_KEYS;
    unsigned int answer = WORK_PASSED;
    if ((work->index >= R2D_SKELETONVIEW_PLOT_KEYS) && (key < args->shown->graph_key_count))
    {
        const R2dSkeletonEditorShown *const shown = args->shown;
        unsigned int row = 0u;
        while ((row < shown->graph_rows) && ((shown->graph[row].kind != REDDO2D_DOPESHEET_TIMELINE) ||
                                             (key >= (shown->graph[row].first_key + shown->graph[row].keys))))
        {
            row += 1u;
        }
        answer = (row < shown->graph_rows)
                     ? EMBED_CALL(skeletonview_item_press, SkeletonviewCtx, .work = work, .shown = shown,
                                  .laid = args->laid, .line = shown->graph[row].item)
                     : WORK_PASSED;
    }
    const SkeletonviewPlotPlace share = EMBED_CALL(graph_share, SkeletonviewCtx, .work = work, .laid = args->laid);
    EMBED_CALL(r2d_skeleton_graph.held, R2dSkeletonEditorCfg, .x = share.frame, .y = share.value);
    return (answer == WORK_PASSED) ? WORK_TAKEN : answer;
}

int skeletonview_graph_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewPlotPlace share = EMBED_CALL(graph_share, SkeletonviewCtx, .work = work, .laid = args->laid);
    return ((work->mods & MOD_ALT) != 0u)
               ? EMBED_CALL(r2d_skeleton_graph.stretched, R2dSkeletonEditorCfg, .x = share.frame, .y = share.value,
                            .row_place = graph_row_place(args))
               : EMBED_CALL(r2d_skeleton_graph.panned, R2dSkeletonEditorCfg, .x = share.frame, .y = share.value,
                            .row_place = graph_row_place(args));
}

// `value` put onto `line` with `places` places after the point, GRAPH_PLACES at most
static void graph_number_put(VerbaLinea *line, float value, unsigned int places)
{
    unsigned int scale = 1u;
    for (unsigned int at = 0u; (at < places) && (at < GRAPH_PLACES); at += 1u)
    {
        scale *= 10u;
    }
    // a number of the grid is far inside the range of a long long at its places
    const long long scaled = (long long)arith_round_f32(value * (float)scale);
    const long long whole = scaled / (long long)scale;
    const long long part = (scaled < 0LL) ? -(scaled % (long long)scale) : (scaled % (long long)scale);
    if ((scaled < 0LL) && (whole == 0LL))
    {
        (void)mmgr_line_put(line, "-");
    }
    mmgr_line_decimal_signed(line, whole);
    if (places != 0u)
    {
        (void)mmgr_line_put(line, ".");
        // the part after the point is less than the scale
        mmgr_line_decimal(line, (unsigned long long)part, places);
    }
}

// The grid of the values: a line across the plot at each step, with its number at its left. The step is the least of
// 1, 2 and 5 times a power of 10 whose lines stand R2D_SKELETONVIEW_TICKS apart
EMBED_INLINE void graph_grid_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect plot = args->laid->keys;
    const float *const box = args->shown->plot;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_TICKS);
    // a height in pixels is far inside a float
    const float pixels = (float)((plot.height > 0) ? plot.height : 1) / ((box[3] > 0.0f) ? box[3] : 1.0f);
    static const float s_parts[3] = {2.0f, 2.5f, 2.0f};
    float step = 0.0001f;
    unsigned int places = GRAPH_PLACES;
    for (unsigned int at = 0u; (at < 36u) && ((step * pixels) < (float)apart); at += 1u)
    {
        step *= s_parts[at % 3u];
        // each tenfold step takes a place after the point away
        places -= ((at % 3u) == 2u) && (places > 0u) ? 1u : 0u;
    }
    const float first = arith_ceil_f32(box[1] / step) * step;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    for (unsigned int at = 0u; at < GRAPH_LINES; at += 1u)
    {
        const float value = first + ((float)at * step);
        const int y =
            EMBED_CALL(skeletonview_plot_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = value);
        if (y < plot.y)
        {
            break;
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){plot.x, y, plot.width, 1},
                   .color = palette->line);
        char number[32];
        VerbaLinea line = {number, EMBED_SIZEOF(number), 0u, EMBED_NULL, EMBED_NULL, 0u};
        graph_number_put(&line, value, places);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){plot.x, y - args->laid->row, plot.width, args->laid->row}, .x = plot.x + pad,
                   .text = number, .length = line.at, .color = palette->text_2);
    }
}

// The ruler of the plot: a tick at each step of frames, with its number over it. The step is the least of s_steps
// whose numbers stand R2D_SKELETONVIEW_TICKS apart
EMBED_INLINE void graph_ruler_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect ruler = args->laid->ruler;
    const float *const box = args->shown->plot;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_TICKS);
    // a width in pixels is far inside a float
    const float pixels = (float)((ruler.width > 0) ? ruler.width : 1) / ((box[2] > 0.0f) ? box[2] : 1.0f);
    unsigned int step = s_steps[GRAPH_STEPS - 1u];
    for (unsigned int at = GRAPH_STEPS; at > 0u; at -= 1u)
    {
        // a step of frames is a few hundred, far inside a float
        step = (((float)s_steps[at - 1u] * pixels) >= (float)apart) ? s_steps[at - 1u] : step;
    }
    const float first = arith_ceil_f32(arith_max_f32(box[0], 0.0f) / (float)step) * (float)step;
    const int foot = ruler.y + ruler.height;
    for (unsigned int at = 0u; at < GRAPH_LINES; at += 1u)
    {
        const float frame = first + ((float)at * (float)step);
        const int x =
            EMBED_CALL(skeletonview_plot_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = frame);
        if (x > ruler.x + ruler.width)
        {
            break;
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){x, foot - (ruler.height / 2), 1, ruler.height / 2}, .color = palette->line);
        char number[24];
        VerbaLinea line = {number, EMBED_SIZEOF(number), 0u, EMBED_NULL, EMBED_NULL, 0u};
        // a frame of the ruler is a few thousand at most, far inside an unsigned long long
        mmgr_line_decimal(&line, (unsigned long long)frame, 1u);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){ruler.x, ruler.y, ruler.width, ruler.height / 2}, .x = x + 2, .text = number,
                   .length = line.at, .color = palette->text_2);
    }
    skeletonview_timeline_marks_draw(args, skeletonview_plot_x);
}

// The curve of the row `at`: the line through its points in its color, with the curve outside its keys
// (skeletonview_repeat.c). Then come the handles of each bezier key, then each key
EMBED_INLINE void graph_curve_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonGraphRow *const row = &shown->graph[args->at];
    const Color color = graph_color(palette, row);
    // the curve in the store stands dim behind the curve on show
    const SkeletonviewCtx dim = {.work = work, .shown = shown, .laid = args->laid, .color = palette->text_3};
    for (unsigned int at = 1u; shown->graph_storing && (at < row->stored_points); at += 1u)
    {
        const R2dSkeletonGraphPoint *const point = &shown->graph_stored[row->stored_first + at];
        const float from[2] = {point[-1].frame, point[-1].value};
        const float to[2] = {point->frame, point->value};
        EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = dim.work, .shown = dim.shown, .laid = dim.laid,
                   .color = dim.color, .from = from, .to = to);
    }
    EMBED_CALL(skeletonview_repeat_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid,
               .at = args->at, .color = color);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY);
    const SkeletonviewCtx handle = {.work = work, .shown = shown, .laid = args->laid, .color = palette->text_2};
    for (unsigned int at = 0u; at < row->keys; at += 1u)
    {
        const R2dSkeletonGraphKey *const key = &shown->graph_keys[row->first_key + at];
        if ((key->handled == 0u) || (at + 1u >= row->keys))
        {
            continue;
        }
        const float here[2] = {key->frame, key->value};
        const float there[2] = {key[1].frame, key[1].value};
        EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = handle.work, .shown = handle.shown,
                   .laid = handle.laid, .color = handle.color, .from = here, .to = &key->handles[0]);
        EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = handle.work, .shown = handle.shown,
                   .laid = handle.laid, .color = handle.color, .from = there, .to = &key->handles[2]);
        EMBED_CALL(skeletonview_plot_square_draw, SkeletonviewCtx, .work = handle.work, .shown = handle.shown,
                   .laid = handle.laid, .color = handle.color, .to = &key->handles[0], .pixels = side / 2);
        EMBED_CALL(skeletonview_plot_square_draw, SkeletonviewCtx, .work = handle.work, .shown = handle.shown,
                   .laid = handle.laid, .color = handle.color, .to = &key->handles[2], .pixels = side / 2);
    }
    for (unsigned int at = 0u; at < row->keys; at += 1u)
    {
        const R2dSkeletonGraphKey *const key = &shown->graph_keys[row->first_key + at];
        const float here[2] = {key->frame, key->value};
        const SkeletonviewCtx square = {.work = work,
                                        .shown = shown,
                                        .laid = args->laid,
                                        .color = (key->selected != 0u) ? palette->signal : palette->text};
        EMBED_CALL(skeletonview_plot_square_draw, SkeletonviewCtx, .work = square.work, .shown = square.shown,
                   .laid = square.laid, .color = square.color, .to = here, .pixels = side);
    }
}

// The name of the row `at` in `rect`: its dot, filled where it is on, then its icon and its name stepped in by its
// kind. The dot of a property, of an event and of the draw order has the color of its keys
EMBED_INLINE void graph_name_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonGraphRow *const row = &args->shown->graph[args->at];
    const Rect rect = args->rect;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_INDENT);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY);
    const Rect dot = {rect.x + ((rect.height - side) / 2), rect.y + ((rect.height - side) / 2), side, side};
    const int curve = row->kind == REDDO2D_DOPESHEET_TIMELINE;
    const Color color = (row->timeline != REDDO2D_NONE) ? skeletonview_key_color(palette, row->type) : palette->text;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = dot, .color = palette->line);
    if (row->shown != 0u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){dot.x + 1, dot.y + 1, dot.width - 2, dot.height - 2}, .color = color);
    }
    const int depth = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? 0 : (curve ? 2 : 1);
    const SkeletonviewCtx icon = {
        .work = work, .shown = args->shown, .rect = rect, .x = rect.x + rect.height + (pad / 2) + (depth * indent)};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect,
               .x = skeletonview_item_icon_draw(&icon, row->target, row->type), .text = row->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}),
               .color = curve ? palette->text_2 : palette->text);
}

void skeletonview_graph_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->keys, .color = palette->well);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->ruler.x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
               .color = palette->line);
    EMBED_CALL(graph_grid_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    EMBED_CALL(graph_ruler_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    for (unsigned int at = 0u; at < shown->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &shown->graph[at];
        if ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u) && (row->points != 0u))
        {
            EMBED_CALL(graph_curve_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at);
        }
    }
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
               .rect =
                   EMBED_CALL(skeletonview_before_rect, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid),
               .text = "first", .lit = 0ULL);
    const int bottom = laid->names.y + laid->names.height;
    // a row that the foot of the names cuts stays above it
    WorkCfg listed = *work;
    listed.rect = laid->names;
    const R2dSkeletonSlidePlace slide = EMBED_CALL(skeletonview_slides.place, SkeletonviewSlidesCfg,
                                                   .at = SKELETONVIEW_SLIDE_GRAPH, .row = laid->foot_row);
    const unsigned int first = EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = shown->graph,
                                          .count = shown->graph_rows, .at = shown->graph_first, .steps = slide.steps);
    Rect rect = {laid->names.x, laid->names.y - slide.up, laid->names.width, laid->foot_row};
    for (unsigned int at = first; (at < shown->graph_rows) && (rect.y < bottom); at += 1u)
    {
        // a curve after the first of its property has no name
        if (shown->graph[at].part != 0u)
        {
            continue;
        }
        if ((unsigned long long)shown->graph[at].line == args->lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &listed, .rect = rect,
                       .color = palette->selection_idle);
        }
        EMBED_CALL(graph_name_draw, SkeletonviewCtx, .work = &listed, .shown = shown, .laid = laid, .at = at,
                   .rect = rect);
        rect.y += laid->foot_row;
    }
    // the frame on show is a line of the signal color down the ruler and the plot
    const int x =
        EMBED_CALL(skeletonview_plot_x, SkeletonviewCtx, .shown = shown, .laid = laid, .place = shown->moment);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height}, .color = palette->signal);
    EMBED_CALL(skeletonview_plot_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
}
