// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_rows.c: the calls of view_rows.h, with the steps that only they take
#include "view_rows.h"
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
#include "view_pairs.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

EMBED_INLINE void view_frame_stored_read(const ViewCtx *args);
static void view_frame_stored_job(void *context);

// The rows' texts of a paged text put in the frame after the bytes `out` holds, each cut at `width` columns. The lines
// read a run of consecutive rows at a time
void view_frame_paged(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    ViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    for (unsigned long long at = 0ULL; at < displayed->count;)
    {
        unsigned long long end = at;
        while ((end + 1ULL < displayed->count) && (displayed->number[end + 1ULL] == displayed->number[end] + 1ULL))
        {
            end += 1ULL;
        }
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->key,
                                      .from = displayed->number[at], .to = displayed->number[end] + 1ULL,
                                      .line = displayed->text + at, .count = &count, .owner = g_views_owner);
        for (unsigned long long each = at; each <= end; each += 1ULL)
        {
            const char *const row_text = ((cell != EMBED_NULL) && ((each - at) < count)) ? displayed->text[each] : "";
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = row_text, .cap = POOL_BYTES});
            // the columns a view shows are below 2^32
            const unsigned long long cut = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = row_text,
                                                      .size = whole, .col = (unsigned int)args->width);
            frame->row[each] = (ViewFrameRow){displayed->number[each], bytes->at, cut};
            memor.cpy(&(MemoriaCfg){.dst = frame->bytes + bytes->at, .src = row_text, .bytes = cut});
            bytes->at += cut;
        }
        g_platform_guard->buf_release(cell, g_views_owner);
        at = end + 1ULL;
    }
}

// The rows' texts of a text the store holds put in the frame after the bytes `out` holds, each cut at `width` units.
// The read runs as a job of the store
EMBED_INLINE void view_frame_stored_read(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    ViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    for (unsigned long long at = 0ULL; at < displayed->count; at += 1ULL)
    {
        const unsigned long long line = displayed->number[at];
        unsigned long long whole = 0ULL;
        if ((one != EMBED_NULL) && (line < one->lines.lines))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->lines.lengths,
                                                                         .offset = line * EMBED_SIZEOF(whole),
                                                                         .dst = &whole,
                                                                         .bytes = EMBED_SIZEOF(whole)});
        }
        // a wrapped row holds its line through its own last unit
        const unsigned long long reach = (displayed->to != EMBED_NULL) ? displayed->to[at] : args->width;
        const unsigned long long units = (whole < reach) ? whole : reach;
        // the rows go in from the frame's row `at`, the rows displayed or the sticky rows after them
        ViewFrameRow *const row = &frame->row[args->at + at];
        *row = (ViewFrameRow){line, bytes->at, 0ULL, (displayed->from != EMBED_NULL) ? displayed->from[at] : 0ULL,
                              (displayed->skip != EMBED_NULL) ? displayed->skip[at] : 0ULL};
        // the row's units copied out into a cell of the temporary tier and written as UTF-8
        unsigned short *const copied =
            (units != 0ULL) ? g_platform_guard->temporary_buf_alloc(units * EMBED_SIZEOF(*copied), g_views_owner)
                            : EMBED_NULL;
        if (copied != EMBED_NULL)
        {
            const unsigned long long began = bytes->at;
            {
                unsigned long long line_start = 0ULL;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = (&one->lines)->starts,
                                                                             .offset = line * EMBED_SIZEOF(line_start),
                                                                             .dst = &line_start,
                                                                             .bytes = EMBED_SIZEOF(line_start)});
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = (&one->lines)->units,
                                        .offset = line_start * EMBED_SIZEOF(unsigned short),
                                        .dst = copied,
                                        .bytes = units * EMBED_SIZEOF(unsigned short)});
            }
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = bytes, .units = copied,
                       .count = units);
            row->length = bytes->at - began;
            g_platform_guard->buf_release(copied, g_views_owner);
        }
    }
}

// the rows' text, as a job of the store
static void view_frame_stored_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const ViewStoreCall *const call = (const ViewStoreCall *)context;
    view_frame_stored_read(call->args);
}

void view_frame_stored(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_frame_stored_job, &call);
}
