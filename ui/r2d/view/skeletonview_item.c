// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_item.c: the press on the name of a row of the Dopesheet or of the Graph, as in Spine. It selects the
// item of the row in the tree: a bone, a `slot`, an attachment, a constraint, an event, an animation or Draw Order.
// With Ctrl, the press puts the item into the selection or out of it.
//
// A drag of the name of a bone moves its rows up or down. A selection changes the rows, and thus the press on the name
// of a bone selects at its release
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// The row of the tree whose statement is at the line `line`, and Draw Order for the line 0. The count of the rows where
// no row has it. A record stands before its rows under a skin, and thus the first row is the record itself
static unsigned int item_row_found(const R2dSkeletonEditorShown *shown, unsigned long long line)
{
    const unsigned int kinds = (1u << REDDO2D_TREE_BONE) | (1u << REDDO2D_TREE_SLOT) | (1u << REDDO2D_TREE_ATTACHMENT) |
                               (1u << REDDO2D_TREE_CONSTRAINT) | (1u << REDDO2D_TREE_EVENT) |
                               (1u << REDDO2D_TREE_ANIMATION);
    unsigned int found = shown->rows;
    for (unsigned int at = 0u; (found == shown->rows) && (at < shown->rows); at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &shown->tree[at];
        const int ordered = (row->kind == REDDO2D_TREE_GROUP) && (row->records == REDDO2D_TREE_DRAWN);
        const int own = (((kinds >> row->kind) & 1u) != 0u) && (row->line == line);
        found = ((line == 0ULL) ? ordered : own) ? at : found;
    }
    return found;
}

// the modifier keys of the press that holds a row
static unsigned int s_item_mods;

unsigned int skeletonview_item_held(const SkeletonviewCtx *args)
{
    s_item_mods = args->work->mods;
    return EMBED_CALL(r2d_skeleton_rows.held, R2dSkeletonEditorCfg, .at = args->at) ? WORK_TAKEN
                                                                                    : skeletonview_item_press(args);
}

int skeletonview_item_dragged(const SkeletonviewCtx *args)
{
    const int row = (args->laid->foot_row > 0) ? args->laid->foot_row : 1;
    // a place in the view is a few thousand pixels, far inside a float
    return EMBED_CALL(r2d_skeleton_rows.dragged, R2dSkeletonEditorCfg,
                      .row_place = (float)(args->work->y - args->laid->names.y) / (float)row);
}

void skeletonview_item_released(const SkeletonviewCtx *args)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_rows.dropped, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    if (line == 0u)
    {
        return;
    }
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    WorkCfg press = *args->work;
    press.mods = s_item_mods;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = &press, .shown_out = &shown, .laid_out = &laid);
    (void)EMBED_CALL(skeletonview_item_press, SkeletonviewCtx, .work = &press, .shown = &shown, .laid = &laid,
                     .line = line);
}

unsigned int skeletonview_item_press(const SkeletonviewCtx *args)
{
    const unsigned int row = item_row_found(args->shown, args->line);
    if (row >= args->shown->rows)
    {
        return WORK_PASSED;
    }
    // a double press renames a row of the tree, and Shift takes a range of it. A name has neither
    WorkCfg press = *args->work;
    press.clicks = 1u;
    press.mods = args->work->mods & MOD_CONTROL;
    const unsigned int answer = EMBED_CALL(skeletonview_row_press, SkeletonviewCtx, .work = &press,
                                           .shown = args->shown, .laid = args->laid, .at = row);
    // a drag from the name moves no row of the tree
    skeletonview_drawn_dropped();
    skeletonview_parent_dropped();
    return answer;
}
