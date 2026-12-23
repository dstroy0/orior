// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_fold.c: the arrows of the tree. A row with rows under it opens and closes, as a parent in the
// Hierarchy of Unity does. The table of the editor holds each row, and `tree_seen` lists the rows on show.
//
// A row keeps its state over a read of the text by its identity. That is a digest of its kind, its name and the
// identity of its parent. The read puts the identities of the closed rows into one temporary cell at their count. It
// sorts the cell once, and then finds each new row in it with a binary search
#include "skeleton_editor_internal.h"

#include "../../../includes/compositor/compositor_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"

// 0 or less where the identity `left` comes at or before `right`
static int fold_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the identities that they are
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// 1 where the row `row` has the state that the identities keep, else 0. That is a dot in the state off with `hidden` at
// 1, or else a closed arrow
static unsigned int fold_kept(const R2dSkeletonTreeRow *row, unsigned int hidden)
{
    return (hidden != 0u) ? (unsigned int)(row->viewport == R2D_SKELETON_TREE_DOT_OFF) : row->closed;
}

SkeletonFolds skeleton_editor_folds_taken(unsigned int hidden)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonFolds folds = {NULL, 0u};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        count += fold_kept(&editor->tree[at], hidden);
    }
    if (count == 0u)
    {
        return folds;
    }
    // the second half of the cell is the room of the sort
    unsigned long long *const ids =
        g_platform_guard->temporary_buf_alloc(2u * (size_t)count * sizeof(*ids), g_skeleton_owner);
    if (ids == NULL)
    {
        return folds;
    }
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        if (fold_kept(&editor->tree[at], hidden) != 0u)
        {
            ids[folds.count] = editor->tree[at].id;
            folds.count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = sizeof(*ids), .scratch = ids + count,
                     .count = (size_t)count, .order = fold_order);
    folds.ids = ids;
    return folds;
}

void skeleton_editor_folds_ended(const SkeletonFolds *folds)
{
    if (folds->ids != NULL)
    {
        g_platform_guard->buf_release(folds->ids, g_skeleton_owner);
    }
}

// 1 where the sorted identities `folds` hold `id`, else 0
static unsigned int fold_held(const SkeletonFolds *folds, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = folds->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = folds->ids[middle] < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return (unsigned int)((low < folds->count) && (folds->ids[low] == id));
}

// The rows on show listed again. A row under a closed row is not on show
static void fold_seen_listed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // the depth of the closed row that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    editor->seen = 0u;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &editor->tree[at];
        hiding = (row->depth <= hiding) ? REDDO2D_NONE : hiding;
        if (hiding != REDDO2D_NONE)
        {
            continue;
        }
        editor->tree_seen[editor->seen] = at;
        editor->seen += 1u;
        hiding = (row->closed != 0u) ? row->depth : REDDO2D_NONE;
    }
}

void skeleton_editor_folds_put(const SkeletonFolds *folds, const SkeletonFolds *hidden)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // the identity of the last row at each depth
    unsigned long long above[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0ULL};
    // The bones and the slots of the hierarchy come before the first group, and a bone under a skin has no dot. A
    // `slot` under Draw Order has the dot of its row in the hierarchy (skeleton_editor_hide.c). The dot of an event
    // hides its name in a playback (skeleton_editor_event.c)
    unsigned int grouped = 0u;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        R2dSkeletonTreeRow *const row = &editor->tree[at];
        const unsigned int depth =
            (row->depth <= R2D_SKELETON_EDITOR_TREE_DEEPEST) ? row->depth : R2D_SKELETON_EDITOR_TREE_DEEPEST;
        row->id = EMBED_CALL(
            compositor_kept_digest, CompositorDigestCfg, .seed = above[depth] + row->kind, .bytes = row->name,
            .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES));
        above[depth + 1u] = row->id;
        row->parent = (unsigned int)(((at + 1u) < editor->rows) && (editor->tree[at + 1u].depth > row->depth));
        row->closed = row->parent & fold_held(folds, row->id);
        grouped |= (unsigned int)(row->kind == REDDO2D_TREE_GROUP);
        const int dotted = (row->kind == REDDO2D_TREE_DRAWN) || (row->kind == REDDO2D_TREE_EVENT) ||
                           ((grouped == 0u) && ((row->kind == REDDO2D_TREE_BONE) || (row->kind == REDDO2D_TREE_SLOT)));
        const unsigned int dot =
            (fold_held(hidden, row->id) != 0u) ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
        row->viewport = dotted ? dot : R2D_SKELETON_TREE_DOT_NONE;
    }
    fold_seen_listed();
}

void r2d_skeleton_fold_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].parent == 0u))
    {
        return;
    }
    const unsigned int closed = (editor->tree[args->at].closed == 0u) ? 1u : 0u;
    const unsigned int depth = editor->tree[args->at].depth;
    editor->tree[args->at].closed = closed;
    for (unsigned int at = args->at + 1u; args->every && (at < editor->rows) && (editor->tree[at].depth > depth);
         at += 1u)
    {
        editor->tree[at].closed = editor->tree[at].parent & closed;
    }
    fold_seen_listed();
}

unsigned int r2d_skeleton_fold_revealed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int row = 0u;
    while ((row < editor->rows) && ((editor->tree[row].kind == REDDO2D_TREE_GROUP) ||
                                    ((unsigned long long)editor->tree[row].line != args->line)))
    {
        row += 1u;
    }
    if (row >= editor->rows)
    {
        return REDDO2D_NONE;
    }
    // each row over it that is less deep than the last parent found is its next parent
    unsigned int depth = editor->tree[row].depth;
    for (unsigned int at = row; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const over = &editor->tree[at - 1u];
        const int parent = over->depth < depth;
        over->closed = parent ? 0u : over->closed;
        depth = parent ? over->depth : depth;
    }
    fold_seen_listed();
    unsigned int place = 0u;
    while ((place < editor->seen) && (editor->tree_seen[place] < row))
    {
        place += 1u;
    }
    return place;
}
