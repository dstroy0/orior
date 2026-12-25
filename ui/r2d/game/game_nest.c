// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest.c: the calls of game_nest.h, with the steps that only they take
#include "game_nest.h"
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
#include "game_inspector.h"
#include "game_nest_line.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

#define GAME_NEST_FIRST 1u

#define GAME_NEST_LAST 2u

// the active instance made the parent of each other selected one
#define GAME_NEST_HEADS 5u

#define GAME_NEST_COMMANDS 6u

static const char *const s_nest_commands[GAME_NEST_COMMANDS] = {"clear-parent",         "set-as-first-sibling",
                                                                "set-as-last-sibling",  "set-as-default-parent",
                                                                "clear-default-parent", "make-parent"};

// The span of the text at `text` that changes, and the room of the text that goes in for it. Inside the call that reads
// the text
void game_nest_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    const Reddo2dPlacement *const last = &game->placements[game->count.placements - 1u];
    // two more for the first line end and the end of the text
    size_t added = GAME_NEST_LINE_ADDED + 2u;
    if ((args->length > REDDO2D_FILE_BYTES) || (last->at >= args->length))
    {
        return;
    }
    entry->from = REDDO2D_NONE;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const int target = (order->before[at] != REDDO2D_NONE) || (order->after[at] != REDDO2D_NONE);
        const int named = (entry->named != 0u) && (at == entry->args->parent);
        added += (order->top[at] != 0u) ? (size_t)GAME_NEST_LINE_ADDED : 0u;
        if ((order->moves[at] != 0u) || target || named)
        {
            const unsigned int begin = game->placements[at].at;
            // the length is REDDO2D_FILE_BYTES at most, as tested
            const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                                .length = (unsigned int)args->length, .at = begin);
            entry->from = (entry->from == REDDO2D_NONE) ? begin : entry->from;
            entry->to = end;
        }
    }
    // a block of the last line starts at the line end before it
    entry->from -= 1u;
    // the lines keep their bytes, and those of the tops and of the new parent get more
    entry->room = (size_t)(entry->to - entry->from) + added;
}

// the place `at` of the text as a line and a column of the view, from the line of the instance `near`
Position game_nest_position(const Reddo2dGame *game, const char *text, unsigned int near, unsigned int at)
{
    const Reddo2dPlacement *const placement = &game->placements[near];
    return (Position){(unsigned long long)placement->line - 1ULL,
                      game_inspector_units(text + placement->at, at - placement->at)};
}

// the place of the command `name` among the commands, GAME_NEST_COMMANDS where it is none of them
unsigned int game_nest_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_NEST_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_nest_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// The places that the command of `args` gives. Make Parent takes each other selected instance, and each other command
// takes the tops with a parent
GameNestCfg game_nest_command_run(const GameNestCfg *args)
{
    GameNestCfg place = *args;
    const unsigned int command = game_nest_command(args->name);
    place.heads = (command == GAME_NEST_HEADS) ? 1u : 0u;
    place.nested = 1u - place.heads;
    place.parent = (place.heads != 0u) ? args->index : REDDO2D_NONE;
    place.before = REDDO2D_NONE;
    place.own = (command == GAME_NEST_FIRST) ? GAME_NEST_OWN_FIRST
                                             : ((command == GAME_NEST_LAST) ? GAME_NEST_OWN_LAST : GAME_NEST_OWN_NONE);
    return place;
}

int game_nest_named(const GameNestCfg *args)
{
    return game_nest_command(args->name) < GAME_NEST_COMMANDS;
}

static void nest_edited(const GameNestEntry *entry, unsigned int at, GameNestEdit *edit);
static int nest_block_put(const GameNestEntry *entry, const EachTextLengthCfg *args, unsigned int first, int led,
                          VerbaLinea *out);

// The changes of the line of the instance `at` into `edit`. A top with a new parent takes the name of that parent. It
// also takes the values that keep the instance where it is in the room. A value goes in only where it changes
static void nest_edited(const GameNestEntry *entry, unsigned int at, GameNestEdit *edit)
{
    const GameNestCfg *const args = entry->args;
    const Reddo2dPlacement *const placement = &args->game->placements[at];
    const int stays = (args->own != GAME_NEST_OWN_NONE) || (placement->parent == args->parent);
    if ((entry->order->top[at] == 0u) || stays)
    {
        return;
    }
    edit->parented = 1u;
    edit->parent = (args->parent != REDDO2D_NONE) ? entry->name : NULL;
    Reddo2dTransform frame = {0};
    Reddo2dTransform inside = {0};
    if (!game_frames_frame(&entry->frames, at, &frame) ||
        !game_frames_inside(&entry->frames, args->parent, &frame, &inside))
    {
        return;
    }
    const Reddo2dTransform before = {.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &before, .edit_out = edit);
}

// The lines of the list `first` onto `out`, each after a line end where `led` is 1, and else before one. Each top has
// its changes. 1, or 0 where the text has another line at the place of one
static int nest_block_put(const GameNestEntry *entry, const EachTextLengthCfg *args, unsigned int first, int led,
                          VerbaLinea *out)
{
    int reads = 1;
    for (unsigned int at = first; reads && (at != REDDO2D_NONE); at = entry->order->next[at])
    {
        GameNestEdit edit = {0};
        nest_edited(entry, at, &edit);
        mmgr_line_put(out, led ? "\n" : "");
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                           // the length is REDDO2D_FILE_BYTES at most, as game_nest_measured tested
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = out);
        mmgr_line_put(out, led ? "" : "\n");
    }
    return reads;
}

// The text of the span built into the cell of the write, inside the call that reads the text
void game_nest_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    // the length is REDDO2D_FILE_BYTES at most, as game_nest_measured tested
    const unsigned int length = (unsigned int)args->length;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int at = entry->from;
    int reads = 1;
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    for (unsigned int place = 0u; reads && (place < game->count.placements); place += 1u)
    {
        const unsigned int begin = game->placements[place].at;
        if ((begin < entry->from) || (begin > entry->to))
        {
            continue;
        }
        first = (first == REDDO2D_NONE) ? place : first;
        last = place;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = begin);
        if (order->moves[place] != 0u)
        {
            // the line goes out with the line end before it
            mmgr_line_put_n(&out, args->text + at, (begin - 1u) - at);
            at = end;
        }
        if (order->before[place] != REDDO2D_NONE)
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            reads = nest_block_put(entry, args, order->before[place], 0, &out);
            at = begin;
        }
        if (reads && (entry->named != 0u) && (place == entry->args->parent))
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            const GameNestEdit named = {.name = entry->name};
            reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text, .length = length,
                               .index = place, .edit = &named, .out = &out);
            at = end;
        }
        if (reads && (order->after[place] != REDDO2D_NONE))
        {
            mmgr_line_put_n(&out, args->text + at, end - at);
            reads = nest_block_put(entry, args, order->after[place], 1, &out);
            at = end;
        }
    }
    mmgr_line_put_n(&out, args->text + at, entry->to - at);
    const unsigned long long bytes = mmgr_line_finish(&out);
    if (!reads || (bytes == 0ULL))
    {
        return;
    }
    // the span begins at the line end before its first line, and the text that goes in begins with that line end
    const Position from = game_nest_position(game, args->text, first, entry->from + 1u);
    const Position to = game_nest_position(game, args->text, last, entry->to);
    entry->replace = (GameReplace){.put = entry->put + 1,
                                   .length = bytes - 1ULL,
                                   .from_line = from.line,
                                   .from_column = from.col,
                                   .to_line = to.line,
                                   .to_column = to.col,
                                   .ready = 1};
}
