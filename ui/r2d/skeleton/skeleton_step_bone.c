// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_step.h"

unsigned long long skeleton_step_bone_created_called(const SkeletonStepCfg *args)
{
    if (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0ULL;
    }
    args->own_bone->cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    args->own_bone->slotted = 0;
    SkeletonBoneRead read = {.args = args->args, .bone = REDDO2D_NONE};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context =
            &(SkeletonTextUse){
                skeleton_call_bone_pressed_used,
                &(SkeletonCallCfg){.state = args->state, .own_bone = args->own_bone, .own_physics = args->own_physics},
                &read},
        .run = &read.run});
    if ((args->args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u)
    {
        if (read.bone == REDDO2D_NONE)
        {
            return 0ULL;
        }
        skeleton_work_bone_begun(&(SkeletonWorkCfg){
            .state = args->state, .own_bone = args->own_bone, .args = args->args, .held = BONE_RECREATED});
        args->own_bone->line = args->own_bone->cursor;
        args->own_bone->moved = 1;
        // the press alone puts the bone there with no length
        (void)skeleton_step_bone_dragged(&(SkeletonStepCfg){.state = args->state,
                                                            .own_bone = args->own_bone,
                                                            .own_bone_set = args->own_bone_set,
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
                                                            .args = args->args});
        return args->own_bone->cursor;
    }
    read.run.drag = VIEW_DRAG_BEGUN;
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line == 0u)
    {
        return 0ULL;
    }
    skeleton_work_bone_begun(&(SkeletonWorkCfg){.state = args->state,
                                                .own_bone = args->own_bone,
                                                .args = args->args,
                                                .held = args->own_bone->slotted ? BONE_RECREATED : BONE_CREATED});
    args->own_bone->written = 1;
    args->own_bone->line = line;
    const int keeps = ((args->args->keep & R2D_SKELETON_CREATE_KEEPS) != 0u) && (read.bone != REDDO2D_NONE);
    args->own_bone->cursor = keeps ? args->own_bone->cursor : line;
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = args->own_bone->cursor});
    if (args->own_bone->slotted)
    {
        // the press alone puts the bone there with no length, and its attachments stay in their place
        args->own_bone->moved = 1;
        (void)skeleton_step_bone_dragged(&(SkeletonStepCfg){.state = args->state,
                                                            .own_bone = args->own_bone,
                                                            .own_bone_set = args->own_bone_set,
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
                                                            .args = args->args});
    }
    return args->own_bone->cursor;
}

int skeleton_step_bone_dragged(const SkeletonStepCfg *args)
{
    args->own_bone->pointer.x = args->args->x;
    args->own_bone->pointer.y = args->args->y;
    // a move that stays at the press writes nothing until the drag writes once
    args->own_bone->moved = args->own_bone->moved || (args->args->x != args->own_bone->from[0]) ||
                            (args->args->y != args->own_bone->from[1]);
    if (!args->own_bone->moved)
    {
        return 0;
    }
    SkeletonBoneRead read = {.args = args->args, .bone = REDDO2D_NONE};
    const unsigned int drag = args->own_bone->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    int taken = 0;
    if (args->own_bone->held == BONE_STRETCHED)
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = args->args->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_bone_stretched_used,
                                                             &(SkeletonCallCfg){.state = args->state,
                                                                                .own_bone = args->own_bone,
                                                                                .own_physics = args->own_physics},
                                                             &read},
                               .run = &read.run});
        read.run.drag = drag;
        taken = skeleton_read_run_put(
                    &(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run}) != 0u;
    }
    else
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = args->args->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_bone_drawn_used,
                                                             &(SkeletonCallCfg){.state = args->state,
                                                                                .own_bone = args->own_bone,
                                                                                .own_physics = args->own_physics},
                                                             &read},
                               .run = &read.run});
        if (read.changed == 0u)
        {
            return 0;
        }
        const int again = args->own_bone->held == BONE_RECREATED;
        if (again)
        {
            skeleton_work_compensate_forced(
                &(SkeletonWorkCfg){.state = args->state, .own_compensate = args->own_compensate});
            args->own_bone_set->count = 0u;
            args->own_bone_set->items = 0u;
            args->own_bone_set->rode = args->own_bone->slotted ? args->own_bone->rode : NULL;
            // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
            args->own_bone_set->line = (unsigned int)args->own_bone->line;
            const Reddo2dPoseValues *const local = &args->own_bone->local[read.bone];
            // each move writes the text of the press again, and a value that is as it was there needs no write
            const unsigned int kept =
                ((read.values.rotation == local->rotation) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) : 0u) |
                ((read.values.length == local->length) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u);
            skeleton_work_bones_put(&(SkeletonWorkCfg){.state = args->state,
                                                       .set_out = args->own_bone_set,
                                                       .bone = read.bone,
                                                       .from_read = local,
                                                       .values = &read.values,
                                                       .changed_u32 = read.changed & ~kept});
        }
        if (!again ||
            !skeleton_step_editor_compensate_moved(&(SkeletonStepCfg){.state = args->state,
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
                                                                      .set = args->own_bone_set,
                                                                      .drag = drag,
                                                                      .changes = &taken}))
        {
            taken = skeleton_work_line_written(&(SkeletonWorkCfg){.state = args->state,
                                                                  .key = args->args->key,
                                                                  .line_u64 = args->own_bone->line - 1ULL,
                                                                  .values = &read.values,
                                                                  .changed_u32 = read.changed,
                                                                  .drag = drag});
        }
    }
    args->own_bone->written = args->own_bone->written || taken;
    if (taken)
    {
        skeleton_work_cursor_placed(
            &(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = args->own_bone->cursor});
    }
    return taken;
}

int skeleton_step_color_put(const SkeletonStepCfg *args)
{
    if (skeleton_read_color_ghosting(&(SkeletonReadCfg){.state = args->state}))
    {
        // the text has no part in `Ghosting`
        skeleton_work_ghosts_colored(
            &(SkeletonWorkCfg){.state = args->state,
                               .own_ghosts = args->own_ghosts,
                               .at = args->state->color->pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR,
                               .color = (args->color << 8u) | args->alpha});
        return 0;
    }
    if (args->state->color->pane != R2D_SKELETON_BONE_PANE_COLOR)
    {
        const int dark = args->state->color->pane == R2D_SKELETON_BONE_PANE_DARK;
        return skeleton_step_slot_colored(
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
                               .color = dark ? args->color : ((args->color << 8u) | args->alpha),
                               .dark = dark,
                               .drag = args->drag});
    }
    char digits[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = (args->color << 8u) | 0xffu,
               .count = COLOR_DIGITS_ALPHA, .text_out = digits);
    // the gray of Spine is the default, and has no key
    return skeleton_step_bone_key_put(&(SkeletonStepCfg){.state = args->state,
                                                         .own_picks = args->own_picks,
                                                         .key_word = "color",
                                                         .word = (args->color == 0x989898u) ? NULL : digits,
                                                         .drag = args->drag});
}

int skeleton_step_bone_color_typed(const SkeletonStepCfg *args)
{
    unsigned int color = 0u;
    const unsigned int digits =
        skeleton_read_color_picking(&(SkeletonReadCfg){.state = args->state})
            ? EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = args->text, .length = args->length,
                         .pick = args->state->color->pick, .color_out = &color)
            : 0u;
    // a picker with no alpha takes six digits
    if ((digits == 0u) || (digits > skeleton_read_bone_color_digits(&(SkeletonReadCfg){.state = args->state})))
    {
        return 0;
    }
    return skeleton_step_color_put(&(SkeletonStepCfg){.state = args->state,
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
                                                      .color = color >> 8u,
                                                      .alpha = color & 0xffu,
                                                      .drag = VIEW_DRAG_NONE});
}

int skeleton_step_bone_color_dragged_called(const SkeletonStepCfg *args)
{
    const float across = arith_max_f32(arith_min_f32(args->args->x, 1.0f), 0.0f);
    const float down = arith_max_f32(arith_min_f32(args->args->y, 1.0f), 0.0f);
    const unsigned int before = EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = args->own_color->pick);
    const unsigned int alpha = args->own_color->pick.alpha;
    if (args->own_color->held == R2D_SKELETON_BONE_COLOR_ALPHA)
    {
        // a share from 0 to 1 gives a byte. The top of the bar is a whole alpha
        args->own_color->pick.alpha = (unsigned int)arith_round_f32((1.0f - down) * 255.0f);
    }
    else if (args->own_color->held == R2D_SKELETON_BONE_COLOR_HUE)
    {
        args->own_color->pick.hue = down;
    }
    else
    {
        args->own_color->pick.saturation = across;
        args->own_color->pick.value = 1.0f - down;
    }
    const unsigned int color = EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = args->own_color->pick);
    if ((color == before) && (args->own_color->pick.alpha == alpha))
    {
        return 0;
    }
    const int changed = skeleton_step_color_put(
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
                           .color = color,
                           .alpha = args->own_color->pick.alpha,
                           .drag = args->own_color->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    args->own_color->written = args->own_color->written || changed;
    return changed;
}

int skeleton_step_bone_key_put(const SkeletonStepCfg *args)
{
    return skeleton_act_bone_key_put(&(SkeletonActCfg){.state = args->state,
                                                       .own_picks = args->own_picks,
                                                       .key_word = args->key_word,
                                                       .word = args->word,
                                                       .drag = args->drag});
}

int skeleton_step_bone_keys_turned_called(const SkeletonStepCfg *args)
{
    static const unsigned int s_checks[R2D_SKELETON_BONE_CHECKS] = {REDDO2D_EDIT_ROTATION, REDDO2D_EDIT_SCALE,
                                                                    REDDO2D_EDIT_REFLECTION};
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    R2dSkeletonBoneShown shown;
    skeleton_work_bone_keys_shown(
        &(SkeletonWorkCfg){.state = args->state, .own_bone_length = args->own_bone_length, .shown_out = &shown});
    if ((lead == REDDO2D_NONE) || (args->args->at >= R2D_SKELETON_BONE_TURNS) ||
        (((shown.locked >> args->args->at) & 1u) != 0u))
    {
        return 0;
    }
    const int on = ((shown.on >> args->args->at) & 1u) == 0u;
    const int inherits = args->args->at < R2D_SKELETON_BONE_CHECKS;
    if (!inherits)
    {
        // Name is off and Select is on by default
        const int name = args->args->at == R2D_SKELETON_BONE_NAME;
        const char *const word = name ? (on ? "true" : NULL) : (on ? NULL : "false");
        return skeleton_step_bone_key_put(&(SkeletonStepCfg){.state = args->state,
                                                             .own_picks = args->own_picks,
                                                             .key_word = name ? "name" : "select",
                                                             .word = word,
                                                             .drag = VIEW_DRAG_NONE});
    }
    R2dSkeletonChangeKeys write = {.key_word = "inherit"};
    skeleton_edit_bone_keys_picked(&(SkeletonEditCfg){
        .state = args->state, .own_picks = args->own_picks, .write_out = &write, .lead = lead, .inherits = inherits});
    const unsigned int check = s_checks[args->args->at];
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        const unsigned int own =
            EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                       .options = skeleton_read_inherit_shown(&(SkeletonReadCfg){
                           .state = args->state, .bone = at, .setup = args->state->bone_keys[at].inherit}));
        const unsigned int next = on ? (own | check) : (own & ~check);
        write.words[at] = EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg, .options = next);
        codes[at] = EMBED_CALL(reddo2d_edit_bone.coded, Reddo2dEditCfg, .options = next);
    }
    return (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
               ? skeleton_step_inherit_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                  .picks = write.picks,
                                                                  .codes = codes,
                                                                  .keys = 0})
               : skeleton_act_bone_keys_put(&(SkeletonActCfg){.state = args->state, .write_out = &write});
}

int skeleton_step_bone_keys_keyed_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = NULL};
    skeleton_edit_bone_keys_picked(&(SkeletonEditCfg){
        .state = args->state, .own_picks = args->own_picks, .write_out = &write, .lead = lead, .inherits = 1});
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        codes[at] = skeleton_read_inherit_shown(
            &(SkeletonReadCfg){.state = args->state, .bone = at, .setup = args->state->bone_keys[at].inherit});
    }
    return skeleton_step_inherit_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                            .picks = write.picks,
                                                            .codes = codes,
                                                            .keys = 1});
}

int skeleton_step_bone_length_typed(const SkeletonStepCfg *args)
{
    char act = '=';
    float number = 0.0f;
    if (!EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .act_out = &act, .number_out = &number))
    {
        return 0;
    }
    return skeleton_act_bone_length_put(&(SkeletonActCfg){.state = args->state,
                                                          .own_bone_lengths = args->own_bone_lengths,
                                                          .own_picks = args->own_picks,
                                                          .act = act,
                                                          .operand = number});
}

void skeleton_step_bone_row_picked(const SkeletonStepCfg *args)
{
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    job_ring_run(
        args->state->jobs->ring, args->state->jobs->tree_picked,
        &(R2dSkeletonEditorCfg){
            .at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE), .line_u64 = args->line})});
}

int skeleton_step_bones_changed(const SkeletonStepCfg *args)
{
    int taken = 0;
    return skeleton_step_editor_compensate_moved(&(SkeletonStepCfg){.state = args->state,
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
                                                                    .key = args->key,
                                                                    .set = args->set,
                                                                    .drag = args->drag,
                                                                    .changes = &taken})
               ? taken
               : skeleton_step_bones_written(&(SkeletonStepCfg){.state = args->state,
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
                                                                .own_physics = args->own_physics,
                                                                .own_picture = args->own_picture,
                                                                .own_picture_pixels = args->own_picture_pixels,
                                                                .own_sequence = args->own_sequence,
                                                                .own_sheet_drag = args->own_sheet_drag,
                                                                .own_slot = args->own_slot,
                                                                .own_viewport = args->own_viewport,
                                                                .own_visible = args->own_visible,
                                                                .key = args->key,
                                                                .set = args->set,
                                                                .drag = args->drag});
}

int skeleton_step_bones_written(const SkeletonStepCfg *args)
{
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        return skeleton_step_chain_keyed(&(SkeletonStepCfg){.state = args->state,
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
                                                            .own_physics = args->own_physics,
                                                            .own_picture = args->own_picture,
                                                            .own_picture_pixels = args->own_picture_pixels,
                                                            .own_sequence = args->own_sequence,
                                                            .own_sheet_drag = args->own_sheet_drag,
                                                            .own_slot = args->own_slot,
                                                            .own_viewport = args->own_viewport,
                                                            .own_visible = args->own_visible,
                                                            .bones = args->set->bones,
                                                            .count = args->set->count,
                                                            .values_read = args->set->values,
                                                            .changed = args->set->changed,
                                                            .drag = args->drag});
    }
    R2dSkeletonChangeBones write = {.set = args->set};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = r2d_skeleton_change.bones, .context = &write, .run = &write.run});
    write.run.drag = args->drag;
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &write.run});
    if (line != 0u)
    {
        skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = line});
    }
    return line != 0u;
}

void skeleton_step_compensate_keyed(const SkeletonStepCfg *args)
{
    unsigned int bones[REDDO2D_BONES];
    unsigned int bits[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
    {
        // a value that a move before this one changed goes with it, also where it is back at the press
        args->own_compensate->touched[at] |= args->changed[at];
        if (args->own_compensate->touched[at] != 0u)
        {
            bones[count] = at;
            bits[count] = args->own_compensate->touched[at];
            values[count] = args->to->bones[at].local;
            count += 1u;
        }
    }
    args->read_out_out->keyed =
        skeleton_step_chain_keyed(&(SkeletonStepCfg){.state = args->state,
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
                                                     .own_physics = args->own_physics,
                                                     .own_picture = args->own_picture,
                                                     .own_picture_pixels = args->own_picture_pixels,
                                                     .own_sequence = args->own_sequence,
                                                     .own_sheet_drag = args->own_sheet_drag,
                                                     .own_slot = args->own_slot,
                                                     .own_viewport = args->own_viewport,
                                                     .own_visible = args->own_visible,
                                                     .bones = bones,
                                                     .count = count,
                                                     .values_read = values,
                                                     .changed = bits,
                                                     .drag = args->read_out_out->drag});
}

void skeleton_step_compensate_moved(const SkeletonStepCfg *args)
{
    CompensateRead *const read = (CompensateRead *)args->context;
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * sizeof(Reddo2dPose), g_skeleton_owner);
    if (poses == NULL)
    {
        return;
    }
    skeleton_work_posed(&(SkeletonWorkCfg){
        .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton, .pose_out = &poses[0]});
    for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
    {
        poses[0].bones[at].local = args->own_compensate->local[at];
    }
    skeleton_read_deform_press_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = &poses[0]});
    const R2dSkeletonBonesSet *const set = read->set;
    unsigned int changed[REDDO2D_BONES] = {0u};
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    Reddo2dPoseValues values[REDDO2D_BONES];
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const unsigned int bone = set->bones[at] % REDDO2D_BONES;
        values[bone] = set->values[at];
        changed[bone] = set->changed[at];
        picks[bone / 64u] |= 1ULL << (bone % 64u);
    }
    const unsigned int options = EMBED_CALL(
        reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks, .values_read = values,
        .options = skeleton_read_compensate_options(&(SkeletonReadCfg){.state = args->state}), .changed_out = changed);
    args->own_compensate->applied = options;
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        skeleton_edit_compensate_deformed(&(SkeletonEditCfg){.state = args->state,
                                                             .own_changes = args->own_changes,
                                                             .own_compensate_made = args->own_compensate_made,
                                                             .own_deform = args->own_deform,
                                                             .read = read,
                                                             .skeleton = args->skeleton,
                                                             .poses = poses,
                                                             .picks = picks});
        skeleton_step_compensate_keyed(&(SkeletonStepCfg){.state = args->state,
                                                          .own_changes = args->own_changes,
                                                          .own_compensate = args->own_compensate,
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
                                                          .own_picture = args->own_picture,
                                                          .own_picture_pixels = args->own_picture_pixels,
                                                          .own_sequence = args->own_sequence,
                                                          .own_sheet_drag = args->own_sheet_drag,
                                                          .own_slot = args->own_slot,
                                                          .own_viewport = args->own_viewport,
                                                          .own_visible = args->own_visible,
                                                          .read_out_out = read,
                                                          .skeleton = args->skeleton,
                                                          .to = &poses[1],
                                                          .changed = changed});
    }
    else
    {
        EMBED_CALL(r2d_skeleton_bone_change.compensated, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = poses, .set_read = set, .picks_read = picks, .changed_read = changed,
                   .options = skeleton_read_compensate_options(&(SkeletonReadCfg){.state = args->state}),
                   .vertices_out = args->own_compensate_made);
    }
    read->made = 1;
    g_platform_guard->buf_release(poses, g_skeleton_owner);
}

void skeleton_step_compensate_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonStepCfg own = *(const SkeletonStepCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_step_compensate_moved(&own);
}

int skeleton_step_editor_compensate_moved(const SkeletonStepCfg *args)
{
    if ((skeleton_read_compensate_options(&(SkeletonReadCfg){.state = args->state}) == 0u) && (args->set->items == 0u))
    {
        return 0;
    }
    const int selected = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    if (!args->own_compensate->held)
    {
        skeleton_work_compensate_dropped(
            &(SkeletonWorkCfg){.state = args->state, .own_compensate = args->own_compensate});
        args->own_compensate->put = 0;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_compensate->touched, .val = 0,
                   .bytes = sizeof(args->own_compensate->touched));
        (void)EMBED_CALL(
            document_key.text_each, DocumentKeyCfg, .key = args->key, .each = skeleton_call_compensate_text_kept_used,
            .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state,
                                                                     .own_compensate = args->own_compensate,
                                                                     .own_deform = args->own_deform,
                                                                     .own_physics = args->own_physics},
                                          .context = NULL});
    }
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)args->own_compensate->length;
    char *const text =
        args->own_compensate->held ? g_platform_guard->temporary_buf_alloc(bytes, g_skeleton_owner) : NULL;
    if (text == NULL)
    {
        return 0;
    }
    CompensateRead read = {.set = args->set, .drag = args->drag};
    read.run.text = text;
    read.run.length = args->own_compensate->length;
    read.run.drag = args->drag;
    read.run.owner = g_skeleton_owner;
    if (g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->own_compensate->cell, .offset = 0u, .dst = text, .bytes = bytes}))
    {
        (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = text, .length = args->own_compensate->length,
                         .use = skeleton_text_use,
                         .context =
                             &(SkeletonTextUse){skeleton_step_compensate_moved_used,
                                                &(SkeletonStepCfg){.state = args->state,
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
                                                                   .own_picture = args->own_picture,
                                                                   .own_picture_pixels = args->own_picture_pixels,
                                                                   .own_sequence = args->own_sequence,
                                                                   .own_sheet_drag = args->own_sheet_drag,
                                                                   .own_slot = args->own_slot,
                                                                   .own_viewport = args->own_viewport,
                                                                   .own_visible = args->own_visible},
                                                &read},
                         .owner = g_skeleton_owner);
    }
    if (read.made)
    {
        const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
        *args->changes =
            animate ? read.keyed
                    : skeleton_work_compensate_run_put(&(SkeletonWorkCfg){.state = args->state,
                                                                          .own_compensate = args->own_compensate,
                                                                          .key = args->key,
                                                                          .read_out_out = &read});
        if (selected && !animate && *args->changes)
        {
            // the statement can have a new line, and the selection stays with it
            args->own_picks->pick_cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) - 1ULL;
        }
    }
    g_platform_guard->buf_release(text, g_skeleton_owner);
    return read.made;
}

int skeleton_step_drag_moved(const SkeletonStepCfg *args)
{
    if (skeleton_read_bone_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_bone_dragged(&(SkeletonStepCfg){.state = args->state,
                                                             .own_bone = args->own_bone,
                                                             .own_bone_set = args->own_bone_set,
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
                                                             .args = args->args});
    }
    if (skeleton_read_position_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_position_dragged(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .own_position = args->own_position,
                                                                 .own_sequence = args->own_sequence,
                                                                 .own_shape = args->own_shape,
                                                                 .own_sheet_drag = args->own_sheet_drag,
                                                                 .own_slot = args->own_slot,
                                                                 .own_viewport = args->own_viewport,
                                                                 .own_visible = args->own_visible,
                                                                 .own_wires = args->own_wires,
                                                                 .args = args->args});
    }
    if (skeleton_read_mesh_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_mesh_dragged(&(SkeletonStepCfg){.state = args->state,
                                                             .own_mesh_made = args->own_mesh_made,
                                                             .own_mesh_text = args->own_mesh_text,
                                                             .own_physics = args->own_physics,
                                                             .own_mesh_edit = args->own_mesh_edit,
                                                             .own_tree = args->own_tree,
                                                             .own_weights_kept = args->own_weights_kept,
                                                             .own_weights_made = args->own_weights_made,
                                                             .own_weights_other = args->own_weights_other,
                                                             .x = args->args->x,
                                                             .y = args->args->y,
                                                             .grip = args->args->grip,
                                                             .keep = args->args->keep});
    }
    if (skeleton_read_paths_new_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_act_paths_new_dragged(&(SkeletonActCfg){.state = args->state,
                                                                .own_new = args->own_new,
                                                                .own_physics = args->own_physics,
                                                                .own_shape = args->own_shape,
                                                                .key = args->args->key,
                                                                .x = args->args->x,
                                                                .y = args->args->y});
    }
    if (skeleton_read_origin_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_work_origin_dragged(&(SkeletonWorkCfg){.state = args->state,
                                                        .own_origin = args->own_origin,
                                                        .x = args->args->x,
                                                        .y = args->args->y,
                                                        .grip = args->args->grip});
        return 0;
    }
    if (skeleton_read_region_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_work_region_dragged(
            &(SkeletonWorkCfg){.state = args->state, .own_region_drag = args->own_region_drag, .args = args->args});
    }
    if (skeleton_read_vertices_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_vertices_dragged(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .own_sequence = args->own_sequence,
                                                                 .own_sheet_drag = args->own_sheet_drag,
                                                                 .own_slot = args->own_slot,
                                                                 .own_vertex_drag = args->own_vertex_drag,
                                                                 .own_vertex_write = args->own_vertex_write,
                                                                 .own_viewport = args->own_viewport,
                                                                 .own_visible = args->own_visible,
                                                                 .key = args->args->key,
                                                                 .x = args->args->x,
                                                                 .y = args->args->y,
                                                                 .keep = args->args->keep});
    }
    // a move that stays at the press writes nothing until the drag writes once
    const int still =
        !args->own_drag->written && (args->args->x == args->own_drag->x) && (args->args->y == args->own_drag->y);
    if (!args->own_drag->held || still)
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &args->own_drag->drag, .x = args->args->x,
                   .y = args->args->y, .grip = args->args->grip, .keep = args->args->keep, .values_out = &values);
    const unsigned int drag = args->own_drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    R2dSkeletonBonesSet *const set = args->own_drag_set;
    const int chained = args->own_drag->chained;
    if (chained)
    {
        skeleton_read_chain_dragged(
            &(SkeletonReadCfg){.state = args->state, .x = args->args->x, .y = args->args->y, .set = set});
    }
    else
    {
        skeleton_work_bones_moved(&(SkeletonWorkCfg){.state = args->state,
                                                     .own_bones = args->own_bones,
                                                     .set_out = set,
                                                     .move = &(R2dSkeletonPickedMove){.drag = &args->own_drag->drag,
                                                                                      .values = &values,
                                                                                      .changed = changed,
                                                                                      .grip = args->args->grip,
                                                                                      .keep = args->args->keep}});
    }
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int adjusted = animate && !chained &&
                         skeleton_step_adjusted(&(SkeletonStepCfg){.state = args->state,
                                                                   .own_adjust_kept = args->own_adjust_kept,
                                                                   .own_key_picks = args->own_key_picks,
                                                                   .own_keys_take = args->own_keys_take,
                                                                   .set = set,
                                                                   .drag = drag});
    // the turns of a chain reach the pointer with each bone under the one before it, and take no Compensation
    const int taken =
        adjusted ||
        (chained ? skeleton_step_bones_written(&(SkeletonStepCfg){.state = args->state,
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
                                                                  .own_physics = args->own_physics,
                                                                  .own_picture = args->own_picture,
                                                                  .own_picture_pixels = args->own_picture_pixels,
                                                                  .own_sequence = args->own_sequence,
                                                                  .own_sheet_drag = args->own_sheet_drag,
                                                                  .own_slot = args->own_slot,
                                                                  .own_viewport = args->own_viewport,
                                                                  .own_visible = args->own_visible,
                                                                  .key = args->args->key,
                                                                  .set = set,
                                                                  .drag = drag})
                 : skeleton_step_bones_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                  .set = set,
                                                                  .drag = drag}));
    args->own_drag->written = args->own_drag->written || taken;
    // the bones on show follow each move of animate mode, also where no key takes it
    return animate || taken;
}

void skeleton_step_bones_cleared_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
    skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
    skeleton_edit_shape_cleared(&(SkeletonEditCfg){.state = args->state, .own_shape = args->own_shape});
}

void skeleton_step_bones_boxed_called(const SkeletonStepCfg *args)
{
    args->own_picks->bone_boxing = 1;
    args->own_picks->box_adds = args->args->adds;
    args->own_picks->box_grip = args->args->grip;
    args->own_picks->box_flips = args->args->flips;
    args->own_picks->bone_box[0] = args->args->x;
    args->own_picks->bone_box[1] = args->args->y;
    args->own_picks->bone_box[2] = args->args->x;
    args->own_picks->bone_box[3] = args->args->y;
}

int skeleton_step_chain_keyed(const SkeletonStepCfg *args)
{
    args->own_changes->change_at = (args->own_changes->change_count != 0u)
                                       ? args->own_changes->change_at
                                       : skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->own_changes->change_serial += 1ULL;
    unsigned int tools[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int bone = args->bones[at];
        args->own_changes->change_count += (args->own_changes->changed[bone] == 0u) ? 1u : 0u;
        args->own_changes->changes[bone] = args->values_read[at];
        args->own_changes->changed[bone] |= args->changed[at];
        tools[bone] = skeleton_read_pose_timelines(
            &(SkeletonReadCfg){.state = args->state, .bone = bone, .changed = args->changed[at]});
    }
    const int written = (args->state->tools->auto_key != 0) &&
                        skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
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
    skeleton_act_pose_bones_posed(&(SkeletonActCfg){.state = args->state,
                                                    .own_highlight = args->own_highlight,
                                                    .own_mesh_text = args->own_mesh_text,
                                                    .own_physics = args->own_physics,
                                                    .own_picture = args->own_picture,
                                                    .own_picture_pixels = args->own_picture_pixels,
                                                    .own_viewport = args->own_viewport});
    return written;
}

int skeleton_step_bone_keys_separated_called(const SkeletonStepCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    if ((lead == REDDO2D_NONE) || (args->args->tool == REDDO2D_TOOL_ROTATE) || (args->args->tool >= REDDO2D_TOOLS) ||
        !skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    const unsigned int bit = 1u << args->args->tool;
    SeparatePress press = {.slot = REDDO2D_NONE,
                           .tool = args->args->tool,
                           .separate = ((args->own_separate->tools[lead] & bit) == 0u) ? 1u : 0u};
    for (unsigned int bone = 0u; bone < skeleton_read_bone_count(&(SkeletonReadCfg){.state = args->state}); bone += 1u)
    {
        const int takes = (bone == lead) || skeleton_edit_bone_picked(&(SkeletonEditCfg){
                                                .state = args->state, .own_picks = args->own_picks, .bone = bone});
        // a truth is 1 or 0
        press.picks[bone / 64u] |= (unsigned long long)takes << (bone % 64u);
    }
    const int written = skeleton_step_separate_written(&(SkeletonStepCfg){.state = args->state,
                                                                          .own_key_picks = args->own_key_picks,
                                                                          .own_keys_take = args->own_keys_take,
                                                                          .press_out = &press});
    // a write that the view refuses leaves each check as it was
    if (written || !press.changed)
    {
        const R2dSkeletonSeparate before = (*args->own_separate);
        EMBED_CALL(r2d_skeleton_separate.turned, R2dSkeletonSeparateCfg, .before_read = &before,
                   .picks_read = press.picks, .tool = press.tool, .separate = press.separate,
                   .after_out = args->own_separate);
    }
    return written;
}

int skeleton_step_values_put(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    ValuesRead read = {.line = args->own_values->line,
                       .puts = 1,
                       .at = args->at,
                       .number = skeleton_work_values_shown(&(SkeletonWorkCfg){
                           .state = args->state,
                           .at = args->at,
                           .number_f32 = EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = args->act,
                                                    .number = args->base, .operand = args->operand)}),
                       .act = args->act,
                       .operand = args->operand,
                       .continues = args->continues};
    if (args->own_values->present)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_values_posed_used,
                                          &(SkeletonCallCfg){.state = args->state,
                                                             .own_bones = args->own_bones,
                                                             .own_bones_vertices = args->own_bones_vertices,
                                                             .own_deform = args->own_deform,
                                                             .own_physics = args->own_physics,
                                                             .own_values = args->own_values,
                                                             .own_values_set = args->own_values_set,
                                                             .own_vertices_taken = args->own_vertices_taken},
                                          &read}});
    }
    if (!read.found)
    {
        return 0;
    }
    int changed = 1;
    if (read.together)
    {
        // the bones on show follow the change of animate mode, also where no key takes it
        changed = skeleton_step_bones_changed(&(SkeletonStepCfg){.state = args->state,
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
                                                                 .key = editor->key,
                                                                 .set = args->own_values_set,
                                                                 .drag = args->drag}) ||
                  !setup;
        // the drag of a field keeps its press until the release
        if (args->own_values->held == 0u)
        {
            skeleton_work_compensate_released(
                &(SkeletonWorkCfg){.state = args->state, .own_compensate = args->own_compensate});
        }
    }
    else if (read.kind == VALUES_VERTICES)
    {
        changed = skeleton_step_vertices_number_put(&(SkeletonStepCfg){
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
            .own_vertices_pressed = args->own_vertices_pressed,
            .own_viewport = args->own_viewport,
            .own_visible = args->own_visible,
            .key = editor->key,
            .tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = args->at),
            .from_read = &read.drag,
            .to_pose_values = &read.values,
            .continues = args->continues});
        // the drag of a field keeps its press until the release
        if (args->own_values->held == 0u)
        {
            skeleton_edit_vertices_released(&(SkeletonEditCfg){
                .state = args->state, .own_shape = args->own_shape, .own_vertex_drag = args->own_vertex_drag});
        }
    }
    else
    {
        skeleton_read_region_snapped(
            &(SkeletonReadCfg){.state = args->state, .values_out = &read.values, .changed = read.changed});
        changed = skeleton_work_line_written(&(SkeletonWorkCfg){.state = args->state,
                                                                .key = editor->key,
                                                                .line_u64 = read.line,
                                                                .values = &read.values,
                                                                .changed_u32 = read.changed,
                                                                .drag = args->drag});
    }
    (void)skeleton_call_values_followed(&(SkeletonCallCfg){.state = args->state,
                                                           .own_bones = args->own_bones,
                                                           .own_bones_vertices = args->own_bones_vertices,
                                                           .own_deform = args->own_deform,
                                                           .own_physics = args->own_physics,
                                                           .own_values = args->own_values,
                                                           .own_values_set = args->own_values_set,
                                                           .own_vertices_taken = args->own_vertices_taken});
    return changed;
}

int skeleton_step_value_typed(const SkeletonStepCfg *args)
{
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == NULL)
    {
        return 0;
    }
    const float value =
        args->own_values->numbers
            .number[skeleton_read_values_axes(&(SkeletonReadCfg){.state = args->state, .at = args->at})][args->at];
    char act = '=';
    float number = 0.0f;
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                      .act_out = &act, .number_out = &number) &&
           skeleton_step_values_put(&(SkeletonStepCfg){.state = args->state,
                                                       .own_bones = args->own_bones,
                                                       .own_bones_vertices = args->own_bones_vertices,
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
                                                       .own_origin = args->own_origin,
                                                       .own_physics = args->own_physics,
                                                       .own_picks = args->own_picks,
                                                       .own_picture = args->own_picture,
                                                       .own_picture_pixels = args->own_picture_pixels,
                                                       .own_region_drag = args->own_region_drag,
                                                       .own_sequence = args->own_sequence,
                                                       .own_shape = args->own_shape,
                                                       .own_sheet_drag = args->own_sheet_drag,
                                                       .own_slot = args->own_slot,
                                                       .own_values = args->own_values,
                                                       .own_values_set = args->own_values_set,
                                                       .own_vertex_drag = args->own_vertex_drag,
                                                       .own_vertex_write = args->own_vertex_write,
                                                       .own_vertices_pressed = args->own_vertices_pressed,
                                                       .own_vertices_taken = args->own_vertices_taken,
                                                       .own_viewport = args->own_viewport,
                                                       .own_visible = args->own_visible,
                                                       .at = args->at,
                                                       .act = act,
                                                       .operand = number,
                                                       .base = value,
                                                       .drag = VIEW_DRAG_NONE,
                                                       .continues = 0});
}

int skeleton_step_value_stepped(const SkeletonStepCfg *args)
{
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == NULL)
    {
        return 0;
    }
    const float step = EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = args->at) *
                       (args->fine ? VALUES_FINE : 1.0f);
    return skeleton_step_values_put(
        &(SkeletonStepCfg){.state = args->state,
                           .own_bones = args->own_bones,
                           .own_bones_vertices = args->own_bones_vertices,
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
                           .own_origin = args->own_origin,
                           .own_physics = args->own_physics,
                           .own_picks = args->own_picks,
                           .own_picture = args->own_picture,
                           .own_picture_pixels = args->own_picture_pixels,
                           .own_region_drag = args->own_region_drag,
                           .own_sequence = args->own_sequence,
                           .own_shape = args->own_shape,
                           .own_sheet_drag = args->own_sheet_drag,
                           .own_slot = args->own_slot,
                           .own_values = args->own_values,
                           .own_values_set = args->own_values_set,
                           .own_vertex_drag = args->own_vertex_drag,
                           .own_vertex_write = args->own_vertex_write,
                           .own_vertices_pressed = args->own_vertices_pressed,
                           .own_vertices_taken = args->own_vertices_taken,
                           .own_viewport = args->own_viewport,
                           .own_visible = args->own_visible,
                           .at = args->at,
                           .act = '+',
                           .operand = args->steps * step,
                           .base = args->own_values->numbers.number[skeleton_read_values_axes(
                               &(SkeletonReadCfg){.state = args->state, .at = args->at})][args->at],
                           .drag = VIEW_DRAG_NONE,
                           .continues = 0});
}

void skeleton_step_value_pressed_called(const SkeletonStepCfg *args)
{
    args->own_values->held = 0u;
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->args->at}) == NULL)
    {
        return;
    }
    skeleton_step_field_opened_called(
        &(SkeletonStepCfg){.state = args->state,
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
                           .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_VALUES + args->args->at}});
    args->own_values->held = args->args->at + 1u;
    args->own_values->from = args->args->y;
    args->own_values->base = args->own_values->numbers.number[skeleton_read_values_axes(
        &(SkeletonReadCfg){.state = args->state, .at = args->args->at})][args->args->at];
    args->own_values->steps = 0.0f;
    args->own_values->moved = 0;
    args->own_values->written = 0;
}
