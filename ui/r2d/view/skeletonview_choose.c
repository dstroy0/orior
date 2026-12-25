// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_choose.c: the words of a new constraint in the Inspector, and the presses of the choose mode
// (skeleton_editor.c). The words stand under the other words of the selected bones in setup mode. The word of
// the kind that waits for its target is lit. A kind that does not take the selected bones stands in the third text
// color
#include "skeletonview_internal.h"

// the words of the kinds, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_choose_words[R2D_SKELETONVIEW_CHOOSE_WORDS] = {
    "New IK Constraint", "New Transform Constraint", "New Path Constraint", "New Physics Constraint"};

void skeletonview_choose_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect inspector = laid->inspector;
    int top = laid->properties_bar.y + laid->properties_bar.height;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CHOOSE_WORDS; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_choose_words[at]);
        const int shows = (args->shown->constraint_kinds != 0u) && ((top + bar) <= (inspector.y + inspector.height));
        laid->choose[at] = shows ? (Rect){inspector.x + pad, top + gap, width, bar - (2 * gap)} : (Rect){0, 0, 0, 0};
        top += bar;
    }
}

int skeletonview_choose_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CHOOSE_WORDS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->choose[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_CHOOSE + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_choose_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_CHOOSE) || (index >= (R2D_SKELETONVIEW_CHOOSE + R2D_SKELETONVIEW_CHOOSE_WORDS)))
    {
        return WORK_PASSED;
    }
    return (EMBED_CALL(r2d_skeleton_choose.begun, R2dSkeletonEditorCfg, .key = args->shown->key,
                       .at = index - R2D_SKELETONVIEW_CHOOSE) != 0u)
               ? WORK_EDITED
               : WORK_TAKEN;
}

unsigned int skeletonview_choose_row_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (shown->choosing == R2D_SKELETON_CHOOSE_NONE)
    {
        return WORK_PASSED;
    }
    const unsigned int line = (args->at < shown->rows) ? shown->tree[args->at].line : 0u;
    // a row with no statement takes no press
    return ((line != 0u) &&
            (EMBED_CALL(r2d_skeleton_choose.put, R2dSkeletonEditorCfg, .key = shown->key, .line = line) != 0u))
               ? WORK_EDITED
               : WORK_TAKEN;
}

unsigned int skeletonview_choose_viewport_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (shown->choosing == R2D_SKELETON_CHOOSE_NONE)
    {
        return WORK_PASSED;
    }
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    // a path stands over the bones where the constraint waits for its path. The press gives its line, and does not
    // select it
    unsigned long long line = 0ULL;
    if (shown->choosing_path)
    {
        line = EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = shown->key, .x = place.x,
                          .y = place.y, .grip = place.grip, .adds = 1, .at = 1u);
    }
    else
    {
        line = EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = place.x, .y = place.y,
                          .grip = place.bone_grip);
    }
    return (EMBED_CALL(r2d_skeleton_choose.put, R2dSkeletonEditorCfg, .key = shown->key, .line = line, .on = 1,
                       .x = place.x, .y = place.y) != 0u)
               ? WORK_EDITED
               : WORK_TAKEN;
}

void skeletonview_choose_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CHOOSE_WORDS; at += 1u)
    {
        const Rect rect = args->laid->choose[at];
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = rect))
        {
            continue;
        }
        const int lit = (shown->choosing == R2D_SKELETON_CHOOSE_NEW) && (shown->choosing_kind == at);
        void (*const word)(const SkeletonviewCtx *) =
            (((shown->constraint_kinds >> at) & 1u) != 0u) ? skeletonview_word_draw : skeletonview_word_locked_draw;
        // a word is lit or not, and so 1 or 0
        EMBED_CALL(word, SkeletonviewCtx, .work = args->work, .rect = rect, .text = s_choose_words[at],
                   .lit = (unsigned long long)lit);
    }
}
