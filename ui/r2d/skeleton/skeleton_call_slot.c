// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_slot.c: the calls of the view on the slots, the constraints and the events
#include "skeleton_call.h"

// the mode of the pencil of each name of a constraint
static const unsigned int s_constraint_choices[R2D_CONSTRAINT_NAMES] = {
    R2D_SKELETON_CHOOSE_BONES, R2D_SKELETON_CHOOSE_CHILD, R2D_SKELETON_CHOOSE_TARGET};

void skeleton_call_slot_parent_moved(const SkeletonCallCfg *args)
{
    SlotParentRead *const read = (SlotParentRead *)args->context;
    EMBED_CALL(r2d_skeleton_bone_change.slots_parented, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
               .run = &read->run, .bone = read->bone, .slot = read->slot, .slot_picks_read = read->picks,
               .rode_out = read->rode);
}

void skeleton_call_slot_parent_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_slot_parent_moved(&own);
}

void skeleton_call_slot_parent_placed(const SkeletonCallCfg *args)
{
    SlotParentRead *const read = (SlotParentRead *)args->context;
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * sizeof(Reddo2dPose), g_skeleton_owner);
    if (poses == NULL)
    {
        return;
    }
    skeleton_work_posed(&(SkeletonWorkCfg){
        .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton, .pose_out = &poses[0]});
    unsigned int changed[REDDO2D_BONES] = {0u};
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    Reddo2dPoseValues values[REDDO2D_BONES];
    values[read->bone] = poses[0].bones[read->bone].local;
    picks[read->bone / 64u] = 1ULL << (read->bone % 64u);
    if (EMBED_CALL(reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                   .values_read = values, .options = read->options, .changed_out = changed) != 0u)
    {
        args->own_bone_set->count = 0u;
        args->own_bone_set->items = 0u;
        args->own_bone_set->rode = read->rode;
        args->own_bone_set->line = read->line;
        EMBED_CALL(r2d_skeleton_bone_change.compensated, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = poses, .set_read = args->own_bone_set, .picks_read = picks,
                   .changed_read = changed, .options = read->options, .attachment = read->attachment,
                   .vertices_out = args->own_slot_vertices);
        args->own_bone_set->rode = NULL;
    }
    g_platform_guard->buf_release(poses, g_skeleton_owner);
}

void skeleton_call_slot_parent_placed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_slot_parent_placed(&own);
}

void skeleton_call_constraint_read(const SkeletonCallCfg *args)
{
    R2dSkeletonConstraintRead *const read = (R2dSkeletonConstraintRead *)args->context;
    const unsigned int constraint = read->constraint;
    Reddo2dPose *const pose =
        (constraint < args->skeleton->count.constraints)
            ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                  .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton})
            : NULL;
    if (pose == NULL)
    {
        return;
    }
    const int animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state});
    *read = EMBED_CALL(r2d_skeleton_constraint_rule.read, R2dSkeletonConstraintRuleCfg, .skeleton_read = args->skeleton,
                       .pose_read = pose, .constraint = constraint, .animates = animates,
                       .animation = animates ? skeleton_read_animation_found(
                                                   &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
                                             : REDDO2D_NONE,
                       .place = skeleton_read_place(&(SkeletonReadCfg){.state = args->state}));
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_constraint_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_constraint_read(&own);
}

void skeleton_call_constraint_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[CONSTRAINT_MARKS] = {placed ? marks.serial : 0ULL,
                                                       editor->mode,
                                                       skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                       args->state->picked->constraint_picked,
                                                       args->own_constraint->serial,
                                                       args->state->skins->serial,
                                                       args->state->play->span.frames};
    if (args->state->play->playing || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_constraint->marks,
                                       .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_constraint->marks, .src = seen, .bytes = sizeof(seen));
    R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    *read = (R2dSkeletonConstraintRead){.constraint = args->state->picked->constraint_picked};
    args->own_constraint->row_count = 0u;
    if (placed && (args->state->picked->constraint_picked != REDDO2D_NONE))
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context =
                &(SkeletonTextUse){skeleton_call_constraint_read_used,
                                   &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, read}});
    }
    const unsigned int count = read->found
                                   ? EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                                .read_from = read, .rules_out = args->own_constraint->rows)
                                   : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = args->own_constraint->rows[at];
        // a value of a constraint is far inside the range of a float
        const float number = (float)(read->values[rule->value] * EMBED_CALL(r2d_skeleton_constraint_rule.scale,
                                                                            R2dSkeletonConstraintRuleCfg, .rule = rule,
                                                                            .read_from = &args->own_constraint->read));
        EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = number, .places = R2D_CONSTRAINT_PLACES,
                   .text_out = args->own_constraint->texts[at]);
    }
    args->own_constraint->row_count = count;
}

unsigned int skeleton_call_constraint_name_chosen(const SkeletonCallCfg *args)
{
    const unsigned int mode = skeleton_read_choosing(&(SkeletonReadCfg){.state = args->state});
    unsigned int name = 0u;
    while ((name < R2D_CONSTRAINT_NAMES) && (s_constraint_choices[name] != mode))
    {
        name += 1u;
    }
    return name;
}

void skeleton_call_constraint_shown(const SkeletonCallCfg *args)
{
    if (skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_read_files_shown(&(SkeletonReadCfg){.state = args->state, .shown_out = args->shown_out});
        return;
    }
    // the rows of a sequence are rows of the same view
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        skeleton_read_sequence_shown(&(SkeletonReadCfg){.state = args->state, .shown_out = args->shown_out});
        return;
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    const R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    const int found = read->constraint < REDDO2D_CONSTRAINTS;
    EMBED_CALL(r2d_skeleton_constraint_rule.rowed, R2dSkeletonConstraintRuleCfg,
               .rules_read = args->own_constraint->rows, .rules = args->own_constraint->row_count, .read_from = read,
               .texts = args->own_constraint->texts, .links = args->own_constraint->linked,
               .changed = found ? args->own_constraint->changed[read->constraint] : 0u,
               .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
               .animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}),
               .switches = args->own_physics->checks,
               .limited = (unsigned int)EMBED_CALL(r2d_skeleton_physics.limited, R2dSkeletonPhysicsCfg,
                                                   .state_read = args->own_physics, .constraint = read->constraint),
               .named = skeleton_call_constraint_name_chosen(args), .shown_out = args->shown_out);
}

unsigned int skeleton_call_constraint_choice(const SkeletonCallCfg *args)
{
    const int named = (args->at < args->state->constraint->row_count) &&
                      (args->state->constraint->rows[args->at]->type == R2D_SKELETON_CONSTRAINT_NAME);
    return named ? s_constraint_choices[args->state->constraint->rows[args->at]->value] : R2D_SKELETON_CHOOSE_NONE;
}

const char *skeleton_call_constraint_text(const SkeletonCallCfg *args)
{
    if (skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_read_files_text(&(SkeletonReadCfg){.state = args->state, .at = args->at});
    }
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence}))
    {
        return skeleton_read_sequence_text(&(SkeletonReadCfg){.state = args->state, .at = args->at});
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    const int numbered = (args->at < args->own_constraint->row_count) &&
                         (args->own_constraint->rows[args->at]->type == R2D_SKELETON_CONSTRAINT_NUMBER);
    return (numbered && !skeleton_read_constraint_locked(
                            &(SkeletonReadCfg){.state = args->state, .rule = args->own_constraint->rows[args->at]}))
               ? args->own_constraint->texts[args->at]
               : NULL;
}

int skeleton_call_constraint_copied_called(const SkeletonCallCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){
        .state = args->state, .own_constraint = args->own_constraint, .own_physics = args->own_physics});
    const R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    args->own_copied->held = args->args_read->on && read->found;
    if (args->own_copied->held)
    {
        args->own_copied->kind = read->kind;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_copied->values, .src = read->values,
                   .bytes = sizeof(read->values));
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .own_toast = args->own_toast,
            .toast = &(R2dSkeletonToast){.action = "Copy", .things = {"Constraints", NULL}, .counts = {1u, 0u}}});
    }
    return args->own_copied->held;
}

unsigned int skeleton_call_constraint_noted_called(const SkeletonCallCfg *args)
{
    if ((args->args_read->at >= args->state->tree->rows) || (args->args_read->to >= args->state->tree->tree[args->args_read->at].note_count))
    {
        return args->state->tree->rows;
    }
    return skeleton_read_tree_row_placed(&(SkeletonReadCfg){
        .state = args->state,
        .kind = REDDO2D_TREE_CONSTRAINT,
        .place = args->state->tree->tree[args->args_read->at].notes[args->args_read->to] & ~R2D_SKELETON_NOTE_TARGET});
}

void skeleton_call_event_keys(const SkeletonCallCfg *args)
{
    args->own_event->key_count = 0u;
    args->own_event->serial += 1ULL;
    if ((args->state->play->playing != 0) || args->state->panes->pane[R2D_SKELETON_PANE_AUDIO].open)
    {
        // the text can change while a play goes on, and while the Audio pane shows the keys
        skeleton_call_event_audio_read(
            &(SkeletonCallCfg){.state = args->state, .skeleton = args->skeleton, .context = NULL});
    }
    args->own_event->key_count =
        EMBED_CALL(r2d_skeleton_timeline_key.read, R2dSkeletonTimelineKeyCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .timeline = REDDO2D_TIMELINE_EVENT, .keys = args->own_event->keys,
                   .count = R2D_SKELETON_EDITOR_SHEET_KEYS, .owner = g_skeleton_owner);
    for (unsigned int at = 0u; at < args->own_event->key_count; at += 1u)
    {
        const Reddo2dDopesheetRow row = {
            .kind = REDDO2D_DOPESHEET_TIMELINE,
            .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, args->own_event->keys[at].target),
            .timeline = REDDO2D_TIMELINE_EVENT};
        const int named = skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = args->state,
                                                                         .skeleton = args->skeleton,
                                                                         .sheet = &row,
                                                                         .value_u32 = 0u,
                                                                         .foot = R2D_SKELETON_EDITOR_DOPESHEET}) ||
                          skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = args->state,
                                                                         .skeleton = args->skeleton,
                                                                         .sheet = &row,
                                                                         .value_u32 = 0u,
                                                                         .foot = R2D_SKELETON_EDITOR_GRAPH});
        args->own_event->keys[at].value = named ? 1u : 0u;
    }
}

void skeleton_call_event_read(const SkeletonCallCfg *args)
{
    EMBED_CALL(r2d_skeleton_event_field.read, R2dSkeletonEventFieldCfg, .skeleton_read = args->skeleton,
               .animation = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state})
                                ? skeleton_read_animation_found(
                                      &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
                                : REDDO2D_NONE,
               .place = skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
               .read_out = (R2dSkeletonEventRead *)args->context);
}

void skeleton_call_event_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_event_read(&own);
}

int skeleton_call_event_taken(const SkeletonCallCfg *args)
{
    *args->read_out_out = (R2dSkeletonEventRead){.event = args->event};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){skeleton_call_event_read_used,
                                                                        &(SkeletonCallCfg){.state = args->state},
                                                                        args->read_out_out}});
    const R2dSkeletonEventChange *const change = skeleton_work_event_change_found(
        &(SkeletonWorkCfg){.state = args->state, .own_event = args->own_event, .event = args->event});
    if (args->read_out_out->found && (change != NULL) &&
        skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        args->read_out_out->values = change->values;
    }
    return args->read_out_out->found;
}

void skeleton_call_event_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[EVENT_MARKS] = {placed ? marks.serial : 0ULL,
                                                  editor->mode,
                                                  skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                  args->state->picked->event_picked,
                                                  args->own_event->serial,
                                                  args->state->play->span.frames};
    if (args->state->play->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_event->marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_event->marks, .src = seen, .bytes = sizeof(seen));
    args->own_event->read.found = 0;
    if (placed && (args->state->picked->event_picked != REDDO2D_NONE))
    {
        (void)skeleton_call_event_taken(&(SkeletonCallCfg){.state = args->state,
                                                           .own_event = args->own_event,
                                                           .event = args->state->picked->event_picked,
                                                           .read_out_out = &args->own_event->read});
    }
    for (unsigned int at = 0u; at < REDDO2D_EVENT_VALUES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(args->own_event->texts[at], R2D_SKELETON_FIELD_BYTES);
        statement_value_put(&line, args->own_event->read.found ? args->own_event->read.values.amounts[at] : 0.0);
        (void)mmgr_line_finish(&line);
    }
}

void skeleton_call_event_shown(const SkeletonCallCfg *args)
{
    skeleton_call_event_followed(&(SkeletonCallCfg){.state = args->state, .own_event = args->own_event});
    *args->shown_out_out =
        (R2dSkeletonEventShown){.offered = args->own_event->read.found && args->own_event->read.values.whole};
    args->shown_out_out->audible = args->own_event->read.audio[0] != '\0';
    // animate mode with no animation takes no change at all
    const int setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP;
    args->shown_out_out->locked = !setup && !skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state});
    args->shown_out_out->audio_locked = !setup;
    for (unsigned int field = 0u; field < R2D_SKELETON_EVENT_FIELDS; field += 1u)
    {
        args->shown_out_out->texts[field] =
            skeleton_read_event_field_text(&(SkeletonReadCfg){.state = args->state, .field = field});
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        args->shown_out_out->names[at] = args->own_event->names[at];
    }
}

const char *skeleton_call_event_text(const SkeletonCallCfg *args)
{
    R2dSkeletonEventShown shown;
    skeleton_call_event_shown(
        &(SkeletonCallCfg){.state = args->state, .own_event = args->own_event, .shown_out_out = &shown});
    const int locked = shown.locked || ((args->field == R2D_SKELETON_EVENT_AUDIO) && shown.audio_locked);
    return (shown.offered && !locked && (args->field < R2D_SKELETON_EVENT_FIELDS)) ? shown.texts[args->field] : NULL;
}

void skeleton_call_event_audio_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    EMBED_CALL(r2d_skeleton_audio.read, R2dSkeletonAudioCfg, .skeleton_read = args->skeleton,
               .animation =
                   skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
               .folder = folder, .owner = g_skeleton_owner);
}

void skeleton_call_event_audio_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_event_audio_read(&own);
}

void skeleton_call_event_sounded(const SkeletonCallCfg *args)
{
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->state->editor->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_event_audio_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, NULL}});
}

void skeleton_call_separate_cleared(const SkeletonCallCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_separate, .val = 0, .bytes = sizeof((*args->own_separate)));
}

void skeleton_call_separate_skeleton_used(const SkeletonCallCfg *args)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)args->context;
    SeparatePress *const press = (SeparatePress *)text->context;
    R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    skeleton_call_keys_body_taken(&(SkeletonCallCfg){.state = args->state,
                                                     .own_keys_take = args->own_keys_take,
                                                     .skeleton = args->skeleton,
                                                     .context = args->context});
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    press->changed =
        (take->fps > 0.0) && (animation != REDDO2D_NONE) &&
        EMBED_CALL(r2d_skeleton_take.separated, R2dSkeletonTakeCfg, .take = take, .skeleton = args->skeleton,
                   .animation = animation, .bones_read = press->picks, .tool = press->tool, .slot = press->slot,
                   .separate = press->separate, .owner = g_skeleton_owner);
}

void skeleton_call_separate_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_separate_skeleton_used(&own);
}

void skeleton_call_separate_text_read(const SkeletonCallCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(
        r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->args->text, .length = args->args->length,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_separate_skeleton_used_used,
                                      &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take},
                                      (void *)args->args},
        .owner = g_skeleton_owner);
}

void skeleton_call_separate_text_read_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_separate_text_read(&own);
}

void skeleton_call_sequence_read(const SkeletonCallCfg *args)
{
    const unsigned int animation =
        skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state})
            ? skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
            : REDDO2D_NONE;
    EMBED_CALL(r2d_skeleton_sequence.read, R2dSkeletonSequenceCfg, .skeleton = args->skeleton, .animation = animation,
               .place = skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
               .frames = skeleton_read_frames(&(SkeletonReadCfg){.state = args->state}),
               .changed_read = args->state->sequence->changed, .changes_read = args->state->sequence->change,
               .read_out = (R2dSkeletonSequenceRead *)args->context);
}

void skeleton_call_sequence_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_sequence_read(&own);
}

void skeleton_call_sequence_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    DocumentMarks marks;
    const int held = skeleton_read_attachment_held(&(SkeletonReadCfg){.state = args->state}) &&
                     (args->state->picked->constraint_picked == REDDO2D_NONE);
    const unsigned int row_line = held ? args->state->tree->tree[args->state->picked->attachment_row].line : 0u;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SEQUENCE_MARKS] = {placed ? marks.serial : 0ULL,
                                                     editor->mode,
                                                     skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                     row_line,
                                                     args->own_sequence->serial,
                                                     args->state->skins->serial,
                                                     args->state->play->span.frames};
    // a play shows a new frame each few milliseconds, and the properties follow it as it stops
    const int plays = args->state->play->playing && (row_line == args->own_sequence->read.row_line);
    if (plays || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_sequence->marks,
                             .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_sequence->marks, .src = seen, .bytes = sizeof(seen));
    R2dSkeletonSequenceRead *const read = &args->own_sequence->read;
    *read = (R2dSkeletonSequenceRead){.row_line = row_line, .keyer = REDDO2D_NONE};
    args->own_sequence->row_count = 0u;
    if (placed && (row_line != 0u))
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = editor->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_sequence_read_used,
                                                             &(SkeletonCallCfg){.state = args->state}, read}});
    }
    args->own_sequence->row_count =
        EMBED_CALL(r2d_skeleton_sequence.rows, R2dSkeletonSequenceCfg, .read = read,
                   .animates = skeleton_read_sequence_animates(&(SkeletonReadCfg){.state = args->state}),
                   .rows_out = args->own_sequence->rows);
    for (unsigned int at = 0u; at < args->own_sequence->row_count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_sequence.text, R2dSkeletonSequenceCfg, .read = read,
                   .animates = skeleton_read_sequence_animates(&(SkeletonReadCfg){.state = args->state}),
                   .row = args->own_sequence->rows[at], .text_out = args->own_sequence->texts[at]);
    }
}

int skeleton_call_sequence_offered(const SkeletonCallCfg *args)
{
    skeleton_call_sequence_followed(&(SkeletonCallCfg){.state = args->state, .own_sequence = args->own_sequence});
    return args->own_sequence->row_count != 0u;
}

void skeleton_call_slot_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int slot = 0u; slot < args->skeleton->count.slots; slot += 1u)
    {
        const Reddo2dSlot *const own = &args->skeleton->slots[slot];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_slot->now[slot], .src = pose->slots[slot].color,
                   .bytes = R2D_SKELETON_SLOT_LIGHTS * sizeof(float));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->own_slot->now[slot][R2D_SKELETON_SLOT_LIGHTS],
                   .src = pose->slots[slot].dark,
                   .bytes = (R2D_SKELETON_SLOT_CHANNELS - R2D_SKELETON_SLOT_LIGHTS) * sizeof(float));
        args->own_slot->tinted[slot] = (own->given >> REDDO2D_SLOT_DARK) & 1u;
        // a blend is a code of REDDO2D_BLEND_*, a small whole number
        args->own_slot->blend[slot] = (unsigned int)own->value[REDDO2D_SLOT_BLEND];
    }
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        args->own_slot->owners[at] = args->skeleton->attachments[at].slot;
    }
    args->own_slot->count = args->skeleton->count.slots;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_slot_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_slot_read(&own);
}

void skeleton_call_slot_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->state->picked->slot_picked == REDDO2D_NONE) && !args->state->panes->pane[R2D_SKELETON_PANE_SLOT_COLOR].open)
    {
        return;
    }
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SLOT_MARKS] = {placed ? marks.serial : 0ULL,
                                                 editor->mode,
                                                 skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                 args->state->play->span.first,
                                                 args->state->skins->serial,
                                                 args->own_slot->serial,
                                                 args->state->play->span.frames};
    if (args->state->play->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_slot->marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_slot->marks, .src = seen, .bytes = sizeof(seen));
    args->own_slot->count = 0u;
    if (placed)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){
                skeleton_call_slot_read_used,
                &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics, .own_slot = args->own_slot},
                NULL}});
    }
}
