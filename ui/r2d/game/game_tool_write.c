// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_write.c: the calls of game_tool_write.h, with the steps that only they take
#include "game_tool_write.h"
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

// the least change of a value that the write of a number shows
#define TOOL_LEAST 0.0005

// the value of `entry` whose word is the first at `at` or after it, GAME_TOOL_VALUES for none
unsigned int game_tool_next(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int at)
{
    unsigned int next = GAME_TOOL_VALUES;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const Reddo2dGameKey *const key = &keys[s_values[value].row];
        const int goes = (((entry->written >> value) & 1u) != 0u) && (key->at != REDDO2D_NONE) && (key->at >= at);
        next = (goes && ((next == GAME_TOOL_VALUES) || (key->at < keys[s_values[next].row].at))) ? value : next;
    }
    return next;
}

// 1 where the line has no key for the value `value` and needs one, as the object has another value
int game_tool_needed(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int value)
{
    if ((((entry->written >> value) & 1u) == 0u) || (keys[s_values[value].row].at != REDDO2D_NONE))
    {
        return 0;
    }
    const double from = (double)entry->object->value[s_values[value].object] / 65536.0;
    return arith_abs(entry->value[value] - from) >= TOOL_LEAST;
}
