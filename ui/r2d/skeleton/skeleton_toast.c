// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_toast.c: the text and the time of a toast
#include "skeleton_toast.h"
#include "verba_scribo/verba_linea.h"

void r2d_skeleton_toast_put(const R2dSkeletonToastCfg *args)
{
    const R2dSkeletonToast *const toast = args->toast;
    VerbaLinea line = mmgr_line_over(args->shown->text, EMBED_SIZEOF(args->shown->text));
    mmgr_line_put(&line, toast->action);
    mmgr_line_put(&line, ":");
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const int alone = (at == 0u) && (toast->counts[1] == 0u);
        if ((toast->things[at] != EMBED_NULL) && ((toast->counts[at] != 0u) || alone))
        {
            mmgr_line_put(&line, " ");
            mmgr_line_put(&line, toast->things[at]);
            mmgr_line_put(&line, " ");
            mmgr_line_decimal(&line, toast->counts[at], 1u);
        }
    }
    (void)mmgr_line_finish(&line);
    args->shown->fresh = 1;
}

int r2d_skeleton_toast_faded(const R2dSkeletonToastCfg *args)
{
    R2dSkeletonToastShown *const shown = args->shown;
    const int begins = shown->fresh;
    const int ends = !begins && (shown->end_ms != 0ULL) && (args->now_ms >= shown->end_ms);
    shown->end_ms = begins ? (args->now_ms + R2D_SKELETON_TOAST_MS) : (ends ? 0ULL : shown->end_ms);
    shown->text[0] = ends ? '\0' : shown->text[0];
    shown->fresh = 0;
    return begins || ends;
}

unsigned long long r2d_skeleton_toast_deadline(const R2dSkeletonToastCfg *args)
{
    // a toast with no time yet waits for the next step, and 1 is a time that is over
    return args->shown_read->fresh ? 1ULL : args->shown_read->end_ms;
}
