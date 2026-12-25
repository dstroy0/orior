// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.c: the calls of game_picks.h, with the steps that only they take
#include "game_picks.h"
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
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

static const char *const s_picks_commands[PICKS_COMMANDS] = {"select-all", "deselect-all", "select-children",
                                                             "invert-selection"};

// 1 where the row `read` is in the selection, as `chosen` gives it, with no selected row over it. `top` is the depth of
// the last such row, and a depth past each row for none. The rows below it come next, each of them deeper. Thus a walk
// over the rows needs no memory
int game_picks_top(const R2dGameTreeRow *read, int chosen, unsigned int *top)
{
    *top = (read->depth <= *top) ? REDDO2D_NONE : *top;
    const int is = chosen && (*top == REDDO2D_NONE);
    *top = is ? read->depth : *top;
    return is;
}

// the place of the command `name` among the commands, PICKS_COMMANDS where it is none of them
unsigned int game_picks_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < PICKS_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_picks_commands[at], .other = name,
                                                .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int r2d_game_picks_named(const R2dGamePicksCfg *args)
{
    return game_picks_command(args->name) < PICKS_COMMANDS;
}

unsigned int game_picks_row(const GameTreeRows *tree, unsigned int index)
{
    unsigned int at = 0u;
    while ((at < tree->count) && ((tree->rows[at].kind != R2D_GAME_TREE_INSTANCE) || (tree->rows[at].index != index)))
    {
        at += 1u;
    }
    return (at < tree->count) ? at : REDDO2D_NONE;
}

int game_picks_instances(const GameTreeRows *tree)
{
    unsigned int first = 0u;
    while ((first < tree->count) && (tree->rows[first].kind != R2D_GAME_TREE_INSTANCE))
    {
        first += 1u;
    }
    return first < tree->count;
}

void game_picks_marked(const GameTreeRows *tree, const R2dGamePicksCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < tree->count; at += 1u)
    {
        const R2dGameTreeRow *const read = &tree->rows[at];
        const int below = !game_picks_top(read, read->chosen != 0u, &top) && (top != REDDO2D_NONE);
        if ((read->kind == R2D_GAME_TREE_INSTANCE) && (read->index < args->count))
        {
            args->tops_out[read->index] = (read->chosen != 0u) ? 1u : (below ? 2u : 0u);
        }
    }
}

unsigned int game_picks_count(const GameTreeRows *tree, const R2dGamePicksCfg *args)
{
    unsigned int top = REDDO2D_NONE;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < tree->count; at += 1u)
    {
        const R2dGameTreeRow *const read = &tree->rows[at];
        const int is = game_picks_top(read, read->chosen != 0u, &top);
        count += (args->tops ? is : (read->chosen != 0u)) ? 1u : 0u;
    }
    return count;
}

void game_picks_tops(const GameTreeRows *tree, const R2dGamePicksCfg *args, int has)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    if (!has)
    {
        if ((args->index < args->count) && !args->heads)
        {
            args->tops_out[args->index] = 1u;
        }
        return;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < tree->count; at += 1u)
    {
        const R2dGameTreeRow *const read = &tree->rows[at];
        const int chosen = (read->chosen != 0u) && !(args->heads && (read->index == args->index));
        if (game_picks_top(read, chosen, &top) && (read->index < args->count))
        {
            args->tops_out[read->index] = 1u;
        }
    }
}
