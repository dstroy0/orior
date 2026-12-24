// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_order.c: the lines that a write of a place moves (game_nest_order.h). Each top goes to a group, and a group
// is the children of one parent. A drag has one group, and the places among the siblings have one for each parent.
//
// A group whose children keep their order moves no line. A parent stands before its children in the text, and thus each
// walk goes over the instances one time
#include "game_nest_order.h"
#include "game_picks.h"

#include "memoria_operor/memoria_operor.h"

// The group of the instances with no parent. Each other group has the place of its parent
#define ORDER_ROOM REDDO2D_INSTANCES

// A group. `before` is the child that the tops go before, and REDDO2D_NONE puts them after `last`, the last line of the
// other children or that of the parent. `seen` is 1 after a top of the group in the walk, and `passed` after `before`.
// `changes` is 1 where a line of the group moves
typedef struct
{
    unsigned int before;
    unsigned int last;
    unsigned char seen;
    unsigned char passed;
    unsigned char changes;
} OrderGroup;

static GameNestOrder s_order;
static OrderGroup s_groups[REDDO2D_INSTANCES + 1u];

// the group that each line which moves goes to
static unsigned int s_goes[REDDO2D_INSTANCES];

// the group of the parent `parent`
static unsigned int order_group(unsigned int parent)
{
    return (parent != REDDO2D_NONE) ? parent : ORDER_ROOM;
}

unsigned int game_nest_marked(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    r2d_game_picks.tops(
        &(R2dGamePicksCfg){.index = args->index, .heads = args->heads != 0u, .count = count, .tops_out = s_order.top});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int has = (args->heads != 0u) && (up == args->index);
        const int takes = (s_order.top[at] != 0u) && !has && ((args->nested == 0u) || (up != REDDO2D_NONE));
        s_order.top[at] = takes ? 1u : 0u;
        s_order.below[at] = (takes || ((up != REDDO2D_NONE) && (s_order.below[up] != 0u))) ? 1u : 0u;
        tops += takes ? 1u : 0u;
    }
    return tops;
}

unsigned int game_nest_child(const GameNestCfg *args, unsigned int at)
{
    const Reddo2dGame *const game = args->game;
    unsigned int child = at;
    while ((child < game->count.placements) &&
           ((game->placements[child].parent != args->parent) || (s_order.below[child] != 0u)))
    {
        child += 1u;
    }
    return (child < game->count.placements) ? child : REDDO2D_NONE;
}

// the place of each group, from the children that no top takes with it
static void order_grouped(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_groups[at] = (OrderGroup){.before = REDDO2D_NONE, .last = at};
    }
    s_groups[ORDER_ROOM] = (OrderGroup){.before = REDDO2D_NONE, .last = REDDO2D_NONE};
    if (args->own == GAME_NEST_OWN_NONE)
    {
        s_groups[order_group(args->parent)].before = args->before;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (s_order.below[at] != 0u)
        {
            continue;
        }
        OrderGroup *const group = &s_groups[order_group(game->placements[at].parent)];
        const int first = (args->own == GAME_NEST_OWN_FIRST) && (group->before == REDDO2D_NONE);
        group->before = first ? at : group->before;
        group->last = at;
        // the lines of the room end after the last instance, a child or not
        s_groups[ORDER_ROOM].last = at;
    }
}

// Whether a line of each group moves. A top with a new parent changes its group. A top that stands at another side of
// one of its siblings changes it too
static void order_changed(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        if (s_order.top[at] != 0u)
        {
            const int stays = (args->own != GAME_NEST_OWN_NONE) || (up == args->parent);
            s_goes[at] = order_group(stays ? up : args->parent);
            OrderGroup *const group = &s_groups[s_goes[at]];
            group->changes = (!stays || (group->passed != 0u)) ? 1u : group->changes;
            group->seen = stays ? 1u : group->seen;
        }
        else if (s_order.below[at] == 0u)
        {
            OrderGroup *const group = &s_groups[order_group(up)];
            group->passed = (at == group->before) ? 1u : group->passed;
            group->changes = ((group->passed == 0u) && (group->seen != 0u)) ? 1u : group->changes;
        }
    }
}

// The lines that move, each put into the list of its place. The last line goes first, and thus a list has the order of
// the text. The answer is the count of those lines
static unsigned int order_listed(const Reddo2dGame *game)
{
    const unsigned int count = game->count.placements;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int with = (s_order.top[at] == 0u) && (s_order.below[at] != 0u);
        s_goes[at] = with ? s_goes[up] : s_goes[at];
        s_order.moves[at] = ((s_order.below[at] != 0u) && (s_groups[s_goes[at]].changes != 0u)) ? 1u : 0u;
        s_order.before[at] = REDDO2D_NONE;
        s_order.after[at] = REDDO2D_NONE;
        lines += s_order.moves[at];
    }
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        if (s_order.moves[at] != 0u)
        {
            const OrderGroup *const group = &s_groups[s_goes[at]];
            unsigned int *const list =
                (group->before != REDDO2D_NONE) ? &s_order.before[group->before] : &s_order.after[group->last];
            s_order.next[at] = *list;
            *list = at;
        }
    }
    return lines;
}

// the lines of the list `first` given their places from `place` on. The answer is the place after them
static unsigned int order_list_placed(unsigned int first, unsigned int place)
{
    unsigned int next = place;
    for (unsigned int at = first; at != REDDO2D_NONE; at = s_order.next[at])
    {
        s_order.places[at] = next;
        next += 1u;
    }
    return next;
}

const GameNestOrder *game_nest_ordered(const GameNestCfg *args)
{
    const unsigned int count = args->game->count.placements;
    const int placed = args->own == GAME_NEST_OWN_NONE;
    const int inside = placed && (args->parent != REDDO2D_NONE) && (s_order.below[args->parent] != 0u);
    if (inside || (placed && (args->before != REDDO2D_NONE) && (s_order.below[args->before] != 0u)))
    {
        return NULL;
    }
    order_grouped(args);
    order_changed(args);
    if (order_listed(args->game) == 0u)
    {
        return NULL;
    }
    unsigned int place = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        place = order_list_placed(s_order.before[at], place);
        if (s_order.moves[at] == 0u)
        {
            s_order.places[at] = place;
            place += 1u;
        }
        place = order_list_placed(s_order.after[at], place);
    }
    return &s_order;
}
