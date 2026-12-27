// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_copy.c: the calls of view_copy.h, with the steps that only they take
#include "view_copy.h"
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
#include "view_find.h"
#include "view_folds.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

EMBED_INLINE void view_copied_span(const CliStoredText *one, const CliViewCursor *cursor, int lines, Position *from,
                                   Position *to);
EMBED_INLINE unsigned long long view_copied_units(const CliStoredText *one, Position from, Position to, int put);
EMBED_INLINE int view_copied_read(const ViewCtx *args);
static void view_copied_job(void *context);

// The span that the cursor `one` copies: its selection, or where `lines` its whole line and its line end. The text's
// last line has no line end
EMBED_INLINE void view_copied_span(const CliStoredText *one, const CliViewCursor *cursor, int lines, Position *from,
                                   Position *to)
{
    const int anchored = EMBED_CALL(view_before, ViewCtx, .one = cursor->anchor, .other = cursor->cursor);
    *from = anchored ? cursor->anchor : cursor->cursor;
    *to = anchored ? cursor->cursor : cursor->anchor;
    if (lines)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, cursor->cursor.line, &start, &length);
        *from = (Position){cursor->cursor.line, 0ULL};
        *to = ((cursor->cursor.line + 1ULL) < one->lines.lines) ? (Position){cursor->cursor.line + 1ULL, 0ULL}
                                                                : (Position){cursor->cursor.line, length};
    }
}

// Whether the cursor at `at` of the `cursors` in order copies a span. With `lines`, it copies its line where the cursor
// before it is on another line. Else it copies its selection where that is not empty
int view_copied_takes(const CliViewCursor *cursors, unsigned int at, int lines)
{
    if (lines)
    {
        return (at == 0u) || (cursors[at].cursor.line != cursors[at - 1u].cursor.line);
    }
    return (cursors[at].cursor.line != cursors[at].anchor.line) || (cursors[at].cursor.col != cursors[at].anchor.col);
}

// The units of the span from `from` to `to` of the stored text `one`: put on the clipboard where `put`, with a line
// end between its lines. Returns how many units it holds
EMBED_INLINE unsigned long long view_copied_units(const CliStoredText *one, Position from, Position to, int put)
{
    unsigned long long count = 0ULL;
    for (unsigned long long line = from.line; line <= to.line; line += 1ULL)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, line, &start, &length);
        const unsigned long long first = (line == from.line) ? from.col : 0ULL;
        const unsigned long long end = (line == to.line) ? to.col : length;
        count += (end > first) ? (end - first) : 0ULL;
        if (put)
        {
            (void)clipboard_units_append(
                &(CarcerMovableCfg){.cell = one->lines.units,
                                    .offset = (start + first) * EMBED_SIZEOF(unsigned short),
                                    .bytes = ((end > first) ? (end - first) : 0ULL) * EMBED_SIZEOF(unsigned short)});
        }
        if (put && (line < to.line))
        {
            (void)clipboard_units_break(&(ClipboardUnitsCtx){.count = 0ULL});
        }
    }
    return count;
}

EMBED_INLINE int view_copied_read(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = view->key);
    if ((one == EMBED_NULL) || view->paged || (one->lines.lines == 0u))
    {
        return 0;
    }
    // Every cursor in the order of the text. Where each selection is empty, each cursor's line goes, a line once. Else
    // each selection that is not empty goes, with a line end between them
    CliViewCursor own = {view->cursor, view->anchor, 0ULL, 0};
    CliViewCursor *const ordered =
        (view->others_count != 0u) ? EMBED_CALL(view_cursors_ordered, ViewCtx, .view = args->view) : EMBED_NULL;
    const CliViewCursor *const cursors = (ordered != EMBED_NULL) ? ordered : &own;
    const unsigned int count = (ordered != EMBED_NULL) ? view->others_count + 1u : 1u;
    int lines = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lines = lines && !view_copied_takes(cursors, at, 0);
    }
    unsigned long long units = 0ULL;
    unsigned long long breaks = 0ULL;
    unsigned int spans = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        Position from;
        Position to;
        if (view_copied_takes(cursors, at, lines))
        {
            view_copied_span(one, &cursors[at], lines, &from, &to);
            units += view_copied_units(one, from, to, 0);
            breaks += (to.line - from.line) + (((spans != 0u) && !lines) ? 1ULL : 0ULL);
            spans += 1u;
        }
    }
    int taken = clipboard_units_take(&(ClipboardUnitsCtx){.count = units, .breaks = breaks});
    spans = 0u;
    for (unsigned int at = 0u; taken && (at < count); at += 1u)
    {
        Position from;
        Position to;
        if (view_copied_takes(cursors, at, lines))
        {
            if ((spans != 0u) && !lines)
            {
                (void)clipboard_units_break(&(ClipboardUnitsCtx){.count = 0ULL});
            }
            view_copied_span(one, &cursors[at], lines, &from, &to);
            (void)view_copied_units(one, from, to, 1);
            spans += 1u;
        }
    }
    view_copied_span(one, &own, lines, args->from_pointer, args->to_pointer);
    g_platform_guard->buf_release(ordered, g_views_owner);
    taken = taken && clipboard_units_put(&(ClipboardUnitsCtx){.count = 0ULL});
    return taken;
}

// the copy, as a job of the store
static void view_copied_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    ViewStoreCall *const call = (ViewStoreCall *)context;
    call->answer = view_copied_read(call->args);
}

// This function puts the selection on the system's clipboard. Where no selection is, it puts the cursor's line and
// its line end. The clipboard reads each line's span from the text's cell, and puts its own line end between lines. It
// writes the span it put into `from_pointer` and `to_pointer`. It gives 1, or 0 where the clipboard took nothing.
// The read runs as a job of the store
int view_copied(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_copied_job, &call);
    return call.answer;
}
