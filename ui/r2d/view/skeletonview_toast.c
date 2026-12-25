// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_toast.c: the toast of the skeleton editor, as Spine has them. It says what an action did, with the count
// of the things that it took. It stands at the middle of the foot of the viewport for a short time, and takes no press
#include "skeletonview_internal.h"

void skeletonview_toast_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect viewport = args->laid->viewport;
    const char *const text = args->shown->toast;
    if (text[0] == '\0')
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int wide = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = text) + (2 * pad);
    if ((wide > viewport.width) || ((bar + (2 * pad)) > viewport.height))
    {
        return;
    }
    const Rect pane = {viewport.x + ((viewport.width - wide) / 2), viewport.y + viewport.height - bar - pad, wide, bar};
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = pane);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = pane, .x = pane.x + pad, .text = text,
               .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = text),
               .color = work->palette->text);
}
