// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_gram_walk.c
 * @brief The search of the Gram index, as zeta_gram_walk.h states it.
 */
#include "zeta_gram_walk.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_theta.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

const char *const ZETA_GRAM_PUBLISHED[16] = {"17.8455995405", "23.1702827012", "27.6701822178", "31.7179799547",
                                             "35.4671842971", "38.9992099640", "42.3635503920", "45.5930289815",
                                             "48.7107766217", "51.7338428133", "54.6752374468", "57.5451651795",
                                             "60.3518119691", "63.1018679824", "65.8008876380", "68.4535449175"};

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *walk_memory(void *block)
{
    if (block == NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/* ---------------------------------------------------------------- the search of the Gram index */

/** @brief The index that no point holds, for a point that the order does not hold. */
#define GRAM_NONE (~(size_t)0u)

/** @brief A point that a round asks for, and its place among the points of the round. */
typedef struct
{
    const DecimalPair *t; /**< The point [BORROWS]. */
    size_t at;            /**< Its place in the round. */
} GramAsked;

/** @brief A point new to the search: its index, and the place in the old order that it goes before. */
typedef struct
{
    size_t place; /**< The place in the old order. */
    size_t index; /**< The index of the point. */
} GramFresh;

/** @brief The order of two points that a round asks for, for memor.sort. */
static int gram_asked_order(const void *left, const void *right)
{
    return pair_order(((const GramAsked *)left)->t, ((const GramAsked *)right)->t);
}

void gram_search_begun(GramSearch *search, GramPhase phase, const DecimalPair *start, const DecimalPair *step)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = search, .bytes = sizeof(*search), .val = 0);
    search->phase = phase;
    search->start = *start;
    search->step = *step;
    // The points and their order grow across the rounds and last until gram_search_ended: the movable tier
    platform_array_begun(&search->points, sizeof(GramPoint), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&search->order, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
}

void gram_search_ended(GramSearch *search)
{
    platform_array_ended(&search->points);
    platform_array_ended(&search->order);
}

void gram_point_read(const GramSearch *search, size_t index, GramPoint *point)
{
    if (platform_array_read(&search->points, index, point) == 0)
    {
        zeta_stop("a point of the search did not read");
    }
}

/**
 * @brief Writes the point at an index of the search.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     index  The index.
 * @param[in]     point  The point [BORROWS].
 */
static void gram_point_written(GramSearch *search, size_t index, const GramPoint *point)
{
    if (platform_array_written(&search->points, index, point) == 0)
    {
        zeta_stop("a point of the search did not write");
    }
}

/**
 * @brief The index of the point at a place of the order.
 *
 * @param[in] order The order [BORROWS].
 * @param[in] place The place.
 * @return          The index.
 */
static size_t gram_order_at(const PlatformArray *order, size_t place)
{
    size_t index = 0u;
    if (platform_array_read(order, place, &index) == 0)
    {
        zeta_stop("the order of the search did not read");
    }
    return index;
}

/**
 * @brief The first place of the order whose point is not below a point, by halves of the order.
 *
 * @param[in]  search The search [BORROWS].
 * @param[in]  t      The point [BORROWS].
 * @param[out] found  The index of the point equal to t, or GRAM_NONE where the order holds none [BORROWS].
 * @return            The place.
 */
static size_t gram_order_place(const GramSearch *search, const DecimalPair *t, size_t *found)
{
    // The order holds the points of the search, which fit the memory of the machine.
    const size_t count = (size_t)search->order.count;
    size_t low = 0u;
    size_t high = count;
    GramPoint point;
    while (low < high)
    {
        const size_t middle = low + ((high - low) / 2u);
        gram_point_read(search, gram_order_at(&search->order, middle), &point);
        if (pair_order(&point.t, t) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *found = GRAM_NONE;
    if (low < count)
    {
        const size_t index = gram_order_at(&search->order, low);
        gram_point_read(search, index, &point);
        *found = (pair_order(&point.t, t) == 0) ? index : GRAM_NONE;
    }
    return low;
}

/**
 * @brief Merges the new points of a round into the order, in one new cell at the count of the two.
 *
 * @param[in,out] search      The search [BORROWS].
 * @param[in]     fresh       The new points, in their order [BORROWS].
 * @param[in]     fresh_count How many.
 */
static void gram_order_merged(GramSearch *search, const GramFresh *fresh, size_t fresh_count)
{
    if (fresh_count == 0u)
    {
        return;
    }
    // The order holds the points of the search, which fit the memory of the machine.
    const size_t old_count = (size_t)search->order.count;
    PlatformArray merged;
    platform_array_begun(&merged, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    if (platform_array_counted(&merged, (unsigned long long)(old_count + fresh_count)) == 0)
    {
        zeta_stop("out of memory");
    }
    size_t from = 0u;
    size_t to = 0u;
    for (size_t at = 0u; at <= fresh_count; at += 1u)
    {
        const size_t until = (at < fresh_count) ? fresh[at].place : old_count;
        while (from < until)
        {
            const size_t index = gram_order_at(&search->order, from);
            if (platform_array_written(&merged, to, &index) == 0)
            {
                zeta_stop("the order of the search did not write");
            }
            from += 1u;
            to += 1u;
        }
        if ((at < fresh_count) && (platform_array_written(&merged, to, &fresh[at].index) == 0))
        {
            zeta_stop("the order of the search did not write");
        }
        to += 1u;
    }
    platform_array_ended(&search->order);
    search->order = merged;
}

void gram_interned(GramSearch *search, const DecimalPair *asked, size_t count, size_t *indices)
{
    if (count == 0u)
    {
        return;
    }
    // The points of the round, their sort and the new points last for this call alone: the temporary tier
    GramAsked *const entries = (GramAsked *)walk_memory(
        platform_cell_taken(count * sizeof(GramAsked), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (size_t at = 0u; at < count; at += 1u)
    {
        entries[at].t = &asked[at];
        entries[at].at = at;
    }
    void *const sort_room = walk_memory(
        platform_cell_taken(count * sizeof(GramAsked), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = entries, .bytes = sizeof(GramAsked), .scratch = sort_room,
                     .count = count, .order = gram_asked_order);
    platform_cell_released(sort_room, platform_place_g_program_owner);
    GramFresh *const fresh = (GramFresh *)walk_memory(
        platform_cell_taken(count * sizeof(GramFresh), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t fresh_count = 0u;
    size_t run = 0u;
    while (run < count)
    {
        size_t end = run + 1u;
        while ((end < count) && (pair_order(entries[end].t, entries[run].t) == 0))
        {
            end += 1u;
        }
        size_t index = GRAM_NONE;
        const size_t place = gram_order_place(search, entries[run].t, &index);
        if (index == GRAM_NONE)
        {
            GramPoint point;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &point, .bytes = sizeof(point), .val = 0);
            point.t = *entries[run].t;
            if (platform_array_appended(&search->points, &point) == 0)
            {
                zeta_stop("out of memory");
            }
            // The points fit the memory of the machine.
            index = (size_t)search->points.count - 1u;
            fresh[fresh_count].place = place;
            fresh[fresh_count].index = index;
            fresh_count += 1u;
        }
        for (size_t at = run; at < end; at += 1u)
        {
            indices[entries[at].at] = index;
        }
        run = end;
    }
    gram_order_merged(search, fresh, fresh_count);
    platform_cell_released(fresh, platform_place_g_program_owner);
    platform_cell_released(entries, platform_place_g_program_owner);
}

/** @brief A point still open in a sweep. */
typedef struct
{
    size_t index;     /**< The point. */
    embed_i32 places; /**< The places to ask at. */
    embed_i64 n_sum;  /**< The cut N to ask at. */
} GramOpen;

/**
 * @brief Decides the Gram index of each point, pass by pass, each pass reading the verdicts of the last.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     points The points, as indices, repeats allowed [BORROWS].
 * @param[in]     count  How many.
 */
void gram_sweep(GramSearch *search, const size_t *points, size_t count)
{
    // The points of the search fit the memory of the machine.
    unsigned char *const seen = (unsigned char *)walk_memory(platform_cell_cleared(
        (size_t)search->points.count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramOpen *const open = (GramOpen *)walk_memory(
        platform_cell_taken((count + 1u) * sizeof(GramOpen), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t open_count = 0u;
    GramPoint point;
    for (size_t at = 0u; at < count; at += 1u)
    {
        if (seen[points[at]])
        {
            continue;
        }
        seen[points[at]] = 1u;
        gram_point_read(search, points[at], &point);
        if (!point.has_index)
        {
            open[open_count].index = points[at];
            open[open_count].places = 1;
            open[open_count].n_sum = 1;
            open_count += 1u;
        }
    }
    platform_cell_released(seen, platform_place_g_program_owner);
    while (open_count > 0u)
    {
        size_t next_count = 0u;
        for (size_t at = 0u; at < open_count; at += 1u)
        {
            const GramOpen asked = open[at];
            search->asked += 1u;
            OriorExactInteger one;
            OriorExactInteger two;
            gram_point_read(search, asked.index, &point);
            search->phase(&point.t, asked.places, asked.n_sum, &one, &two);
            const embed_i64 agree = orior_exact_equal(&one, &two);
            OriorExactInteger big_pi;
            zeta_pi(asked.places + ZETA_GUARD, &big_pi);
            OriorExactInteger scaled = one;
            zeta_require(orior_exact_scale_by_ten(&scaled, ZETA_GUARD), "scale");
            OriorExactInteger ratio;
            z_floor_div(&scaled, &big_pi, &ratio);
            const embed_i64 i = z_small(&ratio);
            OriorExactInteger bound;
            theta_pi_times(i, &big_pi, &bound);
            const embed_i64 low = z_cmp(&one, &bound);
            theta_pi_times(i + 1, &big_pi, &bound);
            const embed_i64 high = z_cmp(&bound, &one);
            const embed_i64 decided = agree * ((1 + low) / 2) * ((1 + high) / 2);
            if (decided)
            {
                point.has_index = 1;
                point.index = i;
                gram_point_written(search, asked.index, &point);
                search->deepest = (asked.places > search->deepest) ? asked.places : search->deepest;
                search->widest = (asked.n_sum > search->widest) ? asked.n_sum : search->widest;
                continue;
            }
            open[next_count].index = asked.index;
            open[next_count].places = asked.places * (embed_i32)(1 + agree);
            open[next_count].n_sum = asked.n_sum * (2 - agree);
            next_count += 1u;
        }
        open_count = next_count;
    }
    platform_cell_released(open, platform_place_g_program_owner);
}

/**
 * @brief Up from the start. Each pass reads the indices at the ends of the open cells, and gates the next cells.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     height The height [BORROWS].
 * @param[out]    found  The brackets, in ascending order of index [BORROWS]. Allocated.
 * @return               How many brackets.
 */
/** @brief The order of two brackets by their index, for memor.sort. */
static int gram_bracket_order(const void *left, const void *right)
{
    const embed_i64 first = ((const GramBracket *)left)->index;
    const embed_i64 second = ((const GramBracket *)right)->index;
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

size_t gram_walk(GramSearch *search, const DecimalPair *height, GramBracket **found)
{
    // The brackets grow across the passes of the walk, and their count comes only at its end: the movable tier
    PlatformArray brackets;
    platform_array_begun(&brackets, sizeof(GramBracket), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    GramPoint first;
    GramPoint second;
    DecimalPair *cells = NULL;
    size_t cell_count = 0u;
    DecimalPair low;
    DecimalPair step;
    low = search->start;
    step = search->step;
    while (pair_below(&low, height) || (cell_count > 0u))
    {
        const int top = pair_below(&low, height);
        DecimalPair reach;
        pair_plus(&low, &step, &reach);
        const DecimalPair high = pair_below(&reach, height) ? reach : *height;
        const size_t asked_count = cell_count + (top ? 1u : 0u);
        DecimalPair *const asked = (DecimalPair *)walk_memory(
            platform_cell_taken((2u * asked_count + 2u) * sizeof(DecimalPair), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = asked, .src = cells, .bytes = 2u * cell_count * sizeof(DecimalPair));
        if (top)
        {
            asked[2u * cell_count] = low;
            asked[(2u * cell_count) + 1u] = high;
        }
        platform_cell_released(cells, platform_place_g_program_owner);
        cells = NULL;
        size_t *const indices = (size_t *)walk_memory(
            platform_cell_taken((2u * asked_count + 1u) * sizeof(size_t), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        gram_interned(search, asked, 2u * asked_count, indices);
        gram_sweep(search, indices, 2u * asked_count);
        size_t next_cells = 0u;
        cells = (DecimalPair *)walk_memory(
            platform_cell_taken((4u * asked_count + 2u) * sizeof(DecimalPair), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        embed_i64 last = 0;
        for (size_t cell = 0u; cell < asked_count; cell += 1u)
        {
            gram_point_read(search, indices[2u * cell], &first);
            gram_point_read(search, indices[(2u * cell) + 1u], &second);
            const embed_i64 start = first.index;
            const embed_i64 end = second.index;
            const embed_i64 points_inside = end - start;
            last = points_inside;
            if (points_inside == 1)
            {
                GramBracket bracket;
                bracket.low = asked[2u * cell];
                bracket.high = asked[(2u * cell) + 1u];
                bracket.index = end;
                if (platform_array_appended(&brackets, &bracket) == 0)
                {
                    zeta_stop("out of memory");
                }
            }
            else if (points_inside > 1)
            {
                DecimalPair centre;
                pair_middle(&asked[2u * cell], &asked[(2u * cell) + 1u], &centre);
                cells[4u * next_cells / 2u] = asked[2u * cell];
                cells[(4u * next_cells / 2u) + 1u] = centre;
                cells[(4u * next_cells / 2u) + 2u] = centre;
                cells[(4u * next_cells / 2u) + 3u] = asked[(2u * cell) + 1u];
                next_cells += 2u;
            }
        }
        cell_count = next_cells;
        platform_cell_released(indices, platform_place_g_program_owner);
        platform_cell_released(asked, platform_place_g_program_owner);
        last *= top;
        DecimalPair next_step;
        if (last == 0)
        {
            pair_twice(&step, &next_step);
        }
        else if (last > 1)
        {
            pair_half(&step, &next_step);
        }
        else
        {
            next_step = step;
        }
        step = next_step;
        if (top)
        {
            low = high;
        }
    }
    platform_cell_released(cells, platform_place_g_program_owner);
    // The brackets fit the memory of the machine. They last past this call until the caller gives them back. No call
    // below the caller holds that life: the persistent tier
    const size_t found_count = (size_t)brackets.count;
    *found = (GramBracket *)walk_memory(platform_cell_taken((found_count + 1u) * sizeof(GramBracket),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (size_t at = 0u; at < found_count; at += 1u)
    {
        if (platform_array_read(&brackets, at, &(*found)[at]) == 0)
        {
            zeta_stop("a bracket of the walk did not read");
        }
    }
    platform_array_ended(&brackets);
    if (found_count > 1u)
    {
        // The sort keeps two brackets of one index in the order that the walk found them
        void *const sort_room = walk_memory(platform_cell_taken(found_count * sizeof(GramBracket),
                                                                platform_place_g_program_owner,
                                                                PLATFORM_TIER_TEMPORARY));
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = *found, .bytes = sizeof(GramBracket), .scratch = sort_room,
                         .count = found_count, .order = gram_bracket_order);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    return found_count;
}

/**
 * @brief Cuts each bracket in half by the Gram index at its midpoint.
 *
 * @param[in,out] search   The search [BORROWS].
 * @param[in,out] brackets The brackets [BORROWS].
 * @param[in]     count    How many.
 */
void gram_cut(GramSearch *search, GramBracket *brackets, size_t count)
{
    // The middles and their indices last for this call alone: the temporary tier
    size_t *const mids = (size_t *)walk_memory(
        platform_cell_cleared(count + 1u, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    DecimalPair *const centres = (DecimalPair *)walk_memory(platform_cell_taken(
        (count + 1u) * sizeof(DecimalPair), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (size_t at = 0u; at < count; at += 1u)
    {
        pair_middle(&brackets[at].low, &brackets[at].high, &centres[at]);
    }
    gram_interned(search, centres, count, mids);
    gram_sweep(search, mids, count);
    GramPoint middle;
    for (size_t at = 0u; at < count; at += 1u)
    {
        gram_point_read(search, mids[at], &middle);
        if (middle.index >= brackets[at].index)
        {
            brackets[at].high = middle.t;
        }
        else
        {
            brackets[at].low = middle.t;
        }
    }
    platform_cell_released(centres, platform_place_g_program_owner);
    platform_cell_released(mids, platform_place_g_program_owner);
}
