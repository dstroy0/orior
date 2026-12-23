// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.c: a new name of an instance (game_rename.h). A parent stands before its children. Thus the span from its
// line to the line of its last child has each line that changes. That span goes to the view as one replace.
//
// The text between those lines stays. The first read of the text gives the size of the cell. The second read fills it,
// as the write of a parent does (game_nest.c)
#include "game_rename.h"
#include "game_editor.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_replace.h"
#include "game_tree.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The write of a name: its call, the last instance whose line changes, and the count of those lines. Then the cell of
// the text with its room
typedef struct
{
    const GameRenameCfg *args;
    unsigned int last;
    unsigned int lines;
    char *put;
    size_t room;
    GameReplace replace;
} GameRenameEntry;

// the place of each instance among the instances of the new text, which is its own
static unsigned int s_places[REDDO2D_INSTANCES];

// 1 where the line of the instance `at` changes: that of the instance itself, and that of each child
static int rename_changes(const GameRenameCfg *args, unsigned int at)
{
    return (at == args->index) || (args->game->placements[at].parent == args->index);
}

// 1 where the instance `at` has the new name
static int rename_has(const GameRenameCfg *args, unsigned int at)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->game->placements[at].name, .other = args->name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

// the place past the line of the instance `at`, inside the call that reads the text. The length is in its bounds
static unsigned int rename_end(const GameRenameEntry *entry, const EachTextLengthCfg *args, unsigned int at)
{
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = entry->args->game->placements[at].at);
}

// 1 where the text has the last line that changes
static int rename_fits(const GameRenameEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->last].at < args->length);
}

// the room of the text that goes in, inside the call that reads the text
static void rename_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the name
    GameRenameEntry *const entry = (GameRenameEntry *)args->context;
    if (rename_fits(entry, args))
    {
        const unsigned int from = entry->args->game->placements[entry->args->index].at;
        entry->room = (size_t)(rename_end(entry, args, entry->last) - from) +
                      ((size_t)entry->lines * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// the lines of the span built into the cell, inside the call that reads the text
static void rename_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the name
    GameRenameEntry *const entry = (GameRenameEntry *)args->context;
    const GameRenameCfg *const cfg = entry->args;
    const Reddo2dPlacement *const first = &cfg->game->placements[cfg->index];
    const Reddo2dPlacement *const last = &cfg->game->placements[entry->last];
    if (!rename_fits(entry, args))
    {
        return;
    }
    const GameNestEdit renamed = {.name = cfg->name};
    const GameNestEdit parented = {.parented = 1u, .parent = cfg->name};
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = first->at;
    int reads = 1;
    for (unsigned int at = cfg->index; reads && (at <= entry->last); at += 1u)
    {
        if (rename_changes(cfg, at))
        {
            mmgr_line_put_n(&out, args->text + from, cfg->game->placements[at].at - from);
            // the length is REDDO2D_FILE_BYTES at most, as rename_fits tested
            reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = cfg->game, .text = args->text,
                               .length = (unsigned int)args->length, .index = at,
                               .edit = (at == cfg->index) ? &renamed : &parented, .out = &out);
            from = rename_end(entry, args, at);
        }
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + last->at, from - last->at),
                                   .ready = reads && (bytes != 0ULL)};
}

unsigned int game_rename_written(const GameRenameCfg *args)
{
    const unsigned int count = args->game->count.placements;
    if (args->name[0] == '\0')
    {
        return REDDO2D_WORD_COUNT;
    }
    if (rename_has(args, args->index))
    {
        return REDDO2D_READ;
    }
    GameRenameEntry entry = {.args = args, .last = args->index};
    int twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        twice = twice || rename_has(args, at);
        const int changes = rename_changes(args, at);
        entry.last = changes ? at : entry.last;
        entry.lines += changes ? 1u : 0u;
        s_places[at] = at;
    }
    if (twice)
    {
        return REDDO2D_TWICE;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = rename_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = rename_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_NONE});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (sent)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = count);
    }
    return sent ? REDDO2D_READ : REDDO2D_UNKNOWN;
}
