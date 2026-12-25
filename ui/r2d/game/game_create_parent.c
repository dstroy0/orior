// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create_parent.c: the calls of game_create_parent.h, with the steps that only they take
#include "game_create_parent.h"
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
#include "game_nest_line.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the end of the line of the instance `at`
unsigned int game_parent_end(const GameCreateParentEntry *entry, const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as game_parent_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = entry->args->game->placements[at].at);
}

// 1 where the text has the place of each line
int game_parent_fits(const GameCreateParentEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->last].at < args->length);
}

// The room of the lines, inside the call that reads the text
void game_parent_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    if (game_parent_fits(entry, args))
    {
        const unsigned int from = entry->args->game->placements[entry->first].at;
        // the two lines of the parent have the object twice, and a line of a top gets one more name
        entry->room = (size_t)(game_parent_end(entry, args, entry->last) - from) +
                      (((size_t)entry->tops + 2u) * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// the line of the new object and that of its instance onto `out`
void game_parent_line_put(const GameCreateParentEntry *entry, VerbaLinea *out)
{
    const Reddo2dGame *const game = entry->args->game;
    const unsigned int up = game->placements[entry->first].parent;
    mmgr_line_put(out, "object ");
    mmgr_line_put(out, entry->args->object);
    mmgr_line_put(out, "\ninstance ");
    mmgr_line_put(out, entry->args->object);
    mmgr_line_ch(out, ' ');
    statement_value_put(out, (double)entry->x / 65536.0);
    mmgr_line_ch(out, ' ');
    statement_value_put(out, (double)entry->y / 65536.0);
    if (up != REDDO2D_NONE)
    {
        mmgr_line_put(out, " parent ");
        statement_name_put(out, game->placements[up].name);
    }
    mmgr_line_put(out, " name ");
    mmgr_line_put(out, entry->name);
    mmgr_line_ch(out, '\n');
}

// The lines built into the cell, inside the call that reads the text
void game_parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *const last = &game->placements[entry->last];
    if (!game_parent_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    game_parent_line_put(entry, &out);
    unsigned int from = first->at;
    int reads = 1;
    for (unsigned int at = entry->first; reads && (at <= entry->last); at += 1u)
    {
        if (entry->marked[at] == 0u)
        {
            continue;
        }
        const Reddo2dPlacement *const placement = &game->placements[at];
        GameNestEdit edit = {
            .parented = 1u, .parent = entry->name, .written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)};
        edit.value[GAME_TOOL_X] = (double)(placement->x - entry->x) / 65536.0;
        edit.value[GAME_TOOL_Y] = (double)(placement->y - entry->y) / 65536.0;
        mmgr_line_put_n(&out, args->text + from, placement->at - from);
        // the length is REDDO2D_FILE_BYTES at most, as game_parent_fits tested
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text,
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = &out);
        from = game_parent_end(entry, args, at);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + last->at, from - last->at),
                                   .ready = reads && (bytes != 0ULL)};
}

int game_parent_ranged(const Reddo2dGame *game, const unsigned char *tops, GameCreateParentEntry *entry)
{
    const unsigned int count = game->count.placements;
    entry->first = REDDO2D_NONE;
    long long x = 0LL;
    long long y = 0LL;
    int level = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (tops[at] == 0u)
        {
            continue;
        }
        const Reddo2dPlacement *const placement = &game->placements[at];
        entry->first = (entry->first == REDDO2D_NONE) ? at : entry->first;
        entry->last = at;
        entry->tops += 1u;
        level = level && (placement->parent == game->placements[entry->first].parent);
        // REDDO2D_INSTANCES places of 32 bits are far inside a long long
        x += placement->x;
        y += placement->y;
    }
    if (entry->tops == 0u)
    {
        return 0;
    }
    entry->x = x / (long long)entry->tops;
    entry->y = y / (long long)entry->tops;
    return level;
}
