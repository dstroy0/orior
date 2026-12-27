// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_search.c: the search box at the top of the tree, as in Spine. Its previous and next buttons stand at its
// right, and after them the button that opens the pane of Find and replace (skeletonview_replace.c).
//
// A press on the box or Enter opens it. The tree dims each node that does not match the text. Enter, F3 and the next
// button select the next match, and Shift with them or the previous button selects the one before. Escape in the box
// clears the search, and the tree scrolls to the selection. The box has a red border while its regular expression does
// not read (skeleton_editor.c)
#include "skeletonview_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the parts of the row of the search
#define SEARCH_FIELD 0u
#define SEARCH_PREVIOUS 1u
#define SEARCH_NEXT 2u
#define SEARCH_REPLACE 3u
_Static_assert((SEARCH_REPLACE + 1u) == R2D_SKELETONVIEW_TREE_SEARCH_PARTS,
               "skeletonview_search.c: the button of Find and replace is the last part of the search");

// the width of a button and the space over and under the box, in pixels of the page
#define SEARCH_BUTTON 20
#define SEARCH_SPACE 2

void skeletonview_search_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TREE_SEARCH_PARTS; at += 1u)
    {
        laid->tree_search[at] = (Rect){0, 0, 0, 0};
    }
    const Rect tree = laid->tree;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SEARCH_BUTTON);
    const int space = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SEARCH_SPACE);
    const int width = tree.width - (2 * pad) - (3 * side);
    // a small Hierarchy keeps its rows
    if ((tree.height < (3 * laid->row)) || (width < (2 * side)))
    {
        return;
    }
    laid->tree_search[SEARCH_FIELD] = (Rect){tree.x + pad, tree.y + space, width, laid->row - (2 * space)};
    laid->tree_search[SEARCH_PREVIOUS] = (Rect){tree.x + pad + width, tree.y, side, laid->row};
    laid->tree_search[SEARCH_NEXT] = (Rect){tree.x + pad + width + side, tree.y, side, laid->row};
    laid->tree_search[SEARCH_REPLACE] = (Rect){tree.x + pad + width + (2 * side), tree.y, side, laid->row};
    laid->tree = (Rect){tree.x, tree.y + laid->row, tree.width, tree.height - laid->row};
}

int skeletonview_search_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TREE_SEARCH_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->tree_search[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_TREE_SEARCH + at;
            return 1;
        }
    }
    return 0;
}

// the next match selected with `forward`, or the one before, and the tree opened as far as its row
static unsigned int search_stepped(const WorkCfg *work, int forward)
{
    const unsigned int row = EMBED_CALL(r2d_skeleton_search.stepped, R2dSkeletonEditorCfg, .on = forward);
    return (row == REDDO2D_NONE) ? WORK_TAKEN
                                 : EMBED_CALL(skeletonview_row_taken, SkeletonviewCtx, .work = work, .at = row);
}

unsigned int skeletonview_search_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_TREE_SEARCH) ||
        (index >= (R2D_SKELETONVIEW_TREE_SEARCH + R2D_SKELETONVIEW_TREE_SEARCH_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_TREE_SEARCH;
    if (part == SEARCH_FIELD)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_SEARCH);
        return WORK_TAKEN;
    }
    if (part == SEARCH_REPLACE)
    {
        EMBED_CALL(r2d_skeleton_replace.opened, R2dSkeletonEditorCfg, .on = !args->shown->replace.open);
        return WORK_TAKEN;
    }
    return search_stepped(args->work, part == SEARCH_NEXT);
}

unsigned int skeletonview_search_key(const SkeletonviewCtx *args)
{
    static const char *const s_keys[4] = {"F3", "Enter", "Shift+F3", "Shift+Enter"};
    const WorkCfg *const work = args->work;
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    const int open = shown.field_open && (shown.field == R2D_SKELETON_FIELD_SEARCH);
    if (open && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = work->name, .other = "Escape", .cap = 16ULL))
    {
        SkeletonviewLaid laid;
        EMBED_CALL(r2d_skeleton_search.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
        EMBED_CALL(skeletonview_row_revealed, SkeletonviewCtx, .work = work, .key = shown.key, .laid = &laid);
        return WORK_TAKEN;
    }
    unsigned int key = 0u;
    while ((key < 4u) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = work->name, .other = s_keys[key], .cap = 16ULL))
    {
        key += 1u;
    }
    // the open field of another part takes its keys first
    if ((key >= 4u) || (shown.field_open && !open))
    {
        return WORK_PASSED;
    }
    if (!open && ((key % 2u) == 1u))
    {
        // the panes before the tree have their use of Enter, and with none of them it opens the box
        return WORK_PASSED;
    }
    return search_stepped(work, key < 2u);
}

unsigned int skeletonview_search_hotkey(const SkeletonviewCtx *args)
{
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Enter", .cap = 16ULL))
    {
        return WORK_PASSED;
    }
    EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_SEARCH);
    return WORK_TAKEN;
}

void skeletonview_search_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect box = args->laid->tree_search[SEARCH_FIELD];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = box))
    {
        return;
    }
    const int open = shown->field_open && (shown->field == R2D_SKELETON_FIELD_SEARCH);
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = box,
               .text = open ? shown->field_text : shown->search_text,
               .length = open ? (unsigned long long)shown->field_length : shown->search_length,
               .lit = open ? 1ULL : 0ULL);
    if (!open && (shown->search_length == 0ULL))
    {
        // the empty box shows the glass, a square at its left
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = (Rect){box.x, box.y, box.height, box.height}, .text = "search", .lit = 0ULL);
    }
    const int one = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 1);
    const Rect edges[4] = {{box.x, box.y, box.width, one},
                           {box.x, box.y + box.height - one, box.width, one},
                           {box.x, box.y, one, box.height},
                           {box.x + box.width - one, box.y, one, box.height}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = edges[at],
                   .color = shown->search_wrong ? work->palette->error : work->palette->line);
    }
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
               .rect = args->laid->tree_search[SEARCH_PREVIOUS], .text = "previous", .lit = 0ULL);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = args->laid->tree_search[SEARCH_NEXT],
               .text = "next", .lit = 0ULL);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
               .rect = args->laid->tree_search[SEARCH_REPLACE], .text = "replace",
               .lit = shown->replace.open ? 1ULL : 0ULL);
}
