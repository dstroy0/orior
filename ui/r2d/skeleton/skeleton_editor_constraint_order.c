// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_constraint_order.c: the order of the constraints in the tree, as in Spine. The constraint at the top
// applies first. In setup mode a drag puts a constraint between two others, and Reset of the row Constraints gives an
// order that fits them (constraint_order.h). Both write the keys `order` as one step of undo
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/constraint_order.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that the key `order` adds to a statement at most, with the line end of an open last line
#define ORDER_ADDS 16u

// A new order: its run, the constraint that moves, and the one that it goes before. The last one is REDDO2D_NONE for
// the end of the list. Both are REDDO2D_NONE for Reset
typedef struct
{
    SkeletonEditorRun run;
    unsigned int moved;
    unsigned int before;
} ConstraintOrdered;

// the constraint of `ordered` put before the other one in `order`
static int ordered_moved(const ConstraintOrdered *ordered, unsigned int count, unsigned int *order)
{
    unsigned int from = 0u;
    while ((from < count) && (order[from] != ordered->moved))
    {
        from += 1u;
    }
    if (from == count)
    {
        return 0;
    }
    // the constraints after it close its place, and those from the other one on make room
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &order[from], .src = &order[from + 1u],
               .bytes = (size_t)(count - from - 1u) * sizeof(order[0]));
    unsigned int to = 0u;
    while ((to < (count - 1u)) && (order[to] != ordered->before))
    {
        to += 1u;
    }
    for (unsigned int at = count - 1u; at > to; at -= 1u)
    {
        order[at] = order[at - 1u];
    }
    order[to] = ordered->moved;
    return 1;
}

static void ordered_made(const Reddo2dSkeleton *skeleton, void *context)
{
    ConstraintOrdered *const ordered = (ConstraintOrdered *)context;
    const unsigned int count = skeleton->count.constraints;
    unsigned int order[REDDO2D_CONSTRAINTS] = {0u};
    const int resets = ordered->moved == REDDO2D_NONE;
    if (count == 0u)
    {
        return;
    }
    if (resets)
    {
        constraint_order_settled(skeleton, order);
    }
    else
    {
        constraint_order_read(skeleton, order);
        if (!ordered_moved(ordered, count, order))
        {
            return;
        }
    }
    const size_t room = ordered->run.length + ((size_t)count * ORDER_ADDS);
    ordered->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (ordered->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(ordered->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_constraint.ordered, Reddo2dEditCfg, .skeleton_read = skeleton,
                                .order_read = order, .text = ordered->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)ordered->run.length, .out = &out, .places_out = places);
    // each statement keeps its line
    skeleton_editor_run_made(&ordered->run, places, out.at,
                             made ? skeleton->constraints[resets ? order[0] : ordered->moved].line : 0u);
}

static void ordered_text_read(const EachTextLengthCfg *args)
{
    ConstraintOrdered *const ordered = (ConstraintOrdered *)args->context;
    ordered->run.text = args->text;
    ordered->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = ordered_made, .context = ordered});
}

// the order of `ordered` put into the text of the view `key`. 1 where the text changed
static int ordered_put(const char *key, ConstraintOrdered *ordered)
{
    if (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = ordered_text_read, .context = ordered);
    if (skeleton_editor_run_put(key, &ordered->run) == 0u)
    {
        return 0;
    }
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_constraint_ordered(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_CONSTRAINT))
    {
        return 0;
    }
    unsigned int first = args->at;
    while ((first > 0u) && (editor->tree[first - 1u].kind == REDDO2D_TREE_CONSTRAINT))
    {
        first -= 1u;
    }
    const unsigned int gap = first + args->to;
    const int inside = (gap < editor->rows) && (editor->tree[gap].kind == REDDO2D_TREE_CONSTRAINT);
    ConstraintOrdered ordered = {.moved = editor->tree_places[args->at],
                                 .before = inside ? editor->tree_places[gap] : REDDO2D_NONE};
    return (ordered.moved != ordered.before) && ordered_put(args->key, &ordered);
}

unsigned int r2d_skeleton_constraint_noted(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = editor->rows;
    if ((args->at >= editor->rows) || (args->to >= editor->tree[args->at].note_count))
    {
        return found;
    }
    const unsigned int place = editor->tree[args->at].notes[args->to] & ~R2D_SKELETON_NOTE_TARGET;
    // the rows of a constraint under the skins come before the one under Constraints
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const int own = (editor->tree[row].kind == REDDO2D_TREE_CONSTRAINT) && (editor->tree_places[row] == place);
        found = own ? row : found;
    }
    return found;
}

int r2d_skeleton_constraint_settled(const R2dSkeletonEditorCfg *args)
{
    ConstraintOrdered ordered = {.moved = REDDO2D_NONE, .before = REDDO2D_NONE};
    return ordered_put(args->key, &ordered);
}
