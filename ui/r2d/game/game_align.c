// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_align.c: the calls of game_align.h, with the steps that only they take
#include "game_align.h"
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
