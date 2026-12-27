// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_work.h"

int skeleton_work_outline_faded(const SkeletonWorkCfg *args)
{
    const int ends = (args->owns->outline->end_ms != 0ULL) && (args->now_ms >= args->owns->outline->end_ms);
    args->owns->outline->end_ms = ends ? 0ULL : args->owns->outline->end_ms;
    return ends;
}

int skeleton_work_picture_row(const SkeletonWorkCfg *args)
{
    const int inside = args->state->picture->drawn && (args->args_read->y < PICTURE_SIDE) &&
                       (args->args_read->x <= PICTURE_SIDE) &&
                       (args->args_read->width <= (PICTURE_SIDE - args->args_read->x));
    if (inside)
    {
        EMBED_CALL(
            memor.cpy, MemoriaCfg, .dst = args->args_read->out,
            .src = &args->state->picture_pixels[((embed_word)args->args_read->y * PICTURE_SIDE) + args->args_read->x],
            .bytes = (embed_word)args->args_read->width * EMBED_SIZEOF(Color));
    }
    return inside;
}

void skeleton_work_picture_ended(const SkeletonWorkCfg *args)
{
    args->owns->picture->drawn = 0;
}

void skeleton_work_picture_aged(const SkeletonWorkCfg *args)
{
    // the places of the nodes and of the rows are those of the new tree
    (*args->owns->picture) = (SkeletonPicture){.node = REDDO2D_NONE, .attachment = REDDO2D_NONE, .slot = REDDO2D_NONE};
}

void skeleton_work_picture_found(const SkeletonWorkCfg *args)
{
    const int viewed = skeleton_read_picture_viewed(&(SkeletonReadCfg){.state = args->state});
    const unsigned int kind = viewed ? REDDO2D_SKELETON_KIND(args->owns->picture->node) : 0u;
    const unsigned int index = viewed ? REDDO2D_SKELETON_INDEX(args->owns->picture->node) : 0u;
    const int slotted = (kind == REDDO2D_SKELETON_SLOT) && (index < args->skeleton->count.slots);
    const unsigned int own = (kind == REDDO2D_NODE_ATTACHMENT) ? index : REDDO2D_NONE;
    const unsigned int found = slotted ? args->pose->slots[index].attachment : own;
    const int imaged =
        (found < args->skeleton->count.attachments) &&
        (skeleton_read_option_kind(&(SkeletonReadCfg){
             .state = args->state, .type = args->skeleton->attachments[found].type}) == R2D_SKELETON_OPTION_IMAGES);
    args->owns->picture->drawn = args->owns->picture->drawn && imaged && (found == args->owns->picture->attachment);
    args->owns->picture->attachment = imaged ? found : REDDO2D_NONE;
    args->owns->picture->slot = imaged ? args->skeleton->attachments[found].slot : REDDO2D_NONE;
}

void skeleton_work_pose_animated(const SkeletonWorkCfg *args)
{
    // the place of the box of a skeleton is far inside the range of a float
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
    if (!EMBED_CALL(r2d_skeleton_physics.wants, R2dSkeletonPhysicsCfg, .state_read = args->owns->physics,
                    .key = args->key_read, .moment = args->moment))
    {
        return;
    }
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * EMBED_SIZEOF(Reddo2dPose), g_skeleton_owner);
    if (poses != EMBED_NULL)
    {
        skeleton_work_pose_animated(&(SkeletonWorkCfg){.state = args->state,
                                                       .skeleton = args->skeleton,
                                                       .pose_out = &poses[0],
                                                       .animation = REDDO2D_NONE,
                                                       .frame_f64 = 0.0});
        EMBED_CALL(r2d_skeleton_physics.forwarded, R2dSkeletonPhysicsCfg, .state = args->owns->physics,
                   .setup_read = &poses[0], .pose = &poses[1], .key = args->key_read, .moment = args->moment);
        g_platform_guard->buf_release(poses, g_skeleton_owner);
    }
}

void skeleton_work_physics_posed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int animates = args->animation != REDDO2D_NONE;
    const unsigned int mode = EMBED_CALL(r2d_skeleton_physics.mode, R2dSkeletonPhysicsCfg,
                                         .state_read = args->owns->physics, .animates = animates);
    const R2dSkeletonPhysicsKey key = {.puts = editor->head.puts,
                                       .skins = args->state->skins->serial,
                                       .animation = args->animation,
                                       .stepped =
                                           (args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u};
    // the frames of an animation are far inside the places of a double
    const double moment =
        animates ? (((double)args->state->play->at + (double)args->state->playback->part) / args->skeleton->fps) : 0.0;
    const double frames = args->state->playback->frames + (double)arith_abs_f32(args->state->playback->part);
    if (mode == R2D_SKELETON_PHYSICS_FORWARD)
    {
        skeleton_work_physics_forwarded(&(SkeletonWorkCfg){
            .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .key_read = &key, .moment = moment});
    }
    EMBED_CALL(r2d_skeleton_physics.posed, R2dSkeletonPhysicsCfg, .state = args->owns->physics, .pose = args->pose_out,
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
            args->pose_out->bones[at].local = (args->state->changes->changed[at] != 0u)
                                                  ? args->state->changes->changes[at]
                                                  : args->pose_out->bones[at].local;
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
                                                   .owns = args->owns,
                                                   .skeleton = args->skeleton,
                                                   .pose_out = args->pose_out,
                                                   .animation = animation});
}

Reddo2dPose *skeleton_work_pose_shown_made(const SkeletonWorkCfg *args)
{
    args->owns->physics->shows = 1;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    args->owns->physics->shows = 0;
    return pose;
}

void skeleton_work_highlight_cleared(const SkeletonWorkCfg *args)
{
    args->owns->highlight->layer = (R2dSkeletonGhostLayer){.pixels = args->owns->highlight->layer.pixels};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &args->owns->highlight->key, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->highlight->key));
}

void *skeleton_work_cell_grown(void *cell, embed_word bytes)
{
    // the old cell goes back first, and thus the new one can take its place and leaves no hole beside it
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_skeleton_owner);
    }
    return g_platform_guard->persistent_buf_alloc(bytes, g_skeleton_owner);
}

int skeleton_work_highlight_layer_taken(const SkeletonWorkCfg *args)
{
    const embed_word room = (embed_word)args->layer->width * args->layer->height;
    args->layer->pixels = args->owns->highlight->layer.pixels;
    if (room > args->owns->highlight->room)
    {
        args->owns->highlight->room = room + (room / 2u);
        args->layer->pixels =
            skeleton_work_cell_grown(args->layer->pixels, args->owns->highlight->room * EMBED_SIZEOF(Color));
        args->owns->highlight->layer.pixels = args->layer->pixels;
        if (args->layer->pixels == EMBED_NULL)
        {
            args->owns->highlight->room = 0u;
            return 0;
        }
    }
    if (room != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->layer->pixels, .val = 0, .bytes = room * EMBED_SIZEOF(Color));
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
                   .src = layer->pixels + ((embed_word)args->args_read->y * layer->width) + args->args_read->x,
                   .bytes = (embed_word)args->args_read->width * EMBED_SIZEOF(Color));
    }
    return inside;
}

void skeleton_work_ghosts_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->ghosts->bones, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->ghosts->bones));
    args->owns->ghosts->locked = 0;
    args->owns->ghosts->serial += 1ULL;
}

void skeleton_work_ghosts_read(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_ghost.hulls, R2dSkeletonGhostCfg, .skeleton = args->skeleton,
               .hulls_out = args->owns->ghosts->hulls);
}

embed_word skeleton_work_ghosts_layer_laid(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        skeleton_read_ghosts_framed(&(SkeletonReadCfg){.state = args->state, .ghost_out = &args->owns->ghost_list[at]});
    }
    R2dSkeletonGhostLayer layer;
    const embed_word most =
        EMBED_CALL(r2d_skeleton_ghost.laid, R2dSkeletonGhostCfg, .settings = &args->owns->ghosts->settings,
                   .ghosts = args->owns->ghost_list, .count = args->count, .height = args->state->editor->head.height,
                   .layer_out = &layer);
    const embed_word room = (embed_word)layer.width * layer.height;
    layer.pixels = args->owns->ghosts->layer.pixels;
    if (room > args->owns->ghosts->layer_room)
    {
        args->owns->ghosts->layer_room = room + (room / 2u);
        layer.pixels = skeleton_work_cell_grown(layer.pixels, args->owns->ghosts->layer_room * EMBED_SIZEOF(Color));
        if (layer.pixels == EMBED_NULL)
        {
            args->owns->ghosts->layer_room = 0u;
            args->owns->ghosts->layer = (R2dSkeletonGhostLayer){.pixels = EMBED_NULL};
            return 0u;
        }
    }
    if (room != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = layer.pixels, .val = 0, .bytes = room * EMBED_SIZEOF(Color));
    }
    args->owns->ghosts->layer = layer;
    return most;
}

int skeleton_work_ghosts_lines_taken(const SkeletonWorkCfg *args)
{
    const unsigned int count = args->shapes * args->state->editor->head.outline_room;
    if (count <= args->owns->ghosts->line_room)
    {
        return 1;
    }
    // the lines of the ghosts are far below the range of an unsigned int
    const unsigned int room = count + (count / 2u);
    args->owns->ghosts->line_count = 0u;
    args->owns->ghosts->lines =
        skeleton_work_cell_grown(args->owns->ghosts->lines, (embed_word)room * EMBED_SIZEOF(R2dSkeletonGhostLine));
    args->owns->ghosts->line_room = (args->owns->ghosts->lines != EMBED_NULL) ? room : 0u;
    return args->owns->ghosts->lines != EMBED_NULL;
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
                          ((embed_word)args->args_read->y * args->state->ghosts->layer.width) + args->args_read->x,
                   .bytes = (embed_word)args->args_read->width * EMBED_SIZEOF(Color));
    }
    return inside;
}

void skeleton_work_ghosts_released(const SkeletonWorkCfg *args)
{
    args->owns->ghosts->slider = 0u;
}

void skeleton_work_ghosts_colored(const SkeletonWorkCfg *args)
{
    if (args->at < R2D_SKELETON_GHOST_COLORS)
    {
        args->owns->ghosts->settings.colors[args->at] = args->color;
        args->owns->ghosts->serial += 1ULL;
    }
}

void skeleton_work_ghosts_number_put(const SkeletonWorkCfg *args)
{
    const float kept =
        EMBED_CALL(r2d_skeleton_ghost.ended, R2dSkeletonGhostCfg, .slider = args->at, .number = args->number_f32);
    args->owns->ghosts->serial += (kept != args->owns->ghosts->settings.sliders[args->at]) ? 1ULL : 0ULL;
    args->owns->ghosts->settings.sliders[args->at] = kept;
}

void skeleton_work_preview_tracks_cleared(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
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
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &args->owns->preview->sheet,
               .owner = g_skeleton_owner);
    args->owns->preview->ready = 0;
}

void skeleton_work_preview_turned(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    if (args->opens && (preview->sheet.pose_bake.cell == EMBED_NULL))
    {
        skeleton_work_preview_tracks_cleared(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    if (!args->opens)
    {
        skeleton_work_preview_sheet_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    preview->slider = 0u;
    preview->last_ms = 0ULL;
}

void skeleton_work_preview_posed(const SkeletonWorkCfg *args)
{
    SkeletonPreview *const preview = args->owns->preview;
    const Reddo2dSkeleton *const skeleton = &preview->sheet.skeleton;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &preview->setup,
               .skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton}),
               .pins_read = args->owns->skins->pins.places, .pins = args->owns->skins->pins.count,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    args->owns->skins->previewed = args->owns->skins->serial;
}

void skeleton_work_preview_closed(const SkeletonWorkCfg *args)
{
    skeleton_work_preview_sheet_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    args->owns->panes->pane[R2D_SKELETON_PANE_PREVIEW].open = 0;
    args->owns->panes->held = 0u;
    args->owns->preview->slider = 0u;
    args->owns->preview->key[0] = '\0';
}

void skeleton_work_preview_released(const SkeletonWorkCfg *args)
{
    args->owns->preview->slider = 0u;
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
                   .src = frame->pixels + ((embed_word)args->args_read->y * frame->width) + args->args_read->x,
                   .bytes = (embed_word)args->args_read->width * EMBED_SIZEOF(Color));
    }
    return inside;
}

Reddo2dPose *skeleton_work_pose_made(const SkeletonWorkCfg *args)
{
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(Reddo2dPose), g_skeleton_owner);
    if (pose != EMBED_NULL)
    {
        skeleton_work_posed(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton, .pose_out = pose});
    }
    return pose;
}
