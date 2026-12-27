// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_paste.c: the pane of the paste of transforms and vertices, in the middle of the viewport. Its title
// stands in its top row, and World and Local stand under it, as Spine asks for the axes of a paste. A press on one of
// them pastes, and Escape closes the pane
#include "skeletonview_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the title of the pane, and the words of its buttons
static const char s_paste_title[] = "Paste";
static const char *const s_paste_words[R2D_SKELETONVIEW_PASTE_PARTS] = {"", "World", "Local"};
_Static_assert((R2D_SKELETONVIEW_PASTE_WORLD == 1u) && (R2D_SKELETONVIEW_PASTE_PARTS == 3u),
               "skeletonview_paste.c: World and Local stand after the ground of the pane");

void skeletonview_paste_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PASTE_PARTS; at += 1u)
    {
        laid->paste_parts[at] = (Rect){0, 0, 0, 0};
    }
    if (!args->shown->pasting)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int side = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                .text = s_paste_words[R2D_SKELETONVIEW_PASTE_WORLD]);
    // the pane is two words wide and two rows high
    const int width = (2 * side) + gap + (2 * pad);
    const int height = (2 * high) + (2 * pad) + gap;
    const Rect view = laid->viewport;
    const int left = view.x + ((view.width - width) / 2);
    const int top = view.y + ((view.height - height) / 2);
    // a viewport smaller than the pane shows its top left
    const int x = (left > view.x) ? left : view.x;
    const int y = (top > view.y) ? top : view.y;
    const int row_y = y + pad + high + gap;
    laid->paste_parts[0] = (Rect){x, y, width, height};
    laid->paste_parts[R2D_SKELETONVIEW_PASTE_WORLD] = (Rect){x + pad, row_y, side, high};
    laid->paste_parts[R2D_SKELETONVIEW_PASTE_WORLD + 1u] = (Rect){x + pad + side + gap, row_y, side, high};
}

int skeletonview_paste_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a button stands over the ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_PASTE_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->paste_parts[at - 1u],
                       .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_PASTE + at - 1u;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_paste_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_PASTE) || (index >= (R2D_SKELETONVIEW_PASTE + R2D_SKELETONVIEW_PASTE_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_PASTE;
    if (part == 0u)
    {
        return WORK_TAKEN;
    }
    const unsigned int axes = (part == R2D_SKELETONVIEW_PASTE_WORLD) ? REDDO2D_AXES_WORLD : REDDO2D_AXES_LOCAL;
    return EMBED_CALL(r2d_skeleton_transform.pasted, R2dSkeletonEditorCfg, .key = args->shown->key, .axes = axes)
               ? WORK_EDITED
               : WORK_TAKEN;
}

unsigned int skeletonview_paste_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    if (shown.pasting &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Escape", .cap = 16ULL))
    {
        EMBED_CALL(r2d_skeleton_transform.closed, R2dSkeletonEditorCfg, .key = shown.key);
        return WORK_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Mod+C", .cap = 16ULL))
    {
        // over the Dopesheet the keys go first, and over the viewport or in setup mode the transforms do
        const int keys = (shown.mode == R2D_SKELETON_EDITOR_ANIMATE) && !shown.pointed;
        const int keyed = keys && EMBED_CALL(r2d_skeleton_clip.copied, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        // a picked constraint gives its settings
        const int constrained =
            EMBED_CALL(r2d_skeleton_constraint.copied, R2dSkeletonEditorCfg, .key = EMBED_NULL, .on = !keyed);
        if (!keyed && !constrained &&
            !EMBED_CALL(r2d_skeleton_transform.copied, R2dSkeletonEditorCfg, .key = shown.key))
        {
            (void)EMBED_CALL(r2d_skeleton_clip.copied, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        }
        return WORK_TAKEN;
    }
    const int pastes = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Mod+V", .cap = 16ULL);
    const unsigned int settings =
        pastes ? EMBED_CALL(r2d_skeleton_constraint.pasted, R2dSkeletonEditorCfg, .key = EMBED_NULL)
               : R2D_SKELETON_PASTE_NONE;
    if (settings != R2D_SKELETON_PASTE_NONE)
    {
        return (settings == R2D_SKELETON_PASTE_WRITTEN) ? WORK_EDITED : WORK_TAKEN;
    }
    return (pastes && EMBED_CALL(r2d_skeleton_transform.asked, R2dSkeletonEditorCfg, .key = shown.key)) ? WORK_TAKEN
                                                                                                        : WORK_PASSED;
}

void skeletonview_paste_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const Rect pane = laid->paste_parts[0];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = pane))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = pane);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int high = laid->paste_parts[R2D_SKELETONVIEW_PASTE_WORLD].height;
    const Rect title = {pane.x + pad, pane.y + pad, pane.width - (2 * pad), high};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x, .text = s_paste_title,
               .length = EMBED_SIZEOF(s_paste_title) - 1u, .color = work->palette->text);
    for (unsigned int at = R2D_SKELETONVIEW_PASTE_WORLD; at < R2D_SKELETONVIEW_PASTE_PARTS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->paste_parts[at],
                   .text = s_paste_words[at], .lit = 0ULL);
    }
}
