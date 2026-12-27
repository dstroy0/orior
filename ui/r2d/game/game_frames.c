// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frames.c: the calls of game_frames.h
#include "game_frames.h"
#include "game_live_rows.h"

// 1 where the game of the last read has the instance `index`
static int frames_found(const GameFrames *frames, unsigned int index)
{
    return (frames->game != EMBED_NULL) && (index < frames->game->count.placements);
}

// the row of the instance `index` in the world, REDDO2D_NONE for none
static unsigned int frames_row(const GameFrames *frames, unsigned int index)
{
    return (index < frames->rows) ? frames->row[index] : REDDO2D_NONE;
}

void game_frames_live(const Reddo2dWorld *world, unsigned int row, embed_i32 share, Reddo2dTransform *frame_out)
{
    *frame_out = (Reddo2dTransform){
        .x = game_live_between(share, world->xprevious[row], world->x[row]),
        .y = game_live_between(share, world->yprevious[row], world->y[row]),
        .xscale = world->image_xscale[row],
        .yscale = world->image_yscale[row],
        .angle = world->image_angle[row],
        .shear = world->image_shear[row],
        .turn = {world->turn_cosine[row], world->turn_sine[row], world->rise_cosine[row], world->rise_sine[row]}};
}

int game_frames_frame(const GameFrames *frames, unsigned int index, Reddo2dTransform *frame_out)
{
    if (!frames_found(frames, index))
    {
        return 0;
    }
    if (frames->world == EMBED_NULL)
    {
        *frame_out = frames->frame[index];
        return 1;
    }
    const unsigned int row = frames_row(frames, index);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    game_frames_live(frames->world, row, frames->share, frame_out);
    return 1;
}

int game_frames_active(const GameFrames *frames, unsigned int index)
{
    if (frames->world == EMBED_NULL)
    {
        return frames_found(frames, index) && (frames->active[index] != 0u);
    }
    const unsigned int row = frames_row(frames, index);
    return (row != REDDO2D_NONE) && REDDO2D_ACTIVE(frames->world->flags[row]);
}

int game_frames_inside(const GameFrames *frames, unsigned int index, const Reddo2dTransform *frame,
                       Reddo2dTransform *local_out)
{
    if (!frames_found(frames, index))
    {
        *local_out = *frame;
        return 1;
    }
    return EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &frames->frame[index], .world = frame,
                      .out = local_out);
}

int game_frames_local(const GameFrames *frames, unsigned int index, const Reddo2dTransform *frame,
                      Reddo2dTransform *local_out)
{
    const unsigned int up = frames_found(frames, index) ? frames->game->placements[index].parent : REDDO2D_NONE;
    return game_frames_inside(frames, up, frame, local_out);
}
