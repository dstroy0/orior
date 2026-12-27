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
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * EMBED_SIZEOF(Reddo2dPose), g_skeleton_owner);
    if (poses == EMBED_NULL)
    {
        return;
    }
    skeleton_work_posed(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .pose_out = &poses[0]});
    unsigned int changed[REDDO2D_BONES] = {0u};
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    Reddo2dPoseValues values[REDDO2D_BONES];
    values[read->bone] = poses[0].bones[read->bone].local;
    picks[read->bone / 64u] = 1ULL << (read->bone % 64u);
    if (EMBED_CALL(reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                   .values_read = values, .options = read->options, .changed_out = changed) != 0u)
    {
        args->owns->bone_set->count = 0u;
        args->owns->bone_set->items = 0u;
        args->owns->bone_set->rode = read->rode;
        args->owns->bone_set->line = read->line;
        EMBED_CALL(r2d_skeleton_bone_change.compensated, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = poses, .set_read = args->owns->bone_set, .picks_read = picks,
                   .changed_read = changed, .options = read->options, .attachment = read->attachment,
                   .vertices_out = args->owns->slot_vertices);
        args->owns->bone_set->rode = EMBED_NULL;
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
    Reddo2dPose *const pose = (constraint < args->skeleton->count.constraints)
                                  ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                                        .state = args->state, .owns = args->owns, .skeleton = args->skeleton})
                                  : EMBED_NULL;
    if (pose == EMBED_NULL)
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
    R2dTextMarks marks;
    const int placed = (editor->key[0] != '\0') && r2d_text_marks(editor->key, &marks);
    const unsigned long long seen[CONSTRAINT_MARKS] = {placed ? marks.serial : 0ULL,
                                                       editor->mode,
                                                       skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                       args->state->picked->constraint_picked,
                                                       args->owns->constraint->serial,
                                                       args->state->skins->serial,
                                                       args->state->play->span.frames};
    if (args->state->play->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->owns->constraint->marks,
                    .bytes = EMBED_SIZEOF(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->constraint->marks, .src = seen, .bytes = EMBED_SIZEOF(seen));
    R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    *read = (R2dSkeletonConstraintRead){.constraint = args->state->picked->constraint_picked};
    args->owns->constraint->row_count = 0u;
    if (placed && (args->state->picked->constraint_picked != REDDO2D_NONE))
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_constraint_read_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, read}});
    }
    const unsigned int count = read->found
                                   ? EMBED_CALL(r2d_skeleton_constraint_rule.ruled, R2dSkeletonConstraintRuleCfg,
                                                .read_from = read, .rules_out = args->owns->constraint->rows)
                                   : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonConstraintRule *const rule = args->owns->constraint->rows[at];
        // a value of a constraint is far inside the range of a float
        const float number = (float)EMBED_CALL(r2d_skeleton_constraint_rule.number, R2dSkeletonConstraintRuleCfg,
                                               .rule = rule, .read_from = read);
        EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = number, .places = R2D_CONSTRAINT_PLACES,
                   .text_out = args->owns->constraint->texts[at]);
    }
    args->owns->constraint->row_count = count;
    for (unsigned int at = 0u; read->found && (at < R2D_SKELETON_GRID_FIELDS); at += 1u)
    {
        const unsigned int line = at / R2D_SKELETON_GRID_NUMBERS;
        const unsigned int number = at % R2D_SKELETON_GRID_NUMBERS;
        const int wired = EMBED_CALL(r2d_skeleton_transform_grid.wired, R2dSkeletonTransformGridCfg,
                                     .grid_read = &read->grid, .from = line, .number = number);
        // a number with no wire shows no text
        args->owns->constraint->grid_texts[at][0] = '\0';
        if (wired)
        {
            EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = read->grid.numbers[line][number],
                       .places = R2D_CONSTRAINT_PLACES, .text_out = args->owns->constraint->grid_texts[at]);
        }
    }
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
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        skeleton_read_sequence_shown(&(SkeletonReadCfg){.state = args->state, .shown_out = args->shown_out});
        return;
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    const int found = read->constraint < REDDO2D_CONSTRAINTS;
    EMBED_CALL(r2d_skeleton_constraint_rule.rowed, R2dSkeletonConstraintRuleCfg,
               .rules_read = args->owns->constraint->rows, .rules = args->owns->constraint->row_count,
               .read_from = read, .texts = args->owns->constraint->texts,
               .grid_texts = args->owns->constraint->grid_texts, .links = args->owns->constraint->linked,
               .changed = found ? args->owns->constraint->changed[read->constraint] : 0u,
               .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
               .animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}),
               .switches = args->owns->physics->checks,
               .limited = (unsigned int)EMBED_CALL(r2d_skeleton_physics.limited, R2dSkeletonPhysicsCfg,
                                                   .state_read = args->owns->physics, .constraint = read->constraint),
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
    if (skeleton_call_sequence_offered(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return skeleton_read_sequence_text(&(SkeletonReadCfg){.state = args->state, .at = args->at});
    }
    skeleton_call_constraint_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const int numbered = (args->at < args->owns->constraint->row_count) &&
                         (args->owns->constraint->rows[args->at]->type == R2D_SKELETON_CONSTRAINT_NUMBER);
    return (numbered && !skeleton_read_constraint_locked(
                            &(SkeletonReadCfg){.state = args->state, .rule = args->owns->constraint->rows[args->at]}))
               ? args->owns->constraint->texts[args->at]
               : EMBED_NULL;
}

const char *skeleton_call_grid_text(const SkeletonCallCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    const int takes = read->found && (read->kind == REDDO2D_CONSTRAINT_TRANSFORM) &&
                      (args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP) && (args->at < R2D_SKELETON_GRID_FIELDS);
    return (takes && (args->owns->constraint->grid_texts[args->at][0] != '\0'))
               ? args->owns->constraint->grid_texts[args->at]
               : EMBED_NULL;
}

int skeleton_call_constraint_copied_called(const SkeletonCallCfg *args)
{
    skeleton_call_constraint_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    args->owns->copied->held = args->args_read->on && read->found;
    if (args->owns->copied->held)
    {
        args->owns->copied->kind = read->kind;
        args->owns->copied->grid = read->grid;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->copied->values, .src = read->values,
                   .bytes = EMBED_SIZEOF(read->values));
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .owns = args->owns,
            .toast = &(R2dSkeletonToast){.action = "Copy", .things = {"Constraints", EMBED_NULL}, .counts = {1u, 0u}}});
    }
    return args->owns->copied->held;
}

unsigned int skeleton_call_constraint_noted_called(const SkeletonCallCfg *args)
{
    if ((args->args_read->at >= args->state->tree->rows) ||
        (args->args_read->to >= args->state->tree->tree[args->args_read->at].note_count))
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
    args->owns->event->key_count = 0u;
    args->owns->event->serial += 1ULL;
    if ((args->state->play->playing != 0) || args->state->panes->pane[R2D_SKELETON_PANE_AUDIO].open)
    {
        // the text can change while a play goes on, and while the Audio pane shows the keys
        skeleton_call_event_audio_read(
            &(SkeletonCallCfg){.state = args->state, .skeleton = args->skeleton, .context = EMBED_NULL});
    }
    args->owns->event->key_count =
        EMBED_CALL(r2d_skeleton_timeline_key.read, R2dSkeletonTimelineKeyCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .timeline = REDDO2D_TIMELINE_EVENT, .keys = args->owns->event->keys,
                   .count = R2D_SKELETON_EDITOR_SHEET_KEYS, .owner = g_skeleton_owner);
    for (unsigned int at = 0u; at < args->owns->event->key_count; at += 1u)
    {
        const Reddo2dDopesheetRow row = {
            .kind = REDDO2D_DOPESHEET_TIMELINE,
            .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, args->owns->event->keys[at].target),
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
        args->owns->event->keys[at].value = named ? 1u : 0u;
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
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .event = args->event});
    if (args->read_out_out->found && (change != EMBED_NULL) &&
        skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}))
    {
        args->read_out_out->values = change->values;
    }
    return args->read_out_out->found;
}

void skeleton_call_event_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dTextMarks marks;
    const int placed = (editor->key[0] != '\0') && r2d_text_marks(editor->key, &marks);
    const unsigned long long seen[EVENT_MARKS] = {placed ? marks.serial : 0ULL,
                                                  editor->mode,
                                                  skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                  args->state->picked->event_picked,
                                                  args->owns->event->serial,
                                                  args->state->play->span.frames};
    if (args->state->play->playing || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->owns->event->marks,
                                                  .bytes = EMBED_SIZEOF(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->event->marks, .src = seen, .bytes = EMBED_SIZEOF(seen));
    args->owns->event->read.found = 0;
    if (placed && (args->state->picked->event_picked != REDDO2D_NONE))
    {
        (void)skeleton_call_event_taken(&(SkeletonCallCfg){.state = args->state,
                                                           .owns = args->owns,
                                                           .event = args->state->picked->event_picked,
                                                           .read_out_out = &args->owns->event->read});
    }
    for (unsigned int at = 0u; at < REDDO2D_EVENT_VALUES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(args->owns->event->texts[at], R2D_SKELETON_FIELD_BYTES);
        statement_value_put(&line, args->owns->event->read.found ? args->owns->event->read.values.amounts[at] : 0.0);
        (void)mmgr_line_finish(&line);
    }
}

void skeleton_call_event_shown(const SkeletonCallCfg *args)
{
    skeleton_call_event_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    *args->shown_out_out =
        (R2dSkeletonEventShown){.offered = args->owns->event->read.found && args->owns->event->read.values.whole};
    args->shown_out_out->audible = args->owns->event->read.audio[0] != '\0';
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
        args->shown_out_out->names[at] = args->owns->event->names[at];
    }
}

const char *skeleton_call_event_text(const SkeletonCallCfg *args)
{
    R2dSkeletonEventShown shown;
    skeleton_call_event_shown(&(SkeletonCallCfg){.state = args->state, .owns = args->owns, .shown_out_out = &shown});
    const int locked = shown.locked || ((args->field == R2D_SKELETON_EVENT_AUDIO) && shown.audio_locked);
    return (shown.offered && !locked && (args->field < R2D_SKELETON_EVENT_FIELDS)) ? shown.texts[args->field]
                                                                                   : EMBED_NULL;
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
                                                         &(SkeletonCallCfg){.state = args->state}, EMBED_NULL}});
}

void skeleton_call_separate_cleared(const SkeletonCallCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->separate, .val = 0,
               .bytes = EMBED_SIZEOF((*args->owns->separate)));
}

void skeleton_call_separate_skeleton_used(const SkeletonCallCfg *args)
{
    SeparatePress *const press = (SeparatePress *)args->context;
    R2dSkeletonTake *const take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    press->changed =
        (take->fps > 0.0) && (animation != REDDO2D_NONE) &&
        EMBED_CALL(r2d_skeleton_take.separated, R2dSkeletonTakeCfg, .take = take, .skeleton = args->skeleton,
                   .animation = animation, .bones_read = press->picks, .tool = press->tool, .slots_read = press->slots,
                   .separate = press->separate, .owner = g_skeleton_owner);
}

void skeleton_call_separate_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_separate_skeleton_used(&own);
}

int skeleton_call_separate_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    (void)skeleton;
    const SeparatePress *const press = (const SeparatePress *)context;
    const unsigned int kind = REDDO2D_SKELETON_KIND(key->target);
    const unsigned int place = REDDO2D_SKELETON_INDEX(key->target);
    const int colored = (kind == REDDO2D_SKELETON_SLOT) && (key->timeline >= REDDO2D_TIMELINE_RGBA) &&
                        (key->timeline <= REDDO2D_TIMELINE_RGB2) &&
                        EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = press->slots,
                                   .words = R2D_SKELETON_SLOT_WORDS, .at = place);
    const int moves =
        (kind == REDDO2D_SKELETON_BONE) &&
        (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline) == press->tool) &&
        EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = press->picks,
                   .words = REDDO2D_POSE_BONE_WORDS, .at = place);
    return colored || moves;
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
    R2dTextMarks marks;
    const int held = skeleton_read_attachment_held(&(SkeletonReadCfg){.state = args->state}) &&
                     (args->state->picked->constraint_picked == REDDO2D_NONE);
    const unsigned int row_line = held ? args->state->tree->tree[args->state->picked->attachment_row].line : 0u;
    const int placed = (editor->key[0] != '\0') && r2d_text_marks(editor->key, &marks);
    const unsigned long long seen[SEQUENCE_MARKS] = {placed ? marks.serial : 0ULL,
                                                     editor->mode,
                                                     skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                     row_line,
                                                     args->owns->sequence->serial,
                                                     args->state->skins->serial,
                                                     args->state->play->span.frames};
    // a play shows a new frame each few milliseconds, and the properties follow it as it stops
    const int plays = args->state->play->playing && (row_line == args->owns->sequence->read.row_line);
    if (plays || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->owns->sequence->marks,
                             .bytes = EMBED_SIZEOF(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->sequence->marks, .src = seen, .bytes = EMBED_SIZEOF(seen));
    R2dSkeletonSequenceRead *const read = &args->owns->sequence->read;
    *read = (R2dSkeletonSequenceRead){.row_line = row_line, .keyer = REDDO2D_NONE};
    args->owns->sequence->row_count = 0u;
    if (placed && (row_line != 0u))
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = editor->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_sequence_read_used,
                                                             &(SkeletonCallCfg){.state = args->state}, read}});
    }
    args->owns->sequence->row_count =
        EMBED_CALL(r2d_skeleton_sequence.rows, R2dSkeletonSequenceCfg, .read = read,
                   .animates = skeleton_read_sequence_animates(&(SkeletonReadCfg){.state = args->state}),
                   .rows_out = args->owns->sequence->rows);
    for (unsigned int at = 0u; at < args->owns->sequence->row_count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_sequence.text, R2dSkeletonSequenceCfg, .read = read,
                   .animates = skeleton_read_sequence_animates(&(SkeletonReadCfg){.state = args->state}),
                   .row = args->owns->sequence->rows[at], .text_out = args->owns->sequence->texts[at]);
    }
}

int skeleton_call_sequence_offered(const SkeletonCallCfg *args)
{
    skeleton_call_sequence_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    return args->owns->sequence->row_count != 0u;
}

void skeleton_call_slot_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    for (unsigned int slot = 0u; slot < args->skeleton->count.slots; slot += 1u)
    {
        const Reddo2dSlot *const own = &args->skeleton->slots[slot];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->slot->now[slot], .src = pose->slots[slot].color,
                   .bytes = R2D_SKELETON_SLOT_LIGHTS * EMBED_SIZEOF(float));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->owns->slot->now[slot][R2D_SKELETON_SLOT_LIGHTS],
                   .src = pose->slots[slot].dark,
                   .bytes = (R2D_SKELETON_SLOT_CHANNELS - R2D_SKELETON_SLOT_LIGHTS) * EMBED_SIZEOF(float));
        args->owns->slot->tinted[slot] = (own->given >> REDDO2D_SLOT_DARK) & 1u;
        // a blend is a code of REDDO2D_BLEND_*, a small whole number
        args->owns->slot->blend[slot] = (unsigned int)own->value[REDDO2D_SLOT_BLEND];
    }
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        args->owns->slot->owners[at] = args->skeleton->attachments[at].slot;
    }
    args->owns->slot->count = args->skeleton->count.slots;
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
    if ((args->state->picked->slot_picked == REDDO2D_NONE) &&
        !args->state->panes->pane[R2D_SKELETON_PANE_SLOT_COLOR].open)
    {
        return;
    }
    R2dTextMarks marks;
    const int placed = (editor->key[0] != '\0') && r2d_text_marks(editor->key, &marks);
    const unsigned long long seen[SLOT_MARKS] = {placed ? marks.serial : 0ULL,
                                                 editor->mode,
                                                 skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                 args->state->play->span.first,
                                                 args->state->skins->serial,
                                                 args->owns->slot->serial,
                                                 args->state->play->span.frames};
    if (args->state->play->playing || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->owns->slot->marks,
                                                  .bytes = EMBED_SIZEOF(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->slot->marks, .src = seen, .bytes = EMBED_SIZEOF(seen));
    args->owns->slot->count = 0u;
    if (placed)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_slot_read_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, EMBED_NULL}});
    }
}
