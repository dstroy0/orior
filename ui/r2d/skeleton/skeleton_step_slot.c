// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_slot.c: the changes of the slots, the constraints and the events
#include "skeleton_step.h"

void skeleton_step_drawn_followed(const SkeletonStepCfg *args)
{
    SkeletonDrawn *const drawn = args->own_drawn;
    unsigned int places[REDDO2D_SLOTS];
    if (EMBED_CALL(r2d_skeleton_slot_order.renumbered, R2dSkeletonSlotOrderCfg, .skeleton_read = args->skeleton,
                   .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])drawn->names, .slots = drawn->slots,
                   .order_out = places))
    {
        args->own_picked->slot_picked = (args->own_picked->slot_picked < drawn->slots)
                                            ? places[args->own_picked->slot_picked]
                                            : args->own_picked->slot_picked;
        args->own_picks->slot_first = (args->own_picks->slot_first < drawn->slots) ? places[args->own_picks->slot_first]
                                                                                   : args->own_picks->slot_first;
        EMBED_CALL(r2d_skeleton_bits.moved, R2dSkeletonBitsCfg, .bits = args->own_picks->slot_picks,
                   .words = R2D_SKELETON_SLOT_WORDS, .places_read = places, .count = drawn->slots);
        skeleton_work_selects_slots_moved(&(SkeletonWorkCfg){
            .state = args->state, .own_selects = args->own_selects, .places = places, .count = drawn->slots});
    }
    drawn->slots = args->skeleton->count.slots;
    for (unsigned int slot = 0u; slot < drawn->slots; slot += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = drawn->names[slot], .src = args->skeleton->slots[slot].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void skeleton_step_drawn_states(const SkeletonStepCfg *args)
{
    const SkeletonDrawn *const drawn = args->state->drawn;
    if (drawn->row >= args->own_tree->rows)
    {
        return;
    }
    const int own = args->own_picked->slot_drawn && (args->own_picked->slot_picked < drawn->slots);
    args->own_picked->slot_row =
        own ? skeleton_read_tree_row_kept(&(SkeletonReadCfg){
                  .state = args->state,
                  .row = skeleton_read_tree_row_placed(&(SkeletonReadCfg){
                      .state = args->state, .kind = REDDO2D_TREE_DRAWN, .place = args->own_picked->slot_picked})})
            : args->own_picked->slot_row;
    const unsigned int keyed = (skeleton_read_drawn_key_frame(&(SkeletonReadCfg){.state = args->state}) ==
                                skeleton_read_place(&(SkeletonReadCfg){.state = args->state}))
                                   ? R2D_SKELETON_EDITOR_KEY_KEYED
                                   : R2D_SKELETON_EDITOR_KEY_NONE;
    const unsigned int state = drawn->changed ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
    // a skeleton with no `slot` has no order to key
    args->own_tree->tree[drawn->row].key_state =
        (skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) && (drawn->slots != 0u))
            ? state
            : R2D_SKELETON_EDITOR_KEY_OFF;
}

int skeleton_step_drawn_changed(const SkeletonStepCfg *args)
{
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_drawn->change, .src = args->order,
               .bytes = sizeof(args->own_drawn->change));
    args->own_drawn->changed = 1;
    if (args->keys || (args->state->tools->auto_key != 0))
    {
        args->own_drawn->keying = 1;
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = VIEW_DRAG_NONE});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_drawn_moved(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int order[REDDO2D_SLOTS] = {0u};
    skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = order});
    if (!EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = order,
                    .slots = args->own_drawn->slots, .slot = args->slot, .count = args->count, .place = args->place))
    {
        return 0;
    }
    if (editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) &&
               skeleton_step_drawn_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                              .order = order,
                                                              .keys = 0});
    }
    // The cursor stays on the `slot`, or on the picked attachment. In setup mode the place of a `slot` is its number,
    // and thus its statement goes to the line of the `slot` at the new place
    const int drags = (args->state->picked->slot_picked != REDDO2D_NONE) ||
                      skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state});
    const unsigned int own = drags ? skeleton_read_drawn_row_at(&(SkeletonReadCfg){
                                         .state = args->state, .place = args->own_drawn->slots - 1u - args->place})
                                   : args->state->picked->attachment_row;
    R2dSkeletonChangeDrawn setup = {.run = {.drag = VIEW_DRAG_BEGUN},
                                    .slots = args->own_drawn->slots,
                                    .order = order,
                                    .line = (own < args->state->tree->rows) ? args->state->tree->tree[own].line : 0u};
    if (setup.line == 0u)
    {
        return 0;
    }
    skeleton_text_used(
        &(SkeletonTextCfg){.key = editor->key, .use = r2d_skeleton_change.drawn, .context = &setup, .run = &setup.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = editor->key, .run = &setup.run});
    if (line == 0u)
    {
        return 0;
    }
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    return 1;
}

int skeleton_step_event_changed(const SkeletonStepCfg *args)
{
    R2dSkeletonEventChange *change = skeleton_work_event_change_found(
        &(SkeletonWorkCfg){.state = args->state, .own_event = args->own_event, .event = args->event});
    if ((change == NULL) && (args->own_event->change_count < EVENT_CHANGES))
    {
        change = &args->own_event->changes[args->own_event->change_count];
        args->own_event->change_count += 1u;
    }
    if (change == NULL)
    {
        return 0;
    }
    *change = (R2dSkeletonEventChange){args->event, 0u, *args->values};
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_event->serial += 1ULL;
    if (args->keys || (args->state->tools->auto_key != 0))
    {
        change->keying = 1u;
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = VIEW_DRAG_NONE});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_event_put(const SkeletonStepCfg *args)
{
    const R2dSkeletonEventRead *const read = &args->own_event->read;
    const unsigned int amount =
        skeleton_read_event_amount(&(SkeletonReadCfg){.state = args->state, .field = args->field});
    const int numbered = amount < REDDO2D_EVENT_VALUES;
    const double kept = numbered ? EMBED_CALL(r2d_skeleton_event_field.kept, R2dSkeletonEventFieldCfg,
                                              .field = args->field, .number = args->number)
                                 : args->number;
    // a number past a bound can give the value on show, which changes nothing
    if (numbered && (kept == read->values.amounts[amount]))
    {
        return 0;
    }
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        R2dSkeletonEventValues values = read->values;
        if (numbered)
        {
            values.amounts[amount] = kept;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values.string, .src = args->text, .bytes = (size_t)args->length);
            values.string[args->length] = '\0';
        }
        return skeleton_step_event_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                              .event = read->event,
                                                              .values = &values,
                                                              .keys = 0});
    }
    char word[R2D_SKELETON_EVENT_WORD];
    const R2dSkeletonEventFieldCfg stated = {
        .field = args->field, .number = kept, .text = args->text, .length = args->length, .word_out = word};
    return skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                          .own_ghosts = args->own_ghosts,
                                                          .own_physics = args->own_physics,
                                                          .own_shape = args->own_shape,
                                                          .own_wires = args->own_wires,
                                                          .key = args->state->editor->key,
                                                          .line = read->line,
                                                          .key_word = r2d_skeleton_event_field.key(&stated),
                                                          .word = r2d_skeleton_event_field.word(&stated),
                                                          .drag = VIEW_DRAG_NONE});
}

int skeleton_step_event_typed(const SkeletonStepCfg *args)
{
    if (skeleton_call_event_text(
            &(SkeletonCallCfg){.state = args->state, .own_event = args->own_event, .field = args->field}) == NULL)
    {
        return 0;
    }
    const unsigned int amount =
        skeleton_read_event_amount(&(SkeletonReadCfg){.state = args->state, .field = args->field});
    if (amount >= REDDO2D_EVENT_VALUES)
    {
        // a text that is the text on show changes nothing
        const int same = EMBED_CALL(
            cellul.eq, CatenaFinitaCfg,
            .src = skeleton_read_event_field_text(&(SkeletonReadCfg){.state = args->state, .field = args->field}),
            .other = args->text, .cap = R2D_SKELETON_FIELD_LONG);
        return !same && skeleton_step_event_put(&(SkeletonStepCfg){.state = args->state,
                                                                   .own_changes = args->own_changes,
                                                                   .own_constraint = args->own_constraint,
                                                                   .own_deform = args->own_deform,
                                                                   .own_drawn = args->own_drawn,
                                                                   .own_event = args->own_event,
                                                                   .own_ghosts = args->own_ghosts,
                                                                   .own_inherit = args->own_inherit,
                                                                   .own_key_picks = args->own_key_picks,
                                                                   .own_keys_take = args->own_keys_take,
                                                                   .own_physics = args->own_physics,
                                                                   .own_picture = args->own_picture,
                                                                   .own_sequence = args->own_sequence,
                                                                   .own_shape = args->own_shape,
                                                                   .own_sheet_drag = args->own_sheet_drag,
                                                                   .own_slot = args->own_slot,
                                                                   .own_viewport = args->own_viewport,
                                                                   .own_visible = args->own_visible,
                                                                   .own_wires = args->own_wires,
                                                                   .field = args->field,
                                                                   .number = 0.0,
                                                                   .text = args->text,
                                                                   .length = args->length});
    }
    double number = 0.0;
    return EMBED_CALL(r2d_skeleton_event_field.typed, R2dSkeletonEventFieldCfg, .field = args->field,
                      .number = args->own_event->read.values.amounts[amount], .text = args->text,
                      .length = args->length, .number_out = &number) &&
           skeleton_step_event_put(&(SkeletonStepCfg){.state = args->state,
                                                      .own_changes = args->own_changes,
                                                      .own_constraint = args->own_constraint,
                                                      .own_deform = args->own_deform,
                                                      .own_drawn = args->own_drawn,
                                                      .own_event = args->own_event,
                                                      .own_ghosts = args->own_ghosts,
                                                      .own_inherit = args->own_inherit,
                                                      .own_key_picks = args->own_key_picks,
                                                      .own_keys_take = args->own_keys_take,
                                                      .own_physics = args->own_physics,
                                                      .own_picture = args->own_picture,
                                                      .own_sequence = args->own_sequence,
                                                      .own_shape = args->own_shape,
                                                      .own_sheet_drag = args->own_sheet_drag,
                                                      .own_slot = args->own_slot,
                                                      .own_viewport = args->own_viewport,
                                                      .own_visible = args->own_visible,
                                                      .own_wires = args->own_wires,
                                                      .field = args->field,
                                                      .number = number,
                                                      .text = NULL,
                                                      .length = 0ULL});
}

int skeleton_step_event_stepped(const SkeletonStepCfg *args)
{
    const unsigned int amount =
        (skeleton_call_event_text(
             &(SkeletonCallCfg){.state = args->state, .own_event = args->own_event, .field = args->field}) != NULL)
            ? skeleton_read_event_amount(&(SkeletonReadCfg){.state = args->state, .field = args->field})
            : REDDO2D_EVENT_VALUES;
    if (amount >= REDDO2D_EVENT_VALUES)
    {
        return 0;
    }
    return skeleton_step_event_put(&(SkeletonStepCfg){
        .state = args->state,
        .own_changes = args->own_changes,
        .own_constraint = args->own_constraint,
        .own_deform = args->own_deform,
        .own_drawn = args->own_drawn,
        .own_event = args->own_event,
        .own_ghosts = args->own_ghosts,
        .own_inherit = args->own_inherit,
        .own_key_picks = args->own_key_picks,
        .own_keys_take = args->own_keys_take,
        .own_physics = args->own_physics,
        .own_picture = args->own_picture,
        .own_sequence = args->own_sequence,
        .own_shape = args->own_shape,
        .own_sheet_drag = args->own_sheet_drag,
        .own_slot = args->own_slot,
        .own_viewport = args->own_viewport,
        .own_visible = args->own_visible,
        .own_wires = args->own_wires,
        .field = args->field,
        .number = EMBED_CALL(r2d_skeleton_event_field.stepped, R2dSkeletonEventFieldCfg, .field = args->field,
                             .number = args->own_event->read.values.amounts[amount], .steps = args->steps),
        .text = NULL,
        .length = 0ULL});
}

int skeleton_step_event_keyed_called(const SkeletonStepCfg *args)
{
    if ((args->args->at >= args->state->tree->rows) ||
        (args->state->tree->tree[args->args->at].kind != REDDO2D_TREE_EVENT) ||
        !skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    R2dSkeletonEventRead read;
    const int taken =
        skeleton_call_event_taken(&(SkeletonCallCfg){.state = args->state,
                                                     .own_event = args->own_event,
                                                     .event = args->state->tree->tree_places[args->args->at],
                                                     .read_out_out = &read}) &&
        read.values.whole;
    return taken && skeleton_step_event_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                   .event = read.event,
                                                                   .values = &read.values,
                                                                   .keys = 1});
}

unsigned int skeleton_step_event_made_called(const SkeletonStepCfg *args)
{
    const unsigned int line =
        skeleton_step_event_written(&(SkeletonStepCfg){.state = args->state,
                                                       .own_constraint_picks = args->own_constraint_picks,
                                                       .own_picked = args->own_picked,
                                                       .own_picks = args->own_picks,
                                                       .own_play = args->own_play,
                                                       .own_tree = args->own_tree,
                                                       .key = args->args->key});
    if (line == 0u)
    {
        return 0u;
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    // the new event becomes the pick, and its properties show
    job_ring_run(
        args->state->jobs->ring, args->state->jobs->tree_picked,
        &(R2dSkeletonEditorCfg){
            .at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_EVENT), .line_u64 = line})});
    return line;
}

int skeleton_step_inherit_changed(const SkeletonStepCfg *args)
{
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    const int keying = args->keys || (args->state->tools->auto_key != 0);
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        if (EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->picks,
                       .words = REDDO2D_POSE_BONE_WORDS, .at = bone))
        {
            const unsigned long long bit = 1ULL << (bone % 64u);
            args->own_inherit->change[bone] = args->codes[bone];
            args->own_inherit->changed[bone / 64u] |= bit;
            args->own_inherit->keying[bone / 64u] |= keying ? bit : 0ULL;
        }
    }
    if (keying)
    {
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = VIEW_DRAG_NONE});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_deform_automatic(const SkeletonStepCfg *args)
{
    int written = 0;
    if (args->state->tools->auto_key != 0)
    {
        skeleton_work_deform_keying(&(SkeletonWorkCfg){.state = args->state, .own_deform = args->own_deform});
        written = skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                               .drag = args->drag});
    }
    skeleton_act_pose_bones_posed(&(SkeletonActCfg){.state = args->state,
                                                    .own_highlight = args->own_highlight,
                                                    .own_mesh_text = args->own_mesh_text,
                                                    .own_physics = args->own_physics,
                                                    .own_picture = args->own_picture,
                                                    .own_picture_pixels = args->own_picture_pixels,
                                                    .own_viewport = args->own_viewport});
    return written;
}

int skeleton_step_visible_key(const SkeletonStepCfg *args)
{
    unsigned int tools[REDDO2D_BONES] = {0u};
    return skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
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
                                                       .timelines = tools,
                                                       .lines = NULL,
                                                       .lines_count = 0u,
                                                       .drag = args->drag});
}

int skeleton_step_separate_written(const SkeletonStepCfg *args)
{
    R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    take->count = 0u;
    take->fps = 0.0;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->state->editor->key,
                     .each = skeleton_call_separate_text_read_used,
                     .context = &(SkeletonTextUse){
                         .call = &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take},
                         .context = args->press_out});
    return args->press_out->changed &&
           skeleton_step_keys_placed_written(&(SkeletonStepCfg){.state = args->state,
                                                                .own_key_picks = args->own_key_picks,
                                                                .own_keys_take = args->own_keys_take,
                                                                .drag = VIEW_DRAG_NONE});
}

int skeleton_step_slot_separated_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const unsigned int slot = args->state->picked->slot_picked;
    if ((slot >= REDDO2D_SLOTS) || !skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    SeparatePress press = {.slot = slot, .separate = (args->own_separate->faded[slot] == 0u) ? 1u : 0u};
    const int written = skeleton_step_separate_written(&(SkeletonStepCfg){.state = args->state,
                                                                          .own_key_picks = args->own_key_picks,
                                                                          .own_keys_take = args->own_keys_take,
                                                                          .press_out = &press});
    // a write that the view refuses leaves the check as it was
    args->own_separate->faded[slot] = (written || !press.changed) ? press.separate : args->own_separate->faded[slot];
    return written;
}

int skeleton_step_sequence_written(const SkeletonStepCfg *args)
{
    args->write_out_out->line = args->state->sequence->read.row_line;
    args->write_out_out->run.drag = VIEW_DRAG_NONE;
    return skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                       .own_ghosts = args->own_ghosts,
                                                       .own_physics = args->own_physics,
                                                       .own_shape = args->own_shape,
                                                       .own_wires = args->own_wires,
                                                       .key = args->state->editor->key,
                                                       .run = &args->write_out_out->run,
                                                       .use = r2d_skeleton_sequence_made,
                                                       .context = args->write_out_out});
}

int skeleton_step_sequence_turned(const SkeletonStepCfg *args)
{
    const R2dSkeletonSequenceRead *const read = &args->state->sequence->read;
    if (read->sequence.count == 0u)
    {
        char folder[PATH_MAX_LEN];
        skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
        R2dSkeletonSequenceWrite found = {.finds = 1, .folder = folder};
        return skeleton_step_sequence_written(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_ghosts = args->own_ghosts,
                                                                 .own_physics = args->own_physics,
                                                                 .own_shape = args->own_shape,
                                                                 .own_wires = args->own_wires,
                                                                 .write_out_out = &found});
    }
    char path[REDDO2D_CHAIN_BYTES];
    R2dSkeletonSequenceWrite none = {.path = path};
    return EMBED_CALL(r2d_skeleton_sequence.path, R2dSkeletonSequenceCfg, .read = read, .text_out = path) &&
           skeleton_step_sequence_written(&(SkeletonStepCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_physics = args->own_physics,
                                                             .own_shape = args->own_shape,
                                                             .own_wires = args->own_wires,
                                                             .write_out_out = &none});
}

int skeleton_step_sequence_ranged(const SkeletonStepCfg *args)
{
    R2dSkeletonSequenceWrite write = {.path = NULL};
    return EMBED_CALL(r2d_skeleton_sequence.ranged, R2dSkeletonSequenceCfg, .read = &args->state->sequence->read,
                      .text = args->text, .length = args->length, .sequence_out = &write.sequence) &&
           skeleton_step_sequence_written(&(SkeletonStepCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_physics = args->own_physics,
                                                             .own_shape = args->own_shape,
                                                             .own_wires = args->own_wires,
                                                             .write_out_out = &write});
}

int skeleton_step_sequence_changed(const SkeletonStepCfg *args)
{
    const R2dSkeletonSequenceRead *const read = &args->own_sequence->read;
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) ||
        (read->keyer >= REDDO2D_ATTACHMENTS))
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_sequence.amounts, R2dSkeletonSequenceCfg, .read = read, .row = args->amount,
               .number = args->value, .amounts_out = args->own_sequence->change[read->keyer]);
    const unsigned long long bit = 1ULL << (read->keyer % 64u);
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_sequence->changed[read->keyer / 64u] |= bit;
    args->own_sequence->serial += 1ULL;
    if (args->keys || (args->state->tools->auto_key != 0))
    {
        args->own_sequence->keying[read->keyer / 64u] |= bit;
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = VIEW_DRAG_NONE});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_sequence_number_given(const SkeletonStepCfg *args)
{
    const R2dSkeletonSequenceRead *const read = &args->own_sequence->read;
    const double kept = EMBED_CALL(r2d_skeleton_sequence.ended, R2dSkeletonSequenceCfg, .read = read, .row = args->row,
                                   .number = args->number);
    if (kept == skeleton_read_sequence_number_held(&(SkeletonReadCfg){.state = args->state, .row = args->row}))
    {
        return 0;
    }
    if (args->row == R2D_SKELETON_SEQUENCE_FPS)
    {
        return skeleton_step_sequence_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .amount = REDDO2D_SEQUENCE_DELAY,
                                                                 .value = 1.0 / kept,
                                                                 .keys = 0});
    }
    if (skeleton_read_sequence_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_sequence_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .amount = REDDO2D_SEQUENCE_INDEX,
                                                                 .value = kept,
                                                                 .keys = 0});
    }
    R2dSkeletonSequenceWrite write = {.sequence = read->sequence};
    // the bounds keep the frame a whole number under REDDO2D_SEQUENCE_IMAGES
    write.sequence.setup = (unsigned int)kept;
    return skeleton_step_sequence_written(&(SkeletonStepCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_physics = args->own_physics,
                                                             .own_shape = args->own_shape,
                                                             .own_wires = args->own_wires,
                                                             .write_out_out = &write});
}

int skeleton_step_sequence_typed(const SkeletonStepCfg *args)
{
    if (skeleton_read_sequence_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == NULL)
    {
        return 0;
    }
    const unsigned int row = args->own_sequence->rows[args->at];
    char act = '=';
    float operand = 0.0f;
    if (row == R2D_SKELETON_SEQUENCE_RANGE)
    {
        return skeleton_step_sequence_ranged(&(SkeletonStepCfg){.state = args->state,
                                                                .own_ghosts = args->own_ghosts,
                                                                .own_physics = args->own_physics,
                                                                .own_shape = args->own_shape,
                                                                .own_wires = args->own_wires,
                                                                .text = args->text,
                                                                .length = args->length});
    }
    // a number of a row is far inside the range of a float
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                      .act_out = &act, .number_out = &operand) &&
           skeleton_step_sequence_number_given(&(SkeletonStepCfg){
               .state = args->state,
               .own_changes = args->own_changes,
               .own_constraint = args->own_constraint,
               .own_deform = args->own_deform,
               .own_drawn = args->own_drawn,
               .own_event = args->own_event,
               .own_ghosts = args->own_ghosts,
               .own_inherit = args->own_inherit,
               .own_key_picks = args->own_key_picks,
               .own_keys_take = args->own_keys_take,
               .own_physics = args->own_physics,
               .own_picture = args->own_picture,
               .own_sequence = args->own_sequence,
               .own_shape = args->own_shape,
               .own_sheet_drag = args->own_sheet_drag,
               .own_slot = args->own_slot,
               .own_viewport = args->own_viewport,
               .own_visible = args->own_visible,
               .own_wires = args->own_wires,
               .row = row,
               .number = (double)EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                            .number = (float)skeleton_read_sequence_number_held(
                                                &(SkeletonReadCfg){.state = args->state, .row = row}),
                                            .operand = operand)});
}

int skeleton_step_sequence_stepped(const SkeletonStepCfg *args)
{
    if ((skeleton_read_sequence_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == NULL) ||
        (args->own_sequence->rows[args->at] == R2D_SKELETON_SEQUENCE_RANGE))
    {
        return 0;
    }
    const unsigned int row = args->own_sequence->rows[args->at];
    // a step of a frame is a whole one, also a fine step
    const double whole = (args->steps > 0.0f) ? 1.0 : -1.0;
    return skeleton_step_sequence_number_given(&(SkeletonStepCfg){
        .state = args->state,
        .own_changes = args->own_changes,
        .own_constraint = args->own_constraint,
        .own_deform = args->own_deform,
        .own_drawn = args->own_drawn,
        .own_event = args->own_event,
        .own_ghosts = args->own_ghosts,
        .own_inherit = args->own_inherit,
        .own_key_picks = args->own_key_picks,
        .own_keys_take = args->own_keys_take,
        .own_physics = args->own_physics,
        .own_picture = args->own_picture,
        .own_sequence = args->own_sequence,
        .own_shape = args->own_shape,
        .own_sheet_drag = args->own_sheet_drag,
        .own_slot = args->own_slot,
        .own_viewport = args->own_viewport,
        .own_visible = args->own_visible,
        .own_wires = args->own_wires,
        .row = row,
        .number = skeleton_read_sequence_number_held(&(SkeletonReadCfg){.state = args->state, .row = row}) +
                  ((row == R2D_SKELETON_SEQUENCE_FPS) ? (double)args->steps : whole)});
}

int skeleton_step_sequence_pressed(const SkeletonStepCfg *args)
{
    const unsigned int row =
        (args->at < args->own_sequence->row_count) ? args->own_sequence->rows[args->at] : R2D_SKELETON_SEQUENCE_RANGE;
    if (skeleton_read_sequence_locked(&(SkeletonReadCfg){.state = args->state, .row = row}))
    {
        return 0;
    }
    if (row == R2D_SKELETON_SEQUENCE_CHECK)
    {
        return skeleton_step_sequence_turned(&(SkeletonStepCfg){.state = args->state,
                                                                .own_ghosts = args->own_ghosts,
                                                                .own_physics = args->own_physics,
                                                                .own_shape = args->own_shape,
                                                                .own_wires = args->own_wires});
    }
    const unsigned int moded =
        EMBED_CALL(r2d_skeleton_sequence.moded, R2dSkeletonSequenceCfg, .row = row, .word = args->word_u32);
    const double mode = (double)moded;
    return (moded != REDDO2D_NONE) && (mode != args->own_sequence->read.amounts[REDDO2D_SEQUENCE_MODE]) &&
           skeleton_step_sequence_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                             .amount = REDDO2D_SEQUENCE_MODE,
                                                             .value = mode,
                                                             .keys = 0});
}

int skeleton_step_sequence_key(const SkeletonStepCfg *args)
{
    const R2dSkeletonSequenceRead *const read = &args->own_sequence->read;
    return (args->at < args->own_sequence->row_count) &&
           (args->own_sequence->rows[args->at] == R2D_SKELETON_SEQUENCE_RANGE) &&
           skeleton_step_sequence_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                             .amount = REDDO2D_SEQUENCE_MODE,
                                                             .value = read->amounts[REDDO2D_SEQUENCE_MODE],
                                                             .keys = 1});
}

unsigned int skeleton_step_event_written(const SkeletonStepCfg *args)
{
    const int sound = (args->own_picked->file_row < args->own_tree->rows) &&
                      (args->own_tree->tree[args->own_picked->file_row].kind == REDDO2D_TREE_SOUND);
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE,
                                   .block_made = reddo2d_edit_event.made,
                                   .word = sound ? args->own_tree->tree[args->own_picked->file_row].name : NULL};
    const unsigned int line =
        skeleton_call_skin_new_written(&(SkeletonCallCfg){.state = args->state, .key = args->key, .made_out = &made});
    skeleton_step_folder_record_taken(&(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_picks = args->own_picks,
                                                         .own_play = args->own_play,
                                                         .own_tree = args->own_tree,
                                                         .key = args->key,
                                                         .kind = REDDO2D_TREE_EVENT,
                                                         .line = line});
    return line;
}

int skeleton_step_slot_changes_shown(const SkeletonStepCfg *args)
{
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_slot->serial += 1ULL;
    if (args->keys)
    {
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = args->drag});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_slots_changed(const SkeletonStepCfg *args)
{
    const int keyed = args->keys || (args->state->tools->auto_key != 0);
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS] = {0ULL};
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) ||
        (skeleton_step_tint_picked(&(SkeletonStepCfg){
             .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .picks_out = picks}) ==
         REDDO2D_NONE))
    {
        return 0;
    }
    for (unsigned int slot = 0u; slot < args->own_slot->count; slot += 1u)
    {
        if (!skeleton_read_slot_among(&(SkeletonReadCfg){.state = args->state, .picks = picks, .slot = slot}) ||
            ((args->dark_read != NULL) && (args->own_slot->tinted[slot] == 0u)))
        {
            continue;
        }
        const unsigned int color = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                              .channels = args->own_slot->now[slot], .count = R2D_SKELETON_SLOT_LIGHTS);
        const unsigned int dark = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                             .channels = &args->own_slot->now[slot][R2D_SKELETON_SLOT_LIGHTS],
                                             .count = R2D_SKELETON_SLOT_CHANNELS - R2D_SKELETON_SLOT_LIGHTS);
        skeleton_work_slot_change_put(
            &(SkeletonWorkCfg){.state = args->state,
                               .own_slot = args->own_slot,
                               .slot = slot,
                               .parts = args->parts,
                               .color = color,
                               .dark_u32 = (args->dark_read != NULL) ? *args->dark_read : dark,
                               .keys = keyed});
    }
    return skeleton_step_slot_changes_shown(&(SkeletonStepCfg){.state = args->state,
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
                                                               .keys = keyed,
                                                               .drag = args->drag});
}

int skeleton_step_slots_written(const SkeletonStepCfg *args)
{
    R2dSkeletonChangeKeys write = {
        .run = {.drag = args->drag}, .count = args->state->slot->count, .key_word = args->key_word};
    if ((args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP) ||
        (skeleton_step_tint_picked(&(SkeletonStepCfg){.state = args->state,
                                                      .own_picks = args->own_picks,
                                                      .own_tree = args->own_tree,
                                                      .picks_out = write.picks}) == REDDO2D_NONE))
    {
        return 0;
    }
    for (unsigned int slot = 0u; slot < args->state->slot->count; slot += 1u)
    {
        const int stays = args->tinted && (args->state->slot->tinted[slot] == 0u);
        write.picks[slot / 64u] &= ~((stays ? 1ULL : 0ULL) << (slot % 64u));
        write.words[slot] = args->word;
    }
    return skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                       .own_ghosts = args->own_ghosts,
                                                       .own_physics = args->own_physics,
                                                       .own_shape = args->own_shape,
                                                       .own_wires = args->own_wires,
                                                       .key = args->state->editor->key,
                                                       .run = &write.run,
                                                       .use = r2d_skeleton_change.slotted,
                                                       .context = &write});
}

int skeleton_step_slot_colored(const SkeletonStepCfg *args)
{
    R2dSkeletonSlotShown shown;
    skeleton_act_slot_shown(&(SkeletonActCfg){.state = args->state,
                                              .own_physics = args->own_physics,
                                              .own_slot = args->own_slot,
                                              .shown_out_slot_shown = &shown});
    if (!shown.offered || (args->dark && !shown.tinted) || (args->color == (args->dark ? shown.dark : shown.color)))
    {
        return 0;
    }
    if (args->dark && !shown.locked)
    {
        // a dark color says that Tint Black is on, and thus the default stays in the statement
        char word[R2D_SKELETON_FIELD_BYTES];
        EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = args->color, .count = COLOR_DIGITS,
                   .text_out = word);
        return skeleton_step_slots_written(&(SkeletonStepCfg){.state = args->state,
                                                              .own_ghosts = args->own_ghosts,
                                                              .own_physics = args->own_physics,
                                                              .own_picks = args->own_picks,
                                                              .own_shape = args->own_shape,
                                                              .own_tree = args->own_tree,
                                                              .own_wires = args->own_wires,
                                                              .key_word = "dark",
                                                              .word = word,
                                                              .tinted = 1,
                                                              .drag = args->drag});
    }
    // each selected `slot` keeps its own alpha where the color alone changes, and its own color with the alpha
    const unsigned int light =
        EMBED_CALL(r2d_skeleton_slot_color.parts, R2dSkeletonSlotColorCfg, .color = args->color, .other = shown.color);
    return args->dark ? skeleton_step_slots_changed(&(SkeletonStepCfg){.state = args->state,
                                                                       .own_changes = args->own_changes,
                                                                       .own_constraint = args->own_constraint,
                                                                       .own_deform = args->own_deform,
                                                                       .own_drawn = args->own_drawn,
                                                                       .own_event = args->own_event,
                                                                       .own_inherit = args->own_inherit,
                                                                       .own_key_picks = args->own_key_picks,
                                                                       .own_keys_take = args->own_keys_take,
                                                                       .own_physics = args->own_physics,
                                                                       .own_picks = args->own_picks,
                                                                       .own_picture = args->own_picture,
                                                                       .own_sequence = args->own_sequence,
                                                                       .own_sheet_drag = args->own_sheet_drag,
                                                                       .own_slot = args->own_slot,
                                                                       .own_tree = args->own_tree,
                                                                       .own_viewport = args->own_viewport,
                                                                       .own_visible = args->own_visible,
                                                                       .parts = R2D_SKELETON_SLOT_COLOR_BIT,
                                                                       .dark_read = &args->color,
                                                                       .keys = 0,
                                                                       .drag = args->drag})
                      : skeleton_step_tint_put(&(SkeletonStepCfg){.state = args->state,
                                                                  .own_changes = args->own_changes,
                                                                  .own_constraint = args->own_constraint,
                                                                  .own_deform = args->own_deform,
                                                                  .own_drawn = args->own_drawn,
                                                                  .own_event = args->own_event,
                                                                  .own_ghosts = args->own_ghosts,
                                                                  .own_inherit = args->own_inherit,
                                                                  .own_key_picks = args->own_key_picks,
                                                                  .own_keys_take = args->own_keys_take,
                                                                  .own_physics = args->own_physics,
                                                                  .own_picks = args->own_picks,
                                                                  .own_picture = args->own_picture,
                                                                  .own_sequence = args->own_sequence,
                                                                  .own_shape = args->own_shape,
                                                                  .own_sheet_drag = args->own_sheet_drag,
                                                                  .own_slot = args->own_slot,
                                                                  .own_tint_words = args->own_tint_words,
                                                                  .own_tree = args->own_tree,
                                                                  .own_viewport = args->own_viewport,
                                                                  .own_visible = args->own_visible,
                                                                  .own_wires = args->own_wires,
                                                                  .parts = light,
                                                                  .color = args->color,
                                                                  .drag = args->drag});
}

int skeleton_step_slot_keyed_called(const SkeletonStepCfg *args)
{
    R2dSkeletonSlotShown shown;
    skeleton_act_slot_shown(&(SkeletonActCfg){.state = args->state,
                                              .own_physics = args->own_physics,
                                              .own_slot = args->own_slot,
                                              .shown_out_slot_shown = &shown});
    if (!shown.offered || (args->args->at >= R2D_SKELETON_SLOT_PARTS))
    {
        return 0;
    }
    const unsigned int parts =
        shown.separate ? (1u << args->args->at) : (R2D_SKELETON_SLOT_COLOR_BIT | R2D_SKELETON_SLOT_ALPHA_BIT);
    return skeleton_step_slots_changed(&(SkeletonStepCfg){.state = args->state,
                                                          .own_changes = args->own_changes,
                                                          .own_constraint = args->own_constraint,
                                                          .own_deform = args->own_deform,
                                                          .own_drawn = args->own_drawn,
                                                          .own_event = args->own_event,
                                                          .own_inherit = args->own_inherit,
                                                          .own_key_picks = args->own_key_picks,
                                                          .own_keys_take = args->own_keys_take,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_picture = args->own_picture,
                                                          .own_sequence = args->own_sequence,
                                                          .own_sheet_drag = args->own_sheet_drag,
                                                          .own_slot = args->own_slot,
                                                          .own_tree = args->own_tree,
                                                          .own_viewport = args->own_viewport,
                                                          .own_visible = args->own_visible,
                                                          .parts = parts,
                                                          .dark_read = NULL,
                                                          .keys = 1,
                                                          .drag = VIEW_DRAG_NONE});
}

unsigned int skeleton_step_tint_picked(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    const unsigned int lead =
        EMBED_CALL(r2d_skeleton_tree_find.slotted, R2dSkeletonTreeFindCfg, .nodes_read = nodes,
                   .count = (nodes != NULL) ? count : 0u, .places_read = args->state->slot->owners,
                   .slots = args->state->slot->count, .bits_out = args->picks_out, .words = R2D_SKELETON_SLOT_WORDS);
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    return lead;
}

R2dSkeletonTintShown skeleton_step_tint_shown(const SkeletonStepCfg *args)
{
    R2dSkeletonTintShown shown = {.small = args->own_tint->small, .channel = args->own_tint->channel};
    if (!args->state->panes->pane[R2D_SKELETON_PANE_SLOT_COLOR].open)
    {
        return shown;
    }
    skeleton_call_slot_followed(
        &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics, .own_slot = args->own_slot});
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS];
    const unsigned int lead = skeleton_step_tint_picked(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .picks_out = picks});
    if (lead == REDDO2D_NONE)
    {
        return shown;
    }
    shown.offered = 1;
    shown.color = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = args->own_slot->now[lead],
                             .count = R2D_SKELETON_SLOT_LIGHTS);
    R2dSkeletonColorPick *const pick = &args->own_tint->picker.pick;
    *pick = EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = *pick, .color = shown.color >> 8u);
    pick->alpha = shown.color & 0xffu;
    const R2dSkeletonColorMark mark =
        EMBED_CALL(r2d_skeleton_color.marked, R2dSkeletonColorCfg, .pick = *pick, .field = args->own_tint->channel,
                   .channels = args->own_slot->now[lead]);
    shown.mark[0] = mark.across;
    shown.mark[1] = mark.down;
    shown.bar = mark.bar;
    for (unsigned int field = 0u; field < R2D_SKELETON_TINT_FIELDS; field += 1u)
    {
        EMBED_CALL(r2d_skeleton_color.texted, R2dSkeletonColorCfg, .pick = *pick, .color = shown.color, .field = field,
                   .text_out = args->own_tint->texts[field]);
        shown.texts[field] = args->own_tint->texts[field];
    }
    return shown;
}

int skeleton_step_tint_put(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int sets = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    R2dSkeletonChangeKeys write = {.run = {.drag = args->drag}, .count = args->own_slot->count, .key_word = "color"};
    if ((args->parts == 0u) || (!sets && !skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state})) ||
        (skeleton_step_tint_picked(&(SkeletonStepCfg){.state = args->state,
                                                      .own_picks = args->own_picks,
                                                      .own_tree = args->own_tree,
                                                      .picks_out = write.picks}) == REDDO2D_NONE))
    {
        return 0;
    }
    const int keys = args->state->tools->auto_key != 0;
    for (unsigned int slot = 0u; slot < args->own_slot->count; slot += 1u)
    {
        if (!skeleton_read_slot_among(&(SkeletonReadCfg){.state = args->state, .picks = write.picks, .slot = slot}))
        {
            continue;
        }
        const unsigned int now = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                            .channels = args->own_slot->now[slot], .count = R2D_SKELETON_SLOT_LIGHTS);
        const unsigned int own = EMBED_CALL(r2d_skeleton_slot_color.mixed, R2dSkeletonSlotColorCfg,
                                            .color = args->color, .other = now, .parts = args->parts);
        if (!sets)
        {
            skeleton_work_slot_change_put(&(SkeletonWorkCfg){
                .state = args->state,
                .own_slot = args->own_slot,
                .slot = slot,
                .parts = args->parts,
                .color = own,
                .dark_u32 = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                       .channels = &args->own_slot->now[slot][R2D_SKELETON_SLOT_LIGHTS],
                                       .count = R2D_SKELETON_SLOT_CHANNELS - R2D_SKELETON_SLOT_LIGHTS),
                .keys = keys});
            continue;
        }
        EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = own, .count = COLOR_DIGITS_ALPHA,
                   .text_out = args->own_tint_words[slot]);
        // white with a whole alpha is the default, and has no key
        write.words[slot] = (own != 0xffffffffu) ? args->own_tint_words[slot] : NULL;
    }
    return sets ? skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                              .own_ghosts = args->own_ghosts,
                                                              .own_physics = args->own_physics,
                                                              .own_shape = args->own_shape,
                                                              .own_wires = args->own_wires,
                                                              .key = editor->key,
                                                              .run = &write.run,
                                                              .use = r2d_skeleton_change.slotted,
                                                              .context = &write})
                : skeleton_step_slot_changes_shown(&(SkeletonStepCfg){.state = args->state,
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
                                                                      .keys = keys,
                                                                      .drag = args->drag});
}

int skeleton_step_tint_picker_put(const SkeletonStepCfg *args)
{
    const unsigned int color =
        EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = args->state->tint->picker.pick);
    const unsigned int parts =
        EMBED_CALL(r2d_skeleton_slot_color.parts, R2dSkeletonSlotColorCfg, .color = color, .other = args->before);
    return skeleton_step_tint_put(&(SkeletonStepCfg){.state = args->state,
                                                     .own_changes = args->own_changes,
                                                     .own_constraint = args->own_constraint,
                                                     .own_deform = args->own_deform,
                                                     .own_drawn = args->own_drawn,
                                                     .own_event = args->own_event,
                                                     .own_ghosts = args->own_ghosts,
                                                     .own_inherit = args->own_inherit,
                                                     .own_key_picks = args->own_key_picks,
                                                     .own_keys_take = args->own_keys_take,
                                                     .own_physics = args->own_physics,
                                                     .own_picks = args->own_picks,
                                                     .own_picture = args->own_picture,
                                                     .own_sequence = args->own_sequence,
                                                     .own_shape = args->own_shape,
                                                     .own_sheet_drag = args->own_sheet_drag,
                                                     .own_slot = args->own_slot,
                                                     .own_tint_words = args->own_tint_words,
                                                     .own_tree = args->own_tree,
                                                     .own_viewport = args->own_viewport,
                                                     .own_visible = args->own_visible,
                                                     .own_wires = args->own_wires,
                                                     .parts = parts,
                                                     .color = color,
                                                     .drag = args->drag});
}

int skeleton_step_tint_dragged_called(const SkeletonStepCfg *args)
{
    BoneColor *const picker = &args->own_tint->picker;
    if (!skeleton_step_tint_shown(&(SkeletonStepCfg){.state = args->state,
                                                     .own_physics = args->own_physics,
                                                     .own_picks = args->own_picks,
                                                     .own_slot = args->own_slot,
                                                     .own_tint = args->own_tint,
                                                     .own_tree = args->own_tree})
             .offered ||
        (picker->held == REDDO2D_NONE))
    {
        return 0;
    }
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = picker->pick);
    const float across = arith_clamp_f32(args->args->x, 0.0f, 1.0f);
    const float down = arith_clamp_f32(args->args->y, 0.0f, 1.0f);
    const float up = 1.0f - down;
    if (picker->held == R2D_SKELETON_TINT_HELD_ALPHA)
    {
        args->own_tint->picker.pick =
            EMBED_CALL(r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick,
                       .field = R2D_SKELETON_TINT_ALPHA, .number = up);
    }
    else if (picker->held == R2D_SKELETON_TINT_HELD_BAR)
    {
        // the bar of the hue goes down from red, and each other bar goes up from 0
        args->own_tint->picker.pick = EMBED_CALL(
            r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick,
            .field = args->own_tint->channel, .number = (args->own_tint->channel == R2D_SKELETON_TINT_HUE) ? down : up);
    }
    else
    {
        picker->pick = EMBED_CALL(r2d_skeleton_color.dragged, R2dSkeletonColorCfg, .pick = picker->pick,
                                  .field = args->own_tint->channel, .x = across, .y = down);
    }
    const int changed =
        skeleton_step_tint_picker_put(&(SkeletonStepCfg){.state = args->state,
                                                         .own_changes = args->own_changes,
                                                         .own_constraint = args->own_constraint,
                                                         .own_deform = args->own_deform,
                                                         .own_drawn = args->own_drawn,
                                                         .own_event = args->own_event,
                                                         .own_ghosts = args->own_ghosts,
                                                         .own_inherit = args->own_inherit,
                                                         .own_key_picks = args->own_key_picks,
                                                         .own_keys_take = args->own_keys_take,
                                                         .own_physics = args->own_physics,
                                                         .own_picks = args->own_picks,
                                                         .own_picture = args->own_picture,
                                                         .own_sequence = args->own_sequence,
                                                         .own_shape = args->own_shape,
                                                         .own_sheet_drag = args->own_sheet_drag,
                                                         .own_slot = args->own_slot,
                                                         .own_tint_words = args->own_tint_words,
                                                         .own_tree = args->own_tree,
                                                         .own_viewport = args->own_viewport,
                                                         .own_visible = args->own_visible,
                                                         .own_wires = args->own_wires,
                                                         .before = before,
                                                         .drag = picker->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    picker->written = picker->written || changed;
    return changed;
}

const char *skeleton_step_tint_text(const SkeletonStepCfg *args)
{
    return (skeleton_step_tint_shown(&(SkeletonStepCfg){.state = args->state,
                                                        .own_physics = args->own_physics,
                                                        .own_picks = args->own_picks,
                                                        .own_slot = args->own_slot,
                                                        .own_tint = args->own_tint,
                                                        .own_tree = args->own_tree})
                .offered &&
            (args->field < R2D_SKELETON_TINT_FIELDS))
               ? args->own_tint->texts[args->field]
               : NULL;
}

int skeleton_step_tint_typed(const SkeletonStepCfg *args)
{
    if (!skeleton_step_tint_shown(&(SkeletonStepCfg){.state = args->state,
                                                     .own_physics = args->own_physics,
                                                     .own_picks = args->own_picks,
                                                     .own_slot = args->own_slot,
                                                     .own_tint = args->own_tint,
                                                     .own_tree = args->own_tree})
             .offered ||
        (args->length == 0ULL))
    {
        return 0;
    }
    const unsigned int before =
        EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick);
    if (args->field != R2D_SKELETON_TINT_HEX)
    {
        // a field has a few digits, and its number fits a float
        const float asked = (float)cellul.to_ulong(&(TransfiguroCfg){.src = args->text});
        args->own_tint->picker.pick = EMBED_CALL(
            r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick, .field = args->field,
            .number = arith_min_f32(
                asked / EMBED_CALL(r2d_skeleton_color.most, R2dSkeletonColorCfg, .field = args->field), 1.0f));
        return skeleton_step_tint_picker_put(&(SkeletonStepCfg){.state = args->state,
                                                                .own_changes = args->own_changes,
                                                                .own_constraint = args->own_constraint,
                                                                .own_deform = args->own_deform,
                                                                .own_drawn = args->own_drawn,
                                                                .own_event = args->own_event,
                                                                .own_ghosts = args->own_ghosts,
                                                                .own_inherit = args->own_inherit,
                                                                .own_key_picks = args->own_key_picks,
                                                                .own_keys_take = args->own_keys_take,
                                                                .own_physics = args->own_physics,
                                                                .own_picks = args->own_picks,
                                                                .own_picture = args->own_picture,
                                                                .own_sequence = args->own_sequence,
                                                                .own_shape = args->own_shape,
                                                                .own_sheet_drag = args->own_sheet_drag,
                                                                .own_slot = args->own_slot,
                                                                .own_tint_words = args->own_tint_words,
                                                                .own_tree = args->own_tree,
                                                                .own_viewport = args->own_viewport,
                                                                .own_visible = args->own_visible,
                                                                .own_wires = args->own_wires,
                                                                .before = before,
                                                                .drag = VIEW_DRAG_NONE});
    }
    unsigned int color = 0u;
    if (EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = args->text, .length = args->length,
                   .pick = args->own_tint->picker.pick, .color_out = &color) == 0u)
    {
        return 0;
    }
    args->own_tint->picker.pick = EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg,
                                             .pick = args->own_tint->picker.pick, .color = color >> 8u);
    args->own_tint->picker.pick.alpha = color & 0xffu;
    return skeleton_step_tint_picker_put(&(SkeletonStepCfg){.state = args->state,
                                                            .own_changes = args->own_changes,
                                                            .own_constraint = args->own_constraint,
                                                            .own_deform = args->own_deform,
                                                            .own_drawn = args->own_drawn,
                                                            .own_event = args->own_event,
                                                            .own_ghosts = args->own_ghosts,
                                                            .own_inherit = args->own_inherit,
                                                            .own_key_picks = args->own_key_picks,
                                                            .own_keys_take = args->own_keys_take,
                                                            .own_physics = args->own_physics,
                                                            .own_picks = args->own_picks,
                                                            .own_picture = args->own_picture,
                                                            .own_sequence = args->own_sequence,
                                                            .own_shape = args->own_shape,
                                                            .own_sheet_drag = args->own_sheet_drag,
                                                            .own_slot = args->own_slot,
                                                            .own_tint_words = args->own_tint_words,
                                                            .own_tree = args->own_tree,
                                                            .own_viewport = args->own_viewport,
                                                            .own_visible = args->own_visible,
                                                            .own_wires = args->own_wires,
                                                            .before = before,
                                                            .drag = VIEW_DRAG_NONE});
}

int skeleton_step_tint_stepped(const SkeletonStepCfg *args)
{
    if (!skeleton_step_tint_shown(&(SkeletonStepCfg){.state = args->state,
                                                     .own_physics = args->own_physics,
                                                     .own_picks = args->own_picks,
                                                     .own_slot = args->own_slot,
                                                     .own_tint = args->own_tint,
                                                     .own_tree = args->own_tree})
             .offered ||
        (args->field >= R2D_SKELETON_TINT_HEX))
    {
        return 0;
    }
    const unsigned int before =
        EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick);
    // the digits of a field are its number on show
    const float now = (float)cellul.to_ulong(&(TransfiguroCfg){.src = args->own_tint->texts[args->field]});
    args->own_tint->picker.pick = EMBED_CALL(
        r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = args->own_tint->picker.pick, .field = args->field,
        .number = arith_clamp_f32((now + args->steps) /
                                      EMBED_CALL(r2d_skeleton_color.most, R2dSkeletonColorCfg, .field = args->field),
                                  0.0f, 1.0f));
    return skeleton_step_tint_picker_put(&(SkeletonStepCfg){.state = args->state,
                                                            .own_changes = args->own_changes,
                                                            .own_constraint = args->own_constraint,
                                                            .own_deform = args->own_deform,
                                                            .own_drawn = args->own_drawn,
                                                            .own_event = args->own_event,
                                                            .own_ghosts = args->own_ghosts,
                                                            .own_inherit = args->own_inherit,
                                                            .own_key_picks = args->own_key_picks,
                                                            .own_keys_take = args->own_keys_take,
                                                            .own_physics = args->own_physics,
                                                            .own_picks = args->own_picks,
                                                            .own_picture = args->own_picture,
                                                            .own_sequence = args->own_sequence,
                                                            .own_shape = args->own_shape,
                                                            .own_sheet_drag = args->own_sheet_drag,
                                                            .own_slot = args->own_slot,
                                                            .own_tint_words = args->own_tint_words,
                                                            .own_tree = args->own_tree,
                                                            .own_viewport = args->own_viewport,
                                                            .own_visible = args->own_visible,
                                                            .own_wires = args->own_wires,
                                                            .before = before,
                                                            .drag = VIEW_DRAG_NONE});
}

int skeleton_step_slot_tinted_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const char *const key = args->state->editor->key;
    R2dSkeletonSlotShown shown;
    skeleton_act_slot_shown(&(SkeletonActCfg){.state = args->state,
                                              .own_physics = args->own_physics,
                                              .own_slot = args->own_slot,
                                              .shown_out_slot_shown = &shown});
    if (!shown.offered || shown.locked)
    {
        return 0;
    }
    // each selected `slot` takes the state that the `slot` on show goes to, and the change keeps the place of each one
    unsigned long long picks[R2D_SKELETON_SLOT_WORDS] = {0ULL};
    (void)skeleton_step_tint_picked(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .picks_out = picks});
    const unsigned int tint = shown.tinted ? 0u : 1u;
    int turned = 0;
    for (unsigned int slot = 0u; slot < args->own_slot->count; slot += 1u)
    {
        if (!skeleton_read_slot_among(&(SkeletonReadCfg){.state = args->state, .picks = picks, .slot = slot}) ||
            (args->own_slot->tinted[slot] == tint))
        {
            continue;
        }
        R2dSkeletonChangeTint turn = {
            .run = {.drag = turned ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN}, .slot = slot, .tint = tint};
        turned = skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_physics = args->own_physics,
                                                             .own_shape = args->own_shape,
                                                             .own_wires = args->own_wires,
                                                             .key = key,
                                                             .run = &turn.run,
                                                             .use = r2d_skeleton_change.tint,
                                                             .context = &turn}) ||
                 turned;
    }
    return turned;
}

int skeleton_step_visible_written(const SkeletonStepCfg *args)
{
    return skeleton_step_run_stayed(&(SkeletonStepCfg){.state = args->state,
                                                       .own_ghosts = args->own_ghosts,
                                                       .own_physics = args->own_physics,
                                                       .own_shape = args->own_shape,
                                                       .own_wires = args->own_wires,
                                                       .key = args->key,
                                                       .run = &args->read_change_word->run,
                                                       .use = r2d_skeleton_change.word,
                                                       .context = args->read_change_word});
}

int skeleton_step_visible_turned_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->state->tree->rows) ||
        (args->state->tree->tree[args->args->at].clip == R2D_SKELETON_TREE_CLIP_NONE))
    {
        return 0;
    }
    const unsigned int place = args->state->tree->tree_places[args->args->at];
    const unsigned int slot = args->own_visible->slot_of[place];
    const unsigned int next =
        (skeleton_read_visible_shown(&(SkeletonReadCfg){.state = args->state, .slot = slot}) == place) ? REDDO2D_NONE
                                                                                                       : place;
    if (editor->mode == R2D_SKELETON_EDITOR_SETUP)
    {
        R2dSkeletonChangeWord read = {.slot = slot, .attachment = next};
        return skeleton_step_visible_written(&(SkeletonStepCfg){.state = args->state,
                                                                .own_ghosts = args->own_ghosts,
                                                                .own_physics = args->own_physics,
                                                                .own_shape = args->own_shape,
                                                                .own_wires = args->own_wires,
                                                                .key = args->args->key,
                                                                .read_change_word = &read});
    }
    if (args->state->play->span.frames == 0u)
    {
        return 0;
    }
    args->own_changes->change_at = ((args->own_changes->change_count != 0u) ||
                                    skeleton_read_visible_held(&(SkeletonReadCfg){.state = args->state}))
                                       ? args->own_changes->change_at
                                       : skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_visible->change[slot] = next;
    args->own_visible->changed[slot / 64u] |= 1ULL << (slot % 64u);
    if (args->state->tools->auto_key)
    {
        args->own_visible->keying[slot / 64u] |= 1ULL << (slot % 64u);
        return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                            .drag = VIEW_DRAG_NONE});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    return 0;
}

int skeleton_step_visible_keyed_called(const SkeletonStepCfg *args)
{
    const int slotted = (args->args->at < args->state->tree->rows) &&
                        ((args->state->tree->tree[args->args->at].kind == REDDO2D_TREE_SLOT) ||
                         (args->state->tree->tree[args->args->at].kind == REDDO2D_TREE_DRAWN)) &&
                        (args->state->tree->tree[args->args->at].key_state != R2D_SKELETON_EDITOR_KEY_OFF);
    const unsigned int slot = slotted ? args->state->tree->tree_places[args->args->at] : REDDO2D_NONE;
    if (slot >= args->own_visible->slots)
    {
        return 0;
    }
    const unsigned long long bit = 1ULL << (slot % 64u);
    args->own_visible->change[slot] =
        skeleton_read_visible_shown(&(SkeletonReadCfg){.state = args->state, .slot = slot});
    args->own_changes->change_at = ((args->own_changes->change_count != 0u) ||
                                    skeleton_read_visible_held(&(SkeletonReadCfg){.state = args->state}))
                                       ? args->own_changes->change_at
                                       : skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_visible->changed[slot / 64u] |= bit;
    args->own_visible->keying[slot / 64u] |= bit;
    return skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
                                                        .drag = VIEW_DRAG_NONE});
}
