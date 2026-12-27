// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_draw_order.c: the moves of a `slot` in Draw Order of the tree, as Spine takes them. A drag of a `slot`
// there puts it between two others at the release, and a line shows the place until then. A drag of a constraint under
// Constraints does the same, and a folder of either one goes with each record in it. A constraint or a folder of them
// also drops on a skin, which has a frame then (skeletonview_parent.c).
//
// The keys + and - move the `slot`
// or the folder of the selection by one place toward the front or the back, and with Shift by 5
#include "skeletonview_internal.h"

// how far the pointer goes from the press before a drag begins, and the thickness of the line
#define DRAWN_GRIP 4
#define DRAWN_LINE 2
// the places that a key moves with Shift
#define DRAWN_JUMP 5

// The drag. It holds whether a press on a row is down, the row with its kind, the height of the press, and whether
// the drag began. Then comes the gap of the list under the pointer, 0 over the first row, or REDDO2D_NONE. The row
// under the gap follows, and the depth of the pointer. Then comes 1 where the list is the slots of the hierarchy, which
// stand in the draw order while the filters take the bones out. Last are 1 for the list of the constraints, and the
// skin under the pointer that takes them, REDDO2D_NONE for none
typedef struct
{
    int held;
    unsigned int row;
    unsigned int kind;
    int y;
    int moved;
    unsigned int gap;
    unsigned int to;
    unsigned int level;
    int slots;
    int constrained;
    unsigned int skin;
} SkeletonviewDrawn;

static SkeletonviewDrawn s_drawn = {.gap = REDDO2D_NONE, .skin = REDDO2D_NONE};

void skeletonview_drawn_pressed(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const int slots = shown->tree[args->at].kind == REDDO2D_TREE_SLOT;
    // the row of the same `slot` under Draw Order has its line too, and stands after it
    unsigned int row = args->at;
    while (slots && (row < shown->rows) &&
           ((shown->tree[row].kind != REDDO2D_TREE_DRAWN) || (shown->tree[row].line != shown->tree[args->at].line)))
    {
        row += 1u;
    }
    if (row >= shown->rows)
    {
        return;
    }
    const unsigned int kind = shown->tree[row].kind;
    s_drawn = (SkeletonviewDrawn){.held = 1,
                                  .row = row,
                                  .kind = kind,
                                  .y = args->work->y,
                                  .gap = REDDO2D_NONE,
                                  .slots = slots,
                                  .constrained = ((kind == REDDO2D_TREE_FOLDER) ? shown->tree[row].records : kind) ==
                                                 REDDO2D_TREE_CONSTRAINT,
                                  .skin = REDDO2D_NONE};
    skeletonview_tree_drag_begun();
}

void skeletonview_drawn_dropped(void)
{
    s_drawn = (SkeletonviewDrawn){.gap = REDDO2D_NONE, .skin = REDDO2D_NONE};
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
    // the rows of a group are its records and its folders
    while ((first > 0u) && (shown->tree[first - 1u].kind != REDDO2D_TREE_GROUP))
    {
        first -= 1u;
    }
    unsigned int end = s_drawn.row;
    while ((end < shown->rows) && (shown->tree[end].kind != REDDO2D_TREE_GROUP))
    {
        end += 1u;
    }
    *first_out = first;
    return end - first;
}

// The place among the rows on show of the gap `gap` of the list, whose first row is `first`. In a list of the slots of
// the hierarchy, a gap stands over a `slot`, or after the rows of the last one
static unsigned int drawn_place(const R2dSkeletonEditorShown *shown, unsigned int first, unsigned int gap)
{
    if (!s_drawn.slots)
    {
        return EMBED_CALL(skeletonview_row_place, SkeletonviewCtx, .shown = shown, .at = first) + gap;
    }
    unsigned int over = 0u;
    unsigned int place = 0u;
    while ((place < shown->seen) && (shown->tree[shown->tree_seen[place]].kind != REDDO2D_TREE_GROUP))
    {
        const unsigned int slot = (shown->tree[shown->tree_seen[place]].kind == REDDO2D_TREE_SLOT) ? 1u : 0u;
        if ((slot != 0u) && (over == gap))
        {
            return place;
        }
        over += slot;
        place += 1u;
    }
    return place;
}

// The count of the rows on show from the place `place` on that are before the row `end`
static unsigned int drawn_seen(const R2dSkeletonEditorShown *shown, unsigned int place, unsigned int end)
{
    unsigned int at = place;
    while ((at < shown->seen) && (shown->tree_seen[at] < end))
    {
        at += 1u;
    }
    return at - place;
}

// The row under the gap of the drag into its `to`, and the depth of the pointer into its `level`
static void drawn_row_found(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int first = 0u;
    const unsigned int count = drawn_rows_found(shown, &first);
    if ((count == 0u) || (s_drawn.gap == REDDO2D_NONE))
    {
        return;
    }
    const unsigned int place = drawn_place(shown, first, 0u);
    const int seen = !s_drawn.slots && (s_drawn.gap < drawn_seen(shown, place, first + count));
    // a `slot` of the hierarchy has its row under Draw Order, past the rows of the folders
    unsigned int whole = first;
    unsigned int over = 0u;
    while ((whole < (first + count)) &&
           (!s_drawn.slots || (shown->tree[whole].kind != REDDO2D_TREE_DRAWN) || (over != s_drawn.gap)))
    {
        over += (shown->tree[whole].kind == REDDO2D_TREE_DRAWN) ? 1u : 0u;
        whole += 1u;
    }
    s_drawn.to = seen ? shown->tree_seen[place + s_drawn.gap] : whole;
    // the arrow of each depth stands at the right of the one before it
    s_drawn.level = 0u;
    while ((s_drawn.level < R2D_SKELETON_EDITOR_TREE_DEEPEST) &&
           (args->work->x >= EMBED_CALL(skeletonview_row_arrow, SkeletonviewCtx, .work = args->work,
                                        .rect = args->laid->tree, .at = s_drawn.level + 1u)
                                 .x))
    {
        s_drawn.level += 1u;
    }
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
    // the pointer is inside the tree, and thus its row is not below 0
    const long long over =
        (long long)laid->first + (long long)((args->work->y - laid->tree.y + (laid->row / 2)) / laid->row);
    if (s_drawn.slots)
    {
        // each `slot` whose middle is over the pointer stands before the gap
        unsigned int before = 0u;
        while ((before < count) && ((long long)drawn_place(args->shown, first, before) < over))
        {
            before += 1u;
        }
        return before;
    }
    const unsigned int place = drawn_place(args->shown, first, 0u);
    const unsigned int seen = drawn_seen(args->shown, place, first + count);
    const long long gap = over - (long long)place;
    return (gap < 0LL) ? 0u : ((gap > (long long)seen) ? seen : (unsigned int)gap);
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
    s_drawn.skin = (s_drawn.moved && s_drawn.constrained)
                       ? EMBED_CALL(skeletonview_skin_row_found, SkeletonviewCtx, .work = args->work,
                                    .shown = args->shown, .laid = args->laid, .at = s_drawn.row)
                       : REDDO2D_NONE;
    s_drawn.gap = (s_drawn.moved && (s_drawn.skin == REDDO2D_NONE)) ? drawn_gap_found(args) : REDDO2D_NONE;
    drawn_row_found(args);
    return 1;
}

int skeletonview_drawn_released(void)
{
    const SkeletonviewDrawn drag = s_drawn;
    skeletonview_drawn_dropped();
    if ((drag.gap != REDDO2D_NONE) || (drag.skin != REDDO2D_NONE))
    {
        int (*const ordered)(const R2dSkeletonEditorCfg *) =
            drag.constrained ? r2d_skeleton_constraint.ordered : r2d_skeleton_draw_order.placed;
        const int skinned = drag.skin != REDDO2D_NONE;
        int (*const placed)(const R2dSkeletonEditorCfg *) = skinned ? r2d_skeleton_tree.skinned : ordered;
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        (void)EMBED_CALL(placed, R2dSkeletonEditorCfg, .key = shown.key, .at = drag.row,
                         .to = skinned ? drag.skin : drag.to, .part = drag.level);
    }
    return drag.held;
}

void skeletonview_drawn_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    unsigned int first = 0u;
    EMBED_CALL(skeletonview_row_frame_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = laid,
               .at = s_drawn.skin);
    if ((s_drawn.gap == REDDO2D_NONE) || (drawn_rows_found(args->shown, &first) == 0u))
    {
        return;
    }
    // the rows on show of a tree are far inside an int, and a gap over the tree has a place below 0
    const int place = (int)drawn_place(args->shown, first, s_drawn.gap) - (int)laid->first;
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
    if ((steps == 0) || !EMBED_CALL(r2d_skeleton_draw_order.offered, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_PASSED;
    }
    return EMBED_CALL(r2d_skeleton_draw_order.stepped, R2dSkeletonEditorCfg, .steps = steps) ? WORK_EDITED : WORK_TAKEN;
}
