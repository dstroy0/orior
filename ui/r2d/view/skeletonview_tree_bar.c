// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_tree_bar.c: the buttons at the top of the tree, as in Spine: Expand, Collapse and Auto scroll. They
// stand at the right end of the row of the tab Hierarchy.
//
// Expand and Collapse open and close the selected nodes with each row under them. With no selection, and at a double
// press, they take the whole tree. While Auto scroll is on, a selection in the viewport opens and scrolls the tree to
// its row. A right press on the button scrolls to the selection at once.
//
// Alt with Left collapses and Alt with Right expands. Alt with Up and Alt with Down select the row before and the row
// after
#include "skeletonview_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the buttons from the left: their icons, and the place of each
#define TREE_BAR_EXPAND 0u
#define TREE_BAR_COLLAPSE 1u
#define TREE_BAR_SCROLL 2u
static const char *const s_bar_icons[R2D_SKELETONVIEW_TREE_BAR_PARTS] = {"expand", "collapse", "scroll"};
_Static_assert(TREE_BAR_SCROLL + 1u == R2D_SKELETONVIEW_TREE_BAR_PARTS,
               "skeletonview_tree_bar.c: Auto scroll is the last button of the tree");

void skeletonview_tree_bar_laid(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect head = laid->panels.head[R2D_PANEL_HIERARCHY];
    const Rect tab = laid->panels.tab[R2D_PANEL_HIERARCHY];
    const int pad =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD);
    const int side = head.height;
    int right = head.x + head.width - pad;
    for (unsigned int at = R2D_SKELETONVIEW_TREE_BAR_PARTS; at > 0u; at -= 1u)
    {
        right -= side;
        // a narrow Hierarchy keeps its tab, and the buttons that have no room go
        const int fits = (side > 0) && (right >= (tab.x + tab.width));
        laid->tree_bar[at - 1u] = fits ? (Rect){right, head.y, side, side} : (Rect){0, 0, 0, 0};
    }
}

int skeletonview_tree_bar_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TREE_BAR_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->tree_bar[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_TREE_BAR + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_tree_bar_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_TREE_BAR) || (index >= (R2D_SKELETONVIEW_TREE_BAR + R2D_SKELETONVIEW_TREE_BAR_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_TREE_BAR;
    if (part == TREE_BAR_SCROLL)
    {
        EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SCROLL);
        return WORK_TAKEN;
    }
    EMBED_CALL(r2d_skeleton_fold.put, R2dSkeletonEditorCfg, .on = (part == TREE_BAR_COLLAPSE),
               .every = (args->work->clicks >= 2u));
    return WORK_TAKEN;
}

unsigned int skeletonview_tree_bar_right_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if (index == (R2D_SKELETONVIEW_TREE_BAR + TREE_BAR_SCROLL))
    {
        EMBED_CALL(skeletonview_row_revealed, SkeletonviewCtx, .work = args->work, .key = args->shown->key,
                   .laid = args->laid);
        return WORK_TAKEN;
    }
    // a right press on a row opens or closes it with each row under it
    const int arrow = (index >= R2D_SKELETONVIEW_ROW_ARROWS) &&
                      (index < (R2D_SKELETONVIEW_ROW_ARROWS + R2D_SKELETON_EDITOR_TREE_ROWS));
    const int row = (index >= R2D_SKELETONVIEW_ROWS) && (index < R2D_SKELETONVIEW_SHEET);
    if (!arrow && !row)
    {
        return WORK_PASSED;
    }
    EMBED_CALL(r2d_skeleton_fold.turned, R2dSkeletonEditorCfg,
               .at = index - (arrow ? R2D_SKELETONVIEW_ROW_ARROWS : R2D_SKELETONVIEW_ROWS), .every = 1);
    return WORK_TAKEN;
}

void skeletonview_row_followed(const SkeletonviewCtx *args)
{
    if (args->shown->view_settings[R2D_SKELETON_SETTING_SCROLL])
    {
        EMBED_CALL(skeletonview_row_revealed, SkeletonviewCtx, .work = args->work, .key = args->shown->key,
                   .laid = args->laid);
    }
}

// The tree scrolled as far as the row `at` needs to come into view
static void tree_bar_row_viewed(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int place = 0u;
    while ((place < shown->seen) && (shown->tree_seen[place] < args->at))
    {
        place += 1u;
    }
    const int row = (args->laid->row > 0) ? args->laid->row : 1;
    // the height of the tree is not negative
    const unsigned int held = (unsigned int)(args->laid->tree.height / row);
    const unsigned int first = args->laid->first;
    const int over = place < first;
    const int under = (held != 0u) && (place >= (first + held));
    args->work->work->scroll = over ? place : (under ? (place - held + 1u) : first);
}

unsigned int skeletonview_tree_bar_key(const SkeletonviewCtx *args)
{
    static const char *const s_keys[4] = {"Alt+Up", "Alt+Down", "Alt+Left", "Alt+Right"};
    const WorkCfg *const work = args->work;
    unsigned int key = 0u;
    while ((key < 4u) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = work->name, .other = s_keys[key], .cap = 16ULL))
    {
        key += 1u;
    }
    if (key >= 4u)
    {
        return WORK_PASSED;
    }
    if (key >= 2u)
    {
        EMBED_CALL(r2d_skeleton_fold.put, R2dSkeletonEditorCfg, .on = (key == 2u));
        return WORK_TAKEN;
    }
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    const unsigned int row = EMBED_CALL(r2d_skeleton_fold.stepped, R2dSkeletonEditorCfg, .on = (key == 1u));
    // a mode that waits for a press on a row takes no key
    if ((row >= shown.rows) || ((shown.parenting | shown.choosing | shown.skin_adding) != 0u))
    {
        return WORK_TAKEN;
    }
    WorkCfg press = *work;
    press.mods = 0u;
    press.clicks = 1u;
    const unsigned int answer =
        EMBED_CALL(skeletonview_row_press, SkeletonviewCtx, .work = &press, .shown = &shown, .laid = &laid, .at = row);
    // no drag follows a key
    skeletonview_parent_dropped();
    skeletonview_drawn_dropped();
    EMBED_CALL(tree_bar_row_viewed, SkeletonviewCtx, .work = work, .shown = &shown, .laid = &laid, .at = row);
    return answer;
}

void skeletonview_tree_bar_draw(const SkeletonviewCtx *args)
{
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TREE_BAR_PARTS; at += 1u)
    {
        const int lit = (at == TREE_BAR_SCROLL) && args->shown->view_settings[R2D_SKELETON_SETTING_SCROLL];
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = args->work, .rect = args->laid->tree_bar[at],
                   .text = s_bar_icons[at], .lit = lit ? 1ULL : 0ULL);
    }
}
