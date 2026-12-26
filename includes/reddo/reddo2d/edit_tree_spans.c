// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_spans.c: the lines of a text that an edit of the tree needs, read through the caller. The records of the
// skeleton name the lines, and no other line comes in
#include "edit_tree_internal.h"
#include "memoria_operor/memoria_operor.h"

void tree_spans_joined(TreeSpans *spans)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < spans->count; at += 1u)
    {
        const TreeSpan span = spans->span[at];
        const int joins = (kept != 0u) && (span.line <= (spans->span[kept - 1u].last + 1u));
        if (joins)
        {
            TreeSpan *const before = &spans->span[kept - 1u];
            before->last = (span.last > before->last) ? span.last : before->last;
        }
        else
        {
            spans->span[kept] = span;
            kept += 1u;
        }
    }
    spans->count = kept;
}

int tree_spans_read(const Reddo2dEditTreeCfg *args, TreeSpans *spans)
{
    // the lines grow through the reads, and thus they go onto the movable tier. One cell then takes them at their size
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    int whole = 1;
    for (unsigned int at = 0u; whole && (at < spans->count); at += 1u)
    {
        TreeSpan *const span = &spans->span[at];
        // the text is below REDDO2D_FILE_BYTES, which an unsigned int holds
        span->at = (unsigned int)platform_text_size(&lines);
        whole = EMBED_CALL(args->lines, Reddo2dSkeletonLinesCfg, .context = args->context, .first = span->line,
                           .last = span->last, .out = &lines.line);
        mmgr_line_ch(&lines.line, '\n');
        whole = whole && (mmgr_line_ok(&lines.line) != EMBED_FALSE);
        span->end = (unsigned int)platform_text_size(&lines);
    }
    const size_t bytes = whole ? (size_t)platform_text_size(&lines) : 0u;
    spans->text = whole ? g_platform_guard->temporary_buf_alloc(bytes + 1u, args->owner) : NULL;
    if (spans->text != NULL)
    {
        spans->text[bytes] = '\0';
        if ((bytes != 0u) && !platform_text_read(&lines, 0ULL, spans->text, bytes))
        {
            g_platform_guard->buf_release(spans->text, args->owner);
            spans->text = NULL;
        }
    }
    platform_text_ended(&lines);
    return spans->text != NULL;
}
