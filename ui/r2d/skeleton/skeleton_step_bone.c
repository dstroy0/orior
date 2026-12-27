// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_step.h"

// The new bone of a press of Create for the selected slots, put into the text. The first run gives the slots their new
// chains, and the second one has the bone. The answer is the line of the bone, 0 for none. `read` has the parent of it,
// REDDO2D_NONE where no selected bone takes one
static unsigned int bone_slots_put(const SkeletonStepCfg *args, SkeletonBoneRead *read)
{
    unsigned int line = 1u;
    for (unsigned int step = 0u; (line != 0u) && (step < 2u); step += 1u)
    {
        read->run = (R2dSkeletonRun){.drag = (step == 0u) ? R2D_TEXT_BEGUN : R2D_TEXT_JOINED};
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_slotted_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, read},
            .run = &read->run,
            .lined = 1});
        line = (read->bone != REDDO2D_NONE) ? skeleton_read_run_put(&(SkeletonReadCfg){
                                                  .state = args->state, .key = args->args->key, .run = &read->run})
                                            : 0u;
    }
    return line;
}

unsigned long long skeleton_step_bone_created_called(const SkeletonStepCfg *args)
{
    if (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0ULL;
    }
    args->owns->bone->cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    args->owns->bone->slotted = 0;
    SkeletonBoneRead read = {.args = args->args, .bone = REDDO2D_NONE};
    const int takes = ((args->args->keep & R2D_SKELETON_CREATE_AGAIN) == 0u) &&
                      (skeleton_read_slot_first(&(SkeletonReadCfg){.state = args->state}) != REDDO2D_NONE);
    unsigned int line = takes ? bone_slots_put(args, &read) : 0u;
    const int taken = read.bone != REDDO2D_NONE;
    if (!taken)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_pressed_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .setup = 1});
    }
    if ((args->args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u)
    {
        if (read.bone == REDDO2D_NONE)
        {
            return 0ULL;
        }
        skeleton_work_bone_begun(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .args = args->args, .held = BONE_RECREATED});
        args->owns->bone->line = args->owns->bone->cursor;
        args->owns->bone->moved = 1;
        // the press alone puts the bone there with no length
        (void)skeleton_step_bone_dragged(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
        return args->owns->bone->cursor;
    }
    if (!taken)
    {
        read.run.drag = R2D_TEXT_BEGUN;
        line =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    }
    if (line == 0u)
    {
        return 0ULL;
    }
    skeleton_work_bone_begun(&(SkeletonWorkCfg){.state = args->state,
                                                .owns = args->owns,
                                                .args = args->args,
                                                .held = args->owns->bone->slotted ? BONE_RECREATED : BONE_CREATED});
    args->owns->bone->written = 1;
    args->owns->bone->line = line;
    const int keeps = ((args->args->keep & R2D_SKELETON_CREATE_KEEPS) != 0u) && (read.bone != REDDO2D_NONE);
    args->owns->bone->cursor = keeps ? args->owns->bone->cursor : line;
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = args->owns->bone->cursor});
    if (args->owns->bone->slotted)
    {
        // the press alone puts the bone there with no length, and its attachments stay in their place
        args->owns->bone->moved = 1;
        (void)skeleton_step_bone_dragged(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    return args->owns->bone->cursor;
}

int skeleton_step_bone_dragged(const SkeletonStepCfg *args)
{
    args->owns->bone->pointer.x = args->args->x;
    args->owns->bone->pointer.y = args->args->y;
    // a move that stays at the press writes nothing until the drag writes once
    args->owns->bone->moved = args->owns->bone->moved || (args->args->x != args->owns->bone->from[0]) ||
                              (args->args->y != args->owns->bone->from[1]);
    if (!args->owns->bone->moved)
    {
        return 0;
    }
    SkeletonBoneRead read = {.args = args->args, .bone = REDDO2D_NONE};
    const unsigned int drag = args->owns->bone->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
    int taken = 0;
    if (args->owns->bone->held == BONE_STRETCHED)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_stretched_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .setup = 1});
        read.run.drag = drag;
        taken = skeleton_read_run_put(
                    &(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run}) != 0u;
    }
    else
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_drawn_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .lined = 1});
        if (read.changed == 0u)
        {
            return 0;
        }
        const int again = args->owns->bone->held == BONE_RECREATED;
        if (again)
        {
            skeleton_work_compensate_forced(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
            args->owns->bone_set->count = 0u;
            args->owns->bone_set->items = 0u;
            args->owns->bone_set->rode = args->owns->bone->slotted ? args->owns->bone->rode : EMBED_NULL;
            // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
            args->owns->bone_set->line = (unsigned int)args->owns->bone->line;
            const Reddo2dPoseValues *const local = &args->owns->bone->local[read.bone];
            // each move writes the text of the press again, and a value that is as it was there needs no write
            const unsigned int kept =
                ((read.values.rotation == local->rotation) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) : 0u) |
                ((read.values.length == local->length) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u);
            skeleton_work_bones_put(&(SkeletonWorkCfg){.state = args->state,
                                                       .set_out = args->owns->bone_set,
                                                       .bone = read.bone,
                                                       .from_read = local,
                                                       .values = &read.values,
                                                       .changed_u32 = read.changed & ~kept});
        }
        if (!again || !skeleton_step_editor_compensate_moved(&(SkeletonStepCfg){.state = args->state,
                                                                                .owns = args->owns,
                                                                                .key = args->args->key,
                                                                                .set = args->owns->bone_set,
                                                                                .drag = drag,
                                                                                .changes = &taken}))
        {
            taken = skeleton_work_line_written(&(SkeletonWorkCfg){.state = args->state,
                                                                  .key = args->args->key,
                                                                  .line_u64 = args->owns->bone->line - 1ULL,
                                                                  .values = &read.values,
                                                                  .changed_u32 = read.changed,
                                                                  .drag = drag});
        }
    }
    args->owns->bone->written = args->owns->bone->written || taken;
    if (taken)
    {
        skeleton_work_cursor_placed(
            &(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = args->owns->bone->cursor});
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
                               .owns = args->owns,
                               .at = args->state->color->pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR,
                               .color = (args->color << 8u) | args->alpha});
        return 0;
    }
    if (args->state->color->pane != R2D_SKELETON_BONE_PANE_COLOR)
    {
        const int dark = args->state->color->pane == R2D_SKELETON_BONE_PANE_DARK;
        return skeleton_step_slot_colored(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
                               .color = dark ? args->color : ((args->color << 8u) | args->alpha),
                               .dark = dark,
                               .drag = args->drag});
    }
    char digits[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = (args->color << 8u) | 0xffu,
               .count = COLOR_DIGITS_ALPHA, .text_out = digits);
    // the gray of Spine is the default, and has no key
    return skeleton_step_bone_key_put(&(SkeletonStepCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .key_word = "color",
                                                         .word = (args->color == 0x989898u) ? EMBED_NULL : digits,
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
                                                      .owns = args->owns,
                                                      .color = color >> 8u,
                                                      .alpha = color & 0xffu,
                                                      .drag = R2D_TEXT_ALONE});
}

int skeleton_step_bone_color_dragged_called(const SkeletonStepCfg *args)
{
    const float across = arith_max_f32(arith_min_f32(args->args->x, 1.0f), 0.0f);
    const float down = arith_max_f32(arith_min_f32(args->args->y, 1.0f), 0.0f);
    const unsigned int before =
        EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = args->owns->color->pick);
    const unsigned int alpha = args->owns->color->pick.alpha;
    if (args->owns->color->held == R2D_SKELETON_BONE_COLOR_ALPHA)
    {
        // a share from 0 to 1 gives a byte. The top of the bar is a whole alpha
        args->owns->color->pick.alpha = (unsigned int)arith_round_f32((1.0f - down) * 255.0f);
    }
    else if (args->owns->color->held == R2D_SKELETON_BONE_COLOR_HUE)
    {
        args->owns->color->pick.hue = down;
    }
    else
    {
        args->owns->color->pick.saturation = across;
        args->owns->color->pick.value = 1.0f - down;
    }
    const unsigned int color = EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = args->owns->color->pick);
    if ((color == before) && (args->owns->color->pick.alpha == alpha))
    {
        return 0;
    }
    const int changed = skeleton_step_color_put(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .color = color,
                           .alpha = args->owns->color->pick.alpha,
                           .drag = args->owns->color->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    args->owns->color->written = args->owns->color->written || changed;
    return changed;
}

int skeleton_step_bone_key_put(const SkeletonStepCfg *args)
{
    return skeleton_act_bone_key_put(&(SkeletonActCfg){
        .state = args->state, .owns = args->owns, .key_word = args->key_word, .word = args->word, .drag = args->drag});
}

int skeleton_step_bone_keys_turned_called(const SkeletonStepCfg *args)
{
    static const unsigned int s_checks[R2D_SKELETON_BONE_CHECKS] = {REDDO2D_EDIT_ROTATION, REDDO2D_EDIT_SCALE,
                                                                    REDDO2D_EDIT_REFLECTION};
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    R2dSkeletonBoneShown shown;
    skeleton_work_bone_keys_shown(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .shown_out = &shown});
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
        const char *const word = name ? (on ? "true" : EMBED_NULL) : (on ? EMBED_NULL : "false");
        return skeleton_step_bone_key_put(&(SkeletonStepCfg){.state = args->state,
                                                             .owns = args->owns,
                                                             .key_word = name ? "name" : "select",
                                                             .word = word,
                                                             .drag = R2D_TEXT_ALONE});
    }
    R2dSkeletonChangeKeys write = {.key_word = "inherit"};
    skeleton_edit_bone_keys_picked(&(SkeletonEditCfg){
        .state = args->state, .owns = args->owns, .write_out = &write, .lead = lead, .inherits = inherits});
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
               ? skeleton_step_inherit_changed(&(SkeletonStepCfg){
                     .state = args->state, .owns = args->owns, .picks = write.picks, .codes = codes, .keys = 0})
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
    R2dSkeletonChangeKeys write = {.key_word = EMBED_NULL};
    skeleton_edit_bone_keys_picked(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .write_out = &write, .lead = lead, .inherits = 1});
    unsigned int codes[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        codes[at] = skeleton_read_inherit_shown(
            &(SkeletonReadCfg){.state = args->state, .bone = at, .setup = args->state->bone_keys[at].inherit});
    }
    return skeleton_step_inherit_changed(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .picks = write.picks, .codes = codes, .keys = 1});
}

int skeleton_step_bone_length_typed(const SkeletonStepCfg *args)
{
    char act = '=';
    float number = 0.0f;
    R2dSkeletonMath math;
    if (!EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .names = R2D_SKELETON_MATH_LENGTH, .math_out = &math, .act_out = &act, .number_out = &number))
    {
        return 0;
    }
    return skeleton_act_bone_length_put(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .act = act, .operand = number, .math = &math});
}

void skeleton_step_bone_row_picked(const SkeletonStepCfg *args)
{
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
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
                                                                    .owns = args->owns,
                                                                    .key = args->key,
                                                                    .set = args->set,
                                                                    .drag = args->drag,
                                                                    .changes = &taken})
               ? taken
               : skeleton_step_bones_written(&(SkeletonStepCfg){
                     .state = args->state, .owns = args->owns, .key = args->key, .set = args->set, .drag = args->drag});
}

int skeleton_step_bones_written(const SkeletonStepCfg *args)
{
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        return skeleton_step_chain_keyed(&(SkeletonStepCfg){.state = args->state,
                                                            .owns = args->owns,
                                                            .bones = args->set->bones,
                                                            .count = args->set->count,
                                                            .values_read = args->set->values,
                                                            .changed = args->set->changed,
                                                            .drag = args->drag});
    }
    R2dSkeletonChangeBones write = {.set = args->set};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key, .use = r2d_skeleton_change.bones, .setup = 1, .context = &write, .run = &write.run});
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
        args->owns->compensate->touched[at] |= args->changed[at];
        if (args->owns->compensate->touched[at] != 0u)
        {
            bones[count] = at;
            bits[count] = args->owns->compensate->touched[at];
            values[count] = args->to->bones[at].local;
            count += 1u;
        }
    }
    args->read_out_out->keyed = skeleton_step_chain_keyed(&(SkeletonStepCfg){.state = args->state,
                                                                             .owns = args->owns,
                                                                             .bones = bones,
                                                                             .count = count,
                                                                             .values_read = values,
                                                                             .changed = bits,
                                                                             .drag = args->read_out_out->drag});
}

void skeleton_step_compensate_moved(const SkeletonStepCfg *args)
{
    CompensateRead *const read = (CompensateRead *)args->context;
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * EMBED_SIZEOF(Reddo2dPose), g_skeleton_owner);
    if (poses == EMBED_NULL)
    {
        return;
    }
    skeleton_work_posed(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .pose_out = &poses[0]});
    for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
    {
        poses[0].bones[at].local = args->owns->compensate->local[at];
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
    args->owns->compensate->applied = options;
    if (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        skeleton_edit_compensate_deformed(&(SkeletonEditCfg){.state = args->state,
                                                             .owns = args->owns,
                                                             .read = read,
                                                             .skeleton = args->skeleton,
                                                             .poses = poses,
                                                             .picks = picks});
        skeleton_step_compensate_keyed(&(SkeletonStepCfg){.state = args->state,
                                                          .owns = args->owns,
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
                   .vertices_out = args->owns->compensate_made);
    }
    read->made = 1;
    g_platform_guard->buf_release(poses, g_skeleton_owner);
}

int skeleton_step_editor_compensate_moved(const SkeletonStepCfg *args)
{
    if ((skeleton_read_compensate_options(&(SkeletonReadCfg){.state = args->state}) == 0u) && (args->set->items == 0u))
    {
        return 0;
    }
    const int selected = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    if (!args->owns->compensate->held)
    {
        skeleton_work_compensate_dropped(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->compensate->touched, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->compensate->touched));
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_compensate_posed_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, EMBED_NULL}});
        // each move works from the skeleton of the press, and the one that r2d keeps takes the moves
        args->owns->compensate->held =
            args->owns->compensate->held && skeleton_text_copied(args->key, &args->owns->compensate->copy);
        skeleton_press_begun();
    }
    if (!args->owns->compensate->held)
    {
        skeleton_work_compensate_dropped(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        return 0;
    }
    CompensateRead read = {
        .set = args->set,
        .drag = args->drag,
        .run = {.drag = args->drag, .owner = g_skeleton_owner, .key = args->key, .lines = skeleton_press_lines}};
    skeleton_step_compensate_moved(&(SkeletonStepCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .skeleton = &args->owns->compensate->copy.skeleton,
                                                      .context = &read});
    if (read.made)
    {
        const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
        *args->changes = animate
                             ? read.keyed
                             : skeleton_work_compensate_run_put(&(SkeletonWorkCfg){
                                   .state = args->state, .owns = args->owns, .key = args->key, .read_out_out = &read});
        if (selected && !animate && *args->changes)
        {
            // the statement can have a new line, and the selection stays with it
            args->owns->picks->pick_cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) - 1ULL;
        }
    }
    return read.made;
}

int skeleton_step_drag_moved(const SkeletonStepCfg *args)
{
    if (skeleton_read_bone_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_bone_dragged(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    if (skeleton_read_position_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_position_dragged(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    if (skeleton_read_mesh_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_mesh_dragged(&(SkeletonStepCfg){.state = args->state,
                                                             .owns = args->owns,
                                                             .x = args->args->x,
                                                             .y = args->args->y,
                                                             .grip = args->args->grip,
                                                             .keep = args->args->keep});
    }
    if (skeleton_read_paths_new_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_act_paths_new_dragged(&(SkeletonActCfg){
            .state = args->state, .owns = args->owns, .key = args->args->key, .x = args->args->x, .y = args->args->y});
    }
    if (skeleton_read_origin_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_work_origin_dragged(&(SkeletonWorkCfg){.state = args->state,
                                                        .owns = args->owns,
                                                        .x = args->args->x,
                                                        .y = args->args->y,
                                                        .grip = args->args->grip});
        return 0;
    }
    if (skeleton_read_region_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_work_region_dragged(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    if (skeleton_read_vertices_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_step_vertices_dragged(&(SkeletonStepCfg){.state = args->state,
                                                                 .owns = args->owns,
                                                                 .key = args->args->key,
                                                                 .x = args->args->x,
                                                                 .y = args->args->y,
                                                                 .keep = args->args->keep});
    }
    // a move that stays at the press writes nothing until the drag writes once
    const int still =
        !args->owns->drag->written && (args->args->x == args->owns->drag->x) && (args->args->y == args->owns->drag->y);
    if (!args->owns->drag->held || still)
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &args->owns->drag->drag, .x = args->args->x,
                   .y = args->args->y, .grip = args->args->grip, .keep = args->args->keep, .values_out = &values);
    const unsigned int drag = args->owns->drag->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
    R2dSkeletonBonesSet *const set = args->owns->drag_set;
    const int chained = args->owns->drag->chained;
    if (chained)
    {
        skeleton_read_chain_dragged(
            &(SkeletonReadCfg){.state = args->state, .x = args->args->x, .y = args->args->y, .set = set});
    }
    else
    {
        skeleton_work_bones_moved(&(SkeletonWorkCfg){.state = args->state,
                                                     .owns = args->owns,
                                                     .set_out = set,
                                                     .move = &(R2dSkeletonPickedMove){.drag = &args->owns->drag->drag,
                                                                                      .values = &values,
                                                                                      .changed = changed,
                                                                                      .grip = args->args->grip,
                                                                                      .keep = args->args->keep}});
    }
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int adjusted =
        animate && !chained &&
        skeleton_step_adjusted(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .set = set, .drag = drag});
    // the turns of a chain reach the pointer with each bone under the one before it, and take no Compensation
    const int taken =
        adjusted ||
        (chained ? skeleton_step_bones_written(&(SkeletonStepCfg){
                       .state = args->state, .owns = args->owns, .key = args->args->key, .set = set, .drag = drag})
                 : skeleton_step_bones_changed(&(SkeletonStepCfg){
                       .state = args->state, .owns = args->owns, .key = args->args->key, .set = set, .drag = drag}));
    args->owns->drag->written = args->owns->drag->written || taken;
    // the bones on show follow each move of animate mode, also where no key takes it
    return animate || taken;
}

void skeleton_step_bones_cleared_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_shape_cleared(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
}

void skeleton_step_bones_boxed_called(const SkeletonStepCfg *args)
{
    args->owns->picks->bone_boxing = 1;
    args->owns->picks->box_adds = args->args->adds;
    args->owns->picks->box_grip = args->args->grip;
    args->owns->picks->box_flips = args->args->flips;
    args->owns->picks->bone_box[0] = args->args->x;
    args->owns->picks->bone_box[1] = args->args->y;
    args->owns->picks->bone_box[2] = args->args->x;
    args->owns->picks->bone_box[3] = args->args->y;
}

int skeleton_step_chain_keyed(const SkeletonStepCfg *args)
{
    args->owns->changes->change_at = (args->owns->changes->change_count != 0u)
                                         ? args->owns->changes->change_at
                                         : skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->owns->changes->change_serial += 1ULL;
    unsigned int tools[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int bone = args->bones[at];
        args->owns->changes->change_count += (args->owns->changes->changed[bone] == 0u) ? 1u : 0u;
        args->owns->changes->changes[bone] = args->values_read[at];
        args->owns->changes->changed[bone] |= args->changed[at];
        tools[bone] = skeleton_read_pose_timelines(
            &(SkeletonReadCfg){.state = args->state, .bone = bone, .changed = args->changed[at]});
    }
    const int written =
        (args->state->tools->auto_key != 0) && skeleton_step_pose_keyed(&(SkeletonStepCfg){.state = args->state,
                                                                                           .owns = args->owns,
                                                                                           .timelines = tools,
                                                                                           .lines = EMBED_NULL,
                                                                                           .lines_count = 0u,
                                                                                           .drag = args->drag});
    skeleton_act_pose_bones_posed(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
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
    SeparatePress press = {.tool = args->args->tool,
                           .separate = ((args->owns->separate->tools[lead] & bit) == 0u) ? 1u : 0u};
    for (unsigned int bone = 0u; bone < skeleton_read_bone_count(&(SkeletonReadCfg){.state = args->state}); bone += 1u)
    {
        const int takes =
            (bone == lead) ||
            skeleton_edit_bone_picked(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = bone});
        // a truth is 1 or 0
        press.picks[bone / 64u] |= (unsigned long long)takes << (bone % 64u);
    }
    const int written = skeleton_step_separate_written(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .press_out = &press});
    // a write that the view refuses leaves each check as it was
    if (written || !press.changed)
    {
        const R2dSkeletonSeparate before = (*args->owns->separate);
        EMBED_CALL(r2d_skeleton_separate.turned, R2dSkeletonSeparateCfg, .before_read = &before,
                   .picks_read = press.picks, .tool = press.tool, .separate = press.separate,
                   .after_out = args->owns->separate);
    }
    return written;
}

int skeleton_step_values_put(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    ValuesRead read = {
        .line = args->owns->values->line,
        .puts = 1,
        .at = args->at,
        .number = skeleton_work_values_shown(&(SkeletonWorkCfg){
            .state = args->state,
            .at = args->at,
            .number_f32 = EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = args->act,
                                     .number = args->base, .operand = args->operand, .math = args->math)}),
        .act = args->act,
        .operand = args->operand,
        .math = args->math,
        .continues = args->continues};
    if (args->owns->values->present)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_values_posed_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read}});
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
                                                                 .owns = args->owns,
                                                                 .key = editor->key,
                                                                 .set = args->owns->values_set,
                                                                 .drag = args->drag}) ||
                  !setup;
        // the drag of a field keeps its press until the release
        if (args->owns->values->held == 0u)
        {
            skeleton_work_compensate_released(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        }
    }
    else if (read.kind == VALUES_VERTICES)
    {
        changed = skeleton_step_vertices_number_put(&(SkeletonStepCfg){
            .state = args->state,
            .owns = args->owns,
            .key = editor->key,
            .tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = args->at),
            .from_read = &read.drag,
            .to_pose_values = &read.values,
            .continues = args->continues});
        // the drag of a field keeps its press until the release
        if (args->owns->values->held == 0u)
        {
            skeleton_edit_vertices_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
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
    (void)skeleton_call_values_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    return changed;
}

int skeleton_step_value_typed(const SkeletonStepCfg *args)
{
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == EMBED_NULL)
    {
        return 0;
    }
    const float value =
        args->owns->values->numbers
            .number[skeleton_read_values_axes(&(SkeletonReadCfg){.state = args->state, .at = args->at})][args->at];
    char act = '=';
    float number = 0.0f;
    R2dSkeletonMath math;
    const unsigned int names =
        (args->owns->values->kind == VALUES_BONE) ? (R2D_SKELETON_MATH_LENGTH | R2D_SKELETON_MATH_ROTATION) : 0u;
    return EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                      .names = names, .math_out = &math, .act_out = &act, .number_out = &number) &&
           skeleton_step_values_put(&(SkeletonStepCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .at = args->at,
                                                       .act = act,
                                                       .operand = number,
                                                       .math = &math,
                                                       .base = value,
                                                       .drag = R2D_TEXT_ALONE,
                                                       .continues = 0});
}

int skeleton_step_value_stepped(const SkeletonStepCfg *args)
{
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->at}) == EMBED_NULL)
    {
        return 0;
    }
    const float step = EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = args->at) *
                       (args->fine ? VALUES_FINE : 1.0f);
    return skeleton_step_values_put(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .at = args->at,
                           .act = '+',
                           .operand = args->steps * step,
                           .base = args->owns->values->numbers.number[skeleton_read_values_axes(
                               &(SkeletonReadCfg){.state = args->state, .at = args->at})][args->at],
                           .drag = R2D_TEXT_ALONE,
                           .continues = 0});
}

int skeleton_step_bones_stepped_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const SkeletonReadCfg read = {.state = args->state};
    const int held = skeleton_read_picks_held(&read);
    R2dSkeletonChangeSteps change = {.bone = skeleton_read_bone_lead(&read), .down = args->args->at};
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) || (change.bone == REDDO2D_NONE))
    {
        return 0;
    }
    if (held)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = change.picks, .src = args->state->picks->bone_picks,
                   .bytes = EMBED_SIZEOF(change.picks));
    }
    change.picks[change.bone / 64u] |= 1ULL << (change.bone % 64u);
    skeleton_text_used(&(SkeletonTextCfg){
        .key = editor->key, .use = r2d_skeleton_change.stepped, .setup = 1, .context = &change, .run = &change.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = editor->key, .run = &change.run});
    if (line == 0u)
    {
        return 0;
    }
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    if (held)
    {
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .picks = change.picks, .line_u64 = line});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    return 1;
}

int skeleton_step_value_flipped_called(const SkeletonStepCfg *args)
{
    static const char s_flip[] = "*-1";
    // the first field of Scale is that of x
    unsigned int first = 0u;
    while ((first < R2D_SKELETON_VALUES) &&
           (EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = first) != REDDO2D_TOOL_SCALE))
    {
        first += 1u;
    }
    return (args->args->at < 2u) && skeleton_step_value_typed(&(SkeletonStepCfg){.state = args->state,
                                                                                 .owns = args->owns,
                                                                                 .at = first + args->args->at,
                                                                                 .text = s_flip,
                                                                                 .length = EMBED_SIZEOF(s_flip) - 1u});
}

void skeleton_step_value_pressed_called(const SkeletonStepCfg *args)
{
    args->owns->values->held = 0u;
    if (skeleton_read_value_text(&(SkeletonReadCfg){.state = args->state, .at = args->args->at}) == EMBED_NULL)
    {
        return;
    }
    skeleton_step_field_opened_called(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_VALUES + args->args->at}});
    args->owns->values->held = args->args->at + 1u;
    args->owns->values->from = args->args->y;
    args->owns->values->base = args->owns->values->numbers.number[skeleton_read_values_axes(
        &(SkeletonReadCfg){.state = args->state, .at = args->args->at})][args->args->at];
    args->owns->values->steps = 0.0f;
    args->owns->values->moved = 0;
    args->owns->values->written = 0;
}
