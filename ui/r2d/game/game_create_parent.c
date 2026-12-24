// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create_parent.c: Create Empty Parent (game_create_parent.h). The line of the new parent goes before that of the
// first top, and each top keeps its place in the text. Thus a parent stands before its children.
//
// The new parent has no turn and the scale 1, and the change of a place is then a difference. The span from the first
// top to the last one goes to the view as one replace, as that of a family does (game_family.c)
#include "game_create_parent.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_picks.h"
#include "game_replace.h"
#include "game_tree.h"

#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// The write: its call, the first top and the last one, and their count. Then the place of the new parent and its name.
// Last, the cell of the text, its size, and the replace
typedef struct
{
    const GameCreateParentCfg *args;
    unsigned int first;
    unsigned int last;
    unsigned int tops;
    long long x;
    long long y;
    char name[REDDO2D_CHAIN_BYTES];
    char *put;
    size_t room;
    GameReplace replace;
} GameCreateParentEntry;

// 1 for each instance that goes below the new parent
static unsigned char s_tops[REDDO2D_INSTANCES];

// the place of each instance among the instances of the new text
static unsigned int s_places[REDDO2D_INSTANCES];

// The tops marked, with the first of them, the last one and the mean of their places. 1, or 0 where there is none or
// where two of them have different parents
static int parent_ranged(GameCreateParentEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if ((game == NULL) || (entry->args->index >= game->count.placements))
    {
        return 0;
    }
    const unsigned int count = game->count.placements;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = entry->args->index, .count = count, .tops_out = s_tops});
    entry->first = REDDO2D_NONE;
    long long x = 0LL;
    long long y = 0LL;
    int level = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (s_tops[at] == 0u)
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

int game_create_parent_offered(const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args};
    return parent_ranged(&entry);
}

// the end of the line of the instance `at`
static unsigned int parent_end(const GameCreateParentEntry *entry, const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as parent_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = entry->args->game->placements[at].at);
}

// 1 where the text has the place of each line
static int parent_fits(const GameCreateParentEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->last].at < args->length);
}

// The room of the lines, inside the call that reads the text
static void parent_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    if (parent_fits(entry, args))
    {
        const unsigned int from = entry->args->game->placements[entry->first].at;
        // the two lines of the parent have the object twice, and a line of a top gets one more name
        entry->room = (size_t)(parent_end(entry, args, entry->last) - from) +
                      (((size_t)entry->tops + 2u) * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// the line of the new object and that of its instance onto `out`
static void parent_line_put(const GameCreateParentEntry *entry, VerbaLinea *out)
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
static void parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *const last = &game->placements[entry->last];
    if (!parent_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    parent_line_put(entry, &out);
    unsigned int from = first->at;
    int reads = 1;
    for (unsigned int at = entry->first; reads && (at <= entry->last); at += 1u)
    {
        if (s_tops[at] == 0u)
        {
            continue;
        }
        const Reddo2dPlacement *const placement = &game->placements[at];
        GameNestEdit edit = {
            .parented = 1u, .parent = entry->name, .written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)};
        edit.value[GAME_TOOL_X] = (double)(placement->x - entry->x) / 65536.0;
        edit.value[GAME_TOOL_Y] = (double)(placement->y - entry->y) / 65536.0;
        mmgr_line_put_n(&out, args->text + from, placement->at - from);
        // the length is REDDO2D_FILE_BYTES at most, as parent_fits tested
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text,
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = &out);
        from = parent_end(entry, args, at);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + last->at, from - last->at),
                                   .ready = reads && (bytes != 0ULL)};
}

int game_create_parent_written(const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args};
    if (!parent_ranged(&entry) || !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = args->game,
                                              .base = args->object, .name_out = entry.name))
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = parent_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = parent_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_places[at] = at + ((at >= entry.first) ? 1u : 0u);
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = count + 1u);
    *args->index_out = entry.first;
    return 1;
}
