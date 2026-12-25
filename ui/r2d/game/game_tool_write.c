// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_write.c: the calls of game_tool_write.h, with the steps that only they take
#include "game_tool_write.h"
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
#include "game_inspector.h"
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

void game_tool_line_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the drag
    GameToolEntry *const entry = (GameToolEntry *)args->context;
    unsigned int count = 0u;
    // a text of a game is below REDDO2D_FILE_BYTES, as the read of the editor holds it, and fits an unsigned int
    const int reads =
        (args->length <= REDDO2D_FILE_BYTES) && (entry->placement->at < args->length) &&
        (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                    .at = entry->placement->at, .keys_out = entry->keys, .keys_count_out = &count) == REDDO2D_READ);
    // a line of another statement stands there after an edit that the editor did not read yet
    if (!reads || (count != (TOOL_PLACES + REDDO2D_PLACEMENT_KEYS)) ||
        (entry->keys[s_values[GAME_TOOL_Y].row].at == REDDO2D_NONE))
    {
        return;
    }
    unsigned int end = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int given = entry->keys[row].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? entry->keys[row].at : 0u), entry->keys[row].length};
        // the end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        end = (past > end) ? past : end;
    }
    const unsigned int first = entry->keys[s_values[GAME_TOOL_X].row].at;
    if ((end - first) > TOOL_LINE_BYTES)
    {
        return;
    }
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    unsigned int at = first;
    for (unsigned int value = game_tool_next(entry, entry->keys, at); value != GAME_TOOL_VALUES;
         value = game_tool_next(entry, entry->keys, at))
    {
        const Reddo2dGameKey *const key = &entry->keys[s_values[value].row];
        mmgr_line_put_n(&put, args->text + at, key->at - at);
        statement_value_put(&put, entry->value[value]);
        at = key->at + key->length;
    }
    mmgr_line_put_n(&put, args->text + at, end - at);
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        if (game_tool_needed(entry, entry->keys, value))
        {
            mmgr_line_ch(&put, ' ');
            mmgr_line_put(&put, entry->keys[s_values[value].row].key);
            mmgr_line_ch(&put, ' ');
            statement_value_put(&put, entry->value[value]);
        }
    }
    const unsigned long long length = mmgr_line_finish(&put);
    const char *const line = args->text + entry->placement->at;
    const unsigned long long number = (unsigned long long)entry->placement->line - 1ULL;
    const int same = (length == (unsigned long long)(end - first)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + first, .other = entry->put,
                                 .bytes = (embed_word)length) == 0);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = length,
                                   .from_line = number,
                                   .from_column = game_inspector_units(line, first - entry->placement->at),
                                   .to_line = number,
                                   .to_column = game_inspector_units(line, end - entry->placement->at),
                                   .ready = !same};
}
