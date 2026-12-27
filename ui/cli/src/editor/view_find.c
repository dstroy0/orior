// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_find.c: the calls of view_find.h, with the steps that only they take
#include "view_find.h"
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
#include "view_cursors.h"
#include "view_edits.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

static void view_match_save(const Found3Cfg *args);
EMBED_INLINE void view_matches_read(const ViewCtx *args);

// the field's units copied into a temporary cell, EMBED_NULL where it is empty or no cell is there; the caller gives
// the copy back
unsigned short *view_query_copy(const ViewCtx *args)
{
    return EMBED_CALL(view_cell_copy, ViewCtx,
                      .entry = args->replace ? args->view_read->replace_text : args->view_read->find_query,
                      .count = args->replace ? args->view_read->replace_length : args->view_read->find_length,
                      .size = EMBED_SIZEOF(unsigned short));
}

// the matches copied into a temporary cell, EMBED_NULL where there are none or no cell is there; the caller gives the
// copy back
unsigned long long (*view_matches_copy(const ViewCtx *args))[3]
{
    return EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view_read->match, .count = args->view_read->matches,
                      .size = 3ULL * EMBED_SIZEOF(unsigned long long));
}

// a match found saved among those found, where they have room
static void view_match_save(const Found3Cfg *args)
{
    ViewMatchesFound *const found = args->context;
    if (found->count >= CLI_VIEW_MATCHES)
    {
        return;
    }
    found->match[found->count][0] = args->line;
    found->match[found->count][1] = args->from;
    found->match[found->count][2] = args->to;
    found->count += 1ULL;
}

// the matches read off `size` bytes of the `[[line, from, to], ...]` the pages' and the store's finds write
EMBED_INLINE void view_matches_read(const ViewCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long number[3] = {0ULL, 0ULL, 0ULL};
    unsigned int part = 0u;
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = 0ULL,
                                            .size = size, .set = "0123456789");
         at < size; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                    .size = size, .set = "0123456789"))
    {
        number[part] = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &at);
        part += 1u;
        if (part == 3u)
        {
            EMBED_CALL(view_match_save, Found3Cfg, .context = args->found, .line = number[0], .from = number[1],
                       .to = number[2]);
            part = 0u;
        }
    }
}

int view_matches_find(const ViewCtx *args)
{
    // The matches written as text, a paged text's through the pages and a text in the store by the store. They read
    // back into `found`
    const unsigned long long capacity = CLI_VIEW_MATCHES * 24ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity, g_views_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    char error_text[256];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    VerbaLinea out = {cell, capacity, 0ULL};
    const int written =
        args->view_read->paged
            ? EMBED_CALL(cli_pages_out_err_msg_needle.find, CliPagesOutErrMsgNeedleCfg, .key = args->view_read->key,
                         .needle = args->needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why)
            : EMBED_CALL(document_out_needle.find, DocumentOutNeedleCfg, .key = args->view_read->key,
                         .needle = args->needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why);
    if (written && mmgr_line_ok(&out))
    {
        EMBED_CALL(view_matches_read, ViewCtx, .found = args->found, .text = cell, .size = out.at);
    }
    g_platform_guard->buf_release(cell, g_views_owner);
    return 1;
}

// the place among the frame's rows `displayed` of the first row at or past the line `line`, by a binary search
unsigned long long view_rows_find(const ViewCtx *args)
{
    unsigned long long low = 0ULL;
    unsigned long long high = args->displayed->count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (args->displayed->number[middle] < args->line)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// find's state put in the frame: its query as UTF-8, `count` bytes at max, and its replace text, `bytes` bytes at
// max. Then its choices, and its matches on the frame's rows
void view_frame_find(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    ViewFrame *const frame = args->frame;
    VerbaLinea query_line = {frame->find.query, args->count, 0ULL};
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = view);
    if (units != EMBED_NULL)
    {
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &query_line, .units = units,
                   .count = view->find_length);
        g_platform_guard->buf_release(units, g_views_owner);
    }
    frame->find.query_length = query_line.at;
    // the replace text as UTF-8, `replace_bytes` bytes at max, where its field shows
    VerbaLinea replace_line = {frame->find.replace, args->bytes, 0ULL};
    unsigned short *const replace_units =
        view->replace_open ? EMBED_CALL(view_query_copy, ViewCtx, .view_read = view, .replace = 1) : EMBED_NULL;
    if (replace_units != EMBED_NULL)
    {
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &replace_line, .units = replace_units,
                   .count = view->replace_length);
        g_platform_guard->buf_release(replace_units, g_views_owner);
    }
    frame->find.replace_open = view->replace_open;
    frame->find.replace_length = replace_line.at;
    frame->find.replace_at = view->replace_at;
    frame->find.focus = view->find_focus;
    frame->find.at = view->find_at;
    frame->find.regex = view->find_regex;
    frame->find.match_case = view->find_case;
    frame->find.word_text = view->find_word;
    frame->find.count = view->matches;
    frame->find.current = view->current;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view);
    for (unsigned long long at = 0ULL; (match != EMBED_NULL) && (at < view->matches); at += 1ULL)
    {
        const unsigned long long low =
            EMBED_CALL(view_rows_find, ViewCtx, .displayed = args->displayed, .line = match[at][0]);
        if ((low < args->displayed->count) && (args->displayed->number[low] == match[at][0]))
        {
            frame->match[frame->matches][0] = match[at][0];
            frame->match[frame->matches][1] = match[at][1];
            frame->match[frame->matches][2] = match[at][2];
            frame->matches += 1ULL;
        }
    }
    g_platform_guard->buf_release(match, g_views_owner);
}

// The first of the view's matches whose start is not before `place`, by a binary search over the matches. They are in
// the order of their starts
unsigned long long view_match_after(const ViewCtx *args)
{
    unsigned long long low = 0ULL;
    unsigned long long high = args->view_read->matches;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        unsigned long long one[3];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view_read->match,
                                .offset = middle * 3ULL * EMBED_SIZEOF(unsigned long long),
                                .dst = one,
                                .bytes = 3ULL * EMBED_SIZEOF(unsigned long long)});
        const Position start = {one[0], one[1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = start, .other = args->place) ||
            (args->exact && (start.line == args->place.line) && (start.col == args->place.col)))
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}
