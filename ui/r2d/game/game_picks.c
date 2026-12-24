// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.c: the selection of more than one instance (game_picks.h). A selected instance has the state `chosen` in
// its row of the tree. A read of the game keeps it as it keeps an eye or a hand (game_tree.c). Thus the module takes no
// memory
#include "game_picks.h"
#include "game_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the commands of the selection, in the order of the menu
#define PICKS_ALL 0u
#define PICKS_NONE 1u
#define PICKS_CHILDREN 2u
#define PICKS_INVERTED 3u
#define PICKS_COMMANDS 4u

static const char *const s_picks_commands[PICKS_COMMANDS] = {"select-all", "deselect-all", "select-children",
                                                             "invert-selection"};

// 1 where the row `row` of all rows is an instance
static int picks_instance(unsigned int row)
{
    const R2dGameTreeRow *const read = game_tree_at(row);
    return (read != NULL) && (read->kind == R2D_GAME_TREE_INSTANCE);
}

// the first selected row made the active one, and the room at the top where the selection has none
static void picks_first_activated(void)
{
    unsigned int first = 0u;
    while ((game_tree_at(first) != NULL) && (game_tree_at(first)->chosen == 0u))
    {
        first += 1u;
    }
    game_tree_activated((game_tree_at(first) != NULL) ? first : 0u);
}

// the row `row` of all rows put into the selection, or taken out of it
static void picks_turned(unsigned int row)
{
    R2dGameTreeRow *const turned = game_tree_at(row);
    turned->chosen = (turned->chosen == 0u) ? 1u : 0u;
    if (turned->chosen != 0u)
    {
        game_tree_activated(row);
    }
    else if (game_tree_active() == row)
    {
        picks_first_activated();
    }
}

// the instances on show from the active row to the row `row` of all rows as the new selection
static void picks_through(unsigned int row)
{
    const unsigned int active = game_tree_active();
    const unsigned int first = (active < row) ? active : row;
    const unsigned int last = (active < row) ? row : active;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        game_tree_at(at)->chosen = 0u;
    }
    for (unsigned int shown = 0u; game_tree_shown(shown) != REDDO2D_NONE; shown += 1u)
    {
        const unsigned int at = game_tree_shown(shown);
        game_tree_at(at)->chosen = ((at >= first) && (at <= last) && picks_instance(at)) ? 1u : 0u;
    }
    // the active row can stand under a closed arrow
    game_tree_at(active)->chosen = 1u;
}

// The row `row` of all rows joined to the selection by `how`. 1, or 0 for a row of REDDO2D_NONE
static int picks_joined(unsigned int row, unsigned int how)
{
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    if ((how == R2D_GAME_PICK_KEPT) && (game_tree_at(row)->chosen != 0u))
    {
        return 1;
    }
    const int alone = (how == R2D_GAME_PICK_ALONE) || (how == R2D_GAME_PICK_KEPT);
    if (alone || !picks_instance(row) || !picks_instance(game_tree_active()))
    {
        const R2dGameTreeRow *const read = game_tree_at(row);
        EMBED_CALL(r2d_game_tree.chosen, R2dGameTreeCfg, .kind = read->kind, .index = read->index);
    }
    else if (how == R2D_GAME_PICK_TURNED)
    {
        picks_turned(row);
    }
    else if (how == R2D_GAME_PICK_ADDED)
    {
        game_tree_at(row)->chosen = 1u;
        game_tree_activated(row);
    }
    else
    {
        picks_through(row);
    }
    return 1;
}

int r2d_game_picks_joined(const R2dGamePicksCfg *args)
{
    return picks_joined(game_tree_shown(args->at), args->how);
}

// 1 where the row `read` is in the selection, as `chosen` gives it, with no selected row over it. `top` is the depth of
// the last such row, and a depth past each row for none. The rows below it come next, each of them deeper. Thus a walk
// over the rows needs no memory
static int picks_top(const R2dGameTreeRow *read, int chosen, unsigned int *top)
{
    *top = (read->depth <= *top) ? REDDO2D_NONE : *top;
    const int is = chosen && (*top == REDDO2D_NONE);
    *top = is ? read->depth : *top;
    return is;
}

// the row of the instance `index` among all rows, or REDDO2D_NONE
static unsigned int picks_row(unsigned int index)
{
    unsigned int at = 0u;
    while ((game_tree_at(at) != NULL) && (!picks_instance(at) || (game_tree_at(at)->index != index)))
    {
        at += 1u;
    }
    return (game_tree_at(at) != NULL) ? at : REDDO2D_NONE;
}

int r2d_game_picks_pressed(const R2dGamePicksCfg *args)
{
    const int joined = picks_joined(picks_row(args->index), args->how);
    game_tree_revealed();
    return joined;
}

void r2d_game_picks_marked(const R2dGamePicksCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int below = !picks_top(read, read->chosen != 0u, &top) && (top != REDDO2D_NONE);
        if (picks_instance(at) && (read->index < args->count))
        {
            args->tops_out[read->index] = (read->chosen != 0u) ? 1u : (below ? 2u : 0u);
        }
    }
}

int r2d_game_picks_given(const R2dGamePicksCfg *args)
{
    unsigned int changed = 0u;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        R2dGameTreeRow *const row = game_tree_at(at);
        const int is = picks_instance(at) && (row->index < args->count) && (args->marks[row->index] != 0u);
        changed |= ((row->chosen != 0u) != is) ? 1u : 0u;
        row->chosen = is ? 1u : 0u;
    }
    if ((changed != 0u) && (game_tree_at(game_tree_active())->chosen == 0u))
    {
        picks_first_activated();
    }
    return changed != 0u;
}

unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args)
{
    unsigned int top = REDDO2D_NONE;
    unsigned int count = 0u;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int is = picks_top(read, read->chosen != 0u, &top);
        count += (args->tops ? is : (read->chosen != 0u)) ? 1u : 0u;
    }
    return count;
}

int r2d_game_picks_has(const R2dGamePicksCfg *args)
{
    const R2dGameTreeRow *const read = game_tree_at(picks_row(args->index));
    return (read != NULL) && (read->chosen != 0u);
}

void r2d_game_picks_tops(const R2dGamePicksCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    if (!r2d_game_picks_has(args))
    {
        if ((args->index < args->count) && !args->heads)
        {
            args->tops_out[args->index] = 1u;
        }
        return;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int chosen = (read->chosen != 0u) && !(args->heads && (read->index == args->index));
        if (picks_top(read, chosen, &top) && (read->index < args->count))
        {
            args->tops_out[read->index] = 1u;
        }
    }
}

int r2d_game_picks_activated(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_has(args))
    {
        return 0;
    }
    game_tree_activated(picks_row(args->index));
    game_tree_revealed();
    return 1;
}

// the place of the command `name` among the commands, PICKS_COMMANDS where it is none of them
static unsigned int picks_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < PICKS_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_picks_commands[at], .other = name,
                                                .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int r2d_game_picks_named(const R2dGamePicksCfg *args)
{
    return picks_command(args->name) < PICKS_COMMANDS;
}

int r2d_game_picks_offered(const R2dGamePicksCfg *args)
{
    const unsigned int command = picks_command(args->name);
    if (command == PICKS_NONE)
    {
        return (game_tree_at(0u) != NULL) && (game_tree_active() != 0u);
    }
    if (command == PICKS_CHILDREN)
    {
        return r2d_game_picks_count(&(R2dGamePicksCfg){.tops = 1}) != 0u;
    }
    unsigned int first = 0u;
    while ((game_tree_at(first) != NULL) && !picks_instance(first))
    {
        first += 1u;
    }
    return (command < PICKS_COMMANDS) && (game_tree_at(first) != NULL);
}

int r2d_game_picks_commanded(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_offered(args))
    {
        return 0;
    }
    const unsigned int command = picks_command(args->name);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        R2dGameTreeRow *const row = game_tree_at(at);
        const int before = row->chosen != 0u;
        const int below = !picks_top(row, before, &top) && (top != REDDO2D_NONE);
        const int left = (command == PICKS_CHILDREN) ? (before || below) : ((command == PICKS_INVERTED) && !before);
        row->chosen = (picks_instance(at) && ((command == PICKS_ALL) || left)) ? 1u : 0u;
    }
    const R2dGameTreeRow *const active = game_tree_at(game_tree_active());
    if ((active == NULL) || (active->chosen == 0u))
    {
        picks_first_activated();
    }
    return 1;
}
