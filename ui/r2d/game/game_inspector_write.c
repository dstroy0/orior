// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_write.c: the calls of game_inspector_write.h, with the steps that only they take
#include "game_inspector_write.h"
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
#include "game_replace.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the bytes that part the words of a line, and those that end it
static const char s_write_gaps[] = " \t\r\n";

// The write of an edit, laid against its line inside the call that reads the text. First the call, then the text that
// goes in. Last the answer of the span, and the replace
typedef struct
{
    const GameInspectorWriteCfg *args;
    char put[GAME_INSPECTOR_ENTRY_BYTES];
    unsigned int answer;
    GameReplace replace;
} GameInspectorEntry;

static void inspector_entry_read(const EachTextLengthCfg *args);

unsigned int game_inspector_last(const GameInspectorWriteCfg *args)
{
    unsigned int end = args->at;
    for (unsigned int key = 0u; key < args->count; key += 1u)
    {
        const int given = args->keys[key].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? args->keys[key].at : 0u), args->keys[key].length};
        // each end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        end = (past > end) ? past : end;
    }
    return end;
}

void game_inspector_placed(const GameInspectorWriteCfg *args)
{
    const Reddo2dGameKey *const key = &args->keys[args->word];
    const int given = key->at != REDDO2D_NONE;
    const StatementWord word = {args->text + (given ? key->at : 0u), key->length};
    // each end of a word is inside the text, whose length is an unsigned int
    *args->row_out = (GameInspectorRow){
        .shown = {.key = key->key, .given = given ? 1u : 0u, .keyed = key->keyed, .spaced = key->spaced},
        .line_at = args->at,
        .at = given ? (unsigned int)(statement_word_from(args->text, word) - args->text) : REDDO2D_NONE,
        .past = given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u,
        .from = key->from,
        .end = args->end,
        .word = args->word};
}

unsigned int game_inspector_span(const GameInspectorWriteCfg *args)
{
    const GameInspectorRow *const row = args->row;
    const int empty = args->field_length == 0u;
    if (empty && ((row->shown.given == 0u) || (row->from == REDDO2D_NONE)))
    {
        return (row->shown.given == 0u) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT;
    }
    if (empty)
    {
        // Explicit cast reads the byte before the key as the unsigned byte that chr seeks
        const int gap = (row->from > row->line_at) &&
                        (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_write_gaps, .cap = 2u,
                                    .byte = (uint8_t)args->line[row->from - row->line_at - 1u]) != NULL);
        *args->from_out = (unsigned long long)(row->from - row->line_at) - (gap ? 1ULL : 0ULL);
        *args->to_out = (unsigned long long)(row->past - row->line_at);
        return REDDO2D_READ;
    }
    const int given = row->shown.given != 0u;
    *args->from_out = (unsigned long long)((given ? row->at : row->end) - row->line_at);
    *args->to_out = (unsigned long long)((given ? row->past : row->end) - row->line_at);
    if (!given)
    {
        mmgr_line_ch(args->put, (row->added != 0u) ? '\n' : ' ');
    }
    if (!given && (row->shown.keyed != 0u))
    {
        mmgr_line_put(args->put, row->shown.key);
        mmgr_line_ch(args->put, ' ');
    }
    // a word with a gap goes in quotes
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->field, .cap = args->field_length,
                                  .other = s_write_gaps, .other_cap = sizeof(s_write_gaps) - 1u) != args->field_length;
    mmgr_line_put(args->put, parted ? "\"" : "");
    mmgr_line_put_n(args->put, args->field, args->field_length);
    mmgr_line_put(args->put, parted ? "\"" : "");
    return REDDO2D_READ;
}

// The write of the edit laid against the line of its row, inside the call that reads the text
static void inspector_entry_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the edit
    GameInspectorEntry *const entry = (GameInspectorEntry *)args->context;
    const GameInspectorRow *const row = entry->args->row;
    if (row->end > args->length)
    {
        return;
    }
    const char *const line = args->text + row->line_at;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    GameInspectorWriteCfg span = *entry->args;
    span.line = line;
    span.put = &put;
    span.from_out = &from;
    span.to_out = &to;
    entry->answer = game_inspector_span(&span);
    if (entry->answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned long long number = (unsigned long long)row->shown.line - 1ULL;
    const unsigned long long column = game_inspector_units(line, from);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = mmgr_line_finish(&put),
                                   .from_line = number,
                                   .from_column = column,
                                   .to_line = number,
                                   .to_column = column + game_inspector_units(line + from, to - from),
                                   .ready = 1};
}

unsigned int game_inspector_entered(const GameInspectorWriteCfg *args)
{
    GameInspectorEntry entry = {.args = args, .answer = REDDO2D_UNKNOWN};
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = inspector_entry_read,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_NONE});
    return (entry.answer != REDDO2D_READ) ? entry.answer : (sent ? REDDO2D_READ : REDDO2D_UNKNOWN);
}
