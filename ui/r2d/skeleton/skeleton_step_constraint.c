// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_constraint.c: the changes of the constraints
#include "skeleton_step.h"

int skeleton_step_constraint_written(const SkeletonStepCfg *args)
{
    char word[R2D_CONSTRAINT_WORD_BYTES];
    const int held = EMBED_CALL(r2d_skeleton_constraint_rule.worded, R2dSkeletonConstraintRuleCfg, .rule = args->rule,
                                .value = args->value, .text_out = word);
    return skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                          .own_ghosts = args->own_ghosts,
                                                          .own_physics = args->own_physics,
                                                          .own_shape = args->own_shape,
                                                          .own_wires = args->own_wires,
                                                          .key = args->state->editor->key,
                                                          .line = args->state->constraint->read.line,
                                                          .key_word = args->rule->word,
                                                          .word = held ? word : NULL,
                                                          .drag = args->drag});
}

int skeleton_step_constraint_held_put(const SkeletonStepCfg *args)
{
    // a change of another frame went with that frame
    args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_constraint->changed[args->constraint] |= args->bits;
    args->own_constraint->serial += 1ULL;
    if (args->keys || (args->state->tools->auto_key != 0))
    {
        args->own_constraint->keying[args->constraint] |= args->bits;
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

int skeleton_step_constraint_changed(const SkeletonStepCfg *args)
{
    skeleton_work_constraint_amounts_held(
        &(SkeletonWorkCfg){.state = args->state, .own_constraint = args->own_constraint, .bits = args->bits});
    return skeleton_step_constraint_held_put(&(SkeletonStepCfg){.state = args->state,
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
                                                                .constraint = args->own_constraint->read.constraint,
                                                                .bits = args->bits,
                                                                .keys = args->keys,
                                                                .drag = VIEW_DRAG_NONE});
}

int skeleton_step_constraint_positioned(const SkeletonStepCfg *args)
{
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP)
    {
        char word[R2D_SKELETON_FIELD_BYTES];
        VerbaLinea out = mmgr_line_over(word, sizeof(word));
        statement_value_put(&out, args->value);
        (void)mmgr_line_finish(&out);
        return skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                              .own_ghosts = args->own_ghosts,
                                                              .own_physics = args->own_physics,
                                                              .own_shape = args->own_shape,
                                                              .own_wires = args->own_wires,
                                                              .key = args->state->editor->key,
                                                              .line = args->line,
                                                              .key_word = "position",
                                                              .word = word,
                                                              .drag = args->drag});
    }
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) ||
        (args->constraint >= REDDO2D_CONSTRAINTS))
    {
        return 0;
    }
    // a position is a few lengths of a path, far inside the range of a float
    args->own_constraint->change[args->constraint][REDDO2D_PATH_POSITION] = (float)args->value;
    return skeleton_step_constraint_held_put(&(SkeletonStepCfg){.state = args->state,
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
                                                                .constraint = args->constraint,
                                                                .bits = R2D_CONSTRAINT_BIT(REDDO2D_TIMELINE_POSITION),
                                                                .keys = 0,
                                                                .drag = args->drag});
}

int skeleton_step_constraint_put(const SkeletonStepCfg *args)
{
    const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[args->at];
    R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    if ((args->value == read->values[rule->value]) ||
        skeleton_read_constraint_locked(&(SkeletonReadCfg){.state = args->state, .rule = rule}))
    {
        return 0;
    }
    const int links = args->own_constraint->linked && ((rule->flags & R2D_CONSTRAINT_LINKED) != 0u);
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        for (unsigned int row = 0u; row < args->own_constraint->row_count; row += 1u)
        {
            const R2dSkeletonConstraintRule *const other = args->own_constraint->rows[row];
            const int takes = (row == args->at) || (links && ((other->flags & R2D_CONSTRAINT_LINKED) != 0u));
            read->values[other->value] = takes ? args->value : read->values[other->value];
        }
        return skeleton_step_constraint_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                   .bits = R2D_CONSTRAINT_BIT(rule->timeline),
                                                                   .keys = 0});
    }
    double values[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int puts =
        EMBED_CALL(r2d_skeleton_constraint_rule.linked, R2dSkeletonConstraintRuleCfg,
                   .rules_read = args->own_constraint->rows, .rules = args->own_constraint->row_count,
                   .read_from = read, .at = args->at, .links = links, .value = args->value, .values_out = values);
    int written = 0;
    // each write reads the rows again, and thus the walk takes the rows of now
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = args->own_constraint->row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = args->own_constraint->rows, .bytes = sizeof(rows));
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (((puts >> row) & 1u) != 0u)
        {
            written |= skeleton_step_constraint_written(
                &(SkeletonStepCfg){.state = args->state,
                                   .own_ghosts = args->own_ghosts,
                                   .own_physics = args->own_physics,
                                   .own_shape = args->own_shape,
                                   .own_wires = args->own_wires,
                                   .rule = rows[row],
                                   .value = values[row],
                                   .drag = written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        }
    }
    return written;
}

int skeleton_step_constraint_typed(const SkeletonStepCfg *args)
{
    if (skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        return (args->at == FILES_PATH) &&
               skeleton_step_files_path_put(
                   &(SkeletonStepCfg){.state = args->state,
                                      .key = args->state->editor->key,
                                      .kind = skeleton_read_files_kind(&(SkeletonReadCfg){.state = args->state}),
                                      .path = args->text});
    }
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        return skeleton_step_sequence_typed(&(SkeletonStepCfg){.state = args->state,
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
                                                               .at = args->at,
                                                               .text = args->text,
                                                               .length = args->length});
    }
    char act = '=';
    float operand = 0.0f;
    if ((skeleton_call_constraint_text(&(SkeletonCallCfg){.state = args->state,
                                                          .own_constraint = args->own_constraint,
                                                          .own_physics = args->own_physics,
                                                          .own_sequence = args->own_sequence,
                                                          .at = args->at}) == NULL) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[args->at];
    const double scale = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                    .read_from = &args->own_constraint->read);
    // a value of a constraint is far inside the range of a float
    const float held = (float)(args->own_constraint->read.values[rule->value] * scale);
    const double number = (double)EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                             .number = held, .operand = operand);
    return skeleton_step_constraint_put(&(SkeletonStepCfg){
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
        .at = args->at,
        .value = EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg, .rule = rule,
                            .read_from = &args->own_constraint->read, .value = number)});
}

int skeleton_step_constraint_stepped(const SkeletonStepCfg *args)
{
    if (skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        return skeleton_step_sequence_stepped(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .at = args->at,
                                                                 .steps = args->steps});
    }
    if (skeleton_call_constraint_text(&(SkeletonCallCfg){.state = args->state,
                                                         .own_constraint = args->own_constraint,
                                                         .own_physics = args->own_physics,
                                                         .own_sequence = args->own_sequence,
                                                         .at = args->at}) == NULL)
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[args->at];
    const double scale = EMBED_CALL(r2d_skeleton_constraint_rule.scale, R2dSkeletonConstraintRuleCfg, .rule = rule,
                                    .read_from = &args->own_constraint->read);
    const double number = (args->own_constraint->read.values[rule->value] * scale) + ((double)args->steps * rule->step);
    return skeleton_step_constraint_put(&(SkeletonStepCfg){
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
        .at = args->at,
        .value = EMBED_CALL(r2d_skeleton_constraint_rule.bounded, R2dSkeletonConstraintRuleCfg, .rule = rule,
                            .read_from = &args->own_constraint->read, .value = number)});
}

int skeleton_step_constraint_match(const SkeletonStepCfg *args)
{
    // each write reads the constraint again, and thus the walk takes the rows and the offsets of now
    const R2dSkeletonConstraintRead read = args->state->constraint->read;
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    const unsigned int count = args->state->constraint->row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = args->state->constraint->rows, .bytes = sizeof(rows));
    int written = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        double value = 0.0;
        if (EMBED_CALL(r2d_skeleton_constraint_rule.offset, R2dSkeletonConstraintRuleCfg, .rule = rows[row],
                       .read_from = &read, .values_out = &value))
        {
            written |= skeleton_step_constraint_written(
                &(SkeletonStepCfg){.state = args->state,
                                   .own_ghosts = args->own_ghosts,
                                   .own_physics = args->own_physics,
                                   .own_shape = args->own_shape,
                                   .own_wires = args->own_wires,
                                   .rule = rows[row],
                                   .value = value,
                                   .drag = written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        }
    }
    return written;
}

int skeleton_step_constraint_pressed_called(const SkeletonStepCfg *args)
{
    if (skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        if (args->args->at == FILES_LIMIT)
        {
            EMBED_CALL(r2d_skeleton_media.limited, R2dSkeletonMediaCfg,
                       .kind = skeleton_read_files_kind(&(SkeletonReadCfg){.state = args->state}));
            job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
        }
        return 0;
    }
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        return skeleton_step_sequence_pressed(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .at = args->args->at,
                                                                 .word_u32 = args->args->to});
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    if (args->args->at >= args->own_constraint->row_count)
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[args->args->at];
    if (rule->type == R2D_SKELETON_CONSTRAINT_LINK)
    {
        args->own_constraint->linked = !args->own_constraint->linked;
        return 0;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_SWITCH)
    {
        args->own_physics->checks ^= 1u << rule->value;
        skeleton_step_physics_rested(&(SkeletonStepCfg){.state = args->state,
                                                        .own_physics = args->own_physics,
                                                        .own_preview = args->own_preview,
                                                        .constraint = REDDO2D_NONE});
        return 0;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_KEY)
    {
        if (rule->value == R2D_CONSTRAINT_RESET_ALL)
        {
            skeleton_step_physics_rested(&(SkeletonStepCfg){.state = args->state,
                                                            .own_physics = args->own_physics,
                                                            .own_preview = args->own_preview,
                                                            .constraint = REDDO2D_NONE});
            return 0;
        }
        // Reset takes each selected constraint
        const unsigned long long picks = skeleton_read_constraint_picks(&(SkeletonReadCfg){.state = args->state});
        for (unsigned int at = 0u; at < args->own_physics->constraints; at += 1u)
        {
            if (((picks >> (at % 64u)) & 1ULL) != 0ULL)
            {
                skeleton_step_physics_rested(&(SkeletonStepCfg){.state = args->state,
                                                                .own_physics = args->own_physics,
                                                                .own_preview = args->own_preview,
                                                                .constraint = at});
            }
        }
        return 0;
    }
    if (skeleton_read_constraint_locked(&(SkeletonReadCfg){.state = args->state, .rule = rule}))
    {
        return 0;
    }
    if (rule->type == R2D_SKELETON_CONSTRAINT_ACT)
    {
        return skeleton_step_constraint_match(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_ghosts = args->own_ghosts,
                                                                 .own_physics = args->own_physics,
                                                                 .own_shape = args->own_shape,
                                                                 .own_wires = args->own_wires});
    }
    if ((rule->type == R2D_SKELETON_CONSTRAINT_WORDS) && (args->args->to < R2D_SKELETON_CONSTRAINT_CHOICES) &&
        (EMBED_CALL(r2d_skeleton_constraint_rule.words, R2dSkeletonConstraintRuleCfg, .rule = rule,
                    .text = 1)[args->args->to] != NULL))
    {
        // a place of a word is a small whole number
        return skeleton_step_constraint_put(&(SkeletonStepCfg){.state = args->state,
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
                                                               .at = args->args->at,
                                                               .value = (double)args->args->to});
    }
    return (rule->type == R2D_SKELETON_CONSTRAINT_CHECK) &&
           skeleton_step_constraint_put(
               &(SkeletonStepCfg){.state = args->state,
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
                                  .at = args->args->at,
                                  .value = (args->own_constraint->read.values[rule->value] != 0.0) ? 0.0 : 1.0});
}

unsigned long long skeleton_step_constraint_named_called(const SkeletonStepCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    const R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    if ((args->args->at >= args->own_constraint->row_count) ||
        (args->own_constraint->rows[args->args->at]->type != R2D_SKELETON_CONSTRAINT_NAME))
    {
        return 0ULL;
    }
    const unsigned int name = args->own_constraint->rows[args->args->at]->value;
    if (name == R2D_CONSTRAINT_TARGET)
    {
        return read->target_line;
    }
    if (name == R2D_CONSTRAINT_CHILD)
    {
        return (read->links == 2u) ? read->bone_lines[1] : 0ULL;
    }
    // each bone of the constraint becomes the selection, and the cursor goes to the first of them
    const unsigned int bones = (read->kind == REDDO2D_CONSTRAINT_IK) ? 1u : read->links;
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    for (unsigned int at = 0u; (at < bones) && (at < REDDO2D_BONES); at += 1u)
    {
        (void)skeleton_act_bones_picked_called(&(SkeletonActCfg){
            .state = args->state,
            .own_picks = args->own_picks,
            .args = &(R2dSkeletonEditorCfg){.line = read->bone_lines[bones - 1u - at], .adds = at != 0u}});
    }
    return (bones != 0u) ? read->bone_lines[0] : 0ULL;
}

int skeleton_step_constraint_keyed_called(const SkeletonStepCfg *args)
{
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        return skeleton_step_sequence_key(&(SkeletonStepCfg){.state = args->state,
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
                                                             .at = args->args->at});
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    if ((args->args->at >= args->own_constraint->row_count) ||
        (skeleton_read_constraint_state(&(SkeletonReadCfg){
             .state = args->state, .rule = args->own_constraint->rows[args->args->at]}) == R2D_SKELETON_EDITOR_KEY_OFF))
    {
        return 0;
    }
    const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[args->args->at];
    if ((rule->timeline == REDDO2D_TIMELINE_RESET) && (rule->value == R2D_CONSTRAINT_RESET_ALL))
    {
        // a reset has no value, and one put of keys takes the key of each constraint
        const unsigned long long physics = args->own_constraint->read.physics;
        for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
        {
            const unsigned int bit =
                (((physics >> (at % 64u)) & 1ULL) != 0ULL) ? R2D_CONSTRAINT_BIT(rule->timeline) : 0u;
            args->own_constraint->changed[at] |= bit;
            args->own_constraint->keying[at] |= bit;
        }
        args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
        args->own_constraint->serial += 1ULL;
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
    return skeleton_step_constraint_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                               .bits = R2D_CONSTRAINT_BIT(rule->timeline),
                                                               .keys = 1});
}

int skeleton_step_constraint_pasted_setup(const SkeletonStepCfg *args)
{
    int now_written = args->written;
    // each write reads the rows again, and thus the walk takes the rows and the values of now
    const R2dSkeletonConstraintRule *rows[R2D_SKELETON_CONSTRAINT_ROWS];
    double values[REDDO2D_CONSTRAINT_VALUES];
    const unsigned int count = args->state->constraint->row_count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rows, .src = args->state->constraint->rows, .bytes = sizeof(rows));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = args->state->constraint->read.values,
               .bytes = sizeof(values));
    int led = 0;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = rows[row];
        if (!EMBED_CALL(r2d_skeleton_constraint_rule.valued, R2dSkeletonConstraintRuleCfg, .rule = rule))
        {
            continue;
        }
        const double value = args->state->copied->values[rule->value];
        const int differs = value != values[rule->value];
        // a value that the statement leaves out can follow the value before it
        if (differs || led)
        {
            now_written |= skeleton_step_constraint_written(
                &(SkeletonStepCfg){.state = args->state,
                                   .own_ghosts = args->own_ghosts,
                                   .own_physics = args->own_physics,
                                   .own_shape = args->own_shape,
                                   .own_wires = args->own_wires,
                                   .rule = rule,
                                   .value = value,
                                   .drag = now_written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        }
        led = differs && ((rule->flags & R2D_CONSTRAINT_LEADS) != 0u);
        const unsigned int own = rule->value - REDDO2D_PHYSICS_INERTIA;
        const int global = (rule->flags & R2D_CONSTRAINT_GLOBAL) != 0u;
        const double on = global ? args->state->copied->values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] : 0.0;
        if (global && (on != values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own]))
        {
            now_written |= skeleton_step_line_word_put(
                &(SkeletonStepCfg){.state = args->state,
                                   .own_ghosts = args->own_ghosts,
                                   .own_physics = args->own_physics,
                                   .own_shape = args->own_shape,
                                   .own_wires = args->own_wires,
                                   .key = args->state->editor->key,
                                   .line = args->state->constraint->read.line,
                                   .key_word = EMBED_CALL(r2d_skeleton_constraint_rule.global_word,
                                                          R2dSkeletonConstraintRuleCfg, .at = own),
                                   .word = (on != 0.0) ? "true" : NULL,
                                   .drag = now_written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        }
    }
    return now_written;
}

unsigned int skeleton_step_constraint_pasted_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    if (!args->state->copied->held)
    {
        return R2D_SKELETON_PASTE_NONE;
    }
    const SkeletonEditor *const editor = args->state->editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const unsigned int picked = args->own_picked->constraint_picked;
    const unsigned long long picks = skeleton_read_constraint_picks(&(SkeletonReadCfg){.state = args->state});
    unsigned int takes = 0u;
    int written = 0;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        if (((picks >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        // the read follows the picked constraint, and each selected one has its turn there
        args->own_picked->constraint_picked = at;
        skeleton_call_constraint_followed(&(SkeletonCallCfg){
            .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
        if (args->own_constraint->read.found && (args->own_constraint->read.kind == args->state->copied->kind))
        {
            written = setup ? skeleton_step_constraint_pasted_setup(&(SkeletonStepCfg){.state = args->state,
                                                                                       .own_ghosts = args->own_ghosts,
                                                                                       .own_physics = args->own_physics,
                                                                                       .own_shape = args->own_shape,
                                                                                       .own_wires = args->own_wires,
                                                                                       .written = written})
                            : (skeleton_work_constraint_pasted_change(
                                   &(SkeletonWorkCfg){.state = args->state, .own_constraint = args->own_constraint}) ||
                               written);
            takes += 1u;
        }
    }
    args->own_picked->constraint_picked = picked;
    skeleton_call_toasted(&(SkeletonCallCfg){
        .state = args->state,
        .own_toast = args->own_toast,
        .toast = &(R2dSkeletonToast){.action = "Paste", .things = {"Constraints", NULL}, .counts = {takes, 0u}}});
    if (!setup && written)
    {
        // each change then takes its key in one step of undo
        args->own_changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
        args->own_constraint->serial += 1ULL;
        written = (args->state->tools->auto_key != 0) &&
                  skeleton_step_visible_key(&(SkeletonStepCfg){.state = args->state,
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
        job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    }
    return written ? R2D_SKELETON_PASTE_WRITTEN : R2D_SKELETON_PASTE_TAKEN;
}

int skeleton_step_constraint_globaled_called(const SkeletonStepCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    if ((args->args->at >= args->own_constraint->row_count) ||
        (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP) ||
        ((args->own_constraint->rows[args->args->at]->flags & R2D_CONSTRAINT_GLOBAL) == 0u))
    {
        return 0;
    }
    const unsigned int own = args->own_constraint->rows[args->args->at]->value - REDDO2D_PHYSICS_INERTIA;
    const int on = args->own_constraint->read.values[REDDO2D_PHYSICS_INERTIA_GLOBAL + own] != 0.0;
    return skeleton_step_line_word_put(&(SkeletonStepCfg){
        .state = args->state,
        .own_ghosts = args->own_ghosts,
        .own_physics = args->own_physics,
        .own_shape = args->own_shape,
        .own_wires = args->own_wires,
        .key = args->state->editor->key,
        .line = args->own_constraint->read.line,
        .key_word = EMBED_CALL(r2d_skeleton_constraint_rule.global_word, R2dSkeletonConstraintRuleCfg, .at = own),
        .word = on ? NULL : "true",
        .drag = VIEW_DRAG_NONE});
}

int skeleton_step_constraint_ordered_called(const SkeletonStepCfg *args)
{
    const int folder = (args->args->at < args->own_tree->rows) &&
                       (args->own_tree->tree[args->args->at].records == REDDO2D_TREE_CONSTRAINT) &&
                       (args->own_tree->tree[args->args->at].kind == REDDO2D_TREE_FOLDER);
    if (!folder && ((args->args->at >= args->own_tree->rows) ||
                    (args->own_tree->tree[args->args->at].kind != REDDO2D_TREE_CONSTRAINT)))
    {
        return 0;
    }
    // the nodes of the drag: the constraint, or each constraint of the folder
    unsigned int nodes[REDDO2D_CONSTRAINTS];
    unsigned int count = 0u;
    for (unsigned int row = args->args->at;
         (row < args->own_tree->rows) && (count < REDDO2D_CONSTRAINTS) &&
         ((row == args->args->at) || (args->own_tree->tree[row].depth > args->own_tree->tree[args->args->at].depth));
         row += 1u)
    {
        nodes[count] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
        count += (args->own_tree->tree[row].kind == REDDO2D_TREE_CONSTRAINT) ? 1u : 0u;
    }
    // the constraint after the gap is the first one from its row on, past the rows of folders
    unsigned int gap = args->args->to;
    while ((gap < args->own_tree->rows) && (args->own_tree->tree[gap].kind == REDDO2D_TREE_FOLDER))
    {
        gap += 1u;
    }
    const int inside = (gap < args->own_tree->rows) && (args->own_tree->tree[gap].kind == REDDO2D_TREE_CONSTRAINT);
    const unsigned int before = inside ? args->own_tree->tree_places[gap] : REDDO2D_NONE;
    unsigned int own = 0u;
    while ((own < count) && (REDDO2D_SKELETON_INDEX(nodes[own]) != before))
    {
        own += 1u;
    }
    // a gap between two constraints of the drag is no place for it
    if ((own != 0u) && (own < count))
    {
        return 0;
    }
    // the folders come from the rows before the move
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_gap_read(&(SkeletonReadCfg){.state = args->state, .args = args->args, .path_out = path});
    char from[REDDO2D_CHAIN_BYTES] = "";
    if (folder)
    {
        skeleton_read_folder_path(&(SkeletonReadCfg){.state = args->state, .row = args->args->at, .path_out = from});
    }
    // the order changes no place in the file. Each constraint goes over the one after the gap, and thus they keep
    // their order
    int moved = 0;
    for (unsigned int at = 0u; (own != 0u) && (at < count); at += 1u)
    {
        R2dSkeletonChangeOrder ordered = {.run = {.drag = moved ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN},
                                          .moved = REDDO2D_SKELETON_INDEX(nodes[at]),
                                          .before = before};
        moved = skeleton_step_ordered_put(
                    &(SkeletonStepCfg){.state = args->state, .key = args->args->key, .ordered = &ordered}) ||
                moved;
    }
    return skeleton_step_folder_dragged(&(SkeletonStepCfg){.state = args->state,
                                                           .own_constraint_picks = args->own_constraint_picks,
                                                           .own_picked = args->own_picked,
                                                           .own_picks = args->own_picks,
                                                           .own_play = args->own_play,
                                                           .own_shape = args->own_shape,
                                                           .own_tree = args->own_tree,
                                                           .key = args->args->key,
                                                           .nodes = nodes,
                                                           .count = count,
                                                           .from = from,
                                                           .to_read = path,
                                                           .moved = moved}) ||
           moved;
}

int skeleton_step_constraint_settled_called(const SkeletonStepCfg *args)
{
    const int folder = skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state});
    char path[REDDO2D_CHAIN_BYTES] = "";
    if (folder)
    {
        skeleton_read_folder_path(
            &(SkeletonReadCfg){.state = args->state, .row = args->own_picked->folder_row, .path_out = path});
    }
    R2dSkeletonChangeOrder ordered = {.moved = REDDO2D_NONE, .before = REDDO2D_NONE, .folder = folder ? path : NULL};
    const int changed = skeleton_step_ordered_put(
        &(SkeletonStepCfg){.state = args->state, .key = args->args->key, .ordered = &ordered});
    if (folder && changed)
    {
        skeleton_step_folder_path_picked(&(SkeletonStepCfg){.state = args->state,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .records = REDDO2D_TREE_CONSTRAINT,
                                                            .path = path});
    }
    return changed;
}
