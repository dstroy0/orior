// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_search.c: the levels of a search from the starts down, and their distributions from the last level up
#include "game_search.h"
#include "memoria_operor/memoria_operor.h"

#include "../0_experimental/exact_zeta/zeta_shuffle.h"

// a child that ends here and has no node on the next level
#define GAME_NO_NODE 0xFFFFFFFFu

// where a move leads: a node of the next level, or an outcome. `weight` is its count of ways where chance moves
typedef struct
{
    unsigned int node;
    unsigned int weight;
    GameOutcome outcome;
} GameChild;

// a position that a child leads to, with the child
typedef struct
{
    GameState state;
    unsigned int child;
} GameReached;

// The positions of one level, each one time and in order, and their children. The children of node `at` go from
// firsts[at] to below firsts[at + 1]
typedef struct
{
    GameState *states;
    unsigned int count;
    GameChild *children;
    unsigned int *firsts;
} GameLevel;

typedef struct
{
    const GameSearchCfg *args;
    GameLevel levels[GAME_PLIES_MOST + 1u];
    GameChild *starts;
    unsigned int visited;
} GameSearch;

static int game_reached_order(const void *left, const void *right)
{
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const GameReached *)left)->state.bytes,
                   .other = ((const GameReached *)right)->state.bytes, .bytes = GAME_STATE_BYTES);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

static void *game_cell(const GameSearch *search, unsigned long long count, embed_word size)
{
    // The levels last until the search gives their distributions, past the call that makes each one: the persistent
    // tier
    return platform_cell_cleared(count + 1ULL, size, search->args->place, PLATFORM_TIER_PERSISTENT);
}

// The positions that `count` children reach as a level, with the node of each child. `reached` has room for twice the
// children, as the sort needs. A child that ends its game, or has no ply left, gets its outcome and no node
static int game_level_opened(GameSearch *search, GameReached *reached, GameChild *children, unsigned int count,
                             unsigned int plies_left, GameLevel *level)
{
    const Game *const game = search->args->game;
    unsigned int open = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const GameOutcome verdict = game->verdict(game, &reached[at].state);
        children[at].node = GAME_NO_NODE;
        children[at].outcome = (verdict != GAME_RUNNING) ? verdict : GAME_UNRESOLVED;
        if ((verdict == GAME_RUNNING) && (plies_left != 0u))
        {
            const GameState state = reached[at].state;
            reached[open] = (GameReached){.state = state, .child = at};
            open += 1u;
        }
    }
    search->visited += open;
    if (search->visited > search->args->most)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = reached, .bytes = EMBED_SIZEOF(GameReached),
                     .scratch = &reached[count], .count = (embed_word)open, .order = game_reached_order);
    level->states = (GameState *)game_cell(search, open, EMBED_SIZEOF(GameState));
    if (level->states == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < open; at += 1u)
    {
        if ((at == 0u) || (game_reached_order(&reached[at - 1u], &reached[at]) != 0))
        {
            level->states[level->count] = reached[at].state;
            level->count += 1u;
        }
        children[reached[at].child].node = level->count - 1u;
    }
    return 1;
}

// Every move out of each position of a level, and the level that they lead to. 1, or 0 with no room or too many
// positions
static int game_level_expanded(GameSearch *search, unsigned int depth)
{
    const GameSearchCfg *const args = search->args;
    const Game *const game = args->game;
    GameLevel *const level = &search->levels[depth];
    GameMove moves[GAME_MOVES_MOST];
    level->firsts = (unsigned int *)game_cell(search, level->count, EMBED_SIZEOF(unsigned int));
    if (level->firsts == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int node = 0u; node < level->count; node += 1u)
    {
        level->firsts[node + 1u] = level->firsts[node] + game->moves(game, &level->states[node], moves);
    }
    const unsigned int count = level->firsts[level->count];
    level->children = (GameChild *)game_cell(search, count, EMBED_SIZEOF(GameChild));
    // the positions go back at the end of this call: the temporary tier
    GameReached *const reached = (GameReached *)platform_cell_cleared((2ULL * count) + 1ULL, EMBED_SIZEOF(GameReached),
                                                                      args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (level->children != EMBED_NULL) && (reached != EMBED_NULL);
    for (unsigned int node = 0u; ok && (node < level->count); node += 1u)
    {
        const GameState *const state = &level->states[node];
        const unsigned int first = level->firsts[node];
        const unsigned int move_count = game->moves(game, state, moves);
        const int chance = game->to_move(game, state) == GAME_CHANCE;
        for (unsigned int move = 0u; move < move_count; move += 1u)
        {
            level->children[first + move].weight = chance ? game->weight(game, state, &moves[move]) : 1u;
            reached[first + move].state = game->applied(game, state, &moves[move]);
        }
    }
    ok = ok && game_level_opened(search, reached, level->children, count, args->plies - depth - 1u,
                                 &search->levels[depth + 1u]);
    platform_cell_released(reached, args->place);
    return ok;
}

// what a child leads to: a distribution of the next level, or one outcome for sure
static const GameDistribution *game_child_reached(const GameChild *child, const GameDistribution *next,
                                                  const GameDistribution certain[GAME_OUTCOMES])
{
    return (child->node != GAME_NO_NODE) ? &next[child->node] : &certain[child->outcome];
}

// The distribution of one node from those of its children. A policy with a choice mixes every child of the best score,
// as the order of the moves must not decide between them
static int game_node_blended(const GameSearch *search, const GameLevel *level, unsigned int node,
                             const GameDistribution *next, const GameDistribution certain[GAME_OUTCOMES],
                             GameDistribution *result)
{
    const GameSearchCfg *const args = search->args;
    const GameChild *const children = &level->children[level->firsts[node]];
    const unsigned int count = level->firsts[node + 1u] - level->firsts[node];
    const GameMover mover = args->game->to_move(args->game, &level->states[node]);
    const GamePolicy policy =
        (mover == GAME_CHANCE) ? GAME_UNIFORM
                               : ((mover == GAME_PLAYER_ONE) ? args->conditioning->first : args->conditioning->second);
    const int wanted = (policy == GAME_BEST) ? 1 : -1;
    unsigned int best = 0u;
    if (count == 0u)
    {
        // no move out of an open position: the rules of the game are not whole, and that is no draw
        *result = certain[GAME_UNRESOLVED];
        return 1;
    }
    for (unsigned int at = 1u; (policy != GAME_UNIFORM) && (at < count); at += 1u)
    {
        const int order = game_distribution_order(game_child_reached(&children[at], next, certain),
                                                  game_child_reached(&children[best], next, certain));
        best = (order == wanted) ? at : best;
    }
    const GameDistribution *const target = game_child_reached(&children[best], next, certain);
    unsigned int weights = 0u;
    int ok = 1;
    game_distribution_begun(result);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const GameDistribution *const part = game_child_reached(&children[at], next, certain);
        if ((policy == GAME_UNIFORM) || (game_distribution_order(part, target) == 0))
        {
            ok = game_distribution_added(result, part, children[at].weight);
            weights += children[at].weight;
        }
    }
    return ok && game_distribution_ended(result, weights);
}

// the distributions of every level from the last one up, and then those of the starts
static int game_levels_blended(const GameSearch *search, unsigned int depth)
{
    const GameSearchCfg *const args = search->args;
    GameDistribution certain[GAME_OUTCOMES];
    GameDistribution *next = EMBED_NULL;
    int ok = 1;
    for (unsigned int outcome = 0u; outcome < (unsigned int)GAME_OUTCOMES; outcome += 1u)
    {
        // Explicit cast of a number below the count of the outcomes
        game_distribution_certain((GameOutcome)outcome, &certain[outcome]);
    }
    for (unsigned int up = depth; ok && (up > 0u); up -= 1u)
    {
        const GameLevel *const level = &search->levels[up - 1u];
        // The distributions of a level last until the level above has its own: the persistent tier
        GameDistribution *const here =
            (GameDistribution *)game_cell(search, level->count, EMBED_SIZEOF(GameDistribution));
        ok = here != EMBED_NULL;
        for (unsigned int node = 0u; ok && (node < level->count); node += 1u)
        {
            ok = game_node_blended(search, level, node, next, certain, &here[node]);
        }
        platform_cell_released(next, args->place);
        next = here;
    }
    for (unsigned int at = 0u; ok && (at < args->start_count); at += 1u)
    {
        args->distributions[at] = *game_child_reached(&search->starts[at], next, certain);
    }
    platform_cell_released(next, args->place);
    return ok;
}

int game_searched(const GameSearchCfg *args)
{
    GameSearch search = {.args = args};
    unsigned int depth = 0u;
    if (args->plies > GAME_PLIES_MOST)
    {
        return 0;
    }
    search.starts = (GameChild *)game_cell(&search, args->start_count, EMBED_SIZEOF(GameChild));
    // the positions go back before the search goes on: the temporary tier
    GameReached *const reached = (GameReached *)platform_cell_cleared(
        (2ULL * args->start_count) + 1ULL, EMBED_SIZEOF(GameReached), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (search.starts != EMBED_NULL) && (reached != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < args->start_count); at += 1u)
    {
        reached[at].state = args->starts[at];
    }
    ok = ok && game_level_opened(&search, reached, search.starts, args->start_count, args->plies, &search.levels[0]);
    platform_cell_released(reached, args->place);
    while (ok && (depth < args->plies) && (search.levels[depth].count != 0u))
    {
        ok = game_level_expanded(&search, depth);
        depth += 1u;
    }
    ok = ok && game_levels_blended(&search, depth);
    for (unsigned int at = depth + 1u; at > 0u; at -= 1u)
    {
        platform_cell_released(search.levels[at - 1u].children, args->place);
        platform_cell_released(search.levels[at - 1u].firsts, args->place);
        platform_cell_released(search.levels[at - 1u].states, args->place);
    }
    platform_cell_released(search.starts, args->place);
    *args->visited = search.visited;
    return ok;
}

int game_table_made(const GameTableCfg *args)
{
    GameMove moves[GAME_MOVES_MOST];
    const unsigned int count = args->game->moves(args->game, args->state, moves);
    // The caller keeps the rows past this call: the persistent tier. The other two go back at its end
    GameTableRow *const rows = (GameTableRow *)platform_cell_cleared(count + 1ULL, EMBED_SIZEOF(GameTableRow),
                                                                     args->place, PLATFORM_TIER_PERSISTENT);
    GameState *const reached =
        (GameState *)platform_cell_cleared(count + 1ULL, EMBED_SIZEOF(GameState), args->place, PLATFORM_TIER_TEMPORARY);
    GameDistribution *const distributions = (GameDistribution *)platform_cell_cleared(
        count + 1ULL, EMBED_SIZEOF(GameDistribution), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (rows != EMBED_NULL) && (reached != EMBED_NULL) && (distributions != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        reached[at] = args->game->applied(args->game, args->state, &moves[at]);
    }
    ok = ok && game_searched(&(GameSearchCfg){.game = args->game,
                                              .conditioning = args->conditioning,
                                              .starts = reached,
                                              .start_count = count,
                                              .plies = args->plies - 1u,
                                              .most = args->most,
                                              .place = args->place,
                                              .distributions = distributions,
                                              .visited = args->visited});
    unsigned int best = 0u;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        rows[at] = (GameTableRow){.move = moves[at], .distribution = distributions[at]};
        best = (game_distribution_order(&distributions[at], &distributions[best]) > 0) ? at : best;
    }
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        rows[at].chosen = game_distribution_order(&distributions[at], &distributions[best]) == 0;
    }
    platform_cell_released(distributions, args->place);
    platform_cell_released(reached, args->place);
    *args->rows = rows;
    *args->row_count = ok ? count : 0u;
    return ok;
}

// a move that chance makes, by the count of its ways
static unsigned int game_chance_drawn(const Game *game, const GameState *state, const GameMove *moves,
                                      unsigned int count, ZetaTwister *twister)
{
    unsigned int total = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        total += game->weight(game, state, &moves[at]);
    }
    const unsigned int cut = twister_below(twister, total);
    unsigned int running = 0u;
    unsigned int at = 0u;
    while ((at + 1u) < count)
    {
        running += game->weight(game, state, &moves[at]);
        if (cut < running)
        {
            break;
        }
        at += 1u;
    }
    return at;
}

int game_sampled(const GameSampleCfg *args, GameDistribution *distribution)
{
    const Game *const game = args->game;
    unsigned int counts[GAME_OUTCOMES] = {0u};
    GameMove moves[GAME_MOVES_MOST];
    ZetaTwister twister;
    twister_seed(&twister, args->seed);
    for (unsigned int trial = 0u; trial < args->trials; trial += 1u)
    {
        GameState state = *args->state;
        GameOutcome outcome = GAME_UNRESOLVED;
        // the last ply can end a game too, and the walk asks for the verdict once more after it
        for (unsigned int ply = 0u; ply <= args->plies; ply += 1u)
        {
            const GameOutcome verdict = game->verdict(game, &state);
            const int goes_on = (verdict == GAME_RUNNING) && (ply < args->plies);
            const unsigned int count = goes_on ? game->moves(game, &state, moves) : 0u;
            if (count == 0u)
            {
                outcome = (verdict != GAME_RUNNING) ? verdict : GAME_UNRESOLVED;
                break;
            }
            const unsigned int move = (game->to_move(game, &state) == GAME_CHANCE)
                                          ? game_chance_drawn(game, &state, moves, count, &twister)
                                          : twister_below(&twister, count);
            state = game->applied(game, &state, &moves[move]);
        }
        counts[outcome] += 1u;
    }
    int ok = 1;
    game_distribution_begun(distribution);
    for (unsigned int outcome = 0u; ok && (outcome < (unsigned int)GAME_OUTCOMES); outcome += 1u)
    {
        GameDistribution certain;
        // Explicit cast of a number below the count of the outcomes
        game_distribution_certain((GameOutcome)outcome, &certain);
        ok = game_distribution_added(distribution, &certain, counts[outcome]);
    }
    return ok && game_distribution_ended(distribution, args->trials);
}
