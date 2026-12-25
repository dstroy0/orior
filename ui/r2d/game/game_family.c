// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_family.c: the calls of game_family.h, with the steps that only they take
#include "game_family.h"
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
#include "game_replace.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// The write of the lines. First the call, the first and the last instance whose line changes, and the count of those
// lines. Then the cell of the text that goes in, its size, and the replace
typedef struct
{
    const GameFamilyCfg *args;
    unsigned int first;
    unsigned int last;
    unsigned int lines;
    char *put;
    size_t room;
    GameReplace replace;
} GameFamilyEntry;

static int family_has(const GameFamilyCfg *args, unsigned int at);
static unsigned int family_end(const EachTextLengthCfg *args, unsigned int from);
static unsigned int family_start(const EachTextLengthCfg *args, unsigned int from, unsigned int lines);
static int family_fits(const GameFamilyEntry *entry, const EachTextLengthCfg *args);
static void family_measured(const EachTextLengthCfg *args);
static void family_built(const EachTextLengthCfg *args);

// 1 for each instance whose line changes
static int family_has(const GameFamilyCfg *args, unsigned int at)
{
    return (args->marks != NULL) ? (args->marks[at] != 0u)
                                 : ((at == args->index) || (args->game->placements[at].parent == args->index));
}

// the end of the line that begins at `from`
static unsigned int family_end(const EachTextLengthCfg *args, unsigned int from)
{
    // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = from);
}

// the start of the line `lines` lines after the one that begins at `from`, or the end of the text
static unsigned int family_start(const EachTextLengthCfg *args, unsigned int from, unsigned int lines)
{
    unsigned int at = from;
    for (unsigned int line = 0u; (line < lines) && (at < args->length); line += 1u)
    {
        const unsigned int end = family_end(args, at);
        at = (end < args->length) ? (end + 1u) : end;
    }
    return at;
}

// 1 where the text has the place of the first line
static int family_fits(const GameFamilyEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->first].at < args->length);
}

// The room of the lines, inside the call that reads the text
static void family_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    if (family_fits(entry, args))
    {
        const Reddo2dPlacement *const placements = entry->args->game->placements;
        const unsigned int from = placements[entry->first].at;
        const unsigned int lines = placements[entry->last].line - placements[entry->first].line;
        entry->room = (size_t)(family_end(args, family_start(args, from, lines)) - from) +
                      ((size_t)entry->lines * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// The lines built into the cell, inside the call that reads the text
static void family_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    const GameFamilyCfg *const cfg = entry->args;
    const Reddo2dPlacement *const first = &cfg->game->placements[entry->first];
    const Reddo2dPlacement *const last = &cfg->game->placements[entry->last];
    if (!family_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = first->at;
    // the start and the number of the line that the walk is at
    unsigned int start = first->at;
    unsigned int number = first->line;
    int reads = 1;
    for (unsigned int at = entry->first; reads && (at <= entry->last); at += 1u)
    {
        if (family_has(cfg, at))
        {
            GameNestEdit edit = {0};
            start = family_start(args, start, cfg->game->placements[at].line - number);
            number = cfg->game->placements[at].line;
            mmgr_line_put_n(&out, args->text + from, start - from);
            // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
            reads = cfg->edited(cfg->context, at, &edit) &&
                    EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = args->text,
                               .length = (unsigned int)args->length, .at = start, .edit = &edit, .out = &out);
            from = family_end(args, start);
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
                                   .to_column = game_inspector_units(args->text + start, from - start),
                                   .ready = reads && (bytes != 0ULL) && !same};
}

unsigned int game_family_written(const GameFamilyCfg *args)
{
    GameFamilyEntry entry = {.args = args};
    for (unsigned int at = 0u; at < args->game->count.placements; at += 1u)
    {
        const int has = family_has(args, at);
        entry.first = (has && (entry.lines == 0u)) ? at : entry.first;
        entry.last = has ? at : entry.last;
        entry.lines += has ? 1u : 0u;
    }
    if (entry.lines == 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = family_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = family_built, .context = &entry, .replace = &entry.replace, .drag = args->drag});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return sent ? REDDO2D_READ : REDDO2D_UNKNOWN;
}
