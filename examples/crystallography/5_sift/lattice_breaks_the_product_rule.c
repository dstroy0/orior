// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-5-001
//
// A cascade of anchors on a lattice, where the bound from the counts is furthest out.
//
//   Usage:  examples/crystallography/build_crystallography.sh lattice_breaks_the_product_rule [entries]
//
// An anchor is a condition that comes out of the pattern. Each place that has the pattern meets every anchor, and the
// choice of the anchors thus changes no answer. It changes how many other places pass. The usual estimate of those is
// the product of the rates of the anchors. Three anchors on elements at half of the sites would let an eighth through.
//
// That estimate takes the anchors as independent, and a lattice is where they are least so. This measures how far out
// it is on published cells.
//
// A crystal needs no tolerance here. Its points are whole numbers, and a step from one of them is on a taken place or
// it is not. A needle is a few points of the arrangement near a seed, and the pattern is thus one that the crystal has.
#include "memoria_operor/memoria_operor.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../cod_cache.h"

#define RULE_ENTRIES 12u
#define RULE_ANCHORS 3u
#define RULE_TRIALS 40u
#define RULE_SEED 0xC0FFEEu
// the fewest places of a cell for one anchor, and the part of the extent that a needle stays in
#define RULE_PLACES_OF_ANCHOR 4u
#define RULE_REACH 3LL
// the largest population that random.sample of CPython draws from a list of it, for a sample this small
#define RULE_POOLED 21u

// The different places of a tiled cell in the order that they came, and in the order of a search. `near` has the
// numbers of the places near a seed
typedef struct
{
    ExactPoint *places;
    ExactPoint *sorted;
    unsigned int *near;
    unsigned int count;
    unsigned int counts[CRYSTAL_ELEMENTS];
    long long low[COD_AXES];
    long long high[COD_AXES];
} RulePlaces;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

static int rule_point_order(const void *left, const void *right)
{
    const ExactPoint *const one = (const ExactPoint *)left;
    const ExactPoint *const other = (const ExactPoint *)right;
    for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
    {
        if (one->along[axis] != other->along[axis])
        {
            return (one->along[axis] < other->along[axis]) ? -1 : 1;
        }
    }
    return 0;
}

static int rule_number_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the place `offset` from `from` has the element of the offset
static int rule_holds(const RulePlaces *rule, const ExactPoint *from, const ExactPoint *offset)
{
    const ExactPoint wanted = {.along = {from->along[0] + offset->along[0], from->along[1] + offset->along[1],
                                         from->along[2] + offset->along[2]}};
    unsigned int low = 0u;
    unsigned int high = rule->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = rule_point_order(&rule->sorted[middle], &wanted);
        if (order == 0)
        {
            return rule->sorted[middle].value == offset->value;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return 0;
}

// The places of a tiled cell, the last point at each place in it. 1, or 0 where the pool has no room
static int rule_places(const CrystalPoints *tiled, RulePlaces *rule)
{
    // both cells go back at the end of this call: the temporary tier
    unsigned int *const order = (unsigned int *)platform_cell_taken(
        (unsigned long long)tiled->count * EMBED_SIZEOF(unsigned int), COD_PLACE, PLATFORM_TIER_TEMPORARY);
    CrystalPlace *const places = (CrystalPlace *)platform_cell_taken(
        (unsigned long long)tiled->count * EMBED_SIZEOF(CrystalPlace), COD_PLACE, PLATFORM_TIER_TEMPORARY);
    rule->count = ((order != EMBED_NULL) && (places != EMBED_NULL))
                      ? crystal_places(tiled->points, tiled->count, COD_PLACE, order, places)
                      : 0u;
    for (unsigned int element = 0u; element < CRYSTAL_ELEMENTS; element += 1u)
    {
        rule->counts[element] = 0u;
    }
    for (unsigned int at = 0u; at < rule->count; at += 1u)
    {
        const ExactPoint *const point = &tiled->points[order[places[at].first + places[at].count - 1u]];
        rule->places[at] = *point;
        rule->sorted[at] = *point;
        rule->counts[point->value] += 1u;
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            const long long along = point->along[axis];
            rule->low[axis] = ((at == 0u) || (along < rule->low[axis])) ? along : rule->low[axis];
            rule->high[axis] = ((at == 0u) || (along > rule->high[axis])) ? along : rule->high[axis];
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rule->sorted, .bytes = EMBED_SIZEOF(ExactPoint),
                     .scratch = &rule->sorted[tiled->count], .count = rule->count, .order = rule_point_order);
    platform_cell_released(places, COD_PLACE);
    platform_cell_released(order, COD_PLACE);
    return rule->count != 0u;
}

// the numbers of the places inside `reach` of the seed on every axis, with the seed itself not in them
static unsigned int rule_near(const RulePlaces *rule, const ExactPoint *seed, long long reach)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < rule->count; at += 1u)
    {
        long long widest = 0LL;
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            const long long apart = rule->places[at].along[axis] - seed->along[axis];
            const long long size = (apart < 0LL) ? -apart : apart;
            widest = (size > widest) ? size : widest;
        }
        if ((widest > 0LL) && (widest <= reach))
        {
            rule->near[count] = at;
            count += 1u;
        }
    }
    return count;
}

// RULE_ANCHORS of the near places, as random.sample of CPython draws them. It moves the last item of a short list into
// the place of a drawn one, and it draws again for a longer list
static void rule_sampled(const RulePlaces *rule, unsigned int near, ZetaTwister *twister, unsigned int *picked)
{
    for (unsigned int at = 0u; at < RULE_ANCHORS; at += 1u)
    {
        if (near <= RULE_POOLED)
        {
            const unsigned int drawn = twister_below(twister, near - at);
            picked[at] = rule->near[drawn];
            rule->near[drawn] = rule->near[near - at - 1u];
        }
        else
        {
            int again = 1;
            while (again)
            {
                picked[at] = rule->near[twister_below(twister, near)];
                again = 0;
                for (unsigned int before = 0u; before < at; before += 1u)
                {
                    again = again || (picked[before] == picked[at]);
                }
            }
        }
    }
}

// 1 where every step from a place stays inside the tiled extent. A needle over the edge of the tiles cannot pass
// whatever the arrangement is
static int rule_askable(const RulePlaces *rule, const ExactPoint *from, const ExactPoint offsets[RULE_ANCHORS])
{
    int inside = 1;
    for (unsigned int anchor = 0u; anchor < RULE_ANCHORS; anchor += 1u)
    {
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            const long long moved = from->along[axis] + offsets[anchor].along[axis];
            inside = inside && (moved >= rule->low[axis]) && (moved <= rule->high[axis]);
        }
    }
    return inside;
}

// The places that pass, over the count that the product rule gives, for one needle. 1, or 0 where the draw gives none
static int rule_needle(const RulePlaces *rule, long long reach, ZetaTwister *twister, double *ratio)
{
    const ExactPoint seed = rule->places[twister_below(twister, rule->count)];
    const unsigned int near = rule_near(rule, &seed, reach);
    unsigned int picked[RULE_ANCHORS];
    ExactPoint offsets[RULE_ANCHORS];
    unsigned int askable = 0u;
    unsigned int survivors = 0u;
    if (near < RULE_ANCHORS)
    {
        return 0;
    }
    rule_sampled(rule, near, twister, picked);
    for (unsigned int anchor = 0u; anchor < RULE_ANCHORS; anchor += 1u)
    {
        offsets[anchor] = rule->places[picked[anchor]];
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            offsets[anchor].along[axis] -= seed.along[axis];
        }
    }
    for (unsigned int at = 0u; at < rule->count; at += 1u)
    {
        if (rule_askable(rule, &rule->places[at], offsets))
        {
            int holds = 1;
            for (unsigned int anchor = 0u; (anchor < RULE_ANCHORS) && holds; anchor += 1u)
            {
                holds = rule_holds(rule, &rule->places[at], &offsets[anchor]);
            }
            askable += 1u;
            survivors += holds ? 1u : 0u;
        }
    }
    if (askable < 2u)
    {
        return 0;
    }
    double predicted = (double)askable;
    for (unsigned int anchor = 0u; anchor < RULE_ANCHORS; anchor += 1u)
    {
        predicted *= (double)rule->counts[offsets[anchor].value] / (double)rule->count;
    }
    // the seed always passes, and only the places past it are evidence
    *ratio = (double)((survivors > 1u) ? (survivors - 1u) : 0u) / predicted;
    return predicted > 0.0;
}

// The ratios of the needles of one entry. The answer is their count, or -1 where the pool has no room
static int rule_cascade(const CrystalPoints *tiled, ZetaTwister *twister, double ratios[RULE_TRIALS])
{
    RulePlaces rule = {0};
    int found = -1;
    // each cell goes back at the end of this call: the temporary tier
    rule.places = (ExactPoint *)platform_cell_taken(3ULL * tiled->count * EMBED_SIZEOF(ExactPoint), COD_PLACE,
                                                    PLATFORM_TIER_TEMPORARY);
    rule.near = (unsigned int *)platform_cell_taken((unsigned long long)tiled->count * EMBED_SIZEOF(unsigned int),
                                                    COD_PLACE, PLATFORM_TIER_TEMPORARY);
    rule.sorted = (rule.places != EMBED_NULL) ? &rule.places[tiled->count] : EMBED_NULL;
    if ((rule.places != EMBED_NULL) && (rule.near != EMBED_NULL) && rule_places(tiled, &rule))
    {
        long long widest = 0LL;
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            const long long extent = rule.high[axis] - rule.low[axis];
            widest = (extent > widest) ? extent : widest;
        }
        found = 0;
        for (unsigned int trial = 0u; (trial < RULE_TRIALS) && (rule.count >= (RULE_ANCHORS * RULE_PLACES_OF_ANCHOR));
             trial += 1u)
        {
            found += rule_needle(&rule, widest / RULE_REACH, twister, &ratios[found]);
        }
    }
    platform_cell_released(rule.near, COD_PLACE);
    platform_cell_released(rule.places, COD_PLACE);
    return found;
}

// the median of the ratios, which the call puts in their order
static double rule_median(double *ratios, unsigned int count, double *spare)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ratios, .bytes = EMBED_SIZEOF(double), .scratch = spare,
                     .count = count, .order = rule_number_order);
    return ((count % 2u) != 0u) ? ratios[count / 2u] : ((ratios[(count / 2u) - 1u] + ratios[count / 2u]) / 2.0);
}

static void rule_ratio_put(VerbaLinea *line, double ratio)
{
    char cell[COD_NAME];
    VerbaLinea words = mmgr_line_over(cell, COD_NAME);
    mmgr_line_fixed(&words, ratio, 2u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, 12u);
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned int limit = cod_limit(argc, argv, RULE_ENTRIES);
    CodCache cache;
    ZetaTwister twister;
    unsigned int read = 0u;
    unsigned int needles = 0u;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    // the ratios of every entry with the room of a sort after them, to the end of the program: the persistent tier
    const unsigned long long room = (unsigned long long)cache.count * RULE_TRIALS;
    double *const every =
        (double *)platform_cell_taken(2ULL * room * EMBED_SIZEOF(double), COD_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = every != EMBED_NULL;
    twister_seed(&twister, RULE_SEED);
    mmgr_line_put(line, "\n  Predicted before measuring: survivors run far above the product of the anchor\n"
                        "  rates, because a lattice positions its anchors as far from independently as\n"
                        "  anything does. A ratio near one would mean the estimate holds here.\n\n"
                        "  entry        points   elements  median      worst       needles\n");
    for (unsigned int at = 0u; (at < cache.count) && (read < limit) && ok; at += 1u)
    {
        CrystalDeposit deposit;
        CrystalPoints tiled = {0};
        const char *const name = cache.names[at].name;
        if ((cod_deposit(line, name, &deposit) == CRYSTAL_READ) &&
            (cod_points(line, name, &deposit, &tiled) == CRYSTAL_READ))
        {
            double *const ratios = &every[needles];
            const int found = rule_cascade(&tiled, &twister, ratios);
            ok = found >= 0;
            if (found > 0)
            {
                // Explicit cast of a count above 0
                const unsigned int count = (unsigned int)found;
                read += 1u;
                needles += count;
                mmgr_line_put(line, "  ");
                mmgr_line_put_columns(line, name, 13u);
                cod_number_put(line, tiled.count, 9u);
                cod_number_put(line, deposit.element_count, 10u);
                rule_ratio_put(line, rule_median(ratios, count, &every[room]));
                rule_ratio_put(line, ratios[count - 1u]);
                mmgr_line_decimal(line, count, 1u);
                mmgr_line_ch(line, '\n');
            }
        }
        platform_cell_released(tiled.points, COD_PLACE);
        crystal_deposit_released(&deposit);
    }
    if (ok && (needles != 0u))
    {
        mmgr_line_put(line, "\n  ");
        mmgr_line_decimal(line, read, 1u);
        mmgr_line_put(line, " structures, ");
        mmgr_line_decimal(line, needles, 1u);
        mmgr_line_put(line, " needles\n  median survivors over predicted: ");
        mmgr_line_fixed(line, rule_median(every, needles, &every[room]), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n  the product rule is out by that factor on a published lattice, and it is a\n"
                            "  necessary condition either way: everything holding the pattern still survives\n\n");
    }
    else
    {
        mmgr_line_put(line, ok ? "\n  no usable needles\n\n" : "  the pool has no room for the places of a deposit\n");
    }
    platform_cell_released(every, COD_PLACE);
    cod_released(&cache);
    return (ok && (needles != 0u)) ? 0 : 1;
}
