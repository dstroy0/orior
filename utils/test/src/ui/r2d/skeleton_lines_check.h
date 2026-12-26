// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_lines_check.h: the lines of a text for an edit that asks for the lines that it needs. A check of such an
// edit has no view, and the text stands in for it
#ifndef SKELETON_LINES_CHECK_H
#define SKELETON_LINES_CHECK_H
#include "../../../../../includes/reddo/reddo2d/skeleton_line.h"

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
    if ((from == NULL) || (last == NULL))
    {
        return 0;
    }
    const char *const stop = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = last, .end = end);
    // the lines lie inside the text
    (void)mmgr_line_put_n(args->out, from, (size_t)(stop - from));
    return 1;
}

#endif
