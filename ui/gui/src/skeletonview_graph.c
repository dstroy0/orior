// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_graph.c: the Graph of the skeleton editor, in the room of the Dopesheet where its tab is on show. The
// names of its rows stand at the left, each after its dot. The plot stands at the right, under the ruler of its frames.
//
// The plot puts the frame across and the value up. Each curve with a set dot is a line through its points, in the
// color of its value. Each key is a square on its curve, and the selected key stands in the signal color. A key of a
// bezier joins its handles by lines. A line of the signal color marks the frame on show. The wheel zooms the plot round
// the pointer, and scrolls the names
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/window/input_event.h"
#include "../../cli/src/editor/view.h"

// the steps between two numbers of the ruler, in frames, from the least
#define GRAPH_STEPS 9u
static const unsigned int s_steps[GRAPH_STEPS] = {1u, 2u, 5u, 10u, 20u, 50u, 100u, 200u, 500u};
// The most pixels from the plot that a place goes before it stops, far inside an int. Then the most lines of the grid
// of the values, and the most places after the point of a number of the grid
#define GRAPH_FAR 100000.0f
#define GRAPH_LINES 64u
#define GRAPH_PLACES 4u

// the place across the plot of the frame `place`
EMBED_INLINE int graph_x(const SkeletonviewCtx *args)
{
    const GuiRect plot = args->laid->keys;
    const float *const box = args->shown->plot;
    const float across = (box[2] > 0.0f) ? box[2] : 1.0f;
    const float x = (float)plot.x + (((args->place - box[0]) / across) * (float)plot.width);
    // a place past the plot stops GRAPH_FAR pixels from it, far inside an int
    return (int)arith_round_f32(arith_min_f32(arith_max_f32(x, -GRAPH_FAR), GRAPH_FAR));
}

// the place down the plot of the value `place`
EMBED_INLINE int graph_y(const SkeletonviewCtx *args)
{
    const GuiRect plot = args->laid->keys;
    const float *const box = args->shown->plot;
    const float up = (box[3] > 0.0f) ? box[3] : 1.0f;
    const float y = (float)(plot.y + plot.height) - (((args->place - box[1]) / up) * (float)plot.height);
    // a place past the plot stops GRAPH_FAR pixels from it, far inside an int
    return (int)arith_round_f32(arith_min_f32(arith_max_f32(y, -GRAPH_FAR), GRAPH_FAR));
}

// the frame of the plot at the place `x`, and the value at the place `y`
typedef struct
{
    float frame;
    float value;
} GraphPlace;

EMBED_INLINE GraphPlace graph_place(const SkeletonviewCtx *args)
{
    const GuiRect plot = args->laid->keys;
    const float *const box = args->shown->plot;
    // a place in the view is a few thousand pixels, far inside a float
    const float across = (float)((plot.width > 0) ? plot.width : 1);
    const float down = (float)((plot.height > 0) ? plot.height : 1);
    return (GraphPlace){box[0] + (((float)(args->x - plot.x) / across) * box[2]),
                        box[1] + (((float)(plot.y + plot.height - args->y) / down) * box[3])};
}

// The color of the curve `at` of a key of `length` curves. One curve takes the link color. Else x and red take the
// red of a failed dot, and y and green the green of a dot that is up. Blue takes the link color, and alpha the second
// text color
EMBED_INLINE GuiColor graph_color(const SkeletonviewCtx *args)
{
    const GuiPalette *const palette = args->work->palette;
    const GuiColor colors[4] = {palette->dot_failed, palette->dot_up, palette->link, palette->text_2};
    return (args->length <= 1ULL) ? palette->link : colors[args->at % 4u];
}

// the row of the Graph at the place `y` of the names, from the first row on show, and the count of rows past the last
EMBED_INLINE unsigned int graph_row_at(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // the place is inside the names, and the row under it is not negative
    const unsigned int row =
        args->shown->graph_first + (unsigned int)((args->y - laid->names.y) / ((laid->row > 0) ? laid->row : 1));
    return (row < args->shown->graph_rows) ? row : args->shown->graph_rows;
}

int skeletonview_graph_hit(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid->ruler, .x = work->x, .y = work->y))
    {
        *work->index_out = GUI_SKELETONVIEW_PLOT_RULER;
        return 1;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        *work->index_out = GUI_SKELETONVIEW_PLOT;
        return 1;
    }
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid->names, .x = work->x, .y = work->y))
    {
        return 0;
    }
    const unsigned int row = EMBED_CALL(graph_row_at, SkeletonviewCtx, .shown = shown, .laid = laid, .y = work->y);
    const int dot = work->x < laid->names.x + laid->row;
    *work->index_out = (row == shown->graph_rows) ? GUI_SKELETONVIEW_SHEET
                                                  : ((dot ? GUI_SKELETONVIEW_DOTS : GUI_SKELETONVIEW_CURVES) + row);
    return 1;
}

unsigned int skeletonview_graph_press(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const unsigned int index = work->index;
    if (index == GUI_SKELETONVIEW_PLOT_RULER)
    {
        const GraphPlace place =
            EMBED_CALL(graph_place, SkeletonviewCtx, .shown = shown, .laid = args->laid, .x = work->x, .y = work->y);
        const float frame = arith_round_f32(place.frame);
        // a frame of the ruler is a few thousand at most, far inside an unsigned int
        (void)EMBED_CALL(cli_skeleton_sheet.framed, CliSkeletonEditorCfg,
                         .at = (frame > 0.0f) ? (unsigned int)frame : 0u);
        return GUI_WORK_TAKEN;
    }
    if ((index >= GUI_SKELETONVIEW_DOTS) && (index < GUI_SKELETONVIEW_DOTS + shown->graph_rows))
    {
        EMBED_CALL(cli_skeleton_graph.dotted, CliSkeletonEditorCfg, .at = index - GUI_SKELETONVIEW_DOTS);
        return GUI_WORK_TAKEN;
    }
    if ((index >= GUI_SKELETONVIEW_CURVES) && (index < GUI_SKELETONVIEW_CURVES + shown->graph_rows))
    {
        const CliViewInput placed = {.type = CLI_VIEW_POSITION,
                                     .row = shown->graph[index - GUI_SKELETONVIEW_CURVES].line - 1ULL,
                                     .column = 0ULL};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = shown->key, .input = &placed,
                         .err_msg = &err_msg);
        return GUI_WORK_CURSOR;
    }
    return ((index == GUI_SKELETONVIEW_PLOT) || (index == GUI_SKELETONVIEW_SHEET)) ? GUI_WORK_TAKEN : GUI_WORK_PASSED;
}

int skeletonview_graph_wheel(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        const GraphPlace place =
            EMBED_CALL(graph_place, SkeletonviewCtx, .shown = args->shown, .laid = laid, .x = work->x, .y = work->y);
        EMBED_CALL(cli_skeleton_graph.zoomed, CliSkeletonEditorCfg, .x = place.frame, .y = place.value,
                   .rows = work->rows);
        return 1;
    }
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid->names, .x = work->x, .y = work->y))
    {
        return 0;
    }
    // the rows of a Graph are far fewer than an int counts
    const long long asked = (long long)args->shown->graph_first + (long long)work->rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    EMBED_CALL(cli_skeleton_graph.scrolled, CliSkeletonEditorCfg, .at = (asked < 0LL) ? 0u : (unsigned int)asked);
    return 1;
}

// the place x, y of `work` as a share of the plot, across from its left and up from its foot
EMBED_INLINE GraphPlace graph_share(const SkeletonviewCtx *args)
{
    const GuiRect plot = args->laid->keys;
    // a place in the view is a few thousand pixels, far inside a float
    const float across = (float)((plot.width > 0) ? plot.width : 1);
    const float down = (float)((plot.height > 0) ? plot.height : 1);
    return (GraphPlace){(float)(args->work->x - plot.x) / across, (float)(plot.y + plot.height - args->work->y) / down};
}

unsigned int skeletonview_graph_right_press(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->laid->keys, .x = work->x, .y = work->y))
    {
        return GUI_WORK_PASSED;
    }
    const GraphPlace share = EMBED_CALL(graph_share, SkeletonviewCtx, .work = work, .laid = args->laid);
    EMBED_CALL(cli_skeleton_graph.held, CliSkeletonEditorCfg, .x = share.frame, .y = share.value);
    return GUI_WORK_TAKEN;
}

int skeletonview_graph_dragged(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GraphPlace share = EMBED_CALL(graph_share, SkeletonviewCtx, .work = work, .laid = args->laid);
    return ((work->mods & GUI_MOD_ALT) != 0u)
               ? EMBED_CALL(cli_skeleton_graph.stretched, CliSkeletonEditorCfg, .x = share.frame, .y = share.value)
               : EMBED_CALL(cli_skeleton_graph.panned, CliSkeletonEditorCfg, .x = share.frame, .y = share.value);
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
// 1, 2 and 5 times a power of 10 whose lines stand GUI_SKELETONVIEW_TICKS apart
EMBED_INLINE void graph_grid_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect plot = args->laid->keys;
    const float *const box = args->shown->plot;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_TICKS);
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
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GAP);
    for (unsigned int at = 0u; at < GRAPH_LINES; at += 1u)
    {
        const float value = first + ((float)at * step);
        const int y = EMBED_CALL(graph_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = value);
        if (y < plot.y)
        {
            break;
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (GuiRect){plot.x, y, plot.width, 1},
                   .color = palette->line);
        char number[32];
        VerbaLinea line = {number, sizeof(number), 0u, NULL, NULL, 0u};
        graph_number_put(&line, value, places);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (GuiRect){plot.x, y - args->laid->row, plot.width, args->laid->row}, .x = plot.x + pad,
                   .text = number, .length = line.at, .color = palette->text_2);
    }
}

// The ruler of the plot: a tick at each step of frames, with its number over it. The step is the least of s_steps
// whose numbers stand GUI_SKELETONVIEW_TICKS apart
EMBED_INLINE void graph_ruler_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect ruler = args->laid->ruler;
    const float *const box = args->shown->plot;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_TICKS);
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
        const int x = EMBED_CALL(graph_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = frame);
        if (x > ruler.x + ruler.width)
        {
            break;
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (GuiRect){x, foot - (ruler.height / 2), 1, ruler.height / 2}, .color = palette->line);
        char number[24];
        VerbaLinea line = {number, sizeof(number), 0u, NULL, NULL, 0u};
        // a frame of the ruler is a few thousand at most, far inside an unsigned long long
        mmgr_line_decimal(&line, (unsigned long long)frame, 1u);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (GuiRect){ruler.x, ruler.y, ruler.width, ruler.height / 2}, .x = x + 2, .text = number,
                   .length = line.at, .color = palette->text_2);
    }
}

// the line from the frame and value `from` to `to` of the plot, in `color`, clipped to the plot
EMBED_INLINE void graph_line_draw(const SkeletonviewCtx *args, const float *from, const float *to)
{
    EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = args->work->raster,
               .x0 = EMBED_CALL(graph_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = from[0]),
               .y0 = EMBED_CALL(graph_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = from[1]),
               .x1 = EMBED_CALL(graph_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = to[0]),
               .y1 = EMBED_CALL(graph_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = to[1]),
               .color = args->color, .clip = args->laid->keys);
}

// A square of `side` pixels in the middle of the frame and the value `at` of the plot, in `color`
EMBED_INLINE void graph_square_draw(const SkeletonviewCtx *args, const float *at, int side)
{
    const int x = EMBED_CALL(graph_x, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = at[0]);
    const int y = EMBED_CALL(graph_y, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .place = at[1]);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->work->raster,
               .rect =
                   EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                              .one = (GuiRect){x - (side / 2), y - (side / 2), side, side}, .other = args->laid->keys),
               .color = args->color);
}

// The curve of the row `at`: the line through its points in its color, then the handles of each bezier key, then
// each key
EMBED_INLINE void graph_curve_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSkeletonGraphRow *const row = &shown->graph[args->at];
    const GuiColor color =
        EMBED_CALL(graph_color, SkeletonviewCtx, .work = work, .at = row->value, .length = row->curves);
    const SkeletonviewCtx drawn = {.work = work, .shown = shown, .laid = args->laid, .color = color};
    for (unsigned int at = 1u; at < row->points; at += 1u)
    {
        const CliSkeletonGraphPoint *const point = &shown->graph_points[row->first_point + at];
        const float from[2] = {point[-1].frame, point[-1].value};
        const float to[2] = {point->frame, point->value};
        graph_line_draw(&drawn, from, to);
    }
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY);
    const SkeletonviewCtx handle = {.work = work, .shown = shown, .laid = args->laid, .color = palette->text_2};
    for (unsigned int at = 0u; at < row->keys; at += 1u)
    {
        const CliSkeletonGraphKey *const key = &shown->graph_keys[row->first_key + at];
        if ((key->handled == 0u) || (at + 1u >= row->keys))
        {
            continue;
        }
        const float here[2] = {key->frame, key->value};
        const float there[2] = {key[1].frame, key[1].value};
        graph_line_draw(&handle, here, &key->handles[0]);
        graph_line_draw(&handle, there, &key->handles[2]);
        graph_square_draw(&handle, &key->handles[0], side / 2);
        graph_square_draw(&handle, &key->handles[2], side / 2);
    }
    for (unsigned int at = 0u; at < row->keys; at += 1u)
    {
        const CliSkeletonGraphKey *const key = &shown->graph_keys[row->first_key + at];
        const float here[2] = {key->frame, key->value};
        const SkeletonviewCtx square = {.work = work,
                                        .shown = shown,
                                        .laid = args->laid,
                                        .color = (key->selected != 0u) ? palette->signal : palette->text};
        graph_square_draw(&square, here, side);
    }
}

// The name of the row `at` in `rect`: its dot, filled where it is on, then its name stepped in by its kind. A curve
// stands in its color
EMBED_INLINE void graph_name_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const CliSkeletonGraphRow *const row = &args->shown->graph[args->at];
    const GuiRect rect = args->rect;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_INDENT);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY);
    const GuiRect dot = {rect.x + ((rect.height - side) / 2), rect.y + ((rect.height - side) / 2), side, side};
    const int curve = row->kind == REDDO2D_DOPESHEET_TIMELINE;
    const GuiColor color =
        curve ? EMBED_CALL(graph_color, SkeletonviewCtx, .work = work, .at = row->value, .length = row->curves)
              : palette->text;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = dot, .color = palette->line);
    if (row->shown != 0u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (GuiRect){dot.x + 1, dot.y + 1, dot.width - 2, dot.height - 2}, .color = color);
    }
    const int depth = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? 0 : (curve ? 2 : 1);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect,
               .x = rect.x + rect.height + (pad / 2) + (depth * indent), .text = row->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}), .color = color);
}

void skeletonview_graph_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->keys, .color = palette->well);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (GuiRect){laid->ruler.x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
               .color = palette->line);
    EMBED_CALL(graph_grid_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    EMBED_CALL(graph_ruler_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    for (unsigned int at = 0u; at < shown->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const row = &shown->graph[at];
        if ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u))
        {
            EMBED_CALL(graph_curve_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at);
        }
    }
    const int bottom = laid->names.y + laid->names.height;
    GuiRect rect = {laid->names.x, laid->names.y, laid->names.width, laid->row};
    for (unsigned int at = shown->graph_first; (at < shown->graph_rows) && (rect.y < bottom); at += 1u)
    {
        if ((unsigned long long)shown->graph[at].line == args->lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = palette->hover);
        }
        EMBED_CALL(graph_name_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at,
                   .rect = rect);
        rect.y += laid->row;
    }
    // The frame on show is a line of the signal color down the ruler and the plot. A frame of an animation is a few
    // thousand at most, far inside a float
    const int x = EMBED_CALL(graph_x, SkeletonviewCtx, .shown = shown, .laid = laid, .place = (float)shown->at);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (GuiRect){x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
               .color = palette->signal);
}
