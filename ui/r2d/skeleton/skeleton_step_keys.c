// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_keys.c: the changes of the keys of the Dopesheet and the Graph
#include "skeleton_held.h"
#include "skeleton_step.h"

// the timeline of both of each tool
static const unsigned int s_pose_timelines[REDDO2D_TOOLS] = {REDDO2D_TIMELINE_ROTATE, REDDO2D_TIMELINE_TRANSLATE,
                                                             REDDO2D_TIMELINE_SCALE, REDDO2D_TIMELINE_SHEAR};

int skeleton_step_box_edge_moved(const SkeletonStepCfg *args)
{
    SheetBoxEdge *const edge = args->owns->box_edge;
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    // a drag across the Dopesheet is far inside the places of a double
    const double factor =
        EMBED_CALL(r2d_skeleton_take.factor, R2dSkeletonTakeCfg, .frames = (double)(args->place_f32 - edge->pressed),
                   .free = args->free, .moving = edge->moving, .pivot = edge->pivot);
    if (factor == edge->factor)
    {
        return 0;
    }
    SkeletonStepCfg scaled = {.state = args->state,
                              .owns = args->owns,
                              .write = REDDO2D_DOPESHEET_SCALED,
                              .pivot = edge->pivot / take->fps,
                              .factor = factor};
    // a take of the timelines has keys, and a hold for a scale gives it none
    int written = (take->count == 0u) && skeleton_step_keys_edited(&scaled);
    if (!written && ((take->count != 0u) || skeleton_step_keys_whole(&scaled)))
    {
        scaled.drag = edge->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
        written = skeleton_step_keys_scaled(&scaled);
    }
    edge->factor = written ? factor : edge->factor;
    edge->written = edge->written || written;
    return written;
}

unsigned long long skeleton_step_graph_keyed_called(const SkeletonStepCfg *args)
{
    if (args->args->at >= args->owns->graph->graph_key_count)
    {
        return 0ULL;
    }
    args->owns->graph->graph_anchor = EMBED_CALL(
        r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = args->owns->graph->graph,
        .rows_count = args->owns->graph->graph_rows, .keys = args->owns->graph->graph_keys, .at = args->args->at);
    const unsigned int line = args->owns->graph->graph_keys[args->args->at].line;
    const float frame = args->owns->graph->graph_keys[args->args->at].frame;
    skeleton_step_line_chosen(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .line = line, .adds = args->args->adds});
    if (!skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_GRAPH_KEY}))
    {
        return line;
    }
    // the frame of the curve is the time of its key at the fps of the text
    const unsigned int place =
        EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg,
                   .seconds = (double)frame / args->owns->playback->own, .fps = args->owns->playback->own);
    (void)skeleton_step_sheet_framed_called(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .args = &(R2dSkeletonEditorCfg){.at = place / REDDO2D_DOPESHEET_PARTS,
                                                           .part = place % REDDO2D_DOPESHEET_PARTS}});
    return line;
}

int skeleton_step_graph_deleted_called(const SkeletonStepCfg *args)
{
    if (args->args->at >= args->state->graph->graph_key_count)
    {
        return 0;
    }
    args->owns->key_picks->selection[0] = args->state->graph->graph_keys[args->args->at].line;
    args->owns->key_picks->selections = 1u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
    // a place past the keys of the Dopesheet deletes the selection
    return skeleton_step_sheet_deleted_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.at = REDDO2D_NONE}});
}

int skeleton_step_graph_handled_called(const SkeletonStepCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->owns->curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    const unsigned int row =
        (args->args->at < args->owns->graph->graph_key_count)
            ? EMBED_CALL(r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = args->owns->graph->graph,
                         .rows_count = args->owns->graph->graph_rows, .keys = args->owns->graph->graph_keys,
                         .at = args->args->at)
            : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (args->args->handle > 1u) ||
        (args->owns->graph->graph_keys[args->args->at].handled == 0u))
    {
        return 0;
    }
    const unsigned int line = args->owns->graph->graph_keys[args->args->at].line;
    args->owns->graph->graph_anchor = row;
    skeleton_step_line_chosen(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .line = line, .adds = 0});
    const unsigned int entry = skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns})
                                   ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg,
                                                .take_read = skeleton_work_keys_take(
                                                    &(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
                                                .line = line)
                                   : REDDO2D_NONE;
    if (entry == REDDO2D_NONE)
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    EMBED_CALL(r2d_skeleton_curve_drag.gripped, R2dSkeletonCurveDragCfg, .rows = args->owns->graph->graph,
               .keys = args->owns->graph->graph_keys, .row = row, .at = args->args->at, .side = args->args->handle,
               .entry = entry, .separates = args->args->separates, .take_read = take, .drag_out = drag);
    skeleton_work_curve_drag_begun(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .take = take, .args = args->args});
    drag->held = 1;
    return 1;
}

int skeleton_step_curve_edge_moved(const SkeletonStepCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->owns->curve_drag;
    const double moving = (double)drag->ends[drag->edge];
    const double pivot = (double)drag->ends[drag->edge ^ 1u];
    // a drag across the plot is far inside the places of a double
    const double factor =
        EMBED_CALL(r2d_skeleton_take.factor, R2dSkeletonTakeCfg, .frames = (double)(args->x - drag->pressed[0]),
                   .free = args->free, .moving = moving, .pivot = pivot);
    if (factor == drag->shift)
    {
        return 0;
    }
    const int written =
        skeleton_step_keys_scaled(&(SkeletonStepCfg){.state = args->state,
                                                     .owns = args->owns,
                                                     .pivot = pivot / args->take->fps,
                                                     .factor = factor,
                                                     .drag = drag->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    drag->shift = written ? factor : drag->shift;
    drag->written = drag->written || written;
    return written;
}

int skeleton_step_graph_moved_called(const SkeletonStepCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->owns->curve_drag;
    if (args->owns->graph->plot_boxing)
    {
        skeleton_step_plot_swept(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .frame = args->args->x, .value_f32 = args->args->y});
        return 0;
    }
    if (!drag->held)
    {
        return 0;
    }
    R2dSkeletonTake *const take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    if (drag->edge != REDDO2D_NONE)
    {
        return skeleton_step_curve_edge_moved(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .take = take, .x = args->args->x, .free = args->args->free});
    }
    // Ctrl and Alt in a move of keys are Offset of Spine, which moves keys before 0 to the end of the loop
    const int handles = drag->handle != REDDO2D_NONE;
    const int offsets = !handles && (args->args->offsets != 0) && !drag->copies;
    // A handle follows the pointer, and keys move by whole frames unless free. A drag across the plot is far inside the
    // places of a double
    const double reached = EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = take,
                                      .frames = (double)(args->args->x - drag->pressed[0]),
                                      .free = handles || (args->args->free != 0), .wraps = handles || offsets);
    // the axes buttons hold a drag of keys to its time or to its value
    const unsigned int axes = R2D_SKELETON_GRAPH_AXES & ~args->owns->graph->graph_axes_off;
    const int across = handles || ((axes & R2D_SKELETON_GRAPH_LEFT_RIGHT) != 0u);
    const int up = handles || ((axes & R2D_SKELETON_GRAPH_UP_DOWN) != 0u);
    // Shift holds a handle to its line through its key, and Ctrl with Shift scales the other handle too
    float pointer[2] = {args->args->x, args->args->y};
    const double factor = (handles && (args->args->lengths != 0u))
                              ? EMBED_CALL(r2d_skeleton_curve_drag.length, R2dSkeletonCurveDragCfg, .drag = drag,
                                           .plot = args->owns->graph->plot, .pointer = pointer)
                              : 0.0;
    // Alt down again in the drag turns the separate state of the key
    const int turned = handles && (args->args->separates != 0) && !drag->separating;
    drag->separated = turned ? !drag->separated : drag->separated;
    drag->separating = args->args->separates != 0;
    const double held = (double)(pointer[0] - drag->pressed[0]) / take->fps;
    const double shift = handles ? held : (across ? reached : 0.0);
    const float pulled = up ? (pointer[1] - drag->pressed[1]) : 0.0f;
    const float rise = handles
                           ? pulled
                           : skeleton_edit_rise_snapped(&(SkeletonEditCfg){.state = args->state,
                                                                           .owns = args->owns,
                                                                           .args = args->args,
                                                                           .rise = pulled,
                                                                           .row = drag->anchor_row,
                                                                           .start = drag->anchor_value,
                                                                           .anchored = drag->anchor != REDDO2D_NONE});
    // Alt in a move of keys carries the keys after them in time, as Shift of Spine does
    const int carries = !handles && (args->args->carries != 0) && !drag->copies;
    if ((shift == drag->shift) && (rise == drag->rise) && !turned && (carries == drag->carries) &&
        (offsets == drag->offsets))
    {
        return 0;
    }
    skeleton_call_offset_restored(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = take, .carries = carries);
    const R2dSkeletonCurveDragCfg turn = {
        .take = take, .drag = drag, .shift = shift, .rise = rise, .factor = (args->args->lengths > 1u) ? factor : 0.0};
    const int put = (handles ? r2d_skeleton_curve_drag.handled(&turn) : r2d_skeleton_curve_drag.risen(&turn)) &&
                    (!offsets || skeleton_call_offset_wrapped(
                                     &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .shift = shift}));
    const int written =
        put && skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                             .owns = args->owns,
                                                             .write = REDDO2D_DOPESHEET_MOVED,
                                                             .shift = (handles || offsets) ? 0.0 : shift,
                                                             .drag = drag->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    drag->shift = written ? shift : drag->shift;
    drag->rise = written ? rise : drag->rise;
    drag->carries = written ? carries : drag->carries;
    drag->offsets = written ? offsets : drag->offsets;
    drag->written = drag->written || written;
    return written;
}

int skeleton_step_key_deformed_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int shape =
        (args->args->at < args->state->tree->rows) ? args->state->tree->tree_shapes[args->args->at] : REDDO2D_NONE;
    if ((shape >= REDDO2D_ATTACHMENTS) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    const int held = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->owns->deform->changed,
                                .words = R2D_SKELETON_DEFORM_WORDS, .at = shape);
    if (!held)
    {
        R2dSkeletonVertexRead read = {.called = skeleton_edit_deform_taken_used,
                                      .call = &(SkeletonEditCfg){.state = args->state, .owns = args->owns},
                                      .at = shape};
        skeleton_act_vertices_each(
            &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
        if (read.answer == 0u)
        {
            return 0;
        }
    }
    const unsigned long long bit = 1ULL << (shape % 64u);
    args->owns->deform->keying[shape / 64u] |= bit;
    const int written =
        skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .drag = R2D_TEXT_ALONE});
    // the vertices as the frame shows them are no change
    args->owns->deform->changed[shape / 64u] &= ~(held ? 0ULL : bit);
    return written;
}

void skeleton_step_favor_shown_selected(const SkeletonStepCfg *args)
{
    skeleton_act_favor_shown_selected(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
}

int skeleton_step_favor_grabbed_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    FavorSlider *const favor = args->owns->favor;
    favor->held = 0;
    // with no selection the keys of Key shown begin the step of undo of the drag, and the moves add to it
    const int keyed =
        (args->owns->key_picks->selections == 0u) &&
        skeleton_step_key_shown(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .drag = R2D_TEXT_BEGUN});
    if (keyed)
    {
        skeleton_step_favor_shown_selected(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    }
    favor->written = keyed;
    if (!favor->based ||
        !EMBED_CALL(r2d_skeleton_favor_keys.matched, R2dSkeletonFavorKeysCfg, .rows = args->state->graph->graph,
                    .rows_count = args->state->graph->graph_rows, .keys = args->state->graph->graph_keys,
                    .favor_read = favor->keys, .count = favor->count, .place = favor->place))
    {
        skeleton_work_favor_based(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    if ((favor->count == 0u) || !skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    if (!EMBED_CALL(r2d_skeleton_favor_keys.taken, R2dSkeletonFavorKeysCfg, .take_read = take, .favor = favor->keys,
                    .count = favor->count))
    {
        favor->based = 0;
        return 0;
    }
    favor->length = take->length;
    favor->held = 1;
    return 1;
}

int skeleton_step_favor_moved_called(const SkeletonStepCfg *args)
{
    FavorSlider *const favor = args->owns->favor;
    if (!favor->held || (args->args->x == favor->place))
    {
        return 0;
    }
    R2dSkeletonTake *const take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    take->length = favor->length;
    const int put = EMBED_CALL(r2d_skeleton_favor_keys.put, R2dSkeletonFavorKeysCfg, .take = take,
                               .favor_read = favor->keys, .count = favor->count, .place = args->args->x);
    const int written = put && skeleton_step_keys_written(
                                   &(SkeletonStepCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .write = REDDO2D_DOPESHEET_MOVED,
                                                      .shift = 0.0,
                                                      .drag = favor->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    favor->place = written ? args->args->x : favor->place;
    favor->written = favor->written || written;
    return written;
}

unsigned long long skeleton_step_sheet_keyed_called(const SkeletonStepCfg *args)
{
    if (args->args->at >= args->owns->dopesheet->key_count)
    {
        return 0ULL;
    }
    const R2dSkeletonSheetKey *const key = &args->owns->dopesheet->keys[args->args->at];
    const unsigned int line = key->line;
    const R2dSkeletonSheetPickCfg pressed =
        skeleton_read_keys_pick_read(&(SkeletonReadCfg){.state = args->state, .at = args->args->at});
    args->owns->key_picks->anchor = r2d_skeleton_sheet_pick.row(&pressed);
    const unsigned int frame = key->frame;
    const unsigned int part = key->part;
    // a press on a key outside the selection ends the kept boxes
    args->owns->dopesheet->sheet_box_count =
        ((args->args->adds != 0) || skeleton_read_key_selected(&(SkeletonReadCfg){.state = args->state, .line = line}))
            ? args->owns->dopesheet->sheet_box_count
            : 0u;
    skeleton_act_keys_under_chosen(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .at = args->args->at, .adds = args->args->adds});
    if (skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_KEY}))
    {
        (void)skeleton_step_sheet_framed_called(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.at = frame, .part = part}});
    }
    return line;
}

void skeleton_step_sheet_boxed_called(const SkeletonStepCfg *args)
{
    args->owns->key_picks->selections = (args->args->adds != 0) ? args->owns->key_picks->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->key_picks->base, .src = args->owns->key_picks->selection,
               .bytes = (embed_word)args->owns->key_picks->selections * EMBED_SIZEOF(unsigned int));
    args->owns->key_picks->bases = args->owns->key_picks->selections;
    args->owns->dopesheet->boxing = 1;
    // a box without Ctrl takes the place of the kept boxes
    args->owns->dopesheet->sheet_box_count = (args->args->adds != 0) ? args->owns->dopesheet->sheet_box_count : 0u;
    args->owns->dopesheet->box_moved = 0;
    args->owns->dopesheet->box_ends[0] = 3.0e38f;
    args->owns->dopesheet->box_ends[1] = -3.0e38f;
    args->owns->dopesheet->box[0] = args->args->place;
    args->owns->dopesheet->box[1] = args->args->row_place;
    args->owns->dopesheet->box[2] = args->args->place;
    args->owns->dopesheet->box[3] = args->args->row_place;
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
}

void skeleton_step_keys_box_swept(const SkeletonStepCfg *args)
{
    args->owns->dopesheet->box[2] = args->place_f32;
    args->owns->dopesheet->box[3] = args->row_place;
    args->owns->dopesheet->box_moved_ms = args->now_ms;
    args->owns->dopesheet->box_moved = 1;
    R2dSkeletonSheetPickCfg pick = skeleton_read_keys_pick_read(&(SkeletonReadCfg){.state = args->state, .at = 0u});
    pick.box = skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->owns->dopesheet->box});
    pick.under_read = args->owns->key_picks->base;
    pick.under = args->owns->key_picks->bases;
    pick.lines_out = args->owns->key_picks->selection;
    pick.ends_out = args->owns->dopesheet->box_ends;
    args->owns->key_picks->selections = r2d_skeleton_sheet_pick.swept(&pick);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
}

int skeleton_step_keys_replaced(const SkeletonStepCfg *args)
{
    R2dSkeletonTake *const take = args->owns->keys_take;
    if (!EMBED_CALL(r2d_skeleton_held.replaced, R2dSkeletonHeldCfg, .entries = take->entries,
                    .entries_count = take->count, .lines_text = take->text, .write = args->write, .shift = args->shift,
                    .pivot = args->pivot, .factor = args->factor, .shape = args->state->graph->graph_shape,
                    .joins = args->drag == R2D_TEXT_JOINED))
    {
        return 0;
    }
    // the selected keys that the take does not have keep their selection, where the list has room for both
    unsigned int *const lines = args->owns->key_picks->selection;
    const unsigned int others = EMBED_CALL(r2d_skeleton_held.followed, R2dSkeletonHeldCfg, .lines_out = lines,
                                           .lines_count = args->owns->key_picks->selections);
    const unsigned int first = ((others + take->count) <= R2D_SKELETON_EDITOR_SHEET_KEYS) ? others : 0u;
    args->owns->key_picks->selections =
        first + EMBED_CALL(r2d_skeleton_take.lines, R2dSkeletonTakeCfg, .take_read = take, .lines_out = lines + first);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    return 1;
}

int skeleton_step_keys_edited(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    if (!EMBED_CALL(r2d_skeleton_held.edited, R2dSkeletonHeldCfg, .write = args->write, .shift = args->shift,
                    .pivot = args->pivot, .factor = args->factor, .shape = args->state->graph->graph_shape,
                    .lines_out = args->owns->key_picks->selection, .lines_count_out = &count))
    {
        return 0;
    }
    args->owns->key_picks->selections = count;
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    return 1;
}

int skeleton_step_keys_whole(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    // a move by nothing puts each key of the hold back to its place at the press
    if (EMBED_CALL(r2d_skeleton_held.edited, R2dSkeletonHeldCfg, .write = REDDO2D_DOPESHEET_MOVED, .factor = 1.0,
                   .lines_out = args->owns->key_picks->selection, .lines_count_out = &count))
    {
        args->owns->key_picks->selections = count;
        job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
    }
    r2d_skeleton_held.released();
    if (!skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    skeleton_work_drag_kept(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    return 1;
}

int skeleton_step_keys_written(const SkeletonStepCfg *args)
{
    return skeleton_step_keys_replaced(&(SkeletonStepCfg){.state = args->state,
                                                          .owns = args->owns,
                                                          .write = args->write,
                                                          .shift = args->shift,
                                                          .pivot = 0.0,
                                                          .factor = 1.0,
                                                          .drag = args->drag});
}

int skeleton_step_keys_scaled(const SkeletonStepCfg *args)
{
    return skeleton_step_keys_replaced(&(SkeletonStepCfg){.state = args->state,
                                                          .owns = args->owns,
                                                          .write = REDDO2D_DOPESHEET_SCALED,
                                                          .shift = 0.0,
                                                          .pivot = args->pivot,
                                                          .factor = args->factor,
                                                          .drag = args->drag});
}

int skeleton_step_sheet_swept_called(const SkeletonStepCfg *args)
{
    SheetDrag *const drag = args->owns->sheet_drag;
    R2dSkeletonTake *const take = args->owns->keys_take;
    if (skeleton_read_box_edge_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_box_edge_moved(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .place_f32 = args->args->place, .free = args->args->free});
    }
    if (args->owns->dopesheet->boxing)
    {
        skeleton_step_keys_box_swept(&(SkeletonStepCfg){.state = args->state,
                                                        .owns = args->owns,
                                                        .place_f32 = args->args->place,
                                                        .row_place = args->args->row_place,
                                                        .now_ms = args->args->now_ms});
        return 0;
    }
    if (!drag->held)
    {
        return 0;
    }
    // Offset of Spine moves keys before 0 to the end of the loop. Ctrl and Alt in a move or Offset in the bar turn it
    // on, and it goes before Shift
    const int offsets =
        ((args->args->offsets != 0) || (args->owns->dopesheet->sheet_offset != 0)) && (drag->copies == 0);
    // a drag across the Dopesheet is far inside the places of a double
    const double shift =
        EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = take,
                   .frames = (double)(args->args->place - drag->place), .free = args->args->free, .wraps = offsets);
    const unsigned int write = (drag->copies != 0) ? REDDO2D_DOPESHEET_COPIED : REDDO2D_DOPESHEET_MOVED;
    // Shift in the bar or Alt in a move carries the keys after the selection, as Shift of Spine does
    const int carries =
        ((args->args->carries != 0) || (args->owns->dopesheet->sheet_shift != 0)) && !offsets && (drag->copies == 0);
    const int turned = (carries != drag->carries) || (offsets != drag->offsets);
    if ((shift == drag->shift) && !turned)
    {
        return 0;
    }
    const SkeletonStepCfg moved = {
        .state = args->state, .owns = args->owns, .write = write, .shift = shift, .factor = 1.0};
    const int edited = !drag->whole && !carries && !offsets && skeleton_step_keys_edited(&moved);
    if (edited)
    {
        drag->shift = shift;
        drag->written = 1;
        // a move of the keys ends the kept boxes
        args->owns->dopesheet->sheet_box_count = 0u;
        return 1;
    }
    // Shift and Offset need each key of the timelines, and the rest of the drag takes them then
    if (!drag->whole && !skeleton_step_keys_whole(&moved))
    {
        return 0;
    }
    drag->whole = 1;
    skeleton_call_offset_restored(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = take, .carries = carries);
    const int put = !offsets || skeleton_call_offset_wrapped(
                                    &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .shift = shift});
    const int written =
        put && skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                             .owns = args->owns,
                                                             .write = write,
                                                             .shift = offsets ? 0.0 : shift,
                                                             .drag = drag->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    drag->carries = written ? carries : drag->carries;
    drag->offsets = written ? offsets : drag->offsets;
    drag->shift = written ? shift : drag->shift;
    drag->written = drag->written || written;
    // a move of the keys ends the kept boxes
    args->owns->dopesheet->sheet_box_count = written ? 0u : args->owns->dopesheet->sheet_box_count;
    return written;
}

int skeleton_step_sheet_deleted_called(const SkeletonStepCfg *args)
{
    if (args->args->at < args->owns->dopesheet->key_count)
    {
        args->owns->key_picks->selections = 0u;
        skeleton_act_keys_under_chosen(
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .at = args->args->at, .adds = 0});
    }
    args->owns->sheet_drag->held = 0;
    if (!skeleton_call_keys_held(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    const SkeletonStepCfg deleted = {.state = args->state,
                                     .owns = args->owns,
                                     .write = REDDO2D_DOPESHEET_DELETED,
                                     .factor = 1.0,
                                     .drag = R2D_TEXT_ALONE};
    const int written = skeleton_step_keys_edited(&deleted) ||
                        (skeleton_step_keys_whole(&deleted) && skeleton_step_keys_written(&deleted));
    r2d_skeleton_held.released();
    args->owns->key_picks->selections = written ? 0u : args->owns->key_picks->selections;
    args->owns->dopesheet->sheet_box_count = written ? 0u : args->owns->dopesheet->sheet_box_count;
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
    return written;
}

int skeleton_step_advanced(const SkeletonStepCfg *args)
{
    if ((args->owns->play->playing == 0) || (args->owns->play->span.frames == 0u))
    {
        EMBED_CALL(r2d_skeleton_audio.stopped, R2dSkeletonAudioCfg, .event = 0u);
        // a play that ended leaves the frame on show whole, and a press between two frames keeps its place
        const int left = args->owns->playback->played && (args->owns->playback->part != 0.0f);
        args->owns->playback->part = args->owns->playback->played ? 0.0f : args->owns->playback->part;
        args->owns->playback->played = 0;
        if (left)
        {
            job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
        }
        const unsigned long long failed = skeleton_read_physics_failed(&(SkeletonReadCfg){.state = args->state});
        const int swings = skeleton_call_physics_ticked(
            &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
        if (swings)
        {
            job_ring_run(args->state->jobs->ring, args->state->jobs->changes_followed, EMBED_NULL);
        }
        // a spring that fails puts a warning beside its constraint in the tree
        if (skeleton_read_physics_failed(&(SkeletonReadCfg){.state = args->state}) != failed)
        {
            job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
        }
        return left | swings;
    }
    if (args->now_ms < args->owns->play->due_ms)
    {
        return skeleton_step_playback_between_shown(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    }
    skeleton_step_play_stepped(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .way = args->owns->play->playing, .ranges = 1});
    args->owns->playback->next_ms = args->now_ms + PLAYBACK_STEP_MS;
    skeleton_work_event_passed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    args->owns->play->due_ms = EMBED_CALL(
        r2d_skeleton_play.due, R2dSkeletonPlayCfg, .due_ms = args->owns->play->due_ms, .now_ms = args->now_ms,
        .whole_ms = skeleton_read_play_duration(&(SkeletonReadCfg){.state = args->state}));
    return 1;
}

int skeleton_step_played_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->owns->play->span.frames == 0u) ||
        (args->args->control >= R2D_SKELETON_EDITOR_CONTROLS))
    {
        return 0;
    }
    const unsigned int control = args->args->control;
    const int stops = (control != R2D_SKELETON_EDITOR_REVERSE) && (control != R2D_SKELETON_EDITOR_PLAY) &&
                      (control != R2D_SKELETON_EDITOR_LOOP);
    args->owns->play->playing = stops ? 0 : args->owns->play->playing;
    if ((control == R2D_SKELETON_EDITOR_PREVIOUS) || (control == R2D_SKELETON_EDITOR_NEXT))
    {
        skeleton_step_play_stepped(&(SkeletonStepCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .way = (control == R2D_SKELETON_EDITOR_NEXT) ? 1 : -1,
                                                      .ranges = 0});
        return 1;
    }
    if ((control == R2D_SKELETON_EDITOR_REVERSE) || (control == R2D_SKELETON_EDITOR_PLAY))
    {
        skeleton_step_play_started(&(SkeletonStepCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .way = (control == R2D_SKELETON_EDITOR_PLAY) ? 1 : -1,
                                                      .now_ms = args->args->now_ms});
        return 1;
    }
    args->owns->play->loop = (control == R2D_SKELETON_EDITOR_LOOP) ? !args->owns->play->loop : args->owns->play->loop;
    args->owns->play->at = (control == R2D_SKELETON_EDITOR_FIRST) ? 0u : args->owns->play->at;
    args->owns->play->at =
        (control == R2D_SKELETON_EDITOR_LAST) ? (args->owns->play->span.frames - 1u) : args->owns->play->at;
    // Repeat alone leaves the place on show
    args->owns->playback->part = stops ? 0.0f : args->owns->playback->part;
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
    return 1;
}

void skeleton_step_graph_boxed_called(const SkeletonStepCfg *args)
{
    args->owns->key_picks->selections = (args->args->adds != 0) ? args->owns->key_picks->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->key_picks->base, .src = args->owns->key_picks->selection,
               .bytes = (embed_word)args->owns->key_picks->selections * EMBED_SIZEOF(unsigned int));
    args->owns->key_picks->bases = args->owns->key_picks->selections;
    args->owns->graph->plot_boxing = 1;
    args->owns->graph->plot_box[0] = args->args->x;
    args->owns->graph->plot_box[1] = args->args->y;
    args->owns->graph->plot_box[2] = args->args->x;
    args->owns->graph->plot_box[3] = args->args->y;
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, EMBED_NULL);
}

int skeleton_step_key_set_called(const SkeletonStepCfg *args)
{
    const unsigned int bone = skeleton_read_pose_lit_bone(&(SkeletonReadCfg){.state = args->state});
    if ((bone == REDDO2D_NONE) || (args->args->tool >= REDDO2D_TOOLS))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    // with `every`, each transform tool takes a key
    unsigned int changed = 0u;
    for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
    {
        const int takes = (args->args->every != 0) || (tool == args->args->tool);
        changed |= takes ? (1u << s_pose_timelines[tool]) : 0u;
    }
    const unsigned int values = EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg, .changed = changed);
    // each selected bone takes a key, and the bone of the cursor does
    for (unsigned int at = 0u; at < args->state->editor->head.bones; at += 1u)
    {
        const int takes = (at == bone) || skeleton_edit_bone_picked(
                                              &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = at});
        tools[at] =
            takes
                ? skeleton_read_pose_timelines(&(SkeletonReadCfg){.state = args->state, .bone = at, .changed = values})
                : 0u;
    }
    return skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .timelines = tools,
                                                       .lines = EMBED_NULL,
                                                       .lines_count = 0u,
                                                       .drag = R2D_TEXT_ALONE});
}

int skeleton_step_key_boned_called(const SkeletonStepCfg *args)
{
    const int boned = (args->args->at < args->state->tree->rows) &&
                      (args->state->tree->tree[args->args->at].kind == REDDO2D_TREE_BONE);
    const unsigned int bone = boned ? args->state->tree->tree_places[args->args->at] : REDDO2D_NONE;
    if ((bone >= REDDO2D_BONES) || (args->owns->changes->changed[bone] == 0u))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    tools[bone] = skeleton_read_pose_timelines(
        &(SkeletonReadCfg){.state = args->state, .bone = bone, .changed = args->owns->changes->changed[bone]});
    return skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .timelines = tools,
                                                       .lines = EMBED_NULL,
                                                       .lines_count = 0u,
                                                       .drag = R2D_TEXT_ALONE});
}

// The values of each selected bone after the constraints, in the pose on show, put into the changes that no key holds.
// `context` has the bits of the timelines that they key, one word for each bone
static void key_constrained_read(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonStepCfg *const args = (const SkeletonStepCfg *)call;
    unsigned int *const tools = (unsigned int *)context;
    Reddo2dPose *const pose = skeleton_work_pose_shown_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int lit = skeleton_read_pose_lit_bone(&(SkeletonReadCfg){.state = args->state});
    SkeletonChanges *const changes = args->owns->changes;
    for (unsigned int bone = 0u; (bone < skeleton->count.bones) && (bone < REDDO2D_BONES); bone += 1u)
    {
        if ((bone != lit) &&
            !skeleton_edit_bone_picked(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = bone}))
        {
            continue;
        }
        const Reddo2dPoseValues before = pose->bones[bone].local;
        Reddo2dPoseValues after = before;
        EMBED_CALL(reddo2d_pose.constrained, Reddo2dPoseCfg, .pose = pose, .bone = bone, .values_out = &after);
        // a value that no constraint changed is the same number
        const unsigned int changed =
            ((after.rotation != before.rotation) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) : 0u) |
            ((after.x != before.x) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_X) : 0u) |
            ((after.y != before.y) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) : 0u) |
            ((after.scale_x != before.scale_x) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) : 0u) |
            ((after.scale_y != before.scale_y) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y) : 0u) |
            ((after.shear_y != before.shear_y) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y) : 0u);
        if (changed != 0u)
        {
            changes->changes[bone] = after;
            changes->changed[bone] |= changed;
            tools[bone] = skeleton_read_pose_timelines(
                &(SkeletonReadCfg){.state = args->state, .bone = bone, .changed = changed});
        }
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int skeleton_step_key_constrained_called(const SkeletonStepCfg *args)
{
    if ((args->state->editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->state->play->span.frames == 0u))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){key_constrained_read, args, tools}});
    unsigned int any = 0u;
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        any |= tools[bone];
        // a bone with a change adds 1, and else 0
        count += (unsigned int)(args->owns->changes->changed[bone] != 0u);
    }
    if (any == 0u)
    {
        return 0;
    }
    args->owns->changes->change_count = count;
    args->owns->changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->owns->changes->change_serial += 1ULL;
    return skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .timelines = tools,
                                                       .lines = EMBED_NULL,
                                                       .lines_count = 0u,
                                                       .drag = R2D_TEXT_ALONE});
}

int skeleton_step_key_changes_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const SkeletonEditor *const editor = args->state->editor;
    const int changes = (args->owns->changes->change_count != 0u) ||
                        skeleton_read_deform_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_visible_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_inherit_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_slot_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_drawn_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_event_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_constraint_held(&(SkeletonReadCfg){.state = args->state}) ||
                        skeleton_read_sequence_held(&(SkeletonReadCfg){.state = args->state});
    if (!changes || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES];
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        tools[bone] = skeleton_read_pose_timelines(
            &(SkeletonReadCfg){.state = args->state, .bone = bone, .changed = args->owns->changes->changed[bone]});
    }
    skeleton_work_deform_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_visible_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_inherit_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_slot_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_drawn_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_event_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_constraint_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_sequence_keying(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    return skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .timelines = tools,
                                                       .lines = EMBED_NULL,
                                                       .lines_count = 0u,
                                                       .drag = R2D_TEXT_ALONE});
}

int skeleton_step_keys_put(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->owns->sheet_drag->held = 0;
    SkeletonKeysPut put = {.timelines = args->timelines,
                           .lines = args->lines,
                           .lines_count = args->lines_count,
                           .place = skeleton_read_place(&(SkeletonReadCfg){.state = args->state})};
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) ||
        !skeleton_call_keys_picked(&(SkeletonCallCfg){
            .state = args->state, .owns = args->owns, .kept = skeleton_call_pose_kept, .context = &put}))
    {
        return 0;
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = editor->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_pose_text_keyed_used,
                                      &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &put}});
    return put.put && skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                                    .owns = args->owns,
                                                                    .write = REDDO2D_DOPESHEET_MOVED,
                                                                    .shift = 0.0,
                                                                    .drag = args->drag});
}

int skeleton_step_key_shown(const SkeletonStepCfg *args)
{
    R2dSkeletonFootRowCfg rows = skeleton_read_foot_rows(&(SkeletonReadCfg){.state = args->state});
    rows.lines_out = args->owns->pose_shown;
    rows.room = R2D_SKELETON_EDITOR_SHEET_KEYS;
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->owns->pose_shown,
                   .count = r2d_skeleton_foot_row.lines(&rows), .owner = g_skeleton_owner);
    unsigned int tools[REDDO2D_BONES] = {0u};
    return (count != 0u) && skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                                        .owns = args->owns,
                                                                        .timelines = tools,
                                                                        .lines = args->owns->pose_shown,
                                                                        .lines_count = count,
                                                                        .drag = args->drag});
}

// The keys that a hold names, by the sorted lines of their statements
typedef struct
{
    const unsigned int *lines;
    unsigned int count;
} HoldKeys;

// 1 where the lines of the HoldKeys at `context` have the line of `key`
static int hold_named(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    (void)skeleton;
    const HoldKeys *const keys = (const HoldKeys *)context;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = keys->lines, .count = keys->count,
                      .bytes = EMBED_SIZEOF(unsigned int), .name = key->line);
}

// The lines of the keys before the keys of the HoldKeys at `context`, each with the values of the key after it, into
// `keys_under`. Their count goes into the HoldKeys, and its lines are then theirs
static void hold_read(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonStepCfg *const args = (const SkeletonStepCfg *)call;
    HoldKeys *const keys = (HoldKeys *)context;
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton});
    const unsigned int count =
        (animation != REDDO2D_NONE)
            ? EMBED_CALL(reddo2d_dopesheet.previous, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                         .animation = animation, .key_kept = hold_named, .kept_context = keys, .unchanged = 1u,
                         .lines_out = args->owns->keys_under, .keys_room = R2D_SKELETON_EDITOR_SHEET_KEYS)
            : 0u;
    *keys = (HoldKeys){args->owns->keys_under,
                       EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->owns->keys_under,
                                  .count = count, .owner = g_skeleton_owner)};
}

void skeleton_step_keys_hold(const SkeletonStepCfg *args)
{
    HoldKeys keys = {args->lines, args->lines_count};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){hold_read, args, &keys}});
    if ((keys.count == 0u) || !skeleton_call_keys_picked(&(SkeletonCallCfg){
                                  .state = args->state, .owns = args->owns, .kept = hold_named, .context = &keys}))
    {
        return;
    }
    R2dSkeletonTake *const take = args->owns->keys_take;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a key with no curve refuses one
        (void)EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = take->entries,
                         .entries_count = take->count, .entry = at, .curve = REDDO2D_CURVE_LINEAR);
    }
    (void)skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                        .owns = args->owns,
                                                        .write = REDDO2D_DOPESHEET_MOVED,
                                                        .shift = 0.0,
                                                        .drag = R2D_TEXT_JOINED});
}

int skeleton_step_key_shown_hold(const SkeletonStepCfg *args)
{
    if (!skeleton_step_key_shown(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .drag = R2D_TEXT_BEGUN}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take = args->owns->keys_take;
    unsigned int placed = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // the room of the lines is that of a take, and a key that is not new leaves its place to the next one
        args->owns->pose_shown[placed] = take->entries[at].line;
        placed += (unsigned int)((take->entries[at].placed != 0u) && (take->entries[at].line != REDDO2D_NONE));
    }
    const unsigned int count = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg,
                                          .dst = args->owns->pose_shown, .count = placed, .owner = g_skeleton_owner);
    skeleton_step_keys_hold(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .lines = args->owns->pose_shown, .lines_count = count});
    return 1;
}

int skeleton_step_clip_pasted_hold(const SkeletonStepCfg *args)
{
    if (!skeleton_step_clip_pasted_called(args))
    {
        return 0;
    }
    // the pasted keys are the selection
    skeleton_step_keys_hold(&(SkeletonStepCfg){.state = args->state,
                                               .owns = args->owns,
                                               .lines = args->state->key_picks->selection,
                                               .lines_count = args->state->key_picks->selections});
    return 1;
}

int skeleton_step_sheet_followed(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dTextMarks marks;
    if ((args->state->play->span.frames == 0u) || !r2d_text_marks(editor->key, &marks) ||
        (marks.serial == args->state->dopesheet->serial))
    {
        return 0;
    }
    // An edit of the text from outside the editor loses the changes that no key holds. The selection follows its keys
    // by their names
    const unsigned int selected =
        skeleton_work_sheet_selected_named(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    const unsigned int names = args->state->dopesheet->name_count;
    job_ring_run(args->state->jobs->ring, args->state->jobs->changes_cleared, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    skeleton_act_sheet_selected_found(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .count = selected, .names = names});
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
    return 1;
}

int skeleton_step_sheet_framed_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->owns->play->span.frames == 0u))
    {
        return 0;
    }
    skeleton_act_position_put(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .at = args->args->at, .part = args->args->part});
    return 1;
}

int skeleton_step_timeline_held_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int scrubs =
        (args->args->at >= R2D_SKELETON_TIMELINE_SHEET) && (args->args->at <= R2D_SKELETON_TIMELINE_PANE);
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->owns->play->span.frames == 0u))
    {
        return 0;
    }
    args->owns->timeline->hold = args->args->at;
    args->owns->timeline->pane = args->args->control;
    // the frames of an animation are a few thousand at most, far inside the places of a float
    args->owns->timeline->loops =
        scrubs && args->owns->play->loop && (args->args->place < (float)args->owns->play->span.frames);
    const unsigned int place = skeleton_work_timeline_place(
        &(SkeletonWorkCfg){.state = args->state, .column = args->args->place, .fine = args->args->on});
    return scrubs && skeleton_step_sheet_framed_called(
                         &(SkeletonStepCfg){.state = args->state,
                                            .owns = args->owns,
                                            .args = &(R2dSkeletonEditorCfg){.at = place / REDDO2D_DOPESHEET_PARTS,
                                                                            .part = place % REDDO2D_DOPESHEET_PARTS}});
}

int skeleton_step_timeline_scrubbed_called(const SkeletonStepCfg *args)
{
    if ((args->state->timeline->hold == R2D_SKELETON_TIMELINE_FREE) || (args->owns->play->span.frames == 0u))
    {
        return 0;
    }
    const unsigned int place = skeleton_work_timeline_place(
        &(SkeletonWorkCfg){.state = args->state, .column = args->args->place, .fine = args->args->on});
    // a move on the place on show keeps the changes that no key holds
    if (place != skeleton_read_place(&(SkeletonReadCfg){.state = args->state}))
    {
        (void)skeleton_step_sheet_framed_called(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
                               .args = &(R2dSkeletonEditorCfg){.at = place / REDDO2D_DOPESHEET_PARTS,
                                                               .part = place % REDDO2D_DOPESHEET_PARTS}});
    }
    return 1;
}

void skeleton_step_sheet_setting_turned_called(const SkeletonStepCfg *args)
{
    if (args->args->at < R2D_SKELETON_SETTINGS)
    {
        args->owns->dopesheet->sheet_turned ^= 1u << args->args->at;
    }
    // Each setting of the tree changes its rows. Hide viewport skin bones changes the active bones and the pose too
    if ((args->args->at >= R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) &&
        (args->args->at <= R2D_SKELETON_SETTING_SLOT_PATHS))
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    }
    // Sync changes the rows of the Dopesheet and whether the Graph has rows. The settings of the skins change the keys
    // that each of them shows
    if ((args->args->at == R2D_SKELETON_SETTING_SYNC) || (args->args->at == R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) ||
        (args->args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN))
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    }
    if (args->args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN)
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->changes_followed, EMBED_NULL);
    }
}

void skeleton_step_sync_viewed(const SkeletonStepCfg *args)
{
    // a change of Sync mode changes the rows of the Dopesheet
    const int sheeted = skeleton_read_sync_sheeted(&(SkeletonReadCfg){.state = args->state});
    if (sheeted != args->owns->graph->sync_sheeted)
    {
        args->owns->graph->sync_sheeted = sheeted;
        job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    }
    if (!skeleton_read_synced(&(SkeletonReadCfg){.state = args->state}) || (args->owns->graph->plot[2] <= 0.0f))
    {
        return;
    }
    // where nothing moved the plot, it holds the copies of the last call. An exact compare thus finds a move
    const int moved = (args->owns->graph->plot[0] != args->owns->graph->synced_plot[0]) ||
                      (args->owns->graph->plot[2] != args->owns->graph->synced_plot[1]);
    if (moved)
    {
        // a frame of the plot stands in the middle of its column
        R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
        read.from = args->owns->graph->plot[0] + 0.5f;
        read.across = args->owns->graph->plot[2];
        skeleton_edit_sheet_view_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .view = r2d_skeleton_sheet_view.put(&read)});
    }
    float from = 0.0f;
    float across = 0.0f;
    skeleton_read_sheet_viewed(&(SkeletonReadCfg){.state = args->state, .from_out = &from, .across_out = &across});
    args->owns->graph->plot[0] = from - 0.5f;
    args->owns->graph->plot[2] = across;
    args->owns->graph->synced_plot[0] = args->owns->graph->plot[0];
    args->owns->graph->synced_plot[1] = args->owns->graph->plot[2];
}

unsigned int skeleton_step_animation_made_called(const SkeletonStepCfg *args)
{
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit_animation.made};
    const unsigned int line = skeleton_call_skin_new_written(
        &(SkeletonCallCfg){.state = args->state, .key = args->args->key, .made_out = &made});
    if (line == 0u)
    {
        return 0u;
    }
    skeleton_step_folder_record_taken(&(SkeletonStepCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .key = args->args->key,
                                                         .kind = REDDO2D_TREE_ANIMATION,
                                                         .line = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    const unsigned int row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
        .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ANIMATION), .line_u64 = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
    // the sheet has no frames of the new animation yet, and the next sheet makes it the active one
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->play->animation_new,
               .src = (row < args->owns->tree->rows) ? args->owns->tree->tree[row].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    return line;
}
