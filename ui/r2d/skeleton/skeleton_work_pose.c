// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_work.h"

int skeleton_work_outline_faded(const SkeletonWorkCfg *args)
{
    const int ends = (args->own_outline->end_ms != 0ULL) && (args->now_ms >= args->own_outline->end_ms);
    args->own_outline->end_ms = ends ? 0ULL : args->own_outline->end_ms;
    return ends;
}

int skeleton_work_picture_row(const SkeletonWorkCfg *args)
{
    const int inside = args->state->picture->drawn && (args->args_read->y < PICTURE_SIDE) &&
                       (args->args_read->x <= PICTURE_SIDE) &&
                       (args->args_read->width <= (PICTURE_SIDE - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->args_read->out,
                   .src =
                       &args->state->picture_pixels[((size_t)args->args_read->y * PICTURE_SIDE) + args->args_read->x],
                   .bytes = (size_t)args->args_read->width * sizeof(Color));
    }
    return inside;
}

void skeleton_work_picture_ended(const SkeletonWorkCfg *args)
{
    args->own_picture->drawn = 0;
}

void skeleton_work_picture_aged(const SkeletonWorkCfg *args)
{
    // the places of the nodes and of the rows are those of the new tree
    (*args->own_picture) = (SkeletonPicture){.node = REDDO2D_NONE, .attachment = REDDO2D_NONE, .slot = REDDO2D_NONE};
}

void skeleton_work_picture_found(const SkeletonWorkCfg *args)
{
    const int viewed = skeleton_read_picture_viewed(&(SkeletonReadCfg){.state = args->state});
    const unsigned int kind = viewed ? REDDO2D_SKELETON_KIND(args->own_picture->node) : 0u;
    const unsigned int index = viewed ? REDDO2D_SKELETON_INDEX(args->own_picture->node) : 0u;
    const int slotted = (kind == REDDO2D_SKELETON_SLOT) && (index < args->skeleton->count.slots);
    const unsigned int own = (kind == REDDO2D_NODE_ATTACHMENT) ? index : REDDO2D_NONE;
    const unsigned int found = slotted ? args->pose->slots[index].attachment : own;
    const int imaged =
        (found < args->skeleton->count.attachments) &&
        (skeleton_read_option_kind(&(SkeletonReadCfg){
             .state = args->state, .type = args->skeleton->attachments[found].type}) == R2D_SKELETON_OPTION_IMAGES);
    args->own_picture->drawn = args->own_picture->drawn && imaged && (found == args->own_picture->attachment);
    args->own_picture->attachment = imaged ? found : REDDO2D_NONE;
    args->own_picture->slot = imaged ? args->skeleton->attachments[found].slot : REDDO2D_NONE;
}

void skeleton_work_pose_animated(const SkeletonWorkCfg *args)
{
    // the place of the box of a args->skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = args->skeleton, .pose = args->pose_out,
               .skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
               .pins_read = args->state->skins->pins.places, .pins = args->state->skins->pins.count,
               .x = (float)-args->skeleton->x, .y = (float)-args->skeleton->y,
               .every_bone = !skeleton_read_setting_on(
                   &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}));
    if (args->animation != REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = args->pose_out, .animation = args->animation,
                   .time = args->frame_f64 / args->skeleton->fps,
                   .stepped = (args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u);
    }
}

void skeleton_work_physics_forwarded(const SkeletonWorkCfg *args)
{
    if (!EMBED_CALL(r2d_skeleton_physics.wants, R2dSkeletonPhysicsCfg, .state_read = args->own_physics,
                    .key = args->key_read, .moment = args->moment))
    {
        return;
    }
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * sizeof(Reddo2dPose), g_skeleton_owner);
    if (poses != NULL)
    {
        skeleton_work_pose_animated(&(SkeletonWorkCfg){.state = args->state,
                                                       .skeleton = args->skeleton,
                                                       .pose_out = &poses[0],
                                                       .animation = REDDO2D_NONE,
                                                       .frame_f64 = 0.0});
        EMBED_CALL(r2d_skeleton_physics.forwarded, R2dSkeletonPhysicsCfg, .state = args->own_physics,
                   .setup_read = &poses[0], .pose = &poses[1], .key = args->key_read, .moment = args->moment);
        g_platform_guard->buf_release(poses, g_skeleton_owner);
    }
}

void skeleton_work_physics_posed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int animates = args->animation != REDDO2D_NONE;
    const unsigned int mode = EMBED_CALL(r2d_skeleton_physics.mode, R2dSkeletonPhysicsCfg,
                                         .state_read = args->own_physics, .animates = animates);
    const R2dSkeletonPhysicsKey key = {.puts = editor->head.puts,
                                       .skins = args->state->skins->serial,
                                       .animation = args->animation,
                                       .stepped =
                                           (args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u};
    // the frames of an args->animation are far inside the places of a double
    const double moment =
        animates ? (((double)args->state->play->at + (double)args->state->playback->part) / args->skeleton->fps) : 0.0;
    const double frames = args->state->playback->frames + (double)arith_abs_f32(args->state->playback->part);
    if (mode == R2D_SKELETON_PHYSICS_FORWARD)
    {
        skeleton_work_physics_forwarded(&(SkeletonWorkCfg){.state = args->state,
                                                           .own_physics = args->own_physics,
                                                           .skeleton = args->skeleton,
                                                           .key_read = &key,
                                                           .moment = moment});
    }
    EMBED_CALL(r2d_skeleton_physics.posed, R2dSkeletonPhysicsCfg, .state = args->own_physics, .pose = args->pose_out,
               .key = &key, .mode = mode, .way = animates ? args->state->play->playing : 0,
               .passed = animates ? (frames / args->skeleton->fps) : 0.0, .moment = moment);
}

void skeleton_work_posed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int animation =
        ((editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->skeleton->fps > 0.0))
            ? skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
            : REDDO2D_NONE;
    // a frame of an animation is far inside the places of a double
    skeleton_work_pose_animated(
        &(SkeletonWorkCfg){.state = args->state,
                           .skeleton = args->skeleton,
                           .pose_out = args->pose_out,
                           .animation = animation,
                           .frame_f64 = (double)args->state->play->at + (double)args->state->playback->part});
    if (animation != REDDO2D_NONE)
    {
        for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
        {
            // a change of the tools has no part in what the bone inherits
            const unsigned int inherit = args->pose_out->bones[at].local.inherit;
            args->pose_out->bones[at].local =
                (args->state->changes->changed[at] != 0u) ? args->state->changes->changes[at] : args->pose_out->bones[at].local;
            args->pose_out->bones[at].local.inherit = inherit;
        }
        skeleton_read_inherit_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_visible_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_deform_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_slot_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_drawn_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_sequence_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
        skeleton_read_constraint_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = args->pose_out});
    }
    skeleton_work_physics_posed(&(SkeletonWorkCfg){.state = args->state,
                                                   .own_physics = args->own_physics,
                                                   .skeleton = args->skeleton,
                                                   .pose_out = args->pose_out,
                                                   .animation = animation});
}

Reddo2dPose *skeleton_work_pose_shown_made(const SkeletonWorkCfg *args)
{
    args->own_physics->shows = 1;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    args->own_physics->shows = 0;
    return pose;
}

void skeleton_work_highlight_cleared(const SkeletonWorkCfg *args)
{
    args->own_highlight->layer = (R2dSkeletonGhostLayer){.pixels = args->own_highlight->layer.pixels};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &args->own_highlight->key, .val = 0,
               .bytes = sizeof(args->own_highlight->key));
}

int skeleton_work_highlight_layer_taken(const SkeletonWorkCfg *args)
{
    const size_t room = (size_t)args->layer->width * args->layer->height;
    args->layer->pixels = args->own_highlight->layer.pixels;
    if (room > args->own_highlight->room)
    {
        Color *const cell = g_platform_guard->persistent_buf_alloc(room * sizeof(Color), g_skeleton_owner);
        if (cell == NULL)
        {
            return 0;
        }
        if (args->layer->pixels != NULL)
        {
            g_platform_guard->buf_release(args->layer->pixels, g_skeleton_owner);
        }
        args->layer->pixels = cell;
        args->own_highlight->layer.pixels = cell;
        args->own_highlight->room = room;
    }
    if (room != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->layer->pixels, .val = 0, .bytes = room * sizeof(Color));
    }
    return 1;
}

int skeleton_work_highlight_row(const SkeletonWorkCfg *args)
{
    const R2dSkeletonGhostLayer *const layer = &args->state->highlight->layer;
    const int inside = (args->args_read->y < layer->height) && (args->args_read->x <= layer->width) &&
                       (args->args_read->width <= (layer->width - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->args_read->out,
                   .src = layer->pixels + ((size_t)args->args_read->y * layer->width) + args->args_read->x,
                   .bytes = (size_t)args->args_read->width * sizeof(Color));
    }
    return inside;
}

void skeleton_work_ghosts_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_ghosts->bones, .val = 0,
               .bytes = sizeof(args->own_ghosts->bones));
    args->own_ghosts->locked = 0;
    args->own_ghosts->serial += 1ULL;
}

void skeleton_work_ghosts_read(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_ghost.hulls, R2dSkeletonGhostCfg, .skeleton = args->skeleton,
               .hulls_out = args->own_ghosts->hulls);
}

size_t skeleton_work_ghosts_layer_laid(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        skeleton_read_ghosts_framed(&(SkeletonReadCfg){.state = args->state, .ghost_out = &args->own_ghost_list[at]});
    }
    R2dSkeletonGhostLayer layer;
    const size_t most =
        EMBED_CALL(r2d_skeleton_ghost.laid, R2dSkeletonGhostCfg, .settings = &args->own_ghosts->settings,
                   .ghosts = args->own_ghost_list, .count = args->count, .height = args->state->editor->head.height,
                   .layer_out = &layer);
    const size_t room = (size_t)layer.width * layer.height;
    layer.pixels = args->own_ghosts->layer.pixels;
    if (room > args->own_ghosts->layer_room)
    {
        Color *const cell = g_platform_guard->persistent_buf_alloc(room * sizeof(Color), g_skeleton_owner);
        if (cell == NULL)
        {
            return 0u;
        }
        if (layer.pixels != NULL)
        {
            g_platform_guard->buf_release(layer.pixels, g_skeleton_owner);
        }
        layer.pixels = cell;
        args->own_ghosts->layer_room = room;
    }
    if (room != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = layer.pixels, .val = 0, .bytes = room * sizeof(Color));
    }
    args->own_ghosts->layer = layer;
    return most;
}

int skeleton_work_ghosts_lines_taken(const SkeletonWorkCfg *args)
{
    const unsigned int count = args->shapes * args->state->editor->head.outline_room;
    if (count <= args->own_ghosts->line_room)
    {
        return 1;
    }
    R2dSkeletonGhostLine *const cell =
        g_platform_guard->persistent_buf_alloc((size_t)count * sizeof(R2dSkeletonGhostLine), g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (args->own_ghosts->lines != NULL)
    {
        g_platform_guard->buf_release(args->own_ghosts->lines, g_skeleton_owner);
    }
    args->own_ghosts->lines = cell;
    args->own_ghosts->line_room = count;
    return 1;
}

int skeleton_work_ghosts_row(const SkeletonWorkCfg *args)
{
    const int inside = (args->args_read->y < args->state->ghosts->layer.height) &&
                       (args->args_read->x <= args->state->ghosts->layer.width) &&
                       (args->args_read->width <= (args->state->ghosts->layer.width - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->args_read->out,
                   .src = args->state->ghosts->layer.pixels +
                          ((size_t)args->args_read->y * args->state->ghosts->layer.width) + args->args_read->x,
                   .bytes = (size_t)args->args_read->width * sizeof(Color));
    }
    return inside;
}

void skeleton_work_ghosts_released(const SkeletonWorkCfg *args)
{
    args->own_ghosts->slider = 0u;
}

void skeleton_work_ghosts_colored(const SkeletonWorkCfg *args)
{
    if (args->at < R2D_SKELETON_GHOST_COLORS)
    {
        args->own_ghosts->settings.colors[args->at] = args->color;
        args->own_ghosts->serial += 1ULL;
    }
}

void skeleton_work_ghosts_number_put(const SkeletonWorkCfg *args)
{
    const float kept =
        EMBED_CALL(r2d_skeleton_ghost.ended, R2dSkeletonGhostCfg, .slider = args->at, .number = args->number_f32);
    args->own_ghosts->serial += (kept != args->own_ghosts->settings.sliders[args->at]) ? 1ULL : 0ULL;
    args->own_ghosts->settings.sliders[args->at] = kept;
}

void skeleton_work_preview_tracks_cleared(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->own_preview;
    EMBED_CALL(reddo2d_state.cleared, Reddo2dStateCfg, .state = &preview->state);
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        preview->sliders[at][R2D_SKELETON_PREVIEW_SPEED] = 1.0f;
        preview->sliders[at][R2D_SKELETON_PREVIEW_MIX] = 0.2f;
        preview->sliders[at][R2D_SKELETON_PREVIEW_ALPHA] = 1.0f;
        preview->switches[at] = 1u << R2D_SKELETON_PREVIEW_REPEAT;
    }
    preview->track = 0u;
    preview->first = 0u;
}

void skeleton_work_preview_sheet_ended(const SkeletonWorkCfg *args)
{
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &args->own_preview->sheet,
               .owner = g_skeleton_owner);
    args->own_preview->ready = 0;
}

void skeleton_work_preview_turned(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->own_preview;
    if (args->opens && (preview->sheet.pose_bake.cell == NULL))
    {
        skeleton_work_preview_tracks_cleared(
            &(SkeletonWorkCfg){.state = args->state, .own_preview = args->own_preview});
    }
    if (!args->opens)
    {
        skeleton_work_preview_sheet_ended(&(SkeletonWorkCfg){.state = args->state, .own_preview = args->own_preview});
    }
    preview->slider = 0u;
    preview->last_ms = 0ULL;
}

void skeleton_work_preview_posed(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->own_preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &preview->setup,
               .skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton}),
               .pins_read = args->own_skins->pins.places, .pins = args->own_skins->pins.count, .x = (float)-skeleton->x,
               .y = (float)-skeleton->y);
    args->own_skins->previewed = args->own_skins->serial;
}

void skeleton_work_preview_closed(const SkeletonWorkCfg *args)
{
    skeleton_work_preview_sheet_ended(&(SkeletonWorkCfg){.state = args->state, .own_preview = args->own_preview});
    args->own_panes->pane[R2D_SKELETON_PANE_PREVIEW].open = 0;
    args->own_panes->held = 0u;
    args->own_preview->slider = 0u;
    args->own_preview->key[0] = '\0';
}

void skeleton_work_preview_released(const SkeletonWorkCfg *args)
{
    args->own_preview->slider = 0u;
}

int skeleton_work_preview_row(const SkeletonWorkCfg *args)
{
    const Raster *const frame = &args->state->preview->sheet.pose_bake.frame;
    const int inside = args->state->preview->ready && (args->args_read->y < frame->height) &&
                       (args->args_read->x <= frame->width) &&
                       (args->args_read->width <= (frame->width - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->args_read->out,
                   .src = frame->pixels + ((size_t)args->args_read->y * frame->width) + args->args_read->x,
                   .bytes = (size_t)args->args_read->width * sizeof(Color));
    }
    return inside;
}

Reddo2dPose *skeleton_work_pose_made(const SkeletonWorkCfg *args)
{
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose != NULL)
    {
        skeleton_work_posed(&(SkeletonWorkCfg){
            .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton, .pose_out = pose});
    }
    return pose;
}
