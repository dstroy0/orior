// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_lines_check.h: the lines of a text for an edit that asks for the lines that it needs. A check of such an
// edit has no view, and the text stands in for it
#ifndef SKELETON_LINES_CHECK_H
#define SKELETON_LINES_CHECK_H
#include "../../../../../includes/platform/platform_pool.h"
#include "../../../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the most bytes of the text of a check
#define LINES_TEXT 65536u

// the lines of the terminated text at the context of `args`, as a view gives them: 1, or 0 past the text
static int text_lines(const Reddo2dSkeletonLinesCfg *args)
{
    const char *const text = (const char *)args->context;
    const char *const end = text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = LINES_TEXT);
    const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = text, .end = end,
                                        .lines = args->first - 1u);
    const char *const last = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = text, .end = end,
                                        .lines = args->last - 1u);
    if ((from == EMBED_NULL) || (last == EMBED_NULL))
    {
        return 0;
    }
    const char *const stop = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = last, .end = end);
    // the lines lie inside the text
    (void)mmgr_line_put_n(args->out, from, (embed_word)(stop - from));
    return 1;
}

// the count of the lines of the terminated text `text`, with an empty last line where it ends with a line end
static inline unsigned long long lines_total(const char *text)
{
    unsigned long long total = 1ULL;
    const char *at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = LINES_TEXT, .byte = '\n');
    while (at != EMBED_NULL)
    {
        total += 1ULL;
        at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 1, .cap = LINES_TEXT, .byte = '\n');
    }
    return total;
}

// The pieces of the run `run` put into the terminated text `text`, onto `out`. They lie in the order of the text
static inline void lines_pieces_put(const R2dSkeletonRun *run, const char *text, VerbaLinea *out)
{
    const char *const end = text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = LINES_TEXT);
    const char *at = text;
    unsigned int line = 1u;
    for (unsigned long long each = 0ULL; (at != EMBED_NULL) && (each < run->pieces.count); each += 1ULL)
    {
        Reddo2dSkeletonPiece piece = {0u, 0u, 0u, 0u};
        (void)platform_array_read(&run->pieces, each, &piece);
        const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = at,
                                            .end = end, .lines = piece.line - line);
        const char *const to = (from != EMBED_NULL) ? EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg,
                                                                 .text = from, .end = end, .lines = piece.out)
                                                    : EMBED_NULL;
        // the pieces lie inside the text
        (void)mmgr_line_put_n(out, at, (from != EMBED_NULL) ? (embed_word)(from - at) : 0u);
        (void)mmgr_line_put_n(out, run->cell + piece.from, piece.bytes);
        at = to;
        line = piece.line + piece.out;
    }
    (void)mmgr_line_put_n(out, at, (at != EMBED_NULL) ? (embed_word)(end - at) : 0u);
}

#endif
