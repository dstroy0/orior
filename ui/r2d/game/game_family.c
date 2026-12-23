// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_family.c: the lines of an instance and of its children (game_family.h). A parent stands before its children.
// Thus the span from its line to the line of its last child has each line that changes. That span goes to the view as
// one replace.
//
// The text between those lines stays. The first read of the text gives the size of the cell. The second read fills it,
// as the write of a parent does (game_nest.c)
#include "game_family.h"
#include "game_editor.h"
#include "game_inspector.h"
#include "game_replace.h"

#include "memoria_operor/memoria_operor.h"

// The write of the lines. First the call, the last instance whose line changes, and the count of those lines. Then the
// cell of the text that goes in, its size, and the replace
typedef struct
{
    const GameFamilyCfg *args;
    unsigned int last;
    unsigned int lines;
    char *put;
    size_t room;
    GameReplace replace;
} GameFamilyEntry;

// 1 for the instance and for each of its children
static int family_has(const GameFamilyCfg *args, unsigned int at)
{
    return (at == args->index) || (args->game->placements[at].parent == args->index);
}

// the end of the line of the instance `at`
static unsigned int family_end(const GameFamilyEntry *entry, const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = entry->args->game->placements[at].at);
}

// 1 where the text has the place of each line
static int family_fits(const GameFamilyEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->last].at < args->length);
}

// The room of the lines, inside the call that reads the text
static void family_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    if (family_fits(entry, args))
    {
        const unsigned int from = entry->args->game->placements[entry->args->index].at;
        entry->room = (size_t)(family_end(entry, args, entry->last) - from) +
                      ((size_t)entry->lines * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// The lines built into the cell, inside the call that reads the text
static void family_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    const GameFamilyCfg *const cfg = entry->args;
    const Reddo2dPlacement *const first = &cfg->game->placements[cfg->index];
    const Reddo2dPlacement *const last = &cfg->game->placements[entry->last];
    if (!family_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = first->at;
    int reads = 1;
    for (unsigned int at = cfg->index; reads && (at <= entry->last); at += 1u)
    {
        if (family_has(cfg, at))
        {
            GameNestEdit edit = {0};
            mmgr_line_put_n(&out, args->text + from, cfg->game->placements[at].at - from);
            // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
            reads = cfg->edited(cfg->context, at, &edit) &&
                    EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = cfg->game, .text = args->text,
                               .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = &out);
            from = family_end(entry, args, at);
        }
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the same text is no change, and it makes no step of the undo
    const int same = (bytes == (unsigned long long)(from - first->at)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + first->at, .other = entry->put,
                                 .bytes = (embed_word)bytes) == 0);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + last->at, from - last->at),
                                   .ready = reads && (bytes != 0ULL) && !same};
}

unsigned int game_family_written(const GameFamilyCfg *args)
{
    GameFamilyEntry entry = {.args = args, .last = args->index};
    for (unsigned int at = args->index; at < args->game->count.placements; at += 1u)
    {
        const int has = family_has(args, at);
        entry.last = has ? at : entry.last;
        entry.lines += has ? 1u : 0u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = family_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = family_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_NONE});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return sent ? REDDO2D_READ : REDDO2D_UNKNOWN;
}
