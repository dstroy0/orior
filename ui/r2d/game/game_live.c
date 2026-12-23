// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live.c: the instances of a game that plays (game_live.h). The world moves its rows as an instance leaves it. A
// table gives the row of each placement, and one pass over the world fills it at the first use after a step. The table
// is static at the bound of the instances, as the table of the bodies is (game_body.c)
#include "game_live.h"

#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// The runner of the editor, NULL for none, and whether the table has its rows. Then the share of the way from the last
// step to the next that the frame shows, and the row of each placement
typedef struct
{
    Reddo2dRunner *runner;
    unsigned int read;
    embed_i32 share;
    unsigned int row[REDDO2D_INSTANCES];
} GameLive;

static GameLive s_live;

void game_live_begun(const GameLiveCfg *args)
{
    s_live.runner = args->runner;
    s_live.read = 0u;
}

void game_live_owed(const GameLiveCfg *args)
{
    (void)args;
    s_live.read = 0u;
}

int game_live_plays(const GameLiveCfg *args)
{
    (void)args;
    return (s_live.runner != NULL) && EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
}

// the row of each placement of the world, and the share of the frame
static void live_read(void)
{
    const Reddo2dWorld *const world = &s_live.runner->world;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_live.row, .val = 0xff, .bytes = sizeof(s_live.row));
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const unsigned int placement = world->placement[row];
        if ((placement != REDDO2D_NONE) && ((world->flags[row] & REDDO2D_ALIVE) != 0u))
        {
            s_live.row[placement] = row;
        }
    }
    s_live.share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg, .runner_read = s_live.runner);
    s_live.read = 1u;
}

unsigned int game_live_row(const GameLiveCfg *args)
{
    if ((s_live.runner == NULL) || (args->index >= s_live.runner->play.game.count.placements))
    {
        return REDDO2D_NONE;
    }
    if (s_live.read == 0u)
    {
        live_read();
    }
    return s_live.row[args->index];
}

// the place of the frame between the place `before` a step and the place `after` it
static embed_i32 live_between(embed_i32 before, embed_i32 after)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * s_live.share) / REDDO2D_FIXED(1));
}

void game_live_lens(const GameLiveCfg *args)
{
    if (s_live.runner == NULL)
    {
        *args->lens_out = (GameLens){.scale = 1u, .shrink = 1u};
        return;
    }
    if (s_live.read == 0u)
    {
        live_read();
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    const Reddo2dGame *const game = &s_live.runner->play.game;
    GameLens lens = {.x = live_between(world->view_xprevious, world->view_x),
                     .y = live_between(world->view_yprevious, world->view_y),
                     .scale = s_live.runner->scale,
                     .shrink = 1u};
    if (game->view_sized != 0u)
    {
        lens.view[0] = game->view_width;
        lens.view[1] = game->view_height;
        lens.size[0] = live_between(world->view_wprevious, world->view_width);
        lens.size[1] = live_between(world->view_hprevious, world->view_height);
    }
    *args->lens_out = lens;
}

// the value of the variable `variable` of the row `row` of the world
static embed_i32 live_value(unsigned int row, unsigned int variable)
{
    return EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = &s_live.runner->world, .row = row,
                      .variable = variable);
}

int game_live_frame(const GameLiveCfg *args)
{
    const unsigned int row = game_live_row(args);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    *args->frame_out = (Reddo2dTransform){
        .x = live_between(world->xprevious[row], world->x[row]),
        .y = live_between(world->yprevious[row], world->y[row]),
        .xscale = world->image_xscale[row],
        .yscale = world->image_yscale[row],
        .angle = world->image_angle[row],
        .shear = world->image_shear[row],
        .turn = {world->turn_cosine[row], world->turn_sine[row], world->rise_cosine[row], world->rise_sine[row]}};
    return 1;
}

int game_live_active(const GameLiveCfg *args)
{
    const unsigned int row = game_live_row(args);
    return (row != REDDO2D_NONE) && REDDO2D_ACTIVE(s_live.runner->world.flags[row]);
}

int game_live_placement(const GameLiveCfg *args)
{
    if ((s_live.runner == NULL) || (args->index >= s_live.runner->play.game.count.placements))
    {
        return 0;
    }
    Reddo2dPlacement *const placement = args->placement_out;
    *placement = s_live.runner->play.game.placements[args->index];
    if (!game_live_plays(args))
    {
        return 1;
    }
    const unsigned int row = game_live_row(args);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    placement->x = live_value(row, REDDO2D_VARIABLE_LOCAL_X);
    placement->y = live_value(row, REDDO2D_VARIABLE_LOCAL_Y);
    embed_i32 *const value = placement->value;
    value[REDDO2D_PLACEMENT_DEPTH] = world->depth[row];
    value[REDDO2D_PLACEMENT_VISIBLE] = ((world->flags[row] & REDDO2D_VISIBLE) != 0u) ? REDDO2D_FIXED(1) : 0;
    value[REDDO2D_PLACEMENT_IMAGE_SPEED] = world->image_speed[row];
    value[REDDO2D_PLACEMENT_IMAGE_XSCALE] = live_value(row, REDDO2D_VARIABLE_LOCAL_XSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_YSCALE] = live_value(row, REDDO2D_VARIABLE_LOCAL_YSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_ANGLE] = live_value(row, REDDO2D_VARIABLE_LOCAL_ANGLE);
    value[REDDO2D_PLACEMENT_IMAGE_ALPHA] = world->image_alpha[row];
    value[REDDO2D_PLACEMENT_ACTIVE] = ((world->flags[row] & REDDO2D_INACTIVE_SELF) == 0u) ? REDDO2D_FIXED(1) : 0;
    return 1;
}

int game_live_written(const GameLiveCfg *args)
{
    embed_i32 fixed = 0;
    const unsigned int row = game_live_plays(args) ? game_live_row(args) : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (statement_fixed(args->value, &fixed) != REDDO2D_READ))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_live.runner->world, .row = row,
               .variable = args->variable, .value = fixed);
    return 1;
}
