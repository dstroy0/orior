// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_align.c: the calls of game_align.h, with the steps that only they take
#include "game_align.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_frames.h"
#include "game_nest_line.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

#define GAME_ALIGN_COMMANDS 5u

static const char *const s_align_commands[GAME_ALIGN_COMMANDS] = {
    "center-on-children", "move-to-view", "align-with-view", "align-view-to-selected", "toggle-active-state"};

// the place of the command `name` among the commands, GAME_ALIGN_COMMANDS where it is none of them
unsigned int game_align_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_ALIGN_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_align_commands[at],
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int game_align_named(const GameAlignCfg *args)
{
    return game_align_command(args->name) < GAME_ALIGN_COMMANDS;
}

// The Transform in the room of the parent `index` at the mean place of its children, into `center`, from the frames
// `frames`. 1, or 0 where it has no child
int game_align_centered(const GameAlignCfg *args, const GameFrames *frames, GameAlignCenter *center)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    embed_i64 across = 0;
    embed_i64 down = 0;
    embed_i64 count = 0;
    for (unsigned int at = args->index; at < game->count.placements; at += 1u)
    {
        Reddo2dTransform child = {0};
        if ((game->placements[at].parent == args->index) && game_frames_frame(frames, at, &child))
        {
            across += child.x;
            down += child.y;
            count += 1;
        }
    }
    *center = (GameAlignCenter){.game = game, .index = args->index, .frames = *frames};
    if ((count == 0) || !game_frames_frame(frames, args->index, &center->frame))
    {
        return 0;
    }
    // a mean lies between the places of the children, which have 32 bits
    center->frame.x = (embed_i32)(across / count);
    center->frame.y = (embed_i32)(down / count);
    return 1;
}

// The new place of the instance `at` inside its parent. The instance is the parent that moves or one of its children.
// 1, or 0 where a parent with no area gives no way back
int game_align_center_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the parent that goes to the middle
    const GameAlignCenter *const center = (const GameAlignCenter *)context;
    Reddo2dTransform child = {0};
    Reddo2dTransform local = {0};
    const int reads =
        (at == center->index)
            ? game_frames_local(&center->frames, at, &center->frame, &local)
            : (game_frames_frame(&center->frames, at, &child) &&
               reddo2d_transform.in(&(Reddo2dTransformCfg){.parent = &center->frame, .world = &child, .out = &local}));
    const Reddo2dTransform before = {.x = center->game->placements[at].x, .y = center->game->placements[at].y};
    const Reddo2dTransform now = {.x = local.x, .y = local.y};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    return reads;
}
