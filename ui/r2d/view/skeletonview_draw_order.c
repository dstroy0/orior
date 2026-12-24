// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_draw_order.c: the moves of a `slot` in Draw Order of the tree, as Spine takes them. A drag of a `slot`
// there puts it between two others at the release, and a line shows the place until then. A drag of a constraint under
// Constraints does the same. The keys + and - move the
// `slot` of the selection by one place toward the front or the back, and with Shift by 5
#include "skeletonview_internal.h"

// how far the pointer goes from the press before a drag begins, and the thickness of the line
#define DRAWN_GRIP 4
#define DRAWN_LINE 2
// the places that a key moves with Shift
#define DRAWN_JUMP 5

// The drag. It holds whether a press on a row is down, the row with its kind, the height of the press, and whether
// the drag began. Last is the gap of the list under the pointer, 0 over the first `slot`, or REDDO2D_NONE
typedef struct
{
    int held;
    unsigned int row;
    unsigned int kind;
    int y;
    int moved;
    unsigned int gap;
} SkeletonviewDrawn;

static SkeletonviewDrawn s_drawn = {.gap = REDDO2D_NONE};

void skeletonview_drawn_pressed(const SkeletonviewCtx *args)
{
    s_drawn = (SkeletonviewDrawn){
        .held = 1, .row = args->at, .kind = args->shown->tree[args->at].kind, .y = args->work->y, .gap = REDDO2D_NONE};
    skeletonview_tree_drag_begun();
}

void skeletonview_drawn_dropped(void)
{
    s_drawn = (SkeletonviewDrawn){.gap = REDDO2D_NONE};
    skeletonview_tree_drag_ended();
}

// The first row of the list of the press into `first_out`, and the count of its rows. 0 where the row of the press is
// not one of them any more
static unsigned int drawn_rows_found(const R2dSkeletonEditorShown *shown, unsigned int *first_out)
{
    unsigned int first = s_drawn.row;
    if ((first >= shown->rows) || (shown->tree[first].kind != s_drawn.kind))
    {
        return 0u;
    }
    while ((first > 0u) && (shown->tree[first - 1u].kind == s_drawn.kind))
    {
        first -= 1u;
    }
    unsigned int end = s_drawn.row;
    while ((end < shown->rows) && (shown->tree[end].kind == s_drawn.kind))
    {
        end += 1u;
    }
    *first_out = first;
    return end - first;
}

// the place among the rows on show of the first row of Draw Order
static unsigned int drawn_place(const R2dSkeletonEditorShown *shown, unsigned int first)
{
    unsigned int place = 0u;
    while ((place < shown->seen) && (shown->tree_seen[place] < first))
    {
        place += 1u;
    }
    return place;
}

// the gap of the list nearest to the pointer, or REDDO2D_NONE with the pointer off the tree
static unsigned int drawn_gap_found(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    unsigned int first = 0u;
    const unsigned int count = drawn_rows_found(args->shown, &first);
    if ((count == 0u) || !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->tree,
                                     .x = args->work->x, .y = args->work->y))
    {
        return REDDO2D_NONE;
    }
    // the rows of the list are all on show together, and the pointer is inside the tree
    const long long over =
        (long long)laid->first + (long long)((args->work->y - laid->tree.y + (laid->row / 2)) / laid->row);
    const long long gap = over - (long long)drawn_place(args->shown, first);
    return (gap < 0LL) ? 0u : ((gap > (long long)count) ? count : (unsigned int)gap);
}

int skeletonview_drawn_moved(const SkeletonviewCtx *args)
{
    if (!s_drawn.held)
    {
        return 0;
    }
    const int grip = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = DRAWN_GRIP);
    const int down = args->work->y - s_drawn.y;
    const int far = (down > grip) || (down < -grip);
    s_drawn.moved = s_drawn.moved || (far && skeletonview_tree_drag_ready());
    EMBED_CALL(skeletonview_tree_drag_followed, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .at = (s_drawn.moved != 0) ? 1u : 0u, .start = far);
    s_drawn.gap = s_drawn.moved ? drawn_gap_found(args) : REDDO2D_NONE;
    return 1;
}

int skeletonview_drawn_released(void)
{
    const SkeletonviewDrawn drag = s_drawn;
    skeletonview_drawn_dropped();
    if (drag.gap != REDDO2D_NONE)
    {
        int (*const placed)(const R2dSkeletonEditorCfg *) =
            (drag.kind == REDDO2D_TREE_CONSTRAINT) ? r2d_skeleton_constraint.ordered : r2d_skeleton_draw_order.placed;
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        (void)EMBED_CALL(placed, R2dSkeletonEditorCfg, .key = shown.key, .at = drag.row, .to = drag.gap);
    }
    return drag.held;
}

void skeletonview_drawn_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    unsigned int first = 0u;
    if ((s_drawn.gap == REDDO2D_NONE) || (drawn_rows_found(args->shown, &first) == 0u))
    {
        return;
    }
    // the rows on show of a tree are far inside an int, and a gap over the tree has a place below 0
    const int place = (int)(drawn_place(args->shown, first) + s_drawn.gap) - (int)laid->first;
    const int thick = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = DRAWN_LINE);
    const Rect line = {laid->tree.x, laid->tree.y + (place * laid->row) - (thick / 2), laid->tree.width, thick};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = laid->tree),
               .color = work->palette->signal);
}

unsigned int skeletonview_drawn_key(const SkeletonviewCtx *args)
{
    // the names of the two keys on each system, with the places that each moves
    static const struct
    {
        const char *name;
        int steps;
    } s_keys[8] = {{"=", 1},  {"+", 1},  {"Shift+=", DRAWN_JUMP},  {"Shift++", DRAWN_JUMP},
                   {"-", -1}, {"_", -1}, {"Shift+-", -DRAWN_JUMP}, {"Shift+_", -DRAWN_JUMP}};
    int steps = 0;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        steps = cellul.eq(&(CatenaFinitaCfg){.src = args->work->name, .other = s_keys[at].name, .cap = 16ULL})
                    ? s_keys[at].steps
                    : steps;
    }
    if ((steps == 0) || !EMBED_CALL(r2d_skeleton_draw_order.offered, R2dSkeletonEditorCfg, .key = NULL))
    {
        return WORK_PASSED;
    }
    return EMBED_CALL(r2d_skeleton_draw_order.stepped, R2dSkeletonEditorCfg, .steps = steps) ? WORK_EDITED : WORK_TAKEN;
}
