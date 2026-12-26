// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_act.h"

void skeleton_act_picture_changed(const SkeletonActCfg *args)
{
    args->own_picture->attachment = REDDO2D_NONE;
    args->own_picture->slot = REDDO2D_NONE;
    args->own_picture->drawn = 0;
    skeleton_due_put(args->own_due, SKELETON_DUE_FRAME_READ);
}

int skeleton_act_picture_followed(const SkeletonActCfg *args)
{
    const int ends = (args->own_picture->rest_ms != 0ULL) && (args->now_ms >= args->own_picture->rest_ms);
    if (ends)
    {
        args->own_picture->rest_ms = 0ULL;
        args->own_picture->showing = 1;
        skeleton_act_picture_changed(
            &(SkeletonActCfg){.state = args->state, .own_due = args->own_due, .own_picture = args->own_picture});
    }
    return ends;
}

void skeleton_act_picture_pointed_called(const SkeletonActCfg *args)
{
    const unsigned int node =
        args->args->on ? skeleton_read_picture_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at})
                       : REDDO2D_NONE;
    if (args->args->on && (node == args->own_picture->node))
    {
        args->own_picture->row = args->args->at;
        return;
    }
    const int viewed = skeleton_read_picture_viewed(&(SkeletonReadCfg){.state = args->state});
    const int tips =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_TOOLTIPS});
    args->own_picture->node = node;
    args->own_picture->row = args->args->at;
    args->own_picture->showing = args->own_picture->showing && args->args->on && tips;
    const int rests = tips && (node != REDDO2D_NONE) && !args->own_picture->showing;
    args->own_picture->rest_ms = rests ? (args->args->now_ms + PICTURE_REST_MS) : 0ULL;
    if (viewed || skeleton_read_picture_viewed(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_act_picture_changed(
            &(SkeletonActCfg){.state = args->state, .own_due = args->own_due, .own_picture = args->own_picture});
    }
}

int skeleton_act_picture_asked_called(const SkeletonActCfg *args)
{
    (void)args->args;
    if (args->own_picture->node == REDDO2D_NONE)
    {
        return 0;
    }
    args->own_picture->rest_ms = 0ULL;
    args->own_picture->showing = 1;
    skeleton_act_picture_changed(
        &(SkeletonActCfg){.state = args->state, .own_due = args->own_due, .own_picture = args->own_picture});
    return 1;
}

void skeleton_act_play_span_read(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->at == REDDO2D_NONE) ||
        !EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                    .at = args->at, .span_out = &args->own_play->span))
    {
        args->own_play->span = (R2dSheetSpan){0};
    }
}

int skeleton_act_playback_between_shown(const SkeletonActCfg *args)
{
    if (!skeleton_read_playback_between(&(SkeletonReadCfg){.state = args->state}) ||
        (args->now_ms < args->own_playback->next_ms))
    {
        return 0;
    }
    args->own_playback->part = EMBED_CALL(
        r2d_skeleton_play.part, R2dSkeletonPlayCfg, .due_ms = args->state->play->due_ms, .now_ms = args->now_ms,
        .whole_ms = skeleton_read_play_duration(&(SkeletonReadCfg){.state = args->state}), .at = args->state->play->at,
        .frames = args->state->play->span.frames, .loop = args->state->play->loop, .way = args->state->play->playing);
    args->own_playback->played = 1;
    args->own_playback->next_ms = args->now_ms + PLAYBACK_STEP_MS;
    skeleton_due_put(args->own_due, SKELETON_DUE_FRAME_READ);
    return 1;
}

int skeleton_act_playback_released_called(const SkeletonActCfg *args)
{
    const int rates = args->own_playback->slider == (R2D_SKELETON_PLAYBACK_FPS + 1u);
    args->own_playback->slider = 0u;
    if (!rates ||
        (args->own_playback->fps ==
         skeleton_read_playback_shown(&(SkeletonReadCfg){.state = args->state}).sliders[R2D_SKELETON_PLAYBACK_FPS]))
    {
        return 0;
    }
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->args->key, .cursor = &cursor);
    R2dSkeletonChangeRate rate = {.fps = (double)args->own_playback->fps};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_change.rate, .context = &rate, .run = &rate.run});
    if (skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &rate.run}) == 0u)
    {
        return 0;
    }
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = cursor.line + 1ULL});
    skeleton_due_put(args->own_due, SKELETON_DUE_TREE_READ);
    return 1;
}

void skeleton_act_pose_begun(const SkeletonActCfg *args)
{
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->args_each_text_length_cfg->length < R2D_SHEETS_TEXT)
    {
        // the length is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
        (void)EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->args_each_text_length_cfg->text,
                         .length = (unsigned int)args->args_each_text_length_cfg->length, .folder = folder,
                         .sheet = &args->own_viewport->pose_sheet, .owner = g_skeleton_owner, .line_out = &line,
                         .step_out = &step, .missing = skeleton_read_missing(&(SkeletonReadCfg){.state = args->state}),
                         .culled = skeleton_read_culled(&(SkeletonReadCfg){.state = args->state}));
    }
}

void skeleton_act_pose_begun_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonActCfg own = *(const SkeletonActCfg *)held->call;
    own.args_each_text_length_cfg = &text;
    skeleton_act_pose_begun(&own);
}

int skeleton_act_pose_sheet_drawn(const SkeletonActCfg *args)
{
    const Reddo2dSkeleton *const skeleton = &args->own_viewport->pose_sheet.skeleton;
    Reddo2dPose *const pose = skeleton_work_pose_shown_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = skeleton});
    if (pose == NULL)
    {
        return 0;
    }
    skeleton_work_picture_found(
        &(SkeletonWorkCfg){.state = args->state, .own_picture = args->own_picture, .skeleton = skeleton, .pose = pose});
    // the mesh of Edit Mesh shows also in a hidden `slot`
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    skeleton_read_mesh_posed(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton, .pose_out = pose});
    skeleton_edit_pose_bones_kept(&(SkeletonEditCfg){
        .state = args->state, .own_viewport = args->own_viewport, .skeleton = skeleton, .pose = pose});
    // the edges of the images draw first, as the pose bake then keeps the frame on show
    (void)skeleton_act_highlight_drawn(&(SkeletonActCfg){.state = args->state,
                                                         .own_highlight = args->own_highlight,
                                                         .own_viewport = args->own_viewport,
                                                         .pose_out = pose});
    // the outlines on show stay those of the attachments with no preview
    skeleton_read_picture_posed(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton, .pose_out = pose});
    unsigned int line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &args->own_viewport->pose_sheet, .pose_read = pose,
                   .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    skeleton_edit_picture_drawn(&(SkeletonEditCfg){.state = args->state,
                                                   .own_picture = args->own_picture,
                                                   .own_picture_pixels = args->own_picture_pixels,
                                                   .own_viewport = args->own_viewport});
    const Reddo2dPoseBake *const pose_bake = &args->own_viewport->pose_sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    args->own_viewport->posed_frame =
        (R2dSheetFrame){.page = SKELETON_EDITOR_POSED_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return answer == REDDO2D_READ;
}

int skeleton_act_pose_sheet_opened(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->own_viewport->pose_sheet.pose_bake.cell == NULL)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key,
                         .each = skeleton_act_mesh_text_used,
                         .context = &(SkeletonTextUse){.call = &(SkeletonActCfg){.state = args->state,
                                                                                 .own_mesh_text = args->own_mesh_text,
                                                                                 .own_physics = args->own_physics,
                                                                                 .own_viewport = args->own_viewport},
                                                       .context = NULL});
        args->own_viewport->posed_puts = editor->head.puts;
    }
    return args->own_viewport->pose_sheet.pose_bake.cell != NULL;
}

void skeleton_act_pose_bones_posed(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->own_viewport->pose_serial += 1ULL;
    args->own_viewport->posed =
        skeleton_act_pose_sheet_opened(&(SkeletonActCfg){.state = args->state,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_viewport = args->own_viewport}) &&
        skeleton_act_pose_sheet_drawn(&(SkeletonActCfg){.state = args->state,
                                                        .own_highlight = args->own_highlight,
                                                        .own_physics = args->own_physics,
                                                        .own_picture = args->own_picture,
                                                        .own_picture_pixels = args->own_picture_pixels,
                                                        .own_viewport = args->own_viewport});
    if (!args->own_viewport->posed)
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = editor->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_edit_pose_bones_put_used,
                                                             &(SkeletonEditCfg){.state = args->state,
                                                                                .own_physics = args->own_physics,
                                                                                .own_viewport = args->own_viewport},
                                                             NULL}});
    }
}

int skeleton_act_highlight_drawn(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    HighlightKey key;
    // the compare reads each byte, and so the bytes between the parts are clear too
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = sizeof(key));
    skeleton_call_highlight_pose_read(&(SkeletonCallCfg){.state = args->state, .out_out_out = &key.pose});
    key.hovered = args->own_highlight->hovered;
    const int chosen =
        skeleton_read_highlight_wanted(&(SkeletonReadCfg){.state = args->state}) &&
        EMBED_CALL(r2d_skeleton_highlight.chosen, R2dSkeletonHighlightCfg,
                   .outlines_read = args->own_viewport->outlines, .count = args->own_viewport->outline_count,
                   .lead = skeleton_read_highlight_lead(&(SkeletonReadCfg){.state = args->state}),
                   .hovered = args->own_highlight->hovered,
                   .picks_read = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state})
                                     ? args->state->picks->slot_picks
                                     : NULL,
                   .slots_out = key.slots);
    if (!chosen)
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .own_highlight = args->own_highlight});
        return 0;
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &args->own_highlight->key, .bytes = sizeof(key)) == 0)
    {
        return 0;
    }
    skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .own_highlight = args->own_highlight});
    R2dSkeletonGhostLayer layer = {0};
    EMBED_CALL(r2d_skeleton_highlight.laid, R2dSkeletonHighlightCfg, .outlines_read = args->own_viewport->outlines,
               .count = args->own_viewport->outline_count, .places_read = args->own_viewport->outline_places,
               .slots_read = key.slots, .width = editor->head.width, .height = editor->head.height,
               .layer_out = &layer);
    if ((layer.width == 0u) || (layer.height == 0u) ||
        !skeleton_work_highlight_layer_taken(
            &(SkeletonWorkCfg){.state = args->state, .own_highlight = args->own_highlight, .layer = &layer}))
    {
        return 0;
    }
    if (EMBED_CALL(r2d_skeleton_highlight.drawn, R2dSkeletonHighlightCfg, .sheet = &args->own_viewport->pose_sheet,
                   .pose = args->pose_out, .slots_read = key.slots, .hovered = args->own_highlight->hovered,
                   .layer = &layer, .owner = g_skeleton_owner))
    {
        args->own_highlight->layer = layer;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->own_highlight->key, .src = &key, .bytes = sizeof(key));
    }
    return 1;
}

int skeleton_act_ghosts_sheet_begun(const SkeletonActCfg *args)
{
    args->own_ghosts->sheeted = 1;
    return skeleton_act_pose_sheet_opened(&(SkeletonActCfg){.state = args->state,
                                                            .own_mesh_text = args->own_mesh_text,
                                                            .own_physics = args->own_physics,
                                                            .own_viewport = args->own_viewport});
}

int skeleton_act_ghosts_posed(const SkeletonActCfg *args)
{
    const Reddo2dSkeleton *const skeleton = &args->own_viewport->pose_sheet.skeleton;
    Reddo2dPose *const pose = skeleton_act_ghosts_sheet_begun(&(SkeletonActCfg){.state = args->state,
                                                                                .own_ghosts = args->own_ghosts,
                                                                                .own_mesh_text = args->own_mesh_text,
                                                                                .own_physics = args->own_physics,
                                                                                .own_viewport = args->own_viewport})
                                  ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner)
                                  : NULL;
    if (pose == NULL)
    {
        return 0;
    }
    skeleton_work_pose_animated(&(SkeletonWorkCfg){
        .state = args->state,
        .skeleton = skeleton,
        .pose_out = pose,
        .animation = (skeleton->fps > 0.0)
                         ? skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton})
                         : REDDO2D_NONE,
        .frame_f64 = (double)args->frame});
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    const int boned = skeleton_read_ghosts_boned(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int slot = 0u; boned && (slot < skeleton->count.slots); slot += 1u)
    {
        const unsigned int bone = skeleton->slots[slot].bone % REDDO2D_BONES;
        const int own = ((args->own_ghosts->bones[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL;
        pose->slots[slot].attachment = own ? pose->slots[slot].attachment : REDDO2D_NONE;
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose, .physics = NULL, .physics_mode = REDDO2D_PHYSICS_NONE);
    if (args->shape != NULL)
    {
        args->shape->count = skeleton_read_pose_outlined(&(SkeletonReadCfg){.state = args->state,
                                                                            .skeleton = skeleton,
                                                                            .pose = pose,
                                                                            .outlines = args->shape->outlines,
                                                                            .places_out = args->shape->places});
    }
    unsigned int line = 0u;
    const int answer =
        !args->drawn || (EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &args->own_viewport->pose_sheet,
                                    .pose_read = pose, .line_out = &line) == REDDO2D_READ);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    return answer;
}

int skeleton_act_ghosts_shaped(const SkeletonActCfg *args)
{
    return skeleton_read_ghosts_poses(&(SkeletonReadCfg){.state = args->state, .frame = args->frame})
               ? skeleton_act_ghosts_posed(&(SkeletonActCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_mesh_text = args->own_mesh_text,
                                                             .own_physics = args->own_physics,
                                                             .own_viewport = args->own_viewport,
                                                             .frame = args->frame,
                                                             .drawn = 0,
                                                             .shape = args->shape})
               : skeleton_read_ghosts_outlined(
                     &(SkeletonReadCfg){.state = args->state, .frame = args->frame, .shape_out = args->shape});
}

void skeleton_act_ghosts_motion_listed(const SkeletonActCfg *args)
{
    const float at = skeleton_read_frames(&(SkeletonReadCfg){.state = args->state});
    if ((args->own_ghosts->settings.checks[R2D_SKELETON_GHOST_MOTION] == 0u) ||
        !skeleton_act_ghosts_shaped(&(SkeletonActCfg){.state = args->state,
                                                      .own_ghosts = args->own_ghosts,
                                                      .own_mesh_text = args->own_mesh_text,
                                                      .own_physics = args->own_physics,
                                                      .own_viewport = args->own_viewport,
                                                      .frame = at,
                                                      .shape = &args->shapes[0]}))
    {
        return;
    }
    for (unsigned int side = R2D_SKELETON_GHOST_BEFORE; side <= R2D_SKELETON_GHOST_AFTER; side += 1u)
    {
        const float frame =
            EMBED_CALL(r2d_skeleton_ghost.side, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings,
                       .check = side, .at = at, .frames = args->state->play->span.frames, .loops = args->loops);
        if (skeleton_read_ghosts_checked(
                &(SkeletonReadCfg){.state = args->state, .section = R2D_SKELETON_GHOST_MOTION, .check = side}) &&
            skeleton_act_ghosts_shaped(&(SkeletonActCfg){.state = args->state,
                                                         .own_ghosts = args->own_ghosts,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_viewport = args->own_viewport,
                                                         .frame = frame,
                                                         .shape = &args->shapes[1]}))
        {
            args->own_ghosts->line_count = EMBED_CALL(
                r2d_skeleton_ghost.vectors, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings, .check = side,
                .shape = skeleton_read_ghosts_shape_read(
                    &(SkeletonReadCfg){.state = args->state, .shape = &args->shapes[0]}),
                .other = skeleton_read_ghosts_shape_read(
                    &(SkeletonReadCfg){.state = args->state, .shape = &args->shapes[1]}),
                .lines_out = args->own_ghosts->lines, .count = args->own_ghosts->line_count,
                .room = args->own_ghosts->line_room);
        }
    }
}

int skeleton_act_ghosts_pixels(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->ghost->posed)
    {
        if (!skeleton_act_ghosts_posed(&(SkeletonActCfg){.state = args->state,
                                                         .own_ghosts = args->own_ghosts,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_viewport = args->own_viewport,
                                                         .frame = args->ghost->frame,
                                                         .drawn = 1,
                                                         .shape = args->shape}))
        {
            return 0;
        }
        const Reddo2dPoseBake *const bake = &args->own_viewport->pose_sheet.pose_bake;
        // the pixels of a frame are inside its raster, whose sides are a few thousand
        *args->out = (R2dSkeletonGhostPixels){.pixels = bake->frame.pixels +
                                                        ((size_t)bake->box[1] * bake->frame.width) + bake->box[0],
                                              .pitch = bake->frame.width,
                                              .x = (int)bake->box[0],
                                              .y = (int)bake->box[1],
                                              .width = bake->box[2],
                                              .height = bake->box[3]};
        return 1;
    }
    const R2dSheetFrame *const frame = &args->ghost->sheet;
    int held = (args->shape == NULL) ||
               skeleton_read_ghosts_outlined(
                   &(SkeletonReadCfg){.state = args->state, .frame = args->ghost->frame, .shape_out = args->shape});
    for (unsigned int row = 0u; held && (row < frame->height); row += 1u)
    {
        held = EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                          .page = frame->page, .x = frame->x, .y = frame->y + row, .width = frame->width,
                          .row_out = args->plane + ((size_t)row * frame->width));
    }
    // the offsets and the sides of a frame are a few thousand pixels, far inside an int
    *args->out = (R2dSkeletonGhostPixels){.pixels = args->plane,
                                          .pitch = frame->width,
                                          .x = frame->offset_x,
                                          .y = (int)editor->head.height - frame->offset_y - (int)frame->height,
                                          .width = frame->width,
                                          .height = frame->height};
    return held;
}

void skeleton_act_ghosts_drawn(const SkeletonActCfg *args)
{
    const size_t most = skeleton_work_ghosts_layer_laid(&(SkeletonWorkCfg){.state = args->state,
                                                                           .own_ghost_list = args->own_ghost_list,
                                                                           .own_ghosts = args->own_ghosts,
                                                                           .count = args->count});
    const unsigned int width = args->state->editor->head.width;
    // the plane of a ghost comes first, then the two rows of its edge
    const size_t cells = most + (2u * (size_t)width);
    Color *const plane = g_platform_guard->temporary_buf_alloc(cells * sizeof(Color), g_skeleton_owner);
    if (plane == NULL)
    {
        args->own_ghosts->layer.width = 0u;
        args->own_ghosts->layer.height = 0u;
        return;
    }
    Color *const rows = plane + most;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rows, .val = 0, .bytes = 2u * (size_t)width * sizeof(Color));
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const R2dSkeletonGhost *const ghost = &args->own_ghost_list[at];
        const int rayed = ghost->outline == R2D_SKELETON_GHOST_XRAY;
        const int layered = (most != 0u) && ((ghost->images != R2D_SKELETON_GHOST_NONE) ||
                                             (ghost->outline == R2D_SKELETON_GHOST_SILHOUETTE));
        R2dSkeletonGhostPixels pixels = {0};
        const int held =
            layered ? skeleton_act_ghosts_pixels(&(SkeletonActCfg){.state = args->state,
                                                                   .own_ghosts = args->own_ghosts,
                                                                   .own_mesh_text = args->own_mesh_text,
                                                                   .own_physics = args->own_physics,
                                                                   .own_viewport = args->own_viewport,
                                                                   .ghost = ghost,
                                                                   .plane = plane,
                                                                   .shape = rayed ? args->shape : NULL,
                                                                   .out = &pixels})
                    : (rayed && skeleton_act_ghosts_shaped(&(SkeletonActCfg){.state = args->state,
                                                                             .own_ghosts = args->own_ghosts,
                                                                             .own_mesh_text = args->own_mesh_text,
                                                                             .own_physics = args->own_physics,
                                                                             .own_viewport = args->own_viewport,
                                                                             .frame = ghost->frame,
                                                                             .shape = args->shape}));
        if (held && layered)
        {
            EMBED_CALL(r2d_skeleton_ghost.put, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings,
                       .ghost = ghost, .pixels = &pixels, .layer = &args->own_ghosts->layer, .rows = rows,
                       .room = width);
        }
        if (held && rayed)
        {
            args->own_ghosts->line_count = EMBED_CALL(
                r2d_skeleton_ghost.rayed, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings, .ghost = ghost,
                .shape =
                    skeleton_read_ghosts_shape_read(&(SkeletonReadCfg){.state = args->state, .shape = args->shape}),
                .hulls = args->own_ghosts->hulls, .lines_out = args->own_ghosts->lines,
                .count = args->own_ghosts->line_count, .room = args->own_ghosts->line_room);
        }
    }
    g_platform_guard->buf_release(plane, g_skeleton_owner);
}

void skeleton_act_ghosts_made(const SkeletonActCfg *args)
{
    const int loops = (args->state->play->loop != 0) &&
                      (((args->own_ghosts->settings.options >> R2D_SKELETON_GHOST_LOOP) & 1u) != 0u);
    // the overview of the Dopesheet has each key in the order of its frames
    const int listed = (args->state->dopesheet->sheet_rows != 0u) &&
                       (args->state->dopesheet->sheet[0].kind == REDDO2D_DOPESHEET_OVERVIEW);
    const unsigned int count = EMBED_CALL(
        r2d_skeleton_ghost.listed, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings,
        .at = skeleton_read_frames(&(SkeletonReadCfg){.state = args->state}), .frames = args->state->play->span.frames,
        .loops = loops, .keys = listed ? &args->state->dopesheet->keys[args->state->dopesheet->sheet[0].first] : NULL,
        .key_count = listed ? args->state->dopesheet->sheet[0].keys : 0u, .ghosts_out = args->own_ghost_list,
        .spare = args->own_ghosts_spare, .room = GHOSTS_MOST);
    GhostShape *const shapes = g_platform_guard->temporary_buf_alloc(2u * sizeof(GhostShape), g_skeleton_owner);
    if (shapes == NULL)
    {
        return;
    }
    if (skeleton_work_ghosts_lines_taken(
            &(SkeletonWorkCfg){.state = args->state, .own_ghosts = args->own_ghosts, .shapes = count + 2u}))
    {
        if (count != 0u)
        {
            skeleton_act_ghosts_drawn(&(SkeletonActCfg){.state = args->state,
                                                        .own_ghost_list = args->own_ghost_list,
                                                        .own_ghosts = args->own_ghosts,
                                                        .own_mesh_text = args->own_mesh_text,
                                                        .own_physics = args->own_physics,
                                                        .own_viewport = args->own_viewport,
                                                        .count = count,
                                                        .shape = shapes});
        }
        skeleton_act_ghosts_motion_listed(&(SkeletonActCfg){.state = args->state,
                                                            .own_ghosts = args->own_ghosts,
                                                            .own_mesh_text = args->own_mesh_text,
                                                            .own_physics = args->own_physics,
                                                            .own_viewport = args->own_viewport,
                                                            .shapes = shapes,
                                                            .loops = loops});
    }
    g_platform_guard->buf_release(shapes, g_skeleton_owner);
}

void skeleton_act_preview_shown(const SkeletonActCfg *args)
{
    const SkeletonPreview *const preview = args->state->preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    *args->shown_preview_shown = (R2dSkeletonPreviewShown){

        .track = preview->track,
        .slider = preview->slider,
        .first = preview->first,
        .ready = preview->ready,
        .list = preview->ready ? skeleton->animations : NULL,
        .list_count = preview->ready ? skeleton->count.animations : 0u,
        .frame = preview->frame,
        // the size of the box of a skeleton is far inside the range of a float
        .size = {preview->ready ? (float)skeleton->width : 0.0f, preview->ready ? (float)skeleton->height : 0.0f}};
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        args->shown_preview_shown->animations[at] =
            skeleton_read_preview_animation(&(SkeletonReadCfg){.state = args->state, .track = at});
        args->shown_preview_shown->switches[at] = preview->switches[at];
        for (unsigned int slider = 0u; slider < R2D_SKELETON_PREVIEW_SLIDERS; slider += 1u)
        {
            args->shown_preview_shown->sliders[at][slider] = preview->sliders[at][slider];
        }
    }
}
