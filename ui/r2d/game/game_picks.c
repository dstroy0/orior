// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.c: the calls of game_picks.h, with the steps that only they take
#include "game_picks.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/compositor/compositor.h"
#include "../../../includes/compositor/compositor_internal.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/system_calls/query_internal.h"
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
