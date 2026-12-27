// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_fold.c: the arrows of the tree, its filters, and its rows on show
#include "skeleton_tree_fold.h"

#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/platform/platform.h"
#include "skeleton_sorted.h"
#include "skeleton_tree_find.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// 1 where the row `row` has the state `state` of R2D_SKELETON_FOLD_*, else 0
static unsigned int fold_kept(const R2dSkeletonTreeRow *row, unsigned int state)
{
    const unsigned int kept[R2D_SKELETON_FOLD_STATES] = {
        // a compare gives 0 or 1
        row->closed, (unsigned int)(row->viewport == R2D_SKELETON_TREE_DOT_OFF), row->taken};
    return kept[state];
}

// 1 where the row `row` had the state `state` at the last read
static unsigned int fold_held(const R2dSkeletonTreeFoldCfg *args, const R2dSkeletonTreeRow *row, unsigned int state)
{
    return args->stays ? fold_kept(row, state)
                       // the search gives 0 or 1
                       : (unsigned int)EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg,
                                                  .src = args->folds->ids[state], .count = args->folds->count[state],
                                                  .bytes = sizeof(unsigned long long), .name = row->id, .wide = 1);
}

// the depth of the row `row` as the tables of the depths take it
static unsigned int fold_depth(const R2dSkeletonTreeRow *row)
{
    return (row->depth <= R2D_SKELETON_EDITOR_TREE_DEEPEST) ? row->depth : R2D_SKELETON_EDITOR_TREE_DEEPEST;
}

R2dSkeletonFolds r2d_skeleton_tree_fold_taken(const R2dSkeletonTreeFoldCfg *args)
{
    R2dSkeletonFolds folds = {{NULL}, {0u}};
    for (unsigned int state = 0u; state < R2D_SKELETON_FOLD_STATES; state += 1u)
    {
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            count += fold_kept(&args->rows_read[at], state);
        }
        unsigned long long *const ids =
            (count != 0u) ? g_platform_guard->temporary_buf_alloc((embed_word)count * sizeof(*ids), args->owner) : NULL;
        unsigned int kept = 0u;
        for (unsigned int at = 0u; (ids != NULL) && (kept < count); at += 1u)
        {
            ids[kept] = args->rows_read[at].id;
            kept += fold_kept(&args->rows_read[at], state);
        }
        folds.ids[state] = ids;
        folds.count[state] = (ids != NULL) ? EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = ids,
                                                        .count = count, .bytes = sizeof(*ids),
                                                        .order = r2d_skeleton_sorted.name_order, .owner = args->owner)
                                           : 0u;
    }
    return folds;
}

void r2d_skeleton_tree_fold_ended(const R2dSkeletonTreeFoldCfg *args)
{
    // the pool takes its temporary cells back from the last one to the first
    for (unsigned int state = R2D_SKELETON_FOLD_STATES; state > 0u; state -= 1u)
    {
        if (args->folds->ids[state - 1u] != NULL)
        {
            g_platform_guard->buf_release(args->folds->ids[state - 1u], args->owner);
        }
    }
}

void r2d_skeleton_tree_fold_put(const R2dSkeletonTreeFoldCfg *args)
{
    // the identity of the last row at each depth
    unsigned long long above[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0ULL};
    // The bones and the slots of the hierarchy come before the first group, and a bone under a skin has no dot. A
    // `slot` under Draw Order has the dot of its row in the hierarchy. The dot of an event hides its name in a playback
    unsigned int grouped = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        R2dSkeletonTreeRow *const row = &args->rows_out[at];
        const unsigned int depth = fold_depth(row);
        row->id = EMBED_CALL(
            compositor_kept_digest, CompositorDigestCfg, .seed = above[depth] + row->kind, .bytes = row->name,
            .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES));
        // two skins can each have an attachment of one name under one `slot`
        const embed_word skin = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->skin, .cap = REDDO2D_CHAIN_BYTES);
        row->id = (skin != 0u) ? EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .seed = row->id,
                                            .bytes = row->skin, .count = skin)
                               : row->id;
        above[depth + 1u] = row->id;
        // a compare gives 0 or 1
        row->parent = (unsigned int)(((at + 1u) < args->count) && (args->rows_out[at + 1u].depth > row->depth));
        row->closed = row->parent & fold_held(args, row, R2D_SKELETON_FOLD_CLOSED);
        row->taken = fold_held(args, row, R2D_SKELETON_FOLD_TAKEN);
        // a compare gives 0 or 1
        grouped |= (unsigned int)(row->kind == REDDO2D_TREE_GROUP);
        const int dotted = (row->kind == REDDO2D_TREE_DRAWN) || (row->kind == REDDO2D_TREE_EVENT) ||
                           ((grouped == 0u) && ((row->kind == REDDO2D_TREE_BONE) || (row->kind == REDDO2D_TREE_SLOT)));
        const unsigned int dot = (fold_held(args, row, R2D_SKELETON_FOLD_HIDDEN) != 0u) ? R2D_SKELETON_TREE_DOT_OFF
                                                                                        : R2D_SKELETON_TREE_DOT_ON;
        row->viewport = dotted ? dot : R2D_SKELETON_TREE_DOT_NONE;
    }
}

// 1 where the filters take the bones out. The slots then stand in the draw order, and Draw Order goes
static int fold_boneless(const R2dSkeletonTreeFoldCfg *args)
{
    return ((args->bits >> R2D_SKELETON_TREE_FILTER_BONES) & 1u) != 0u;
}

void r2d_skeleton_tree_fold_filtered(const R2dSkeletonTreeFoldCfg *args)
{
    const int boneless = fold_boneless(args);
    const unsigned int matching = args->matching ? 1u : 0u;
    // for each depth, the count of the rows over it that are out
    unsigned int lost[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0u};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        R2dSkeletonTreeRow *const row = &args->rows_out[at];
        const unsigned int depth = fold_depth(row);
        const int ordered = (row->kind == REDDO2D_TREE_DRAWN) ||
                            ((row->kind == REDDO2D_TREE_FOLDER) && (row->records == REDDO2D_TREE_DRAWN)) ||
                            ((row->kind == REDDO2D_TREE_GROUP) && (args->places_read[at] == REDDO2D_TREE_DRAW_ORDER));
        // the bit R2D_SKELETON_TREE_FILTERS is in no filter. Thus a row with no type stays
        row->out =
            ((args->bits >> row->filter) & 1u) | (unsigned int)(boneless && ordered) | (matching & (row->matched ^ 1u));
        row->indent = depth - lost[depth];
        lost[depth + 1u] = lost[depth] + row->out;
    }
    // for each depth, 1 where a row at it shows between here and the last row over it
    unsigned int below[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0u};
    for (unsigned int at = args->count; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const row = &args->rows_out[at - 1u];
        const unsigned int depth = fold_depth(row);
        row->leads = below[depth + 1u];
        below[depth] |= below[depth + 1u] | (row->out ^ 1u);
        below[depth + 1u] = 0u;
    }
}

// The rows on show from the row `from` to the row before `to` put after the `seen` rows of the list. The answer is the
// new count. A row under a closed row is not on show, and a closed row that is out hides none
static unsigned int fold_part_listed(const R2dSkeletonTreeFoldCfg *args, unsigned int from, unsigned int to,
                                     unsigned int seen)
{
    // the depth of the closed row that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    unsigned int count = seen;
    for (unsigned int at = from; at < to; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &args->rows_read[at];
        hiding = (row->depth <= hiding) ? REDDO2D_NONE : hiding;
        if ((hiding != REDDO2D_NONE) || (row->out != 0u))
        {
            continue;
        }
        args->seen_out[count] = at;
        count += 1u;
        hiding = (row->closed != 0u) ? row->depth : REDDO2D_NONE;
    }
    return count;
}

unsigned int r2d_skeleton_tree_fold_listed(const R2dSkeletonTreeFoldCfg *args)
{
    if (!fold_boneless(args))
    {
        return fold_part_listed(args, 0u, args->count, 0u);
    }
    // the row of each `slot` in the hierarchy, and then the first group
    unsigned int slots[REDDO2D_SLOTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = slots, .val = 0xff, .bytes = sizeof(slots));
    unsigned int groups = 0u;
    while ((groups < args->count) && (args->rows_read[groups].kind != REDDO2D_TREE_GROUP))
    {
        const unsigned int place = args->places_read[groups];
        if ((args->rows_read[groups].kind == REDDO2D_TREE_SLOT) && (place < REDDO2D_SLOTS))
        {
            slots[place] = groups;
        }
        groups += 1u;
    }
    unsigned int seen = 0u;
    for (unsigned int at = groups; at < args->count; at += 1u)
    {
        const unsigned int place = args->places_read[at];
        const unsigned int row =
            ((args->rows_read[at].kind == REDDO2D_TREE_DRAWN) && (place < REDDO2D_SLOTS)) ? slots[place] : REDDO2D_NONE;
        if (row == REDDO2D_NONE)
        {
            continue;
        }
        unsigned int end = row + 1u;
        while ((end < groups) && (args->rows_read[end].depth > args->rows_read[row].depth))
        {
            end += 1u;
        }
        seen = fold_part_listed(args, row, end, seen);
    }
    return fold_part_listed(args, groups, args->count, seen);
}

unsigned int r2d_skeleton_tree_fold_place(const R2dSkeletonTreeFoldCfg *args)
{
    unsigned int place = 0u;
    while ((place < args->seen) && (args->seen_read[place] != args->at))
    {
        place += 1u;
    }
    if (place < args->seen)
    {
        return place;
    }
    place = 0u;
    while ((place < args->seen) && (args->seen_read[place] < args->at))
    {
        place += 1u;
    }
    return place;
}

unsigned int r2d_skeleton_tree_fold_ranged(const R2dSkeletonTreeFoldCfg *args)
{
    R2dSkeletonTreeFoldCfg each = *args;
    each.at = args->from;
    const unsigned int from_place = r2d_skeleton_tree_fold_place(&each);
    const unsigned int at_place = r2d_skeleton_tree_fold_place(args);
    const unsigned int first = (from_place < at_place) ? from_place : at_place;
    const unsigned int last = (from_place < at_place) ? at_place : from_place;
    // the place of a row that is not on show is that of the next row, which stands past the end of the range
    const int past =
        (last == from_place) && (last != first) && ((last >= args->seen) || (args->seen_read[last] != args->from));
    R2dSkeletonTreeFindCfg find = {
        .rows_read = args->rows_read, .places_read = args->places_read, .count = args->count, .at = args->from};
    args->nodes_out[0] = r2d_skeleton_tree_find.node(&find);
    unsigned int count = 1u;
    for (unsigned int at = first; (at < args->seen) && ((at < last) || ((at == last) && !past)); at += 1u)
    {
        find.at = args->seen_read[at];
        args->nodes_out[count] = r2d_skeleton_tree_find.node(&find);
        count += (args->nodes_out[count] != REDDO2D_NONE) ? 1u : 0u;
    }
    return count;
}

void r2d_skeleton_tree_fold_matched(const R2dSkeletonTreeFoldCfg *args)
{
    // for each depth, 1 where a row at it or under it matches, between here and the last row over it
    unsigned int below[R2D_SKELETON_EDITOR_TREE_DEEPEST + 2u] = {0u};
    for (unsigned int at = args->count; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const row = &args->rows_out[at - 1u];
        const unsigned int depth = fold_depth(row);
        row->closed &= below[depth + 1u] ^ 1u;
        below[depth] |= below[depth + 1u] | row->matched;
        below[depth + 1u] = 0u;
    }
}

void r2d_skeleton_tree_fold_turned(const R2dSkeletonTreeFoldCfg *args)
{
    R2dSkeletonTreeRow *const rows = args->rows_out;
    if ((args->at >= args->count) || (rows[args->at].parent == 0u))
    {
        return;
    }
    const unsigned int closed = (rows[args->at].closed == 0u) ? 1u : 0u;
    const unsigned int depth = rows[args->at].depth;
    rows[args->at].closed = closed;
    for (unsigned int at = args->at + 1u; args->every && (at < args->count) && (rows[at].depth > depth); at += 1u)
    {
        rows[at].closed = rows[at].parent & closed;
    }
}

void r2d_skeleton_tree_fold_chosen(const R2dSkeletonTreeFoldCfg *args)
{
    unsigned int taken = (args->at < args->count) ? 1u : 0u;
    for (unsigned int at = 0u; args->among && (at < args->count); at += 1u)
    {
        taken |= args->rows_out[at].selected;
    }
    const int whole = args->every || (taken == 0u);
    // the depth of the row that takes the rows under it along, and a depth past each row for none
    unsigned int over = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        R2dSkeletonTreeRow *const row = &args->rows_out[at];
        over = (row->depth <= over) ? REDDO2D_NONE : over;
        const int chosen = whole || (at == args->at) || (args->among && (row->selected != 0u));
        const int under = over != REDDO2D_NONE;
        const int stays = whole && (args->closing == 0u) && (row->kind == REDDO2D_TREE_SKIN);
        row->closed = ((chosen || under) && !stays) ? (row->parent & args->closing) : row->closed;
        over = (chosen && !under) ? row->depth : over;
    }
}

void r2d_skeleton_tree_fold_revealed(const R2dSkeletonTreeFoldCfg *args)
{
    // each row over it that is less deep than the last parent found is its next parent
    unsigned int depth = args->rows_out[args->at].depth;
    for (unsigned int at = args->at; at > 0u; at -= 1u)
    {
        R2dSkeletonTreeRow *const over = &args->rows_out[at - 1u];
        const int parent = over->depth < depth;
        over->closed = (parent && (over->out == 0u)) ? 0u : over->closed;
        depth = parent ? over->depth : depth;
    }
}

void r2d_skeleton_tree_fold_dotted(const R2dSkeletonTreeFoldCfg *args)
{
    R2dSkeletonTreeRow *const rows = args->rows_out;
    const unsigned int state =
        (rows[args->at].viewport == R2D_SKELETON_TREE_DOT_ON) ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
    const unsigned int depth = rows[args->at].depth;
    rows[args->at].viewport = state;
    for (unsigned int at = args->at + 1u; args->every && (at < args->count) && (rows[at].depth > depth); at += 1u)
    {
        const int dotted = rows[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        rows[at].viewport = dotted ? state : R2D_SKELETON_TREE_DOT_NONE;
    }
}

void r2d_skeleton_tree_fold_undotted(const R2dSkeletonTreeFoldCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int dotted = args->rows_out[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        args->rows_out[at].viewport = dotted ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_NONE;
    }
}

void r2d_skeleton_tree_fold_drawn(const R2dSkeletonTreeFoldCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int place = args->places_read[at];
        if ((args->rows_out[at].kind == REDDO2D_TREE_DRAWN) && (place < REDDO2D_SLOTS))
        {
            const int off = ((args->hidden_read[place / 64u] >> (place % 64u)) & 1ULL) != 0ULL;
            args->rows_out[at].viewport = off ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
        }
    }
}
