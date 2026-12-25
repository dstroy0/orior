// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy.c: the calls of game_copy.h, with the steps that only they take
#include "game_copy.h"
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
#include "game_replace.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

static const char *const s_copy_commands[GAME_COPY_COMMANDS] = {
    "cut", "copy", "paste", "paste-as-child-world", "paste-as-child-local", "duplicate", "delete"};

static int copy_object_found(const Reddo2dGame *game, const char *name);

// the place of the command `name` among the commands, GAME_COPY_COMMANDS where it is none of them
unsigned int game_copy_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_COPY_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_copy_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int game_copy_named(const GameCopyCfg *args)
{
    return game_copy_command(args->name) < GAME_COPY_COMMANDS;
}

// 1 where `game` has the object `name`
static int copy_object_found(const Reddo2dGame *game, const char *name)
{
    unsigned int at = 0u;
    while ((at < game->count.objects) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = game->objects[at].name,
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at < game->count.objects;
}

// 1 where `game` has the object of each line of `block`. A block can come from another game
int game_copy_objects_found(const Reddo2dGame *game, const GameCopyBlock *block)
{
    int found = 1;
    for (unsigned int line = 0u; found && (line < block->count); line += 1u)
    {
        Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
        unsigned int count = 0u;
        const int reads =
            EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = block->text, .length = block->length,
                       .at = block->lines[line].at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ;
        if (!reads || (count == 0u) || (keys[0].at == REDDO2D_NONE))
        {
            return 0;
        }
        char object[REDDO2D_CHAIN_BYTES];
        VerbaLinea name = mmgr_line_over(object, sizeof(object));
        mmgr_line_put_n(&name, block->text + keys[0].at, keys[0].length);
        found = (mmgr_line_finish(&name) != 0ULL) && copy_object_found(game, object);
    }
    return found;
}

// the bytes of the line of the new parent put onto the room, inside the call that reads the text
void game_copy_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const unsigned int at = entry->args->game->placements[entry->parent].at;
    if ((args->length <= REDDO2D_FILE_BYTES) && (at < args->length))
    {
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = at);
        entry->room += end - at;
    }
}

// the line of the new parent with its name built into the cell, inside the call that reads the text
void game_copy_parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dPlacement *const parent = &entry->args->game->placements[entry->parent];
    if ((args->length > REDDO2D_FILE_BYTES) || (parent->at >= args->length))
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    const unsigned int end =
        EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = parent->at);
    const GameNestEdit edit = {.name = entry->over};
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    const int reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = args->text, .length = length,
                                 .at = parent->at, .edit = &edit, .out = &out);
    const unsigned long long bytes = mmgr_line_finish(&out);
    const unsigned long long line = (unsigned long long)parent->line - 1ULL;
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .to_line = line,
                                   .to_column = game_inspector_units(args->text + parent->at, end - parent->at),
                                   .ready = reads && (bytes != 0ULL)};
}

// The name of the new parent into the write. 0 where a new name for it passes its bound
int game_copy_parent_named(GameCopyEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if (entry->parent == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dPlacement *const parent = &game->placements[entry->parent];
    entry->named = (parent->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->over, .src = parent->name, .bytes = sizeof(entry->over));
    return (entry->named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                              .base = game->objects[parent->object].name, .name_out = entry->over);
}

static void copy_line_edited(const GameCopyEntry *entry, unsigned int line, GameNestEdit *edit);
static void copy_built(const EachTextLengthCfg *args);

// The changes of the line `line` of the block into `edit`. A child gets the new name of its parent. A top gets the new
// parent, and the values that keep it at its place in the room
static void copy_line_edited(const GameCopyEntry *entry, unsigned int line, GameNestEdit *edit)
{
    const GameCopyLine *const from = &entry->block->lines[line];
    const int top = from->up == REDDO2D_NONE;
    edit->name = (entry->names[line][0] != '\0') ? entry->names[line] : NULL;
    edit->parented = (top && (entry->keeps == COPY_LINE)) ? 0u : 1u;
    edit->parent = top ? ((entry->parent != REDDO2D_NONE) ? entry->over : NULL) : entry->names[from->up];
    Reddo2dTransform inside = {0};
    if (top && (entry->keeps == COPY_WORLD) && game_frames_inside(&entry->frames, entry->parent, &from->frame, &inside))
    {
        EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &from->local, .edit_out = edit);
    }
}

// The lines of the block with their changes built into the cell, each after a line end, inside the call that reads the
// text. They go in after the last instance, or after the statement `game` of a file with none
static void copy_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameCopyBlock *const block = entry->block;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : NULL;
    const unsigned int at = (last != NULL) ? last->at : head->at;
    if ((args->length > REDDO2D_FILE_BYTES) || (at >= args->length))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    int reads = 1;
    for (unsigned int line = 0u; reads && (line < block->count); line += 1u)
    {
        GameNestEdit edit = {0};
        copy_line_edited(entry, line, &edit);
        mmgr_line_ch(&out, '\n');
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = block->text, .length = block->length,
                           .at = block->lines[line].at, .edit = &edit, .out = &out);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                        .length = (unsigned int)args->length, .at = at);
    const unsigned long long line = (unsigned long long)((last != NULL) ? last->line : head->line) - 1ULL;
    const unsigned long long column = game_inspector_units(args->text + at, end - at);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .from_column = column,
                                   .to_line = line,
                                   .to_column = column,
                                   .ready = reads && (bytes != 0ULL)};
}

// The block of `entry` sent to the view, then the name of its parent. 1 where the view took the lines
int game_copy_sent(GameCopyEntry *entry)
{
    int sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = copy_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_BEGUN});
    if (sent && (entry->named != 0u))
    {
        entry->replace.ready = 0;
        sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = game_copy_parent_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_MOVED});
    }
    return sent;
}

// The span from the first line that goes out to the last one, inside the call that reads the text. The lines of the
// instances that go are not in it, and the places of the entry have REDDO2D_NONE for each of them. With no cell, the
// call measures the span alone
void game_copy_deleted_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *last = first;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    unsigned int bytes = 0u;
    unsigned int from = first->at;
    for (unsigned int at = entry->first; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        if ((entry->places[at] != REDDO2D_NONE) || (placement->at >= length))
        {
            continue;
        }
        const unsigned int between = placement->at - from;
        if (entry->put != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->put + bytes, .src = args->text + from, .bytes = between);
        }
        bytes += between;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = placement->at);
        // the line goes with its line end, which the last line of a file can lack
        from = (end < length) ? (end + 1u) : length;
        last = placement;
    }
    entry->room = bytes;
    const int ends = (from > 0u) && (args->text[from - 1u] == '\n');
    entry->replace =
        (GameReplace){.put = (entry->put != NULL) ? entry->put : "",
                      .length = bytes,
                      .from_line = (unsigned long long)first->line - 1ULL,
                      .to_line = (unsigned long long)last->line - (ends ? 0ULL : 1ULL),
                      .to_column = ends ? 0ULL : game_inspector_units(args->text + last->at, from - last->at),
                      .ready = 1};
}
