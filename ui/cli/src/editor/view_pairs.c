// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_pairs.c: the calls of view_pairs.h, with the steps that only they take
#include "view_pairs.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

#define CLI_VIEW_PAIR_LINES 3000ULL

#define CLI_VIEW_STATE 1024u

// The pair read over the lines about a cursor: the request, the state of the first line, and the first line and the
// cursor's line. Last, the pair and bracket the read finds
typedef struct
{
    ViewPairRead *read;
    const char *state;
    unsigned long long first;
    unsigned long long line;
    SymbolPosition found[2];
    int bracket;
} ViewPairLines;

static void view_pair_lines(const EachTextLengthCfg *args);
static int view_pair_within(const ViewCtx *args);

// The closer of the pair `unit` opens, and a quote's closer is itself, or 0 where it opens none. Then whether `unit`
// closes a pair or is a quote. Last, whether it closes a bracket pair, one whose closer is not its opener
unsigned int view_closer_get(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if (args->view_read->pair_open[at] == args->unit)
        {
            return args->view_read->pair_close[at];
        }
    }
    for (unsigned int at = 0u; at < args->view_read->quotes; at += 1u)
    {
        if (args->view_read->quote[at] == args->unit)
        {
            return args->unit;
        }
    }
    return 0u;
}

int view_closes(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if (args->view_read->pair_close[at] == args->unit)
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; at < args->view_read->quotes; at += 1u)
    {
        if (args->view_read->quote[at] == args->unit)
        {
            return 1;
        }
    }
    return 0;
}

int view_closes_bracket(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if ((args->view_read->pair_close[at] == args->unit) && (args->view_read->pair_open[at] != args->unit))
        {
            return 1;
        }
    }
    return 0;
}

// whether `open` and `close` are a bracket pair of the language's, or a quote and itself where `quoted` is 1
int view_on_pair(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if ((args->view_read->pair_open[at] == args->open) && (args->view_read->pair_close[at] == args->close) &&
            (args->open != args->close))
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; args->quoted && (at < args->view_read->quotes); at += 1u)
    {
        if ((args->view_read->quote[at] == args->open) && (args->open == args->close))
        {
            return 1;
        }
    }
    return 0;
}

// the bracket pair at the cursor read off the lines the document gives
static void view_pair_lines(const EachTextLengthCfg *args)
{
    ViewPairLines *const lines = (ViewPairLines *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    lines->read->found =
        EMBED_CALL(symbols_path_text_size_state.pair, SymbolsPathTextSizeStateCfg, .path = lines->read->path,
                   .state = (lines->state[0] != '\0') ? lines->state : "root", .text = args->text, .size = args->length,
                   .at_symbol_position = (SymbolPosition){(unsigned int)(lines->line - lines->first),
                                                          (unsigned int)lines->read->cursor.col},
                   .pair = lines->found, .bracket_pointer = &lines->bracket);
}

// The bracket pair at the cursor of `read` within `reach` lines of it, into its `pair` and `found`. The bracket that
// ends at the cursor comes first, else the one that starts at it, and the one it pairs with second. The lines read
// start from the state the tree keeps for the first of them. Returns whether a bracket of a pair stands at the cursor
// at all, which a wider reach may still pair
static int view_pair_within(const ViewCtx *args)
{
    args->read->found = 0;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    (void)EMBED_CALL(document_key_low.bounds, DocumentKeyLowCfg, .key = args->read->key, .low = &low, .high = &high);
    const unsigned long long line = args->read->cursor.line;
    const unsigned long long reach = (line > args->reach) ? (line - args->reach) : 0ULL;
    const unsigned long long start = (reach > low) ? reach : low;
    const unsigned long long end =
        ((high != 0ULL) && ((line + args->reach) >= high)) ? (high - 1ULL) : (line + args->reach);
    const unsigned long long first = (start < line) ? start : line;
    const unsigned long long last = (end > line) ? end : line;
    char state[CLI_VIEW_STATE];
    state[0] = '\0';
    ViewPairLines lines = {args->read, state, first, line, {{0u, 0u}, {0u, 0u}}, 0};
    if (!EMBED_CALL(document_key.lines_each, DocumentKeyCfg, .key = args->read->key, .first = first, .last = last,
                    .state = state, .capacity = EMBED_SIZEOF(state), .each = view_pair_lines, .context = &lines))
    {
        return 0;
    }
    for (unsigned int at = 0u; args->read->found && (at < 2u); at += 1u)
    {
        args->read->pair[at].line = first + lines.found[at].line;
        args->read->pair[at].col = lines.found[at].col;
    }
    return lines.bracket;
}

// The bracket pair at the cursor of `read`, into its `pair` and `found`. The read takes the cursor's line alone first,
// and a cursor on no bracket ends there, which is most cursor moves. A bracket at the cursor widens the reach a step at
// a time, to CLI_VIEW_PAIR_LINES above and below. It stops once its peer is in the lines read. `found` is 0 where no
// bracket of a pair is at the cursor, its peer lies past the reach, or the lines do not read
void view_pair_read(const ViewCtx *args)
{
    static const unsigned long long s_reaches[] = {0ULL, 64ULL, 512ULL, CLI_VIEW_PAIR_LINES};
    int bracket = 1;
    for (unsigned int at = 0u;
         bracket && !args->read->found && (at < (EMBED_SIZEOF(s_reaches) / EMBED_SIZEOF(s_reaches[0]))); at += 1u)
    {
        bracket = EMBED_CALL(view_pair_within, ViewCtx, .read = args->read, .reach = s_reaches[at]);
    }
}

// the request of `view` at its cursor, with the text's serial and its state count, into `read`
void view_pair_request(const ViewCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->read, .val = 0, .bytes = EMBED_SIZEOF(*args->read)});
    memor.cpy(
        &(MemoriaCfg){.dst = args->read->key, .src = args->view_read->key, .bytes = EMBED_SIZEOF(args->read->key)});
    memor.cpy(
        &(MemoriaCfg){.dst = args->read->path, .src = args->view_read->path, .bytes = EMBED_SIZEOF(args->read->path)});
    args->read->serial = args->serial;
    args->read->states = args->states;
    args->read->cursor = args->view_read->cursor;
}

// whether `one` and `other` ask for the same pair: the same text, serial, state count and cursor
int view_pair_same(const ViewCtx *args)
{
    return (args->pair_one->serial == args->pair_other->serial) &&
           (args->pair_one->states == args->pair_other->states) &&
           (args->pair_one->cursor.line == args->pair_other->cursor.line) &&
           (args->pair_one->cursor.col == args->pair_other->cursor.col) &&
           cellul.eq(
               &(CatenaFinitaCfg){.src = args->pair_one->key, .other = args->pair_other->key, .cap = NAME_MAX_LEN});
}

// the bracket pair at the cursor, into `pair`, as view_pair_read reads it on the caller's thread: 1, or 0 where none
int view_pair(const ViewCtx *args)
{
    ViewPairRead read;
    EMBED_CALL(view_pair_request, ViewCtx, .view_read = args->view_read, .serial = 0ULL, .states = 0u, .read = &read);
    EMBED_CALL(view_pair_read, ViewCtx, .read = &read);
    args->pair[0] = read.pair[0];
    args->pair[1] = read.pair[1];
    return read.found;
}
