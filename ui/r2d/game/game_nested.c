// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nested.c: the instances with a parent in the game editor (game_nested.h). A parent stands before its children in
// the text. Thus one pass over the instances in their order gives the Transform of each of them. The tables are static
// at the bound of the instances, as the table of the rows is (game_live.c)
#include "game_nested.h"

#include "game_live.h"

// the game of the last read, NULL for none, with the Transform of each instance in the room and 1 for an active one
typedef struct
{
    const Reddo2dGame *game;
    Reddo2dTransform frame[REDDO2D_INSTANCES];
    unsigned char active[REDDO2D_INSTANCES];
} GameNested;

static GameNested s_nested;

void game_nested_read(const GameNestedCfg *args)
{
    s_nested.game = args->game;
    const unsigned int count = (args->game != NULL) ? args->game->count.placements : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPlacement *const placement = &args->game->placements[at];
        const embed_i32 *const value = placement->value;
        Reddo2dTransform local = {.x = placement->x,
                                  .y = placement->y,
                                  .xscale = value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                  .yscale = value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                  .angle = value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
        const unsigned int up = placement->parent;
        const int own = value[REDDO2D_PLACEMENT_ACTIVE] != 0;
        if (up == REDDO2D_NONE)
        {
            EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &local);
            s_nested.frame[at] = local;
            s_nested.active[at] = own ? 1u : 0u;
            continue;
        }
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &s_nested.frame[up], .local = &local,
                   .out = &s_nested.frame[at]);
        s_nested.active[at] = own ? s_nested.active[up] : 0u;
    }
}

// 1 where the game of the last read has the instance `index`
static int nested_found(unsigned int index)
{
    return (s_nested.game != NULL) && (index < s_nested.game->count.placements);
}

int game_nested_frame(const GameNestedCfg *args)
{
    if (!nested_found(args->index))
    {
        return 0;
    }
    const GameLiveCfg live = {.index = args->index, .frame_out = args->frame_out};
    if (game_live_plays(&live))
    {
        return game_live_frame(&live);
    }
    *args->frame_out = s_nested.frame[args->index];
    return 1;
}

int game_nested_inside(const GameNestedCfg *args)
{
    if (!nested_found(args->index))
    {
        *args->local_out = *args->frame;
        return 1;
    }
    return EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &s_nested.frame[args->index],
                      .world = args->frame, .out = args->local_out);
}

int game_nested_local(const GameNestedCfg *args)
{
    GameNestedCfg up = *args;
    up.index = nested_found(args->index) ? s_nested.game->placements[args->index].parent : REDDO2D_NONE;
    return game_nested_inside(&up);
}

int game_nested_active(const GameNestedCfg *args)
{
    const GameLiveCfg live = {.index = args->index};
    if (game_live_plays(&live))
    {
        return game_live_active(&live);
    }
    return nested_found(args->index) && (s_nested.active[args->index] != 0u);
}
