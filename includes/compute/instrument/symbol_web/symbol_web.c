// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_web.c: the ranks of a text and the measurements over it. A table with a place for each code point gives each
// symbol its order in the text. One sort by the counts then gives the ranks
#include "symbol_web.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// a value past every code point, the room of the table that a code point indexes
#define SYMBOL_WEB_POINTS 0x110000u

// a symbol by its order in the text, and its count
typedef struct
{
    unsigned int count;
    unsigned int seat;
} SymbolWebCount;

// the larger count first. The sort keeps the order of two equal counts, as the text gives them
static int symbol_web_count_order(const void *left, const void *right)
{
    const unsigned int one = ((const SymbolWebCount *)left)->count;
    const unsigned int other = ((const SymbolWebCount *)right)->count;
    return (one == other) ? 0 : ((one > other) ? -1 : 1);
}

void symbol_ranking_released(SymbolRanking *ranking)
{
    if (ranking == EMBED_NULL)
    {
        return;
    }
    const unsigned int place = ranking->place;
    platform_cell_released(ranking->counts, place);
    platform_cell_released(ranking->ranks, place);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ranking, .bytes = EMBED_SIZEOF(*ranking), .val = 0u);
    ranking->place = place;
}

// The order in the text of each symbol into `ranks`, one from 1 up for each distinct symbol. The count of the distinct
// symbols, or SYMBOL_WEB_POINTS where a symbol is no code point
static unsigned int symbol_web_seated(const SymbolRankingCfg *args, unsigned int *ranks, unsigned int *seats)
{
    unsigned int distinct = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int symbol = args->symbols[at];
        if (symbol >= SYMBOL_WEB_POINTS)
        {
            return SYMBOL_WEB_POINTS;
        }
        if (seats[symbol] == 0u)
        {
            distinct += 1u;
            seats[symbol] = distinct;
        }
        ranks[at] = seats[symbol] - 1u;
    }
    return distinct;
}

// The seats in `ranks` made ranks: counted, sorted by the counts, and each seat given its place in that order
static int symbol_web_ranked(const SymbolRankingCfg *args)
{
    SymbolRanking *const ranking = args->ranking;
    const unsigned int distinct = ranking->distinct;
    SymbolWebCount *const counted = (SymbolWebCount *)platform_cell_cleared(distinct, EMBED_SIZEOF(SymbolWebCount),
                                                                            args->place, PLATFORM_TIER_TEMPORARY);
    SymbolWebCount *const spare = (SymbolWebCount *)platform_cell_cleared(distinct, EMBED_SIZEOF(SymbolWebCount),
                                                                          args->place, PLATFORM_TIER_TEMPORARY);
    const int ok = (counted != EMBED_NULL) && (spare != EMBED_NULL);
    if (ok)
    {
        for (unsigned int seat = 0u; seat < distinct; seat += 1u)
        {
            counted[seat].seat = seat;
        }
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            counted[ranking->ranks[at]].count += 1u;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = counted, .bytes = EMBED_SIZEOF(SymbolWebCount),
                         .scratch = spare, .count = (embed_word)distinct, .order = symbol_web_count_order);
        // the room of the sort now takes the rank of each seat
        for (unsigned int rank = 0u; rank < distinct; rank += 1u)
        {
            ranking->counts[rank] = counted[rank].count;
            spare[counted[rank].seat].seat = rank;
        }
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            ranking->ranks[at] = spare[ranking->ranks[at]].seat;
        }
    }
    platform_cell_released(spare, args->place);
    platform_cell_released(counted, args->place);
    return ok;
}

int symbol_ranking_made(const SymbolRankingCfg *args)
{
    if ((args == EMBED_NULL) || (args->ranking == EMBED_NULL) || (args->symbols == EMBED_NULL))
    {
        return 0;
    }
    SymbolRanking *const ranking = args->ranking;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ranking, .bytes = EMBED_SIZEOF(*ranking), .val = 0u);
    ranking->place = args->place;
    ranking->count = args->count;
    if (args->count == 0u)
    {
        return 1;
    }
    // The ranks and their counts last as long as the result, past this call: the persistent tier
    ranking->ranks = (unsigned int *)platform_cell_taken((unsigned long long)args->count * EMBED_SIZEOF(unsigned int),
                                                         args->place, PLATFORM_TIER_PERSISTENT);
    unsigned int *const seats = (unsigned int *)platform_cell_cleared(SYMBOL_WEB_POINTS, EMBED_SIZEOF(unsigned int),
                                                                      args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (ranking->ranks != EMBED_NULL) && (seats != EMBED_NULL);
    const unsigned int distinct = ok ? symbol_web_seated(args, ranking->ranks, seats) : 0u;
    platform_cell_released(seats, args->place);
    ok = ok && (distinct != SYMBOL_WEB_POINTS);
    if (ok)
    {
        ranking->counts = (unsigned int *)platform_cell_taken(
            (unsigned long long)distinct * EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_PERSISTENT);
        ranking->distinct = distinct;
        ok = (ranking->counts != EMBED_NULL) && symbol_web_ranked(args);
    }
    if (!ok)
    {
        symbol_ranking_released(ranking);
    }
    return ok;
}

int symbol_web(const SymbolRanking *ranking, unsigned int ranks, double *web)
{
    const unsigned long long cells = (unsigned long long)ranks * ranks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = web, .bytes = (embed_word)cells * EMBED_SIZEOF(double), .val = 0u);
    unsigned int pairs = 0u;
    for (unsigned int at = 1u; at < ranking->count; at += 1u)
    {
        const unsigned int first = ranking->ranks[at - 1u];
        const unsigned int second = ranking->ranks[at];
        if ((first < ranks) && (second < ranks))
        {
            web[((unsigned long long)first * ranks) + second] += 1.0;
            pairs += 1u;
        }
    }
    if (pairs == 0u)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < cells; at += 1ULL)
    {
        web[at] /= (double)pairs;
    }
    return 1;
}

int symbol_web_marginal(const SymbolRanking *ranking, unsigned int ranks, double *shares)
{
    const unsigned int reached = (ranking->distinct < ranks) ? ranking->distinct : ranks;
    unsigned int total = 0u;
    for (unsigned int rank = 0u; rank < reached; rank += 1u)
    {
        total += ranking->counts[rank];
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shares, .bytes = (embed_word)ranks * EMBED_SIZEOF(double), .val = 0u);
    for (unsigned int rank = 0u; rank < reached; rank += 1u)
    {
        shares[rank] = (double)ranking->counts[rank] / (double)total;
    }
    return total != 0u;
}

double symbol_web_distance(const double *left, const double *right, unsigned int width)
{
    double sum = 0.0;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        const double apart = left[at] - right[at];
        sum += apart * apart;
    }
    return arith_root(sum);
}

// The mean of every row of `label` but the row `left`, into `mean`. The count of the rows in it
static unsigned int symbol_web_mean(const SymbolWebLeaveCfg *args, unsigned int label, unsigned int left, double *mean)
{
    unsigned int held = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = mean, .bytes = (embed_word)args->width * EMBED_SIZEOF(double), .val = 0u);
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        if ((args->rows[row].label != label) || (row == left))
        {
            continue;
        }
        for (unsigned int at = 0u; at < args->width; at += 1u)
        {
            mean[at] += args->rows[row].values[at];
        }
        held += 1u;
    }
    for (unsigned int at = 0u; (held != 0u) && (at < args->width); at += 1u)
    {
        mean[at] /= (double)held;
    }
    return held;
}

int symbol_web_leave_one_out(const SymbolWebLeaveCfg *args)
{
    double *const mean = (double *)platform_cell_taken((unsigned long long)args->width * EMBED_SIZEOF(double),
                                                       args->place, PLATFORM_TIER_TEMPORARY);
    if (mean == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        double best = 0.0;
        args->found[row] = SYMBOL_WEB_UNPLACED;
        for (unsigned int label = 0u; label < args->label_count; label += 1u)
        {
            if (symbol_web_mean(args, label, row, mean) == 0u)
            {
                continue;
            }
            const double apart = symbol_web_distance(args->rows[row].values, mean, args->width);
            if ((args->found[row] == SYMBOL_WEB_UNPLACED) || (apart < best))
            {
                best = apart;
                args->found[row] = label;
            }
        }
    }
    platform_cell_released(mean, args->place);
    return 1;
}

static unsigned long long symbol_web_order_width(const SymbolWebOrder *order)
{
    unsigned long long width = 1ULL;
    for (unsigned int at = 0u; at < order->order; at += 1u)
    {
        width *= order->ranks;
    }
    return width;
}

unsigned long long symbol_web_deep_width(const SymbolWebOrder *orders, unsigned int count)
{
    unsigned long long width = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        width += symbol_web_order_width(&orders[at]);
    }
    return width;
}

void symbol_web_deep(const SymbolRanking *ranking, const SymbolWebOrder *orders, unsigned int count, double *runs)
{
    double *grid = runs;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long width = symbol_web_order_width(&orders[at]);
        const unsigned int ranks = orders[at].ranks;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = grid, .bytes = (embed_word)width * EMBED_SIZEOF(double), .val = 0u);
        // the place of the run that ends here: a symbol moves each digit up one, and the remainder drops the oldest
        unsigned long long run = 0ULL;
        unsigned int length = 0u;
        unsigned int total = 0u;
        for (unsigned int place = 0u; place < ranking->count; place += 1u)
        {
            const unsigned int rank = ranking->ranks[place];
            run = (rank < ranks) ? (((run * ranks) + rank) % width) : 0ULL;
            length = (rank < ranks) ? (length + 1u) : 0u;
            if (length >= orders[at].order)
            {
                grid[run] += 1.0;
                total += 1u;
            }
        }
        const double share = (total >= SYMBOL_WEB_RUNS_LEAST) ? (double)total : 0.0;
        for (unsigned long long cell = 0ULL; cell < width; cell += 1ULL)
        {
            grid[cell] = (share != 0.0) ? (grid[cell] / share) : 0.0;
        }
        grid = &grid[width];
    }
}

void symbol_web_structural(const SymbolRanking *ranking, unsigned int ranks, double smooth, double *web, double *sums)
{
    const unsigned long long cells = (unsigned long long)ranks * ranks;
    double *const down = sums;
    double *const across = &sums[ranks];
    for (unsigned long long at = 0ULL; at < cells; at += 1ULL)
    {
        web[at] = smooth;
    }
    for (unsigned int at = 1u; at < ranking->count; at += 1u)
    {
        const unsigned int first = ranking->ranks[at - 1u];
        const unsigned int second = ranking->ranks[at];
        if ((first < ranks) && (second < ranks))
        {
            web[((unsigned long long)first * ranks) + second] += 1.0;
        }
    }
    double total = 0.0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sums, .bytes = (embed_word)ranks * 2u * EMBED_SIZEOF(double), .val = 0u);
    for (unsigned long long at = 0ULL; at < cells; at += 1ULL)
    {
        down[at / ranks] += web[at];
        across[at % ranks] += web[at];
        total += web[at];
    }
    for (unsigned long long at = 0ULL; at < cells; at += 1ULL)
    {
        web[at] = arith_log2((web[at] * total) / (down[at / ranks] * across[at % ranks]));
    }
}
