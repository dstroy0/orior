// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_view.c: the calls of the view on the view and its fields
#include "skeleton_call.h"

// the count of the sliders of each pane whose numbers take a text, in the order of the panes
static const unsigned int s_slider_counts[R2D_SKELETON_PANES] = {
    [R2D_SKELETON_PANE_PREVIEW] = R2D_SKELETON_PREVIEW_SLIDERS,
    [R2D_SKELETON_PANE_WEIGHTS] = R2D_SKELETON_WEIGHTS_SLIDERS,
    [R2D_SKELETON_PANE_MESH_TOOLS] = R2D_SKELETON_SOFT_SLIDERS,
    [R2D_SKELETON_PANE_PLAYBACK] = R2D_SKELETON_PLAYBACK_SLIDERS,
    [R2D_SKELETON_PANE_GHOSTING] = R2D_SKELETON_GHOST_SLIDERS,
    [R2D_SKELETON_PANE_EXPORT] = 1u,
    [R2D_SKELETON_PANE_AUDIO] = 1u,
};

void skeleton_call_toasted(const SkeletonCallCfg *args)
{
    EMBED_CALL(r2d_skeleton_toast.put, R2dSkeletonToastCfg, .toast = args->toast, .shown = args->own_toast);
}

int skeleton_call_opened_called(const SkeletonCallCfg *args)
{
    if (skeleton_read_skeleton_tab_at(&(SkeletonReadCfg){.state = args->state, .key = args->args_read->key}) !=
        R2D_SKELETON_EDITOR_TABS)
    {
        return 1;
    }
    if ((*args->own_tab_count) == R2D_SKELETON_EDITOR_TABS)
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_tabs[(*args->own_tab_count)], .src = args->args_read->key,
               .cap = NAME_MAX_LEN);
    (*args->own_tab_count) += 1u;
    return 1;
}

void skeleton_call_adjust_skeleton_used(const SkeletonCallCfg *args)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)args->context;
    SkeletonAdjustMove *const move = (SkeletonAdjustMove *)text->context;
    R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    if (move->begun)
    {
        skeleton_call_keys_body_taken(&(SkeletonCallCfg){.state = args->state,
                                                         .own_keys_take = args->own_keys_take,
                                                         .skeleton = args->skeleton,
                                                         .context = args->context});
        EMBED_CALL(r2d_skeleton_take.kept, R2dSkeletonTakeCfg, .take_read = take, .kept = args->own_adjust_kept);
    }
    EMBED_CALL(r2d_skeleton_take.restored, R2dSkeletonTakeCfg, .take = take, .kept_read = args->own_adjust_kept);
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    move->adjusted =
        (take->fps > 0.0) && (animation != REDDO2D_NONE) &&
        EMBED_CALL(r2d_skeleton_take.adjusted, R2dSkeletonTakeCfg, .take = take, .skeleton = args->skeleton,
                   .animation = animation, .set = move->set, .tool = args->state->tools->tool);
}

void skeleton_call_adjust_skeleton_used_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_adjust_skeleton_used(&own);
}

void skeleton_call_adjust_text_read(const SkeletonCallCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->args->text, .length = args->args->length,
                     .use = skeleton_text_use,
                     .context = &(SkeletonTextUse){skeleton_call_adjust_skeleton_used_used,
                                                   &(SkeletonCallCfg){.state = args->state,
                                                                      .own_adjust_kept = args->own_adjust_kept,
                                                                      .own_keys_take = args->own_keys_take},
                                                   (void *)args->args},
                     .owner = g_skeleton_owner);
}

void skeleton_call_adjust_text_read_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_adjust_text_read(&own);
}

int skeleton_call_clip_copied_called(const SkeletonCallCfg *args)
{
    (void)args->args_read;
    if (!skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}) ||
        !EMBED_CALL(r2d_skeleton_take.copied, R2dSkeletonTakeCfg,
                    .take_read = skeleton_work_keys_take(
                        &(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take}),
                    .clip = args->own_clipboard))
    {
        return 0;
    }
    // a paste takes the last copy, of keys or of transforms
    skeleton_work_transforms_dropped(&(SkeletonWorkCfg){.state = args->state, .own_transforms = args->own_transforms});
    skeleton_call_toasted(&(SkeletonCallCfg){.state = args->state,
                                             .own_toast = args->own_toast,
                                             .toast = &(R2dSkeletonToast){.action = "Copy",
                                                                          .things = {"Keys", NULL},
                                                                          .counts = {args->own_clipboard->count, 0u}}});
    return 1;
}

void skeleton_call_clip_put(const SkeletonCallCfg *args)
{
    ClipPasteRead *const read = (ClipPasteRead *)args->context;
    unsigned int alone[2] = {skeleton_read_sheet_record_found(&(SkeletonReadCfg){
                                 .state = args->state, .skeleton = args->skeleton, .name = args->state->dopesheet->sheet_selected}),
                             REDDO2D_NONE};
    // the attachment is of a kind after that of its `slot`, and thus the two are in order
    const unsigned int held = (alone[0] != REDDO2D_NONE) ? 1u : 0u;
    alone[held] =
        skeleton_read_attachment_held(&(SkeletonReadCfg){.state = args->state})
            ? skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->state->picked->attachment_row})
            : REDDO2D_NONE;
    const unsigned int count = held + ((alone[held] != REDDO2D_NONE) ? 1u : 0u);
    const int several = read->count > 1u;
    read->made = EMBED_CALL(
        r2d_skeleton_take.pasted, R2dSkeletonTakeCfg,
        .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take}),
        .clip_read = args->state->clipboard, .skeleton = args->skeleton, .seconds = read->start,
        .nodes_read = several ? read->nodes : alone, .nodes_count = several ? read->count : count,
        .owner = g_skeleton_owner);
}

void skeleton_call_clip_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_clip_put(&own);
}

unsigned int skeleton_call_compensated(const SkeletonCallCfg *args)
{
    // a word lights only where its option is on
    return args->state->compensate->applied & skeleton_read_compensating(&(SkeletonReadCfg){.state = args->state});
}

int skeleton_call_grabbed_called(const SkeletonCallCfg *args)
{
    SkeletonDragRead read = {
        args->args_read->x, args->args_read->y, args->args_read->grip, args->args_read->line, 0, 0};
    skeleton_read_handle_placed(&(SkeletonReadCfg){.state = args->state, .x_out = &read.x, .y_out = &read.y});
    args->own_drag->held = 0;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args_read->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_drag_skeleton_posed_used,
                                      &(SkeletonCallCfg){.state = args->state,
                                                         .own_bones = args->own_bones,
                                                         .own_bones_vertices = args->own_bones_vertices,
                                                         .own_physics = args->own_physics,
                                                         .own_chain = args->own_chain,
                                                         .own_drag = args->own_drag},
                                      &read}});
    args->own_drag->held = read.begun;
    args->own_drag->chained = read.chained;
    args->own_drag->written = 0;
    args->own_drag->x = read.x;
    args->own_drag->y = read.y;
    return read.begun;
}

R2dSkeletonFolds skeleton_call_folds_taken(const SkeletonCallCfg *args)
{
    return EMBED_CALL(r2d_skeleton_tree_fold.taken, R2dSkeletonTreeFoldCfg, .rows_read = args->state->tree->tree,
                      .count = args->state->tree->rows, .owner = g_skeleton_owner);
}

void skeleton_call_offset_restored(const SkeletonCallCfg *args)
{
    if (args->own_keys_take->wrapped != 0)
    {
        EMBED_CALL(r2d_skeleton_take.restored, R2dSkeletonTakeCfg, .take = args->own_keys_take,
                   .kept_read = args->state->offset_kept);
    }
}

int skeleton_call_offset_wrapped(const SkeletonCallCfg *args)
{
    unsigned int start = 0u;
    unsigned int end = 0u;
    const int ranged =
        skeleton_read_loop_range(&(SkeletonReadCfg){.state = args->state, .start_out = &start, .end_out = &end}) &&
        (args->own_keys_take->fps > 0.0);
    const double fps = (args->own_keys_take->fps > 0.0) ? args->own_keys_take->fps : 1.0;
    // a frame of an animation is far inside the places of a double
    return EMBED_CALL(r2d_skeleton_take.offset, R2dSkeletonTakeCfg, .take = args->own_keys_take, .shift = args->shift,
                      .loop_from = ranged ? ((double)start / fps) : 0.0, .loop_to = ranged ? ((double)end / fps) : 0.0,
                      .owner = g_skeleton_owner);
}

unsigned long long skeleton_call_deadline_ms_called(const SkeletonCallCfg *args)
{
    (void)args->args_read;
    const SkeletonEditor *const editor = args->state->editor;
    const int plays =
        (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->playing != 0) && (args->state->play->span.frames != 0u);
    // the poses between two frames come before the next frame
    const int between = plays && skeleton_read_playback_between(&(SkeletonReadCfg){.state = args->state}) &&
                        (args->state->playback->next_ms < args->state->play->due_ms);
    const unsigned long long played = plays ? (between ? args->state->playback->next_ms : args->state->play->due_ms) : 0ULL;
    const unsigned long long previewed = skeleton_read_preview_deadline(&(SkeletonReadCfg){.state = args->state});
    // the sounds of a play that stopped end at once, and the time 1 is long past
    const int sounds = !plays && EMBED_CALL(r2d_skeleton_audio.sounding, R2dSkeletonAudioCfg, .event = 0u);
    const unsigned long long times[9] = {
        played,
        previewed,
        EMBED_CALL(r2d_skeleton_glide.deadline, R2dSkeletonGlideCfg, .glide_read = args->state->glide),
        skeleton_read_event_deadline(&(SkeletonReadCfg){.state = args->state}),
        skeleton_read_picture_deadline(&(SkeletonReadCfg){.state = args->state}),
        skeleton_read_outline_deadline(&(SkeletonReadCfg){.state = args->state}),
        sounds ? 1ULL : 0ULL,
        EMBED_CALL(r2d_skeleton_toast.deadline, R2dSkeletonToastCfg, .shown_read = args->state->toast),
        plays ? 0ULL : skeleton_call_physics_deadline(args)};
    return EMBED_CALL(r2d_skeleton_play.soonest, R2dSkeletonPlayCfg, .times_read = times, .count = 9u);
}

const R2dSkeletonPosition *skeleton_call_positions(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const int shows = placed && args->state->viewport->framed && !args->state->play->playing && (args->state->shape->shape != 0u) &&
                      (args->state->shape->shape_type == REDDO2D_ATTACHMENT_PATH);
    const unsigned long long seen[POSITION_MARKS] = {
        shows ? 1ULL : 0ULL, shows ? marks.serial : 0ULL,
        editor->mode,        skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
        args->state->shape->shape,       args->state->skins->serial,
        args->state->viewport->pose_serial, args->state->play->span.frames};
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_position->marks, .bytes = sizeof(seen)) != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_position->marks, .src = seen, .bytes = sizeof(seen));
        args->own_position->count = 0u;
        if (shows)
        {
            skeleton_text_used(
                &(SkeletonTextCfg){.key = editor->key,
                                   .use = skeleton_text_use,
                                   .context = &(SkeletonTextUse){skeleton_call_position_handles_read_used,
                                                                 &(SkeletonCallCfg){.state = args->state,
                                                                                    .own_physics = args->own_physics,
                                                                                    .own_position = args->own_position},
                                                                 NULL}});
        }
    }
    *args->count_out = args->own_position->count;
    return args->own_position->handles;
}

unsigned int skeleton_call_select_found_called(const SkeletonCallCfg *args)
{
    SkeletonSelects *const selects = args->own_selects;
    selects->again = NULL;
    if (args->args_read->at < R2D_SKELETON_SELECT_GROUPS)
    {
        selects->again = &selects->groups[args->args_read->at];
        return skeleton_read_selects_row(&(SkeletonReadCfg){.state = args->state, .select = selects->again});
    }
    SkeletonSelect now;
    skeleton_call_selects_read(&(SkeletonCallCfg){.state = args->state, .select = &now});
    const int back = args->args_read->at == R2D_SKELETON_SELECT_BACK;
    // with no selection on, a step back gives the last one
    unsigned int at = selects->at + ((back && (now.id == 0ULL)) ? 1u : 0u);
    unsigned int row = REDDO2D_NONE;
    while ((row == REDDO2D_NONE) && (back ? (at > 1u) : (at < selects->count)))
    {
        at = back ? (at - 1u) : (at + 1u);
        row = skeleton_read_selects_row(&(SkeletonReadCfg){.state = args->state, .select = &selects->history[at - 1u]});
    }
    if (row != REDDO2D_NONE)
    {
        selects->at = at;
        selects->again = &selects->history[at - 1u];
    }
    return row;
}

unsigned int skeleton_call_properties(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int foldered = skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state});
    const int filed = args->state->picked->file_row < args->state->tree->rows;
    return EMBED_CALL(
        r2d_skeleton_properties.shown, R2dSkeletonPropertiesCfg, .setup = editor->mode == R2D_SKELETON_EDITOR_SETUP,
        .shaped = (args->state->shape->shape != 0u) && !skeleton_read_mesh_shaped(&(SkeletonReadCfg){.state = args->state}) &&
                  (args->state->shape->shape_type != REDDO2D_ATTACHMENT_REGION),
        .shape_type = args->state->shape->shape_type, .foldered = foldered,
        .records = foldered ? args->state->tree->tree[args->state->picked->folder_row].records : 0u, .group = args->state->picked->group_picked,
        .files = skeleton_read_files_offered(&(SkeletonReadCfg){.state = args->state}), .filed = filed,
        .sound = filed && (args->state->tree->tree[args->state->picked->file_row].kind == REDDO2D_TREE_SOUND),
        .parents_image = skeleton_read_image_parents(&(SkeletonReadCfg){.state = args->state}),
        .event = args->state->picked->event_picked != REDDO2D_NONE, .slot = args->state->picked->slot_picked != REDDO2D_NONE,
        .adding = args->state->picked->skin_adding, .animation = skeleton_call_animation_led(args),
        .skin = args->state->picked->skin_row != REDDO2D_NONE,
        .parents = skeleton_read_parent_shown(&(SkeletonReadCfg){.state = args->state}),
        .meshed = skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) != R2D_SKELETON_MESH_NONE,
        .skinned = editor->skin != REDDO2D_NONE,
        .linked = skeleton_read_link_held(&(SkeletonReadCfg){.state = args->state}), .under = args->state->picked->link_under,
        .bone = skeleton_read_new_offered(&(SkeletonReadCfg){.state = args->state}));
}

void skeleton_call_order_followed(const SkeletonCallCfg *args)
{
    EMBED_CALL(r2d_skeleton_transform_copy.ordered, R2dSkeletonTransformCopyCfg, .shape = args->state->shape->shape,
               .picks = args->state->shape->vertex_picks, .order_out = args->own_transforms_order);
}

void skeleton_call_panes_raised_called(const SkeletonCallCfg *args)
{
    unsigned int place = 0u;
    while ((place < R2D_SKELETON_PANES) && (args->own_panes->order[place] != args->args_read->at))
    {
        place += 1u;
    }
    for (; (place + 1u) < R2D_SKELETON_PANES; place += 1u)
    {
        args->own_panes->order[place] = args->own_panes->order[place + 1u];
        args->own_panes->order[place + 1u] = args->args_read->at;
    }
}

void skeleton_call_pane_opened(const SkeletonCallCfg *args)
{
    args->own_panes->pane[args->pane].open = 1;
    skeleton_call_panes_raised_called(&(SkeletonCallCfg){
        .state = args->state, .own_panes = args->own_panes, .args_read = &(R2dSkeletonEditorCfg){.at = args->pane}});
}

int skeleton_call_panes_placed_called(const SkeletonCallCfg *args)
{
    if (args->own_panes->held == 0u)
    {
        return 0;
    }
    R2dSkeletonPane *const pane = &args->own_panes->pane[args->own_panes->held - 1u];
    pane->place[0] = args->args_read->x;
    pane->place[1] = args->args_read->y;
    pane->placed = 1;
    return 1;
}

unsigned int skeleton_call_slider_pane(const SkeletonCallCfg *args)
{
    const unsigned int pane = args->at / R2D_SKELETON_PANE_SLIDERS;
    *args->place_out = args->at % R2D_SKELETON_PANE_SLIDERS;
    const int held = (pane < R2D_SKELETON_PANES) && (*args->place_out < s_slider_counts[pane]);
    return held ? pane : R2D_SKELETON_PANES;
}
