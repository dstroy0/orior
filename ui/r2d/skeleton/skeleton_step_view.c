// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_view.c: the changes of the view and its fields
#include "skeleton_step.h"

int skeleton_step_adjusted(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    SkeletonAdjustMove move = {args->set, args->drag == VIEW_DRAG_BEGUN, 0};
    if ((args->state->dopesheet->sheet_adjust == 0) || (args->state->tools->tool >= REDDO2D_TOOL_SHEAR) ||
        (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->state->play->span.frames == 0u) ||
        (args->own_key_picks->selections == 0u) || (!move.begun && (args->own_adjust_kept->count == 0u)))
    {
        return 0;
    }
    if (move.begun)
    {
        take->count = 0u;
        take->fps = 0.0;
        args->own_adjust_kept->count = 0u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key,
                     .each = skeleton_call_adjust_text_read_used,
                     .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state,
                                                                              .own_adjust_kept = args->own_adjust_kept,
                                                                              .own_keys_take = args->own_keys_take},
                                                   .context = &move});
    return move.adjusted && skeleton_step_keys_placed_written(&(SkeletonStepCfg){.state = args->state,
                                                                                 .own_key_picks = args->own_key_picks,
                                                                                 .own_keys_take = args->own_keys_take,
                                                                                 .drag = args->drag});
}

unsigned int skeleton_step_choose_put(const SkeletonStepCfg *args)
{
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_choose_skeleton_read_used,
                                      &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics},
                                      args->read_out},
        .run = &args->read_out->run});
    R2dSkeletonChooseRead next =
        skeleton_work_choose_read_begun(&(SkeletonWorkCfg){.state = args->state, .own_choose = args->own_choose});
    if (args->read_out->grows)
    {
        args->read_out->run.drag = VIEW_DRAG_BEGUN;
        next.line = skeleton_read_run_put(
            &(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &args->read_out->run});
        if (next.line == 0u)
        {
            return 0u;
        }
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key,
            .use = skeleton_text_use,
            .context =
                &(SkeletonTextUse){skeleton_call_choose_skeleton_read_used,
                                   &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, &next},
            .run = &next.run});
        next.run.drag = VIEW_DRAG_MOVED;
    }
    const unsigned int line = skeleton_read_run_put(&(SkeletonReadCfg){
        .state = args->state, .key = args->key, .run = args->read_out->grows ? &next.run : &args->read_out->run});
    if (line == 0u)
    {
        return 0u;
    }
    // the pencil of the bones of a transform or of a path stays on for the next bone
    const unsigned int kind = args->read_out->grows ? next.kind : args->read_out->kind;
    const int lists = (args->own_choose->mode == R2D_SKELETON_CHOOSE_BONES) &&
                      ((kind == REDDO2D_CONSTRAINT_TRANSFORM) || (kind == REDDO2D_CONSTRAINT_PATH));
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    // the pick of a row ends the mode
    job_ring_run(
        args->state->jobs->ring, args->state->jobs->tree_picked,
        &(R2dSkeletonEditorCfg){
            .at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_CONSTRAINT), .line_u64 = line})});
    args->own_choose->mode = lists ? R2D_SKELETON_CHOOSE_BONES : R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int skeleton_step_choose_begun_called(const SkeletonStepCfg *args)
{
    const int again = (args->own_choose->mode == R2D_SKELETON_CHOOSE_NEW) && (args->own_choose->kind == args->args->at);
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (args->args->at > REDDO2D_CONSTRAINT_PHYSICS) ||
        (((skeleton_edit_choose_offered(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks}) >>
           args->args->at) &
          1u) == 0u))
    {
        return 0u;
    }
    args->own_choose->kind = args->args->at;
    args->own_choose->list.count = 0u;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){
            skeleton_edit_choose_selection_read_used,
            &(SkeletonEditCfg){.state = args->state, .own_choose = args->own_choose, .own_picks = args->own_picks},
            NULL}});
    if (args->own_choose->list.count == 0u)
    {
        return 0u;
    }
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NEW;
    if (args->args->at != REDDO2D_CONSTRAINT_PHYSICS)
    {
        return 0u;
    }
    // the constraints go in the order of the bones, a parent before its children, as one step of undo
    unsigned int line = 0u;
    for (unsigned int at = 0u; at < args->own_choose->list.count; at += 1u)
    {
        args->own_choose->mode = R2D_SKELETON_CHOOSE_NEW;
        R2dSkeletonChooseRead read =
            skeleton_work_choose_read_begun(&(SkeletonWorkCfg){.state = args->state, .own_choose = args->own_choose});
        read.single = at;
        read.run.drag = (line != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
        const unsigned int own = skeleton_step_choose_put(&(SkeletonStepCfg){.state = args->state,
                                                                             .own_choose = args->own_choose,
                                                                             .own_physics = args->own_physics,
                                                                             .key = args->args->key,
                                                                             .read_out = &read});
        line = (own != 0u) ? own : line;
    }
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int skeleton_step_choose_turned_called(const SkeletonStepCfg *args)
{
    const unsigned int mode =
        skeleton_call_constraint_choice(&(SkeletonCallCfg){.state = args->state, .at = args->args->at});
    const int again = args->own_choose->mode == mode;
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NONE;
    if (again || (mode == R2D_SKELETON_CHOOSE_NONE) || (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0u;
    }
    args->own_choose->list.count = 0u;
    args->own_choose->mode = args->args->on ? R2D_SKELETON_CHOOSE_CLEARED : mode;
    if (!args->args->on)
    {
        return 0u;
    }
    R2dSkeletonChooseRead read =
        skeleton_work_choose_read_begun(&(SkeletonWorkCfg){.state = args->state, .own_choose = args->own_choose});
    const unsigned int line = skeleton_step_choose_put(&(SkeletonStepCfg){.state = args->state,
                                                                          .own_choose = args->own_choose,
                                                                          .own_physics = args->own_physics,
                                                                          .key = args->args->key,
                                                                          .read_out = &read});
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NONE;
    return line;
}

unsigned int skeleton_step_choose_put_called(const SkeletonStepCfg *args)
{
    if (skeleton_read_choosing(&(SkeletonReadCfg){.state = args->state}) == R2D_SKELETON_CHOOSE_NONE)
    {
        return 0u;
    }
    R2dSkeletonChooseRead read =
        skeleton_work_choose_read_begun(&(SkeletonWorkCfg){.state = args->state, .own_choose = args->own_choose});
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    read.line = (unsigned int)args->args->line;
    read.placed = args->args->on;
    read.x = args->args->x;
    read.y = args->args->y;
    return skeleton_step_choose_put(&(SkeletonStepCfg){.state = args->state,
                                                       .own_choose = args->own_choose,
                                                       .own_physics = args->own_physics,
                                                       .key = args->args->key,
                                                       .read_out = &read});
}

int skeleton_step_clip_pasted_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->state->clipboard->count == 0u) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) ||
        !skeleton_call_keys_whole_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}))
    {
        return 0;
    }
    R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    // a frame of an animation is far inside the places of a double
    ClipPasteRead read = {.start = (double)skeleton_read_place(&(SkeletonReadCfg){.state = args->state}) /
                                   ((double)REDDO2D_DOPESHEET_PARTS * take->fps)};
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &read.count});
    read.nodes = nodes;
    if (nodes != NULL)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(
                SkeletonTextUse){skeleton_call_clip_put_used,
                                 &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}, &read},
            .run = &read.run});
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    const int written =
        (read.made != 0u) && skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                                           .own_key_picks = args->own_key_picks,
                                                                           .own_keys_take = args->own_keys_take,
                                                                           .write = REDDO2D_DOPESHEET_MOVED,
                                                                           .shift = 0.0,
                                                                           .drag = VIEW_DRAG_NONE});
    if (written || (nodes != NULL))
    {
        // the toast counts the keys that went in
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .own_toast = args->own_toast,
            .toast = &(R2dSkeletonToast){
                .action = "Paste", .things = {"Keys", NULL}, .counts = {written ? read.made : 0u, 0u}}});
    }
    return written;
}

int skeleton_step_ordered_put(const SkeletonStepCfg *args)
{
    const int answer =
        skeleton_act_ordered_put(&(SkeletonActCfg){.state = args->state, .key = args->key, .ordered = args->ordered});
    return answer;
}

int skeleton_step_draw_order_placed_called(const SkeletonStepCfg *args)
{
    const int folder = skeleton_read_drawn_foldered(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const int drawn = folder || ((args->args->at < args->own_tree->rows) &&
                                 (args->own_tree->tree[args->args->at].kind == REDDO2D_TREE_DRAWN));
    if (!drawn || (args->own_drawn->row >= args->own_tree->rows) || (args->args->to <= args->own_drawn->row) ||
        (args->args->to > skeleton_read_drawn_rows_end(&(SkeletonReadCfg){.state = args->state})))
    {
        return 0;
    }
    const R2dSkeletonDrawnRun run =
        skeleton_read_drawn_run_read(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const unsigned int from = run.from;
    const unsigned int count = run.count;
    R2dSkeletonDrawnRowCfg over = skeleton_read_drawn_rows_read(&(SkeletonReadCfg){.state = args->state});
    over.row = args->args->to;
    const unsigned int gap = r2d_skeleton_drawn_row.before(&over);
    if ((count == 0u) || ((gap > from) && (gap < (from + count))))
    {
        return 0;
    }
    // the slots below the gap move up where the drag comes from above it
    const unsigned int to = (gap > from) ? (gap - count) : gap;
    const unsigned int place = args->own_drawn->slots - to - count;
    // the folders come from the rows before the move. With the bones out, Draw Order is not on show and gives none
    const int shown = args->own_tree->tree[args->args->at].out == 0u;
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_gap_read(&(SkeletonReadCfg){.state = args->state, .args = args->args, .path_out = path});
    char own[REDDO2D_CHAIN_BYTES] = "";
    if (folder)
    {
        skeleton_read_folder_path(&(SkeletonReadCfg){.state = args->state, .row = args->args->at, .path_out = own});
    }
    const int moved = skeleton_step_drawn_moved(
        &(SkeletonStepCfg){.state = args->state,
                           .own_changes = args->own_changes,
                           .own_constraint = args->own_constraint,
                           .own_deform = args->own_deform,
                           .own_drawn = args->own_drawn,
                           .own_event = args->own_event,
                           .own_inherit = args->own_inherit,
                           .own_key_picks = args->own_key_picks,
                           .own_keys_take = args->own_keys_take,
                           .own_physics = args->own_physics,
                           .own_picture = args->own_picture,
                           .own_sequence = args->own_sequence,
                           .own_sheet_drag = args->own_sheet_drag,
                           .own_slot = args->own_slot,
                           .own_viewport = args->own_viewport,
                           .own_visible = args->own_visible,
                           .slot = args->own_tree->tree_places[skeleton_read_drawn_row_at(
                               &(SkeletonReadCfg){.state = args->state, .place = from + count - 1u})],
                           .count = count,
                           .place = place});
    // in setup mode the place of a `slot` is its number
    unsigned int nodes[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        nodes[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, place + at);
    }
    return (shown && skeleton_step_folder_dragged(&(SkeletonStepCfg){.state = args->state,
                                                                     .own_constraint_picks = args->own_constraint_picks,
                                                                     .own_picked = args->own_picked,
                                                                     .own_picks = args->own_picks,
                                                                     .own_play = args->own_play,
                                                                     .own_shape = args->own_shape,
                                                                     .own_tree = args->own_tree,
                                                                     .key = args->args->key,
                                                                     .nodes = nodes,
                                                                     .count = count,
                                                                     .from = own,
                                                                     .to_read = path,
                                                                     .moved = moved})) ||
           moved;
}

int skeleton_step_draw_order_stepped_called(const SkeletonStepCfg *args)
{
    // a folder moves with each `slot` in it
    const unsigned int folder = skeleton_read_drawn_folder_picked(&(SkeletonReadCfg){.state = args->state});
    const unsigned int row =
        (folder < args->state->tree->rows)
            ? folder
            : skeleton_read_tree_row_placed(&(SkeletonReadCfg){
                  .state = args->state,
                  .kind = REDDO2D_TREE_DRAWN,
                  .place = skeleton_read_drawn_slot_picked(&(SkeletonReadCfg){.state = args->state})});
    const R2dSkeletonDrawnRun run =
        (row < args->state->tree->rows)
            ? skeleton_read_drawn_run_read(&(SkeletonReadCfg){.state = args->state, .row = row})
            : (R2dSkeletonDrawnRun){0u, 0u};
    const unsigned int from = run.from;
    const unsigned int count = run.count;
    if (count == 0u)
    {
        return 0;
    }
    const long long last = (long long)args->own_drawn->slots - (long long)count;
    const long long steps = last - (long long)from + (long long)args->args->steps;
    const long long place = (steps < 0LL) ? 0LL : ((steps > last) ? last : steps);
    // the place is from 0 to the last place
    return skeleton_step_drawn_moved(
        &(SkeletonStepCfg){.state = args->state,
                           .own_changes = args->own_changes,
                           .own_constraint = args->own_constraint,
                           .own_deform = args->own_deform,
                           .own_drawn = args->own_drawn,
                           .own_event = args->own_event,
                           .own_inherit = args->own_inherit,
                           .own_key_picks = args->own_key_picks,
                           .own_keys_take = args->own_keys_take,
                           .own_physics = args->own_physics,
                           .own_picture = args->own_picture,
                           .own_sequence = args->own_sequence,
                           .own_sheet_drag = args->own_sheet_drag,
                           .own_slot = args->own_slot,
                           .own_viewport = args->own_viewport,
                           .own_visible = args->own_visible,
                           .slot = args->state->tree->tree_places[skeleton_read_drawn_row_at(
                               &(SkeletonReadCfg){.state = args->state, .place = from + count - 1u})],
                           .count = count,
                           .place = (unsigned int)place});
}

const char *skeleton_step_field_text_shown(const SkeletonStepCfg *args)
{
    switch (args->own.owner)
    {
    case R2D_SKELETON_FIELD_OF_COLOR:
        return skeleton_read_bone_color_text(&(SkeletonReadCfg){.state = args->state});
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_work_bone_length_text(
            &(SkeletonWorkCfg){.state = args->state, .own_bone_length = args->own_bone_length});
    case R2D_SKELETON_FIELD_OF_SPLIT:
        return skeleton_work_split_text(
            &(SkeletonWorkCfg){.state = args->state, .own_split_text = args->own_split_text});
    case R2D_SKELETON_FIELD_OF_RENAME:
        return skeleton_read_tree_name_text(&(SkeletonReadCfg){.state = args->state});
    case R2D_SKELETON_FIELD_OF_SEARCH:
        return args->own_tree->search_text;
    case R2D_SKELETON_FIELD_OF_REPLACE:
        return skeleton_read_replace_text(
            &(SkeletonReadCfg){.state = args->state, .field = R2D_SKELETON_FIELD_FIND + args->own.at});
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_text(&(SkeletonStepCfg){.state = args->state,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_slot = args->own_slot,
                                                          .own_tint = args->own_tint,
                                                          .own_tree = args->own_tree,
                                                          .field = args->own.at});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_call_event_text(
            &(SkeletonCallCfg){.state = args->state, .own_event = args->own_event, .field = args->own.at});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_call_constraint_text(&(SkeletonCallCfg){.state = args->state,
                                                                .own_constraint = args->own_constraint,
                                                                .own_physics = args->own_physics,
                                                                .own_sequence = args->own_sequence,
                                                                .at = args->own.at});
    case R2D_SKELETON_FIELD_OF_EXPORT:
        return skeleton_read_field_export_text(&(SkeletonReadCfg){.state = args->state, .at = args->own.at});
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_step_slider_text(
            &(SkeletonStepCfg){.state = args->state, .own_slider_text = args->own_slider_text, .at = args->own.at});
    default:
        return skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->own.at});
    }
}

void skeleton_step_field_value_opened(const SkeletonStepCfg *args)
{
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->field});
    const char *const text =
        skeleton_step_field_text_shown(&(SkeletonStepCfg){.state = args->state,
                                                          .own_bone_length = args->own_bone_length,
                                                          .own_constraint = args->own_constraint,
                                                          .own_event = args->own_event,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_sequence = args->own_sequence,
                                                          .own_slider_text = args->own_slider_text,
                                                          .own_slot = args->own_slot,
                                                          .own_split_text = args->own_split_text,
                                                          .own_tint = args->own_tint,
                                                          .own_tree = args->own_tree,
                                                          .own = r2d_skeleton_field_rule.owner(&read)});
    args->own_field->field_open = text != NULL;
    if (text != NULL)
    {
        args->own_field->field = args->field;
        // the text is shorter than R2D_SKELETON_FIELD_LONG, far inside an unsigned int
        args->own_field->field_length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_field->field_text, .src = text,
                   .cap = R2D_SKELETON_FIELD_LONG);
        args->own_field->field_selected = 1;
    }
}

void skeleton_step_field_opened_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->args->at >= R2D_SKELETON_FIELD_VALUES)
    {
        skeleton_step_field_value_opened(&(SkeletonStepCfg){.state = args->state,
                                                            .own_bone_length = args->own_bone_length,
                                                            .own_constraint = args->own_constraint,
                                                            .own_event = args->own_event,
                                                            .own_field = args->own_field,
                                                            .own_physics = args->own_physics,
                                                            .own_picks = args->own_picks,
                                                            .own_sequence = args->own_sequence,
                                                            .own_slider_text = args->own_slider_text,
                                                            .own_slot = args->own_slot,
                                                            .own_split_text = args->own_split_text,
                                                            .own_tint = args->own_tint,
                                                            .own_tree = args->own_tree,
                                                            .field = args->args->at});
        return;
    }
    if (editor->mode != R2D_SKELETON_EDITOR_ANIMATE)
    {
        return;
    }
    const unsigned int number =
        skeleton_read_field_number(&(SkeletonReadCfg){.state = args->state, .field = args->args->at});
    VerbaLinea line = {args->own_field->field_text, sizeof(args->own_field->field_text), 0u, NULL, NULL, 0u};
    if (number != REDDO2D_NONE)
    {
        const unsigned int part = (args->args->at == R2D_SKELETON_FIELD_FRAME)
                                      ? skeleton_read_part(&(SkeletonReadCfg){.state = args->state})
                                      : 0u;
        r2d_skeleton_frames_put(&line, number, part);
    }
    args->own_field->field = args->args->at;
    args->own_field->field_open = 1;
    // a frame has a few digits at most, far inside an unsigned int
    args->own_field->field_length = (unsigned int)line.at;
    args->own_field->field_selected = 1;
}

int skeleton_step_field_typed_called(const SkeletonStepCfg *args)
{
    if (!args->own_field->field_open)
    {
        return 0;
    }
    R2dSkeletonFieldCfg put =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->own_field->field});
    // a color has its own count of digits
    put.digits = (r2d_skeleton_field_rule.owner(&put).owner == R2D_SKELETON_FIELD_OF_TINT)
                     ? COLOR_DIGITS_ALPHA
                     : skeleton_read_bone_color_digits(&(SkeletonReadCfg){.state = args->state});
    put.text = args->args->text;
    put.length = args->args->length;
    put.kept = args->own_field->field_selected ? 0u : args->own_field->field_length;
    put.text_out = args->own_field->field_text;
    const unsigned int length = r2d_skeleton_field_rule.put(&put);
    // a text that the field does not take changes nothing
    if (length == REDDO2D_NONE)
    {
        return 1;
    }
    args->own_field->field_length = length;
    args->own_field->field_selected = 0;
    skeleton_edit_tree_search_typed(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
    skeleton_step_replace_typed(&(SkeletonStepCfg){.state = args->state,
                                                   .own_picks = args->own_picks,
                                                   .own_replace = args->own_replace,
                                                   .own_tree = args->own_tree});
    return 1;
}

void skeleton_step_field_bar_put(const SkeletonStepCfg *args)
{
    skeleton_act_field_bar_put(&(SkeletonActCfg){
        .state = args->state, .own_play = args->own_play, .own_playback = args->own_playback, .field = args->field});
}

void skeleton_step_line_chosen(const SkeletonStepCfg *args)
{
    skeleton_act_line_chosen(&(SkeletonActCfg){
        .state = args->state, .own_key_picks = args->own_key_picks, .line = args->line, .adds = args->adds});
}

int skeleton_step_trace_made(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if (args->own_viewport->pose_sheet.pose_bake.cell == NULL)
    {
        // with Deformed on, the viewport shows the frame of the store, and no pose bake is open
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key,
                         .each = skeleton_act_mesh_text_used,
                         .context = &(SkeletonTextUse){.call = &(SkeletonActCfg){.state = args->state,
                                                                                 .own_mesh_text = args->own_mesh_text,
                                                                                 .own_physics = args->own_physics,
                                                                                 .own_viewport = args->own_viewport},
                                                       .context = NULL});
        args->own_viewport->posed_puts = editor->head.puts;
    }
    if (args->own_viewport->pose_sheet.pose_bake.cell == NULL)
    {
        return 0;
    }
    Raster image = {0};
    EMBED_CALL(reddo2d_bake.image, Reddo2dBakeCfg, .pose_bake = &args->own_viewport->pose_sheet.pose_bake,
               .attachment = edit->mesh.set.attachment, .image_out = &image);
    const Reddo2dEditCfg edits = {.image_read = &image, .trace_read = &edit->trace, .owner = g_skeleton_owner};
    const int made = skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                                 .own_mesh_made = args->own_mesh_made,
                                                                 .own_mesh_text = args->own_mesh_text,
                                                                 .own_physics = args->own_physics,
                                                                 .own_mesh_edit = args->own_mesh_edit,
                                                                 .own_tree = args->own_tree,
                                                                 .own_weights_kept = args->own_weights_kept,
                                                                 .own_weights_made = args->own_weights_made,
                                                                 .own_weights_other = args->own_weights_other,
                                                                 .change_out = reddo2d_edit_mesh.traced,
                                                                 .args_read = &edits,
                                                                 .drag = args->drag});
    if (made)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    }
    return made;
}

void skeleton_step_plot_swept(const SkeletonStepCfg *args)
{
    args->own_graph->plot_box[2] = args->frame;
    args->own_graph->plot_box[3] = args->value_f32;
    // the values of the Graph go up, and `top` of the box is thus its least value
    const Reddo2dSelectBox box =
        skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->own_graph->plot_box});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_key_picks->selection, .src = args->own_key_picks->base,
               .bytes = (size_t)args->own_key_picks->bases * sizeof(unsigned int));
    // the sort keeps each line once
    args->own_key_picks->selections =
        EMBED_CALL(r2d_skeleton_plot.inside, R2dSkeletonPlotCfg, .rows = args->own_graph->graph,
                   .rows_count = args->own_graph->graph_rows, .keys = args->own_graph->graph_keys, .box = box,
                   .lines_out = args->own_key_picks->selection, .count = args->own_key_picks->bases,
                   .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, NULL);
}

void skeleton_step_select_put_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const SkeletonEditor *const editor = args->state->editor;
    const SkeletonSelect *const again = args->own_selects->again;
    args->own_selects->again = NULL;
    if (again == NULL)
    {
        return;
    }
    // the bits of the bones hold while the skeleton keeps the count of its bones
    if ((again->bones != 0ULL) && (again->bones == (unsigned long long)editor->head.bones))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_picks->bone_picks, .src = again->bone_picks,
                   .bytes = sizeof(args->own_picks->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_picks->slot_picks, .src = again->slot_picks,
                   .bytes = sizeof(args->own_picks->slot_picks));
        // the first is the place of a `slot`, or REDDO2D_NONE
        args->own_picks->slot_first = (unsigned int)again->first;
        args->own_picks->pick_bones = editor->head.bones;
        // the cursor is on the row that the view selected, and its line counts from 1
        args->own_picks->pick_cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) - 1ULL;
    }
    if (args->own_shape->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_shape->vertex_picks, .src = again->vertex_picks,
                   .bytes = sizeof(args->own_shape->vertex_picks));
    }
}

int skeleton_step_transform_pasted_called(const SkeletonStepCfg *args)
{
    SkeletonTransforms *const transforms = args->own_transforms;
    if (!transforms->asks)
    {
        return 0;
    }
    transforms->asks = 0;
    if (transforms->holds == TRANSFORMS_VERTICES)
    {
        skeleton_call_order_followed(
            &(SkeletonCallCfg){.state = args->state, .own_transforms_order = args->own_transforms_order});
        const R2dSkeletonVertexOrder *const order = args->own_transforms_order;
        if ((order->count != transforms->vertices) || (order->shape == 0u))
        {
            return 0;
        }
        const int world = args->args->axes == REDDO2D_AXES_WORLD;
        skeleton_call_transforms_toasted(
            &(SkeletonCallCfg){.state = args->state, .own_toast = args->own_toast, .action = "Paste"});
        return skeleton_step_vertices_pasted(&(SkeletonStepCfg){
            .state = args->state,
            .own_changes = args->own_changes,
            .own_constraint = args->own_constraint,
            .own_deform = args->own_deform,
            .own_drawn = args->own_drawn,
            .own_event = args->own_event,
            .own_highlight = args->own_highlight,
            .own_inherit = args->own_inherit,
            .own_key_picks = args->own_key_picks,
            .own_keys_take = args->own_keys_take,
            .own_mesh_text = args->own_mesh_text,
            .own_origin = args->own_origin,
            .own_physics = args->own_physics,
            .own_picture = args->own_picture,
            .own_picture_pixels = args->own_picture_pixels,
            .own_region_drag = args->own_region_drag,
            .own_sequence = args->own_sequence,
            .own_shape = args->own_shape,
            .own_sheet_drag = args->own_sheet_drag,
            .own_slot = args->own_slot,
            .own_vertex_drag = args->own_vertex_drag,
            .own_vertex_write = args->own_vertex_write,
            .own_viewport = args->own_viewport,
            .own_visible = args->own_visible,
            .key = args->args->key,
            .paste = &(R2dSkeletonVertexPaste){.vertex = order->vertex,
                                               .count = order->count,
                                               .places = world ? transforms->world : transforms->local,
                                               .world = world}});
    }
    args->own_transforms_set->count = 0u;
    args->own_transforms_set->items = 0u;
    R2dSkeletonVertexRead read = {.called = skeleton_act_transforms_pasted_used,
                                  .call = &(SkeletonActCfg){.state = args->state,
                                                            .own_bones = args->own_bones,
                                                            .own_bones_vertices = args->own_bones_vertices,
                                                            .own_physics = args->own_physics,
                                                            .own_transforms_alone = args->own_transforms_alone,
                                                            .own_transforms_set = args->own_transforms_set},
                                  .at = args->args->axes};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    if ((args->own_transforms_set->count == 0u) && (args->own_transforms_set->items == 0u))
    {
        return 0;
    }
    skeleton_call_toasted(&(SkeletonCallCfg){
        .state = args->state,
        .own_toast = args->own_toast,
        .toast = &(R2dSkeletonToast){.action = "Paste",
                                     .things = {"Bones", "Attachments"},
                                     .counts = {args->own_transforms_set->count, args->own_transforms_set->items}}});
    const int changed = skeleton_step_bones_changed(&(SkeletonStepCfg){.state = args->state,
                                                                       .own_changes = args->own_changes,
                                                                       .own_compensate = args->own_compensate,
                                                                       .own_compensate_made = args->own_compensate_made,
                                                                       .own_constraint = args->own_constraint,
                                                                       .own_deform = args->own_deform,
                                                                       .own_drawn = args->own_drawn,
                                                                       .own_event = args->own_event,
                                                                       .own_highlight = args->own_highlight,
                                                                       .own_inherit = args->own_inherit,
                                                                       .own_key_picks = args->own_key_picks,
                                                                       .own_keys_take = args->own_keys_take,
                                                                       .own_mesh_text = args->own_mesh_text,
                                                                       .own_physics = args->own_physics,
                                                                       .own_picks = args->own_picks,
                                                                       .own_picture = args->own_picture,
                                                                       .own_picture_pixels = args->own_picture_pixels,
                                                                       .own_sequence = args->own_sequence,
                                                                       .own_sheet_drag = args->own_sheet_drag,
                                                                       .own_slot = args->own_slot,
                                                                       .own_viewport = args->own_viewport,
                                                                       .own_visible = args->own_visible,
                                                                       .key = args->args->key,
                                                                       .set = args->own_transforms_set,
                                                                       .drag = VIEW_DRAG_NONE});
    skeleton_work_compensate_released(&(SkeletonWorkCfg){.state = args->state, .own_compensate = args->own_compensate});
    // the bones on show follow the change of animate mode, also where no key takes it
    return changed || (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
}

int skeleton_step_run_stayed(const SkeletonStepCfg *args)
{
    Position cursor = {0ULL, 0ULL};
    const int held = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor);
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = args->use, .context = args->context, .run = args->run});
    if (skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = args->run}) == 0u)
    {
        return 0;
    }
    if (held)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        // the statement keeps its line, and so does each statement after it
        const ViewInput placed = {.type = VIEW_POSITION, .row = cursor.line, .column = 0ULL};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &placed, .err_msg = &err_msg);
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    if (held && (args->state->picked->attachment_row != REDDO2D_NONE))
    {
        // the picked attachment is the selection of the viewport only while its slot shows it
        skeleton_act_vertices_shaped_called(
            &(SkeletonActCfg){.state = args->state,
                              .own_ghosts = args->own_ghosts,
                              .own_physics = args->own_physics,
                              .own_shape = args->own_shape,
                              .own_wires = args->own_wires,
                              .args = &(R2dSkeletonEditorCfg){.key = args->key, .line = cursor.line + 1ULL}});
    }
    return 1;
}

int skeleton_step_line_word_put(const SkeletonStepCfg *args)
{
    R2dSkeletonChangeWord read = {.run = {.drag = args->drag},
                                  .slot = REDDO2D_NONE,
                                  .attachment = REDDO2D_NONE,
                                  .key_word = args->key_word,
                                  .word = args->word,
                                  .line = args->line};
    if (args->line == 0u)
    {
        return 0;
    }
    return skeleton_step_visible_written(&(SkeletonStepCfg){.state = args->state,
                                                            .own_ghosts = args->own_ghosts,
                                                            .own_physics = args->own_physics,
                                                            .own_shape = args->own_shape,
                                                            .own_wires = args->own_wires,
                                                            .key = args->key,
                                                            .read_change_word = &read});
}

const char *skeleton_step_slider_text(const SkeletonStepCfg *args)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = args->state, .at = args->at, .place_out = &place});
    if (pane == R2D_SKELETON_PANES)
    {
        return NULL;
    }
    VerbaLinea line = mmgr_line_over(args->own_slider_text, R2D_SKELETON_FIELD_BYTES);
    // two places after the point hold each number of a slider
    const double hundredths = (double)arith_round_f32(
        100.0f * skeleton_read_slider_number(&(SkeletonReadCfg){.state = args->state, .pane = pane, .at = place}));
    mmgr_line_general(&line, (hundredths / 100.0) + 0.0, 15u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&line);
    return args->own_slider_text;
}
