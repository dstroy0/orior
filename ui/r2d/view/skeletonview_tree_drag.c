// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_tree_drag.c: the time and the scroll of a drag in the tree, as in Spine. A drag begins a quarter of a
// second after its press, and thus a press with a small slip moves nothing. While the pointer is over or under the
// tree, the tree scrolls that way.
//
// A pointer that stands still gives no move. r2d thus gives the last move again at each time that a drag waits for
// (r2d.c). The wheel and a right press on a row work in a drag too, and the drag then finds its row again
#include "skeletonview_internal.h"

// the milliseconds from the press to the start of its drag, and those of one row of the scroll
#define TREE_DRAG_DELAY_MS 250ULL
#define TREE_DRAG_ROW_MS 50ULL

// The drag. It holds whether a press on a row is down, and whether the pointer went far enough before the delay ended.
// Then comes the way of the scroll, 1 down and -1 up. Last are the times of the press and of the next row, and the last
// place of the pointer
typedef struct
{
    int held;
    int waits;
    int way;
    unsigned long long pressed_ms;
    unsigned long long row_ms;
    int x;
    int y;
} SkeletonviewTreeDrag;

static SkeletonviewTreeDrag s_tree_drag;

void skeletonview_tree_drag_begun(void)
{
    s_tree_drag = (SkeletonviewTreeDrag){.held = 1, .pressed_ms = clock_milliseconds()};
}

void skeletonview_tree_drag_ended(void)
{
    s_tree_drag = (SkeletonviewTreeDrag){0};
}

int r2d_skeletonview_drag_held(void)
{
    return s_tree_drag.held;
}

int skeletonview_tree_drag_ready(void)
{
    return s_tree_drag.held && (clock_milliseconds() >= (s_tree_drag.pressed_ms + TREE_DRAG_DELAY_MS));
}

void skeletonview_tree_drag_followed(const SkeletonviewCtx *args)
{
    const Rect tree = args->laid->tree;
    const int y = args->work->y;
    const int moves = args->at != 0u;
    const int over = moves && (y < tree.y);
    const int under = moves && (y >= (tree.y + tree.height));
    s_tree_drag.waits = (args->start != 0) && !moves;
    s_tree_drag.way = under - over;
    s_tree_drag.x = args->work->x;
    s_tree_drag.y = y;
    const unsigned long long now_ms = clock_milliseconds();
    if ((s_tree_drag.way != 0) && (now_ms >= s_tree_drag.row_ms))
    {
        WorkCfg turned = *args->work;
        turned.rows = s_tree_drag.way;
        EMBED_CALL(skeletonview_tree_scrolled, SkeletonviewCtx, .work = &turned, .shown = args->shown,
                   .laid = args->laid);
        s_tree_drag.row_ms = now_ms + TREE_DRAG_ROW_MS;
    }
}

void skeletonview_tree_drag_again(const SkeletonviewCtx *args)
{
    if (!s_tree_drag.held)
    {
        return;
    }
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &shown, .laid_out = &laid);
    (void)(EMBED_CALL(skeletonview_parent_moved, SkeletonviewCtx, .work = args->work, .shown = &shown, .laid = &laid) ||
           EMBED_CALL(skeletonview_drawn_moved, SkeletonviewCtx, .work = args->work, .shown = &shown, .laid = &laid));
}

int r2d_skeletonview_drag_waits(void)
{
    return s_tree_drag.held && (s_tree_drag.waits || (s_tree_drag.way != 0));
}

int r2d_skeletonview_drag_due(int *x_out, int *y_out)
{
    *x_out = s_tree_drag.x;
    *y_out = s_tree_drag.y;
    const int due = s_tree_drag.waits ? skeletonview_tree_drag_ready() : (clock_milliseconds() >= s_tree_drag.row_ms);
    return r2d_skeletonview_drag_waits() && due;
}
