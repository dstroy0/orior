// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree.c: the calls of game_tree.h, with the steps that only they take
#include "game_tree.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/compositor/compositor.h"
#include "../../../includes/compositor/compositor_internal.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/system_calls/query_internal.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0xff, .bytes = 2u * (size_t)count * sizeof(*links));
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
