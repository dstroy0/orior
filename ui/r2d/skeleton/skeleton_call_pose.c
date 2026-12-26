// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_pose.c: the calls of the view on the previews and the layers of the pose
#include "skeleton_call.h"

unsigned int skeleton_call_exports_row_led(const SkeletonCallCfg *args)
{
    const unsigned int row = skeleton_call_tree_row_one(args);
    const int shows = !args->state->picked->skin_adding && (row < args->state->tree->rows) &&
                      (args->state->tree->tree[row].exports != R2D_SKELETON_EXPORT_NONE);
    return shows ? row : args->state->tree->rows;
}

unsigned int skeleton_call_exports(const SkeletonCallCfg *args)
{
    const unsigned int row = skeleton_call_exports_row_led(args);
    return (row < args->state->tree->rows) ? args->state->tree->tree[row].exports : R2D_SKELETON_EXPORT_NONE;
}

void skeleton_call_playback_slid_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at >= R2D_SKELETON_PLAYBACK_SLIDERS)
    {
        return;
    }
    const int speeds = args->args_read->at == R2D_SKELETON_PLAYBACK_SPEED;
    const unsigned int most = speeds ? R2D_SKELETON_PLAYBACK_SPEED_MOST : R2D_SKELETON_PLAYBACK_FPS_MOST;
    const unsigned int low = (args->args_read->to < most) ? args->args_read->to : most;
    const unsigned int number = (low > 1u) ? low : 1u;
    args->owns->playback->slider = args->args_read->at + 1u;
    args->owns->playback->speed = speeds ? number : args->owns->playback->speed;
    args->owns->playback->fps = speeds ? args->owns->playback->fps : number;
}

unsigned int skeleton_call_physics_mode(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return EMBED_CALL(r2d_skeleton_physics.mode, R2dSkeletonPhysicsCfg, .state_read = args->state->physics,
                      .animates =
                          (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u));
}

int skeleton_call_physics_shown(const SkeletonCallCfg *args)
{
    return skeleton_call_physics_mode(args) == R2D_SKELETON_PHYSICS_CLOCK;
}

int skeleton_call_physics_waits(const SkeletonCallCfg *args)
{
    return !skeleton_call_physics_shown(args) || args->state->compensate->held ||
           args->state->panes->pane[R2D_SKELETON_PANE_EXPORT].open;
}

int skeleton_call_physics_ticked(const SkeletonCallCfg *args)
{
    return !skeleton_call_physics_waits(args) && EMBED_CALL(r2d_skeleton_physics.ticked, R2dSkeletonPhysicsCfg,
                                                            .state = args->owns->physics, .now_ms = args->now_ms);
}

unsigned long long skeleton_call_physics_deadline(const SkeletonCallCfg *args)
{
    return skeleton_call_physics_waits(args)
               ? 0ULL
               : EMBED_CALL(r2d_skeleton_physics.deadline, R2dSkeletonPhysicsCfg, .state_read = args->state->physics);
}

void skeleton_call_highlight_pose_read(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->out_out_out->puts = editor->head.puts;
    args->out_out_out->poses = args->state->viewport->pose_serial;
    args->out_out_out->changes = args->state->changes->change_serial;
    args->out_out_out->skins = args->state->skins->serial;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->out_out_out->hidden, .src = args->state->hidden,
               .bytes = sizeof((*args->state->hidden)));
    args->out_out_out->mode = editor->mode;
    args->out_out_out->at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->out_out_out->first = args->state->play->span.first;
    args->out_out_out->frames = args->state->play->span.frames;
    args->out_out_out->outlines = args->state->viewport->outline_count;
    // a truth is 0 or 1
    args->out_out_out->imaged = (unsigned int)skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SHOW});
}

void skeleton_call_ghosts_slid_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at >= R2D_SKELETON_GHOST_SLIDERS)
    {
        return;
    }
    args->owns->ghosts->slider = args->args_read->at + 1u;
    skeleton_work_ghosts_number_put(
        &(SkeletonWorkCfg){.state = args->state,
                           .owns = args->owns,
                           .at = args->args_read->at,
                           .number_f32 = EMBED_CALL(r2d_skeleton_ghost.slid, R2dSkeletonGhostCfg,
                                                    .slider = args->args_read->at, .number = args->args_read->place)});
}

void skeleton_call_metrics_counted(const SkeletonCallCfg *args)
{
    (void)args->context;
    const SkeletonEditor *const editor = args->state->editor;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
    (void)EMBED_CALL(reddo2d_metrics.counted, Reddo2dMetricsCfg, .skeleton_read = args->skeleton, .pose_read = pose,
                     .outlines_read = args->state->viewport->outlines, .outlines = args->state->viewport->outline_count,
                     .places_read = args->state->viewport->outline_places,
                     .animation = animated ? skeleton_read_animation_found(
                                                 &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
                                           : REDDO2D_NONE,
                     .slots_read = args->owns->metrics->key.slots, .owner = g_skeleton_owner,
                     .counts_out = args->owns->metrics->shown.counts, .picked_out = args->owns->metrics->shown.picked);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_metrics_counted_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_metrics_counted(&own);
}

void skeleton_call_metrics_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (!args->state->panes->pane[R2D_SKELETON_PANE_METRICS].open)
    {
        return;
    }
    MetricsKey key = {.puts = editor->head.puts, .poses = args->state->viewport->pose_serial, .mode = editor->mode};
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u;
         skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) && (word < R2D_SKELETON_SLOT_WORDS);
         word += 1u)
    {
        key.slots[word] = args->state->picks->slot_picks[word];
        any |= key.slots[word];
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &args->owns->metrics->key, .bytes = sizeof(key)) == 0)
    {
        return;
    }
    args->owns->metrics->key = key;
    args->owns->metrics->shown = (R2dSkeletonMetricsShown){.picks = any != 0ULL};
    if (args->state->viewport->pose_sheet.pose_bake.cell != NULL)
    {
        skeleton_call_metrics_counted(&(SkeletonCallCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .skeleton = &args->state->viewport->pose_sheet.skeleton,
                                                         .context = NULL});
        return;
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = editor->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_metrics_counted_used,
                                      &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, NULL}});
}

void skeleton_call_exports_skeleton_used(const SkeletonCallCfg *args)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)args->context;
    SkeletonExports *const exports = (SkeletonExports *)text->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    for (unsigned int bone = 0u; (pose != NULL) && (bone < args->skeleton->count.bones); bone += 1u)
    {
        // the place of the box of a skeleton is far inside the range of a float
        pose->bones[bone].world_x += (float)args->skeleton->x;
        pose->bones[bone].world_y += (float)args->skeleton->y;
    }
    // with no active animation, the current one is the first, which animate mode shows (r2d_skeleton_editor_moded)
    const unsigned int active =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    const unsigned int first = (args->skeleton->count.animations != 0u) ? 0u : REDDO2D_NONE;
    // the text of a skeleton is under 64 MiB, and fits an unsigned int
    exports->started = EMBED_CALL(
        r2d_skeleton_exporter.started, R2dSkeletonExporterCfg, .key = exports->key, .again = exports->again,
        .preview = exports->preview, .text = text->text, .length = (unsigned int)text->length,
        .animation = (active != REDDO2D_NONE) ? active : first,
        .skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
        .pins_read = args->state->skins->pins.places, .pins = args->state->skins->pins.count, .pose_read = pose);
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_call_exports_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_exports_skeleton_used(&own);
}

void skeleton_call_exports_text_read(const SkeletonCallCfg *args)
{
    skeleton_text_read(
        &(SkeletonTextCfg){.key = args->state->editor->key,
                           .text = args->args->text,
                           .length = args->args->length,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_exports_skeleton_used_used,
                                                         &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                                         (void *)args->args}});
}

void skeleton_call_exports_text_read_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_exports_text_read(&own);
}

void skeleton_call_exporter_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (!args->state->panes->pane[R2D_SKELETON_PANE_EXPORT].open)
    {
        return;
    }
    const R2dSkeletonExporterShown shown = skeleton_read_exporter_shown(&(SkeletonReadCfg){.state = args->state});
    if (EMBED_CALL(r2d_skeleton_export_preview.due, R2dSkeletonExportPreviewCfg, .settings_read = shown.settings,
                   .puts = editor->head.puts, .poses = args->state->viewport->pose_serial,
                   .name = args->state->play->span.name, .skin = editor->skin,
                   .pins_read = args->state->skins->pins.places, .pins = args->state->skins->pins.count))
    {
        SkeletonExports exports = {.key = editor->key, .preview = 1};
        (void)EMBED_CALL(
            document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_call_exports_text_read_used,
            .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                          .context = &exports});
    }
}

int skeleton_call_pose_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const SkeletonKeysPut *const put = (const SkeletonKeysPut *)context;
    return EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps) ==
           put->place;
}

// The skeleton `skeleton` with the keys of its animation `animation` at the place of `put` alone, into `made`. The keys
// go into a temporary cell, which the caller gives back, and the animation into `alone`. NULL where the pool has no
// room
static Reddo2dKey *pose_frame_made(const Reddo2dSkeleton *skeleton, unsigned int animation, const SkeletonKeysPut *put,
                                   unsigned int count, Reddo2dSkeleton *made, Reddo2dAnimation *alone)
{
    Reddo2dKey *const keys =
        g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * sizeof(Reddo2dKey), g_skeleton_owner);
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int taken = 0u;
    for (unsigned int at = 0u; (keys != NULL) && (at < held->keys) && (taken < count); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (skeleton_call_pose_kept(put, skeleton, key))
        {
            keys[taken] = *key;
            taken += 1u;
        }
    }
    *alone = *held;
    alone->first_key = 0u;
    alone->keys = taken;
    *made = *skeleton;
    made->animations = alone;
    made->count.animations = 1u;
    made->keys = keys;
    made->count.keys = taken;
    return keys;
}

void skeleton_call_pose_text_keyed(const SkeletonCallCfg *args)
{
    SkeletonKeysPut *const put = (SkeletonKeysPut *)args->context;
    R2dSkeletonTake *const take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    // a put of a key looks at the keys of its frame, which are those of the take
    Reddo2dSkeleton frame;
    Reddo2dAnimation alone;
    Reddo2dKey *const keyed = (animation != REDDO2D_NONE)
                                  ? pose_frame_made(args->skeleton, animation, put, take->count, &frame, &alone)
                                  : NULL;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if ((pose != NULL) && (keyed != NULL))
    {
        skeleton_work_posed(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton, .pose_out = pose});
        unsigned int any = 0u;
        const R2dSkeletonKeyPutCfg keys = {.take = take,
                                           .skeleton = &frame,
                                           .animation = 0u,
                                           .whole = args->skeleton,
                                           .whole_animation = animation,
                                           .frame = args->state->play->at,
                                           .part = skeleton_read_part(&(SkeletonReadCfg){.state = args->state}),
                                           .pose = pose,
                                           .any = &any,
                                           .timelines = put->timelines,
                                           .places_read = put->lines,
                                           .count = put->lines_count};
        if (put->lines != NULL)
        {
            R2dSkeletonKeyPutCfg shown = keys;
            shown.skeleton = args->skeleton;
            shown.animation = animation;
            r2d_skeleton_key_put.lines(&shown);
        }
        const int kept = r2d_skeleton_key_put.bones(&keys) &&
                         skeleton_read_deform_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_visible_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_inherit_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_slot_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_drawn_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_event_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_constraint_put(&(SkeletonReadCfg){.state = args->state, .put = &keys}) &&
                         skeleton_read_sequence_put(&(SkeletonReadCfg){.state = args->state, .put = &keys});
        put->put = kept && (any != 0u);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if (keyed != NULL)
    {
        g_platform_guard->buf_release(keyed, g_skeleton_owner);
    }
}

void skeleton_call_pose_text_keyed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_pose_text_keyed(&own);
}

int skeleton_call_preview_animated_called(const SkeletonCallCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    const unsigned int track = preview->track;
    if (!preview->ready)
    {
        return 0;
    }
    const double mix = (double)preview->sliders[track][R2D_SKELETON_PREVIEW_MIX];
    if (skeleton_read_preview_animation(&(SkeletonReadCfg){.state = args->state, .track = track}) ==
        args->args_read->at)
    {
        return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = track,
                          .mix_duration = mix);
    }
    const unsigned int switches = preview->switches[track];
    // Hold Previous and Additive are not for track 0
    const unsigned int upper = (unsigned int)(track != 0u);
    return EMBED_CALL(reddo2d_state.set, Reddo2dStateCfg, .state = &preview->state,
                      .skeleton_read = &preview->sheet.skeleton, .track = track, .animation = args->args_read->at,
                      .loop = (switches >> R2D_SKELETON_PREVIEW_REPEAT) & 1u,
                      .hold_previous = upper & ((switches >> R2D_SKELETON_PREVIEW_HOLD) & 1u),
                      .additive = upper & ((switches >> R2D_SKELETON_PREVIEW_ADDITIVE) & 1u), .mix_duration = mix);
}

int skeleton_call_preview_valued_called(const SkeletonCallCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    static const float s_most[R2D_SKELETON_PREVIEW_SLIDERS] = {R2D_SKELETON_PREVIEW_SPEED_MOST,
                                                               R2D_SKELETON_PREVIEW_MIX_MOST, 1.0f};
    if (args->args_read->at >= R2D_SKELETON_PREVIEW_SLIDERS)
    {
        return 0;
    }
    const unsigned int track = preview->track;
    const float value = arith_clamp_f32(args->args_read->place, 0.0f, s_most[args->args_read->at]);
    preview->sliders[track][args->args_read->at] = value;
    preview->state.tracks[track].speed = preview->sliders[track][R2D_SKELETON_PREVIEW_SPEED];
    preview->state.tracks[track].alpha = preview->sliders[track][R2D_SKELETON_PREVIEW_ALPHA];
    preview->slider = args->args_read->at + 1u;
    return 1;
}

void skeleton_call_preview_sheet_begun(const SkeletonCallCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->args->length < R2D_SHEETS_TEXT)
    {
        // the length is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
        preview->ready =
            EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->args->text,
                       .length = (unsigned int)args->args->length, .folder = folder, .sheet = &preview->sheet,
                       .owner = g_skeleton_owner, .line_out = &line, .step_out = &step,
                       .missing = skeleton_read_missing(&(SkeletonReadCfg){.state = args->state}),
                       .culled = skeleton_read_culled(&(SkeletonReadCfg){.state = args->state})) == REDDO2D_READ;
    }
}

void skeleton_call_preview_sheet_begun_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_preview_sheet_begun(&own);
}

void skeleton_call_preview_read(const SkeletonCallCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    const SkeletonEditor *const editor = args->state->editor;
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = preview->key, .other = editor->key, .cap = NAME_MAX_LEN);
    if ((preview->sheet.pose_bake.cell != NULL) && same && (preview->puts == editor->head.puts))
    {
        if (preview->ready && (args->owns->skins->previewed != args->owns->skins->serial))
        {
            skeleton_work_preview_posed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        }
        return;
    }
    // the names stay for the new skeleton, as the end of the pose bake ends the old one
    EMBED_CALL(r2d_skeleton_preview_name.kept, R2dSkeletonPreviewNameCfg, .state_read = &preview->state,
               .skeleton_read = preview->ready ? &preview->sheet.skeleton : NULL, .names = preview->names);
    skeleton_work_preview_sheet_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    preview->puts = editor->head.puts;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->key, .src = editor->key, .cap = NAME_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key,
                     .each = skeleton_call_preview_sheet_begun_used,
                     .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                                   .context = NULL});
    if (!preview->ready)
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_preview_name.found, R2dSkeletonPreviewNameCfg, .state = &preview->state,
               .skeleton_read = &preview->sheet.skeleton, .names_read = preview->names);
    skeleton_work_preview_posed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .physics = &preview->physics,
               .constraint = REDDO2D_NONE);
    preview->first = 0u;
}

int skeleton_call_previewed(const SkeletonCallCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    if (!args->state->panes->pane[R2D_SKELETON_PANE_PREVIEW].open || (args->now_ms < preview->due_ms))
    {
        return 0;
    }
    skeleton_call_preview_read(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    if (!preview->ready)
    {
        return 0;
    }
    // the time between two steps of a display is far inside a double
    const double delta = (preview->last_ms != 0ULL) ? ((double)(args->now_ms - preview->last_ms) / 1000.0) : 0.0;
    preview->last_ms = args->now_ms;
    preview->due_ms = args->now_ms + PREVIEW_STEP_MS;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_state.stepped, Reddo2dStateCfg, .state = &preview->state, .delta = delta);
    EMBED_CALL(reddo2d_state.applied, Reddo2dStateCfg, .state = &preview->state, .pose_read = &preview->setup,
               .pose = pose, .physics = &preview->physics);
    unsigned int line = 0u;
    (void)EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &preview->sheet, .pose_read = pose,
                     .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    const Reddo2dPoseBake *const pose_bake = &preview->sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    preview->frame =
        (R2dSheetFrame){.page = SKELETON_EDITOR_PREVIEW_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return 1;
}
