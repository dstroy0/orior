// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_curve.c: the edits of the keys in the plot of the Graph, as Spine does them. The Graph and the
// Dopesheet share one selection of the lines of keys. A press on a key selects it and shows its frame. A drag in empty
// room draws a box, and the box selects each key of a curve on show that it holds.
//
// A drag of a selected key takes the body of the active animation once, at its press (skeleton_editor_keys.c). Each
// curve on show of each selected key goes into the drag, with its key as the take holds it. Each move starts again from
// the take. Each curve takes its value at the press plus the rise of the pointer, and the keys move by the frames of
// the pointer. One undo takes back the whole drag.
//
// A drag of a handle of a bezier holds its one curve. The handle follows the pointer inside its step, and the key takes
// a bezier of its own (dopesheet_curve.c). A key outside the selection becomes the selection at the press. The other
// handle of the same key turns with it, unless the key is separate, and Alt at the press makes the key separate.
//
// A drag of an edge of the box of the selected keys scales them in time from the other edge.
//
// A curve button gives each selected key its curve, as one step of undo.
//
// The cursor of the text names the record of the Graph. Thus each write puts the cursor back on the key that it was on,
// or at its place against the body
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// A curve of a drag: the place of its key in the take and the place of the curve in the key. Then the first byte, the
// bytes and the values of the key in the take at the press
typedef struct
{
    unsigned int entry;
    unsigned int value;
    unsigned int from;
    unsigned int bytes;
    float values[REDDO2D_CURVES];
} CurveHeld;

// The drag of the keys of the Graph: its curves and their count, and the bytes of the take at the press. Then the frame
// and the value of the press, and the shift and the rise of the last write. Then whether it holds and whether it wrote.
//
// A drag of a handle holds one curve. `handle` is 0 for the handle out of its key and 1 for the handle into the next
// key, and REDDO2D_NONE for a drag of keys. `kept` is the key of the handle as the take holds it at the press, and
// `origin` is the frame and the value of the handle there. `partner` is the place in the take of the key with the
// other handle of the same key, REDDO2D_NONE for none. `partner_kept` is that key at the press.
//
// A drag of an edge of the box of the selected keys holds `edge`, 0 for the left and 1 for the right, and
// REDDO2D_NONE for another drag. `ends` are the first and the last frame of the box at the press.
//
// A drag of keys holds the key of its press as `anchor`, its place among the curves of the drag, and REDDO2D_NONE for
// none. `anchor_row` is the row of the Graph of its curve, and `anchor_value` its value in the plot at the press. The
// snaps of the drag move that key.
//
// The cursor ends the record. First comes whether the view gave one. Then comes the place in the take of the key that
// it was on, REDDO2D_NONE for none. Then come its line from 0, or its lines past the body where `after` is 1, and its
// column
typedef struct
{
    CurveHeld curves[CLI_SKELETON_GRAPH_KEYS];
    unsigned int count;
    unsigned int length;
    float pressed[2];
    double shift;
    float rise;
    int held;
    int written;
    unsigned int handle;
    Reddo2dDopesheetEntry kept;
    float origin[2];
    unsigned int partner;
    Reddo2dDopesheetEntry partner_kept;
    unsigned int edge;
    float ends[2];
    unsigned int anchor;
    unsigned int anchor_row;
    float anchor_value;
    int placed;
    unsigned int cursor_entry;
    unsigned long long cursor_line;
    int after;
    unsigned long long cursor_column;
} CurveDrag;

static CurveDrag s_curve_drag;

// The place of the key of the take whose statement is at `line` from 1, REDDO2D_NONE where none is. The keys of a take
// stand in the order of their lines, and a binary search finds one
static unsigned int curve_entry_found(const SkeletonKeysTake *take, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = take->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = take->entries[middle].statement < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < take->count) && (take->entries[low].statement == line)) ? low : REDDO2D_NONE;
}

unsigned long long cli_skeleton_graph_keyed(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= editor->graph_key_count)
    {
        return 0ULL;
    }
    const unsigned int line = editor->graph_keys[args->at].line;
    const float frame = editor->graph_keys[args->at].frame;
    skeleton_editor_line_chosen(line, args->adds);
    // a frame of a key is not below 0, and far inside an unsigned int
    (void)cli_skeleton_sheet_framed(&(CliSkeletonEditorCfg){.at = (unsigned int)(frame + 0.5f)});
    return line;
}

// The curves on show of the selected keys put into the drag, each with its key as the take holds it. A deform has no
// value to set, and stays out
static void curve_curves_held(const SkeletonKeysTake *take)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    CurveDrag *const drag = &s_curve_drag;
    drag->count = 0u;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int moves = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u) &&
                          (curve->timeline != REDDO2D_TIMELINE_DEFORM);
        for (unsigned int at = 0u; moves && (at < curve->keys); at += 1u)
        {
            const CliSkeletonGraphKey *const key = &editor->graph_keys[curve->first_key + at];
            const unsigned int entry = (key->selected != 0u) ? curve_entry_found(take, key->line) : REDDO2D_NONE;
            if ((entry == REDDO2D_NONE) || (drag->count >= CLI_SKELETON_GRAPH_KEYS))
            {
                continue;
            }
            CurveHeld *const held = &drag->curves[drag->count];
            *held = (CurveHeld){entry, curve->value, take->entries[entry].from, take->entries[entry].bytes, {0.0f}};
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = held->values, .src = take->entries[entry].values,
                       .bytes = sizeof(held->values));
            drag->count += 1u;
        }
    }
}

// The drag begun at the frame `x` and the value `y` of `args`, over the take at the press. The cursor of the text and
// its place against the body go into the drag
static void curve_drag_begun(const SkeletonKeysTake *take, const CliSkeletonEditorCfg *args)
{
    CurveDrag *const drag = &s_curve_drag;
    drag->length = take->length;
    drag->pressed[0] = args->x;
    drag->pressed[1] = args->y;
    drag->shift = 0.0;
    drag->rise = 0.0f;
    drag->written = 0;
    Position cursor = {0ULL, 0ULL};
    drag->placed = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = g_skeleton_editor.key, .cursor = &cursor);
    const unsigned long long end = (unsigned long long)take->body.line - 1ULL + take->lines;
    // a line of a text that reads as a skeleton is far inside an unsigned int
    drag->cursor_entry = curve_entry_found(take, (unsigned int)(cursor.line + 1ULL));
    drag->after = cursor.line >= end;
    drag->cursor_line = drag->after ? (cursor.line - end) : cursor.line;
    drag->cursor_column = cursor.col;
}

// the row of the Graph whose curve holds the key `at`, REDDO2D_NONE where none does
static unsigned int curve_row_found(unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int holds = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (at >= curve->first_key) &&
                          (at - curve->first_key < curve->keys);
        found = holds ? row : found;
    }
    return found;
}

int cli_skeleton_graph_grabbed(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    CurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    curve_curves_held(take);
    curve_drag_begun(take, args);
    // the key of the press anchors the snaps of the drag
    const unsigned int row = (args->at < editor->graph_key_count) ? curve_row_found(args->at) : REDDO2D_NONE;
    const unsigned int entry =
        (row != REDDO2D_NONE) ? curve_entry_found(take, editor->graph_keys[args->at].line) : REDDO2D_NONE;
    const unsigned int value = (row != REDDO2D_NONE) ? editor->graph[row].value : REDDO2D_NONE;
    drag->anchor = REDDO2D_NONE;
    drag->anchor_row = row;
    drag->anchor_value = (row != REDDO2D_NONE) ? editor->graph_keys[args->at].value : 0.0f;
    for (unsigned int at = 0u; (entry != REDDO2D_NONE) && (at < drag->count); at += 1u)
    {
        const int pressed = (drag->curves[at].entry == entry) && (drag->curves[at].value == value);
        drag->anchor = pressed ? at : drag->anchor;
    }
    drag->held = drag->count != 0u;
    return drag->held;
}

int cli_skeleton_graph_handled(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    CurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    const unsigned int row = (args->at < editor->graph_key_count) ? curve_row_found(args->at) : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (args->handle > 1u) || (editor->graph_keys[args->at].handled == 0u))
    {
        return 0;
    }
    const CliSkeletonGraphKey key = editor->graph_keys[args->at];
    const unsigned int value = editor->graph[row].value;
    skeleton_editor_line_chosen(key.line, 0);
    const unsigned int entry =
        skeleton_editor_keys_taken() ? curve_entry_found(skeleton_editor_keys_take(), key.line) : REDDO2D_NONE;
    if (entry == REDDO2D_NONE)
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    drag->curves[0] = (CurveHeld){entry, value, take->entries[entry].from, take->entries[entry].bytes, {0.0f}};
    drag->count = 1u;
    drag->kept = take->entries[entry];
    // the other handle of the key is in the key before for the handle 0, and in the next key for the handle 1
    const CliSkeletonGraphRow *const curve = &editor->graph[row];
    const unsigned int place = args->at - curve->first_key;
    const int beside = (args->handle == 0u) ? (place > 0u) : (place + 1u < curve->keys);
    const unsigned int other = (args->handle == 0u) ? (args->at - 1u) : (args->at + 1u);
    drag->partner = beside ? curve_entry_found(take, editor->graph_keys[other].line) : REDDO2D_NONE;
    drag->partner_kept = (drag->partner != REDDO2D_NONE) ? take->entries[drag->partner] : drag->kept;
    // Alt at the press separates the two handles of the key of the handle, as in Spine
    Reddo2dDopesheetEntry *const pivot =
        (args->handle == 0u) ? &drag->kept : ((drag->partner != REDDO2D_NONE) ? &drag->partner_kept : NULL);
    if ((args->separates != 0) && (pivot != NULL))
    {
        pivot->separate = 1u;
    }
    drag->origin[0] = key.handles[2u * args->handle];
    drag->origin[1] = key.handles[(2u * args->handle) + 1u];
    curve_drag_begun(take, args);
    drag->handle = args->handle;
    drag->held = 1;
    return 1;
}

int cli_skeleton_graph_edged(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    CurveDrag *const drag = &s_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    // the box of the selected keys of the curves on show, from its first frame to its last
    float ends[2] = {3.0e38f, -3.0e38f};
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int shown = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int at = 0u; shown && (at < curve->keys); at += 1u)
        {
            const CliSkeletonGraphKey *const key = &editor->graph_keys[curve->first_key + at];
            const int selected = key->selected != 0u;
            ends[0] = (selected && (key->frame < ends[0])) ? key->frame : ends[0];
            ends[1] = (selected && (key->frame > ends[1])) ? key->frame : ends[1];
        }
    }
    if ((args->at > 1u) || !(ends[1] > ends[0]) || !skeleton_editor_keys_taken())
    {
        return 0;
    }
    curve_drag_begun(skeleton_editor_keys_take(), args);
    drag->shift = 1.0;
    drag->ends[0] = ends[0];
    drag->ends[1] = ends[1];
    drag->edge = args->at;
    drag->held = 1;
    return 1;
}

// The selected keys scaled by the edge of the drag at the frame `x`, by whole frames unless `free`. The other edge
// stays, and `shift` of the drag keeps the factor of the last write. 1 where the text changed
static int curve_edge_moved(const SkeletonKeysTake *take, float x, int free)
{
    CurveDrag *const drag = &s_curve_drag;
    const double moving = (double)drag->ends[drag->edge];
    const double pivot = (double)drag->ends[drag->edge ^ 1u];
    // a drag across the plot is far inside the places of a double
    const double frame = moving + (double)(x - drag->pressed[0]);
    const double whole = (double)(long long)(frame + ((frame < 0.0) ? -0.5 : 0.5));
    const double factor = (((free != 0) ? frame : whole) - pivot) / (moving - pivot);
    if (factor == drag->shift)
    {
        return 0;
    }
    const int written =
        skeleton_editor_keys_scaled(pivot / take->fps, factor, drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    drag->shift = written ? factor : drag->shift;
    drag->written = drag->written || written;
    return written;
}

void skeleton_editor_curve_cursor_kept(void)
{
    const CurveDrag *const drag = &s_curve_drag;
    if (!drag->held || !drag->placed)
    {
        return;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const int on_key = (drag->cursor_entry != REDDO2D_NONE) && (take->entries[drag->cursor_entry].line != REDDO2D_NONE);
    const unsigned long long row = on_key        ? (first + take->entries[drag->cursor_entry].line)
                                   : drag->after ? (first + take->lines + drag->cursor_line)
                                                 : drag->cursor_line;
    const ViewInput placed = {.type = VIEW_POSITION, .row = row, .column = drag->cursor_column};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = g_skeleton_editor.key, .input = &placed,
                     .err_msg = &err_msg);
}

// The box moved to the frame `frame` and the value `value`. The selection is the selection at the start of the box,
// and each key of a curve on show that the box holds
static void curve_box_swept(float frame, float value)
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

// The take with each curve of the drag at its value of the press plus `rise`. Each key goes back to its bytes of the
// press first, and the take to its length of the press. 1, or 0 where a new value has no room
static int curve_values_put(SkeletonKeysTake *take, float rise)
{
    const CurveDrag *const drag = &s_curve_drag;
    take->length = drag->length;
    for (unsigned int at = 0u; at < drag->count; at += 1u)
    {
        const CurveHeld *const held = &drag->curves[at];
        Reddo2dDopesheetEntry *const entry = &take->entries[held->entry];
        entry->from = held->from;
        entry->bytes = held->bytes;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->values, .src = held->values, .bytes = sizeof(held->values));
    }
    int put = 1;
    for (unsigned int at = 0u; (rise != 0.0f) && (at < drag->count); at += 1u)
    {
        const CurveHeld *const held = &drag->curves[at];
        put = put && EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = take->entries,
                                .entries_count = take->count, .entry = held->entry, .value = held->value,
                                .number = (double)(held->values[held->value] + rise), .text_out = take->text,
                                .length = take->length, .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
    }
    return put;
}

// The take with the handle of the drag at its place of the press, `shift` seconds and `rise` on. The key of the handle
// and the key of its other handle go back to their records of the press first. 1, or 0 where the key refuses the
// handle
static int curve_handle_put(SkeletonKeysTake *take, double shift, float rise)
{
    const CurveDrag *const drag = &s_curve_drag;
    const unsigned int entry = drag->curves[0].entry;
    take->entries[entry] = drag->kept;
    Reddo2dDopesheetEntry *const partner = (drag->partner != REDDO2D_NONE) ? &take->entries[drag->partner] : NULL;
    if (partner != NULL)
    {
        *partner = drag->partner_kept;
    }
    return EMBED_CALL(reddo2d_dopesheet.handled, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entry = entry, .value = drag->curves[0].value,
                      .handle = drag->handle, .seconds = ((double)drag->origin[0] / take->fps) + shift,
                      .number = (double)(drag->origin[1] + rise), .partner = partner);
}

// The value of a key of a curve on show outside the selection nearest to `target`, within `reach`, into `found`. A
// key of the row `row` comes first, as Spine prefers a key of the same curve. 1, or 0 where no key is within reach
static int curve_key_near(unsigned int row, float target, float reach, float *found)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the distances of the nearest key of the same curve and of any curve, past `reach` where none is near
    float same = reach + 1.0f;
    float any = reach + 1.0f;
    float same_value = 0.0f;
    float any_value = 0.0f;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[at];
        const int shown = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int key = 0u; shown && (key < curve->keys); key += 1u)
        {
            const CliSkeletonGraphKey *const held = &editor->graph_keys[curve->first_key + key];
            const float apart = (held->value > target) ? (held->value - target) : (target - held->value);
            const int free = held->selected == 0u;
            const int nearer_same = free && (at == row) && (apart < same);
            const int nearer_any = free && (apart < any);
            same_value = nearer_same ? held->value : same_value;
            same = nearer_same ? apart : same;
            any_value = nearer_any ? held->value : any_value;
            any = nearer_any ? apart : any;
        }
    }
    *found = (same <= reach) ? same_value : any_value;
    return (same <= reach) || (any <= reach);
}

// The rise `rise` of a drag of keys with the snaps of Spine, within the values `args->snap` of the pointer. With key
// snapping, the key of the press takes the value of a key near it. With Snapping, a rise within reach of 0 keeps the
// values of the press. Shift and Alt flip key snapping for the move. The snap goes to the white line of the Graph
static float curve_rise_snapped(const CliSkeletonEditorCfg *args, float rise)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const CurveDrag *const drag = &s_curve_drag;
    const int anchored = drag->anchor != REDDO2D_NONE;
    const float start = drag->anchor_value;
    const int snapping = editor->graph_snap_off == 0;
    const int keys = anchored && (snapping != (args->flips != 0));
    float found = 0.0f;
    const int near = keys && curve_key_near(drag->anchor_row, start + rise, args->snap, &found);
    const int kept = snapping && !near && (rise <= args->snap) && (rise >= -args->snap);
    editor->plot_snapped = near || (kept && anchored);
    editor->plot_snap = near ? found : start;
    return near ? (found - start) : (kept ? 0.0f : rise);
}

int cli_skeleton_graph_moved(const CliSkeletonEditorCfg *args)
{
    CurveDrag *const drag = &s_curve_drag;
    if (g_skeleton_editor.plot_boxing)
    {
        curve_box_swept(args->x, args->y);
        return 0;
    }
    if (!drag->held)
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    if (drag->edge != REDDO2D_NONE)
    {
        return curve_edge_moved(take, args->x, args->free);
    }
    // A handle follows the pointer, and keys move by whole frames unless free. A drag across the plot is far inside the
    // places of a double
    const int handles = drag->handle != REDDO2D_NONE;
    const double frames = (double)(args->x - drag->pressed[0]);
    const double whole = (double)(long long)(frames + ((frames < 0.0) ? -0.5 : 0.5));
    const double moved = (((args->free != 0) || handles) ? frames : whole) / take->fps;
    const double reached = (handles || ((take->least + moved) >= 0.0)) ? moved : -take->least;
    // the axes buttons hold a drag of keys to its time or to its value
    const unsigned int axes = CLI_SKELETON_GRAPH_AXES & ~g_skeleton_editor.graph_axes_off;
    const int across = handles || ((axes & CLI_SKELETON_GRAPH_LEFT_RIGHT) != 0u);
    const int up = handles || ((axes & CLI_SKELETON_GRAPH_UP_DOWN) != 0u);
    const double shift = across ? reached : 0.0;
    const float pulled = up ? (args->y - drag->pressed[1]) : 0.0f;
    const float rise = handles ? pulled : curve_rise_snapped(args, pulled);
    if ((shift == drag->shift) && (rise == drag->rise))
    {
        return 0;
    }
    const int put = handles ? curve_handle_put(take, shift, rise) : curve_values_put(take, rise);
    const int written = put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, handles ? 0.0 : shift,
                                                            drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    drag->shift = written ? shift : drag->shift;
    drag->rise = written ? rise : drag->rise;
    drag->written = drag->written || written;
    return written;
}

int cli_skeleton_graph_curved(const CliSkeletonEditorCfg *args)
{
    s_curve_drag.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    unsigned int curved = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        curved += (take->entries[at].selected != 0u) &&
                  (unsigned int)EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = take->entries,
                                           .entries_count = take->count, .entry = at, .curve = args->curve);
    }
    return (curved != 0u) && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

int cli_skeleton_graph_shaped(const CliSkeletonEditorCfg *args)
{
    s_curve_drag.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    unsigned int shaped = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        shaped += (take->entries[at].selected != 0u) && (take->entries[at].curves != 0u);
    }
    return (shaped != 0u) &&
           EMBED_CALL(reddo2d_dopesheet.shaped, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .preset = args->preset, .owner = g_skeleton_owner) &&
           skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

int skeleton_editor_curve_held(void)
{
    return s_curve_drag.held;
}

void skeleton_editor_curve_released(void)
{
    s_curve_drag.held = 0;
    s_curve_drag.written = 0;
    s_curve_drag.edge = REDDO2D_NONE;
    g_skeleton_editor.plot_boxing = 0;
    g_skeleton_editor.plot_snapped = 0;
}
