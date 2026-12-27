// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree.c: the calls of game_tree.h, with the steps that only they take
#include "game_tree.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "../r2d_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// 0 or less where the identity `left` comes at or before `right`
int game_tree_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the identities that they are
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// 1 where `row` is in the state `state`, else 0
unsigned int game_tree_stated(const R2dGameTreeRow *row, unsigned int state)
{
    const unsigned int states[GAME_TREE_STATES] = {row->closed, row->off,    row->hidden,  row->before,
                                                   row->adopts, row->chosen, row->followed};
    return states[state];
}

// 1 where the sorted identities `folds` hold `id`, else 0
unsigned int game_tree_fold_held(const GameTreeFolds *folds, unsigned long long id)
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
    return ((low < folds->count) && (folds->ids[low] == id)) ? 1u : 0u;
}

// 1 where an object of `game` carries the light at `light`, else 0
int game_tree_carried(const Reddo2dGame *game, unsigned int light)
{
    unsigned int object = 0u;
    while ((object < game->count.objects) && (game->objects[object].lamp != light))
    {
        object += 1u;
    }
    return object < game->count.objects;
}

// The children of each instance of `game` put into `links`, in the order of their lines. The first numbers have the
// first child of each instance, at the place of the instance. As many numbers after them have its next sibling. The
// answer is the first instance with no parent, and its siblings are the others with none
unsigned int game_tree_linked(const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const next = links + count;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0xff,
               .bytes = 2u * (embed_word)count * EMBED_SIZEOF(*links));
    unsigned int first = REDDO2D_NONE;
    // the last instance goes first, and thus each one stands before its later siblings
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const unsigned int up = game->placements[at].parent;
        unsigned int *const head = (up == REDDO2D_NONE) ? &first : &links[up];
        next[at] = *head;
        *head = at;
    }
    return first;
}

// the order of the states by their identities
int game_tree_state_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the states that they are
    const unsigned long long one = ((const R2dGameTreeState *)left)->id;
    const unsigned long long other = ((const R2dGameTreeState *)right)->id;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// the bits of the identity `id` among the `count` sorted `states`, 0 where none has it
unsigned int game_tree_state_bits(const R2dGameTreeState *states, unsigned int count, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = states[middle].id < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low < count) && (states[low].id == id)) ? states[low].bits : 0u;
}

GameTreeFolds game_tree_folds_taken(const R2dGameTreeRow *rows, unsigned int count, unsigned int state)
{
    GameTreeFolds folds = {EMBED_NULL, 0u};
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        held += game_tree_stated(&rows[at], state);
    }
    // the second half of the cell is the room of the sort
    folds.ids = (held != 0u) ? g_platform_guard->temporary_buf_alloc(2u * (embed_word)held * EMBED_SIZEOF(*folds.ids),
                                                                     g_game_editor_owner)
                             : EMBED_NULL;
    if (folds.ids == EMBED_NULL)
    {
        return folds;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (game_tree_stated(&rows[at], state) != 0u)
        {
            folds.ids[folds.count] = rows[at].id;
            folds.count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = folds.ids, .bytes = EMBED_SIZEOF(*folds.ids),
                     .scratch = folds.ids + held, .count = (embed_word)held, .order = game_tree_order);
    return folds;
}

unsigned int game_tree_bits(const R2dGameTreeRow *rows, unsigned int count, unsigned int at)
{
    unsigned int bits = 0u;
    for (unsigned int state = 0u; (at < count) && (state < GAME_TREE_STATES); state += 1u)
    {
        bits |= game_tree_stated(&rows[at], state) << state;
    }
    return bits;
}

int game_tree_names_stay(const unsigned long long *named, const unsigned long long *before, unsigned int count)
{
    unsigned long long *const ids =
        (count != 0u)
            ? g_platform_guard->temporary_buf_alloc(2u * (embed_word)count * EMBED_SIZEOF(*ids), g_game_editor_owner)
            : EMBED_NULL;
    if (ids == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ids, .src = before, .bytes = (embed_word)count * EMBED_SIZEOF(*ids));
    // the second half of the cell is the room of the sort
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = EMBED_SIZEOF(*ids), .scratch = ids + count,
                     .count = (embed_word)count, .order = game_tree_order);
    const GameTreeFolds names = {ids, count};
    int stay = 1;
    for (unsigned int at = 0u; stay && (at < count); at += 1u)
    {
        stay = (named[at] == 0ULL) || (named[at] == before[at]) || !game_tree_fold_held(&names, named[at]);
    }
    g_platform_guard->buf_release(ids, g_game_editor_owner);
    return stay;
}

GameTreePick game_tree_pick_of(const R2dGameTreeRow *rows, unsigned int count, unsigned int row)
{
    GameTreePick pick = {.row = row, .kind = R2D_GAME_TREE_ROOM};
    if (row < count)
    {
        pick.kind = rows[row].kind;
        pick.id = rows[row].id;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int alike = (rows[at].kind == pick.kind) ? 1u : 0u;
        pick.count += alike;
        pick.place += (at < row) ? alike : 0u;
    }
    return pick;
}

unsigned int game_tree_pick_found(const R2dGameTreeRow *rows, unsigned int count, const GameTreePick *before)
{
    unsigned int alike_count = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        alike_count += (rows[at].kind == before->kind) ? 1u : 0u;
    }
    const int kept = alike_count == before->count;
    unsigned int left = kept ? before->place : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int alike = kept ? (rows[at].kind == before->kind) : (rows[at].id == before->id);
        if (alike && (left == 0u))
        {
            return at;
        }
        left -= alike ? 1u : 0u;
    }
    return 0u;
}

unsigned int game_tree_row_of(const R2dGameTreeRow *rows, unsigned int count, unsigned int row, unsigned int kind)
{
    const int carries =
        (kind == R2D_GAME_TREE_CARRIED) && ((row + 1u) < count) && (rows[row + 1u].kind == R2D_GAME_TREE_CARRIED);
    return carries ? (row + 1u) : row;
}

unsigned int game_tree_mixed(const R2dGameTreeRow *rows, unsigned int count, unsigned int row, unsigned int state)
{
    const unsigned int depth = rows[row].depth;
    const unsigned int own = game_tree_stated(&rows[row], state);
    unsigned int at = row + 1u;
    while ((at < count) && (rows[at].depth > depth) && (game_tree_stated(&rows[at], state) == own))
    {
        at += 1u;
    }
    return ((at < count) && (rows[at].depth > depth)) ? 1u : 0u;
}

int game_tree_reached(unsigned int depth, int named, int every, unsigned int *top)
{
    *top = (depth <= *top) ? REDDO2D_NONE : *top;
    const int below = every && (*top != REDDO2D_NONE);
    *top = (named && (*top == REDDO2D_NONE)) ? depth : *top;
    return named || below;
}
