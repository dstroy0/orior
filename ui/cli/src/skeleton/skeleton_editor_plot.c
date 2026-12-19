// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_plot.c: the calls of the Graph of the skeleton editor, and the box of its plot. The box holds the
// frame at its left, the value at its foot, the frames across it and the values up it. Frame fits the box to the
// curves, Auto fits it at each read, and the wheel zooms it round a place. A right drag pans the box, and Alt with a
// right drag zooms each axis of it apart
#include "skeleton_editor_internal.h"

#include "../../../../includes/arith/arith.h"

// the share of the plot that a fit leaves at each side of what it fits
#define PLOT_MARGIN 0.1f
// The zoom of one turn of the wheel, and the most turns that one call takes. Then the least and the most room of the
// plot along an axis
#define PLOT_ZOOM 1.1f
#define PLOT_TURNS 64
#define PLOT_LEAST 0.001f
#define PLOT_MOST 1000000.0f
// the turns of the wheel that Alt with a right drag across the whole plot zooms by
#define PLOT_STRETCH 16.0f

// The least and the most frame and value that a fit holds, and whether it holds any
typedef struct
{
    float least[2];
    float most[2];
    int any;
} PlotReach;

// `reach` grown to hold the frame `frame` and the value `value`
static void plot_reached(PlotReach *reach, float frame, float value)
{
    const float places[2] = {frame, value};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        reach->least[axis] = (places[axis] < reach->least[axis]) ? places[axis] : reach->least[axis];
        reach->most[axis] = (places[axis] > reach->most[axis]) ? places[axis] : reach->most[axis];
    }
    reach->any = 1;
}

// `reach` grown to hold each key of the curves whose dot is on, with its handles. Where `selected` is 1, it holds each
// selected key alone
static void plot_keys_reached(PlotReach *reach, int selected)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[at];
        const unsigned int keys = ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u)) ? row->keys : 0u;
        for (unsigned int part = 0u; part < keys; part += 1u)
        {
            const CliSkeletonGraphKey *const key = &editor->graph_keys[row->first_key + part];
            if (selected && (key->selected == 0u))
            {
                continue;
            }
            plot_reached(reach, key->frame, key->value);
            if (key->handled != 0u)
            {
                plot_reached(reach, key->handles[0], key->handles[1]);
                plot_reached(reach, key->handles[2], key->handles[3]);
            }
        }
    }
}

void skeleton_editor_graph_fitted(int selected)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    PlotReach reach = {{PLOT_MOST, PLOT_MOST}, {-PLOT_MOST, -PLOT_MOST}, 0};
    if (selected)
    {
        plot_keys_reached(&reach, 1);
    }
    if (!reach.any)
    {
        plot_keys_reached(&reach, 0);
    }
    // with no key, the plot shows each frame of the animation and the values from -1 to 1
    const float frames = (editor->span.frames != 0u) ? (float)editor->span.frames : 1.0f;
    if (!reach.any)
    {
        plot_reached(&reach, 0.0f, -1.0f);
        plot_reached(&reach, frames, 1.0f);
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float apart = reach.most[axis] - reach.least[axis];
        const float room = (apart > 1.0f) ? apart : 1.0f;
        const float middle = (reach.most[axis] + reach.least[axis]) * 0.5f;
        editor->plot[axis + 2u] = room * (1.0f + (2.0f * PLOT_MARGIN));
        editor->plot[axis] = middle - (editor->plot[axis + 2u] * 0.5f);
    }
}

void cli_skeleton_graph_tabbed(const CliSkeletonEditorCfg *args)
{
    g_skeleton_editor.tab =
        (args->at == CLI_SKELETON_EDITOR_GRAPH) ? CLI_SKELETON_EDITOR_GRAPH : CLI_SKELETON_EDITOR_DOPESHEET;
    // while Sync is on, the foot holds each view, and a change of the tab changes no rows
    if (!skeleton_editor_synced())
    {
        skeleton_editor_graph_read();
    }
}

void cli_skeleton_graph_dotted(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= editor->graph_rows)
    {
        return;
    }
    const CliSkeletonGraphRow *const row = &editor->graph[args->at];
    // the dot of the overview reaches each row, the dot of a record its curves, and the dot of a curve itself
    const unsigned int last = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? editor->graph_rows : (args->at + 1u);
    unsigned int end = last;
    while ((row->kind == REDDO2D_DOPESHEET_RECORD) && (end < editor->graph_rows) &&
           (editor->graph[end].kind == REDDO2D_DOPESHEET_TIMELINE))
    {
        end += 1u;
    }
    const int set = row->shown == 0u;
    for (unsigned int at = args->at; at < end; at += 1u)
    {
        if (editor->graph[at].kind == REDDO2D_DOPESHEET_TIMELINE)
        {
            skeleton_editor_graph_dot_put(&editor->graph[at], set);
        }
    }
    skeleton_editor_graph_dots_read();
    if (editor->graph_auto)
    {
        skeleton_editor_graph_fitted(0);
    }
    // while Sync is on, the rows of the Dopesheet follow the curves on show
    if (skeleton_editor_synced())
    {
        skeleton_editor_sheet_read();
    }
}

void cli_skeleton_graph_framed(const CliSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_graph_fitted(1);
}

void cli_skeleton_graph_before(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    // a quarter of the frames on show more stands before frame 0, and Auto goes off so that no fit takes it away
    editor->plot[0] -= editor->plot[2] * 0.25f;
    editor->graph_auto = 0;
}

void cli_skeleton_graph_automatic(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->graph_auto = !editor->graph_auto;
    if (editor->graph_auto)
    {
        skeleton_editor_graph_fitted(0);
    }
}

void cli_skeleton_graph_axis_turned(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // the bit of the axis, 0 for no such axis
    const unsigned int axis = (args->at < 2u) ? (1u << args->at) : 0u;
    const unsigned int off = editor->graph_axes_off ^ axis;
    editor->graph_axes_off = (off == CLI_SKELETON_GRAPH_AXES) ? editor->graph_axes_off : off;
}

void cli_skeleton_graph_snapping_turned(const CliSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.graph_snap_off = !g_skeleton_editor.graph_snap_off;
}

void cli_skeleton_graph_handle_moded(const CliSkeletonEditorCfg *args)
{
    g_skeleton_editor.graph_shape = (args->at < 2u) ? args->at : g_skeleton_editor.graph_shape;
}

void cli_skeleton_graph_zoomed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int turns = (args->rows < -PLOT_TURNS) ? -PLOT_TURNS : ((args->rows > PLOT_TURNS) ? PLOT_TURNS : args->rows);
    const int count = (turns < 0) ? -turns : turns;
    float factor = 1.0f;
    for (int turn = 0; turn < count; turn += 1)
    {
        factor *= PLOT_ZOOM;
    }
    factor = (turns < 0) ? (1.0f / factor) : factor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float had = editor->plot[axis + 2u];
        const float asked = had * factor;
        const float room = (asked < PLOT_LEAST) ? PLOT_LEAST : ((asked > PLOT_MOST) ? PLOT_MOST : asked);
        const float share = (had > 0.0f) ? (room / had) : 1.0f;
        editor->plot[axis] = places[axis] - ((places[axis] - editor->plot[axis]) * share);
        editor->plot[axis + 2u] = room;
    }
}

void cli_skeleton_graph_scrolled(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int last = (editor->graph_rows != 0u) ? (editor->graph_rows - 1u) : 0u;
    editor->graph_first = (args->at < last) ? args->at : last;
}

void cli_skeleton_graph_held(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->plot_held, .src = editor->plot, .bytes = sizeof(editor->plot));
    editor->plot_pressed[0] = args->x;
    editor->plot_pressed[1] = args->y;
    editor->plot_hold = 1;
}

int cli_skeleton_graph_panned(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; editor->plot_hold && (axis < 2u); axis += 1u)
    {
        editor->plot[axis] =
            editor->plot_held[axis] - ((places[axis] - editor->plot_pressed[axis]) * editor->plot_held[axis + 2u]);
    }
    return editor->plot_hold;
}

int cli_skeleton_graph_stretched(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const float places[2] = {args->x, args->y};
    for (unsigned int axis = 0u; editor->plot_hold && (axis < 2u); axis += 1u)
    {
        // a move across the whole plot is PLOT_STRETCH turns of the wheel, and a move to the right or up zooms in
        const float turns = (editor->plot_pressed[axis] - places[axis]) * PLOT_STRETCH;
        const float clamped = arith_min_f32(arith_max_f32(turns, -(float)PLOT_TURNS), (float)PLOT_TURNS);
        const float asked = editor->plot_held[axis + 2u] * arith_pow_f32(PLOT_ZOOM, clamped);
        const float room = arith_min_f32(arith_max_f32(asked, PLOT_LEAST), PLOT_MOST);
        const float pressed = editor->plot_held[axis] + (editor->plot_pressed[axis] * editor->plot_held[axis + 2u]);
        editor->plot[axis] = pressed - (editor->plot_pressed[axis] * room);
        editor->plot[axis + 2u] = room;
    }
    return editor->plot_hold;
}

void skeleton_editor_plot_swept(float frame, float value)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->plot_box[2] = frame;
    editor->plot_box[3] = value;
    const float left = (editor->plot_box[0] < frame) ? editor->plot_box[0] : frame;
    const float right = (editor->plot_box[0] < frame) ? frame : editor->plot_box[0];
    const float foot = (editor->plot_box[1] < value) ? editor->plot_box[1] : value;
    const float top = (editor->plot_box[1] < value) ? value : editor->plot_box[1];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->selection, .src = editor->base,
               .bytes = (size_t)editor->bases * sizeof(unsigned int));
    editor->selections = editor->bases;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int shown = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int at = 0u; shown && (at < curve->keys); at += 1u)
        {
            const CliSkeletonGraphKey *const key = &editor->graph_keys[curve->first_key + at];
            const int inside = (left <= key->frame) && (key->frame <= right) && (foot <= key->value) &&
                               (key->value <= top) && (editor->selections < CLI_SKELETON_EDITOR_SHEET_KEYS);
            // a key inside adds its line, and the sort keeps each line once
            editor->selection[editor->selections] = key->line;
            editor->selections += (unsigned int)inside;
        }
    }
    skeleton_editor_selection_sorted();
}

void cli_skeleton_graph_boxed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->selections = (args->adds != 0) ? editor->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->base, .src = editor->selection,
               .bytes = (size_t)editor->selections * sizeof(unsigned int));
    editor->bases = editor->selections;
    editor->plot_boxing = 1;
    editor->plot_box[0] = args->x;
    editor->plot_box[1] = args->y;
    editor->plot_box[2] = args->x;
    editor->plot_box[3] = args->y;
    skeleton_editor_selection_sorted();
}
