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

/**
 * @brief The hash of a text, by FNV-1a.
 *
 * @param[in] text The text [BORROWS].
 * @return         The hash.
 */
static embed_u64 walk_text_hash(const char *text)
{
    embed_u64 hash = 1469598103934665603u;
    for (const char *at = text; *at != '\0'; at += 1)
    {
        hash = (hash ^ (embed_u64)(unsigned char)*at) * 1099511628211u;
    }
    return hash;
}

/* ---------------------------------------------------------------- the search of the Gram index */

/**
 * @brief The index of a point in the search, with a new record where the point is new.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     t      The point [BORROWS].
 * @return               The index.
 */
size_t gram_intern(GramSearch *search, const DecimalPair *t)
{
    if ((search->count * 2u) >= search->bucket_count)
    {
        const size_t grown = (search->bucket_count == 0u) ? 1024u : (search->bucket_count * 2u);
        // The buckets last in the search for the whole run: the persistent tier
        size_t *const buckets = (size_t *)walk_memory(
            platform_cell_cleared(grown, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
        for (size_t at = 0u; at < search->count; at += 1u)
        {
            size_t place = (size_t)(walk_text_hash(search->points[at].key) & (grown - 1u));
            while (buckets[place] != 0u)
            {
                place = (place + 1u) & (grown - 1u);
            }
            buckets[place] = at + 1u;
        }
        platform_cell_released(search->buckets, platform_place_g_program_owner);
        search->buckets = buckets;
        search->bucket_count = grown;
    }
    static char digits[8192];
    z_text(&t->numerator, digits, sizeof(digits));
    char key[8256];
    {
        VerbaLinea buffer_line = mmgr_line_over(key, sizeof(key));
        mmgr_line_put(&buffer_line, digits);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_decimal_signed(&buffer_line, (int)t->places);
        (void)mmgr_line_finish(&buffer_line);
    }
    size_t place = (size_t)(walk_text_hash(key) & (search->bucket_count - 1u));
    while (search->buckets[place] != 0u)
    {
        const size_t index = search->buckets[place] - 1u;
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = search->points[index].key, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = key, .ci = EMBED_FALSE))
        {
            return index;
        }
        place = (place + 1u) & (search->bucket_count - 1u);
    }
    if (search->count >= search->capacity)
    {
        search->capacity = (search->capacity == 0u) ? 256u : (search->capacity * 2u);
        // The points last in the search for the whole run: the persistent tier
        search->points = (GramPoint *)walk_memory(platform_cell_grown(search->points, search->count * sizeof(GramPoint),
                                                                      search->capacity * sizeof(GramPoint),
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_PERSISTENT));
    }
    GramPoint *const point = &search->points[search->count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = point, .bytes = sizeof(*point), .val = 0);
    point->t = *t;
    // The key lasts in the search for the whole run: the persistent tier
    point->key = (char *)walk_memory(platform_cell_taken(
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = point->key, .src = key,
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    search->buckets[place] = search->count + 1u;
    search->count += 1u;
    return search->count - 1u;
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
    unsigned char *const seen = (unsigned char *)walk_memory(
        platform_cell_cleared(search->count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramOpen *const open = (GramOpen *)walk_memory(
        platform_cell_taken((count + 1u) * sizeof(GramOpen), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t open_count = 0u;
    for (size_t at = 0u; at < count; at += 1u)
    {
        if (seen[points[at]])
        {
            continue;
        }
        seen[points[at]] = 1u;
        if (!search->points[points[at]].has_index)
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
            search->phase(&search->points[asked.index].t, asked.places, asked.n_sum, &one, &two);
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
                GramPoint *const point = &search->points[asked.index];
                point->has_index = 1;
                point->index = i;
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
size_t gram_walk(GramSearch *search, const DecimalPair *height, GramBracket **found)
{
    size_t found_count = 0u;
    size_t found_capacity = 16u;
    // The brackets last past this call until the caller gives them back. No call below the caller holds that life:
    // the persistent tier
    *found = (GramBracket *)walk_memory(
        platform_cell_taken(found_capacity * sizeof(GramBracket), platform_place_g_program_owner,
                            PLATFORM_TIER_PERSISTENT));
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
        for (size_t at = 0u; at < (2u * asked_count); at += 1u)
        {
            indices[at] = gram_intern(search, &asked[at]);
        }
        gram_sweep(search, indices, 2u * asked_count);
        size_t next_cells = 0u;
        cells = (DecimalPair *)walk_memory(
            platform_cell_taken((4u * asked_count + 2u) * sizeof(DecimalPair), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        embed_i64 last = 0;
        for (size_t cell = 0u; cell < asked_count; cell += 1u)
        {
            const embed_i64 start = search->points[indices[2u * cell]].index;
            const embed_i64 end = search->points[indices[(2u * cell) + 1u]].index;
            const embed_i64 points_inside = end - start;
            last = points_inside;
            if (points_inside == 1)
            {
                if (found_count >= found_capacity)
                {
                    found_capacity *= 2u;
                    *found = (GramBracket *)walk_memory(
                        platform_cell_grown(*found, (found_capacity / 2u) * sizeof(GramBracket),
                                            found_capacity * sizeof(GramBracket), platform_place_g_program_owner,
                                            PLATFORM_TIER_PERSISTENT));
                }
                (*found)[found_count].low = asked[2u * cell];
                (*found)[found_count].high = asked[(2u * cell) + 1u];
                (*found)[found_count].index = end;
                found_count += 1u;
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
    // A stable sort by index.
    for (size_t at = 1u; at < found_count; at += 1u)
    {
        const GramBracket moving = (*found)[at];
        size_t place = at;
        while ((place > 0u) && (moving.index < (*found)[place - 1u].index))
        {
            (*found)[place] = (*found)[place - 1u];
            place -= 1u;
        }
        (*found)[place] = moving;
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
    size_t *const mids = (size_t *)walk_memory(
        platform_cell_cleared(count + 1u, sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (size_t at = 0u; at < count; at += 1u)
    {
        DecimalPair centre;
        pair_middle(&brackets[at].low, &brackets[at].high, &centre);
        mids[at] = gram_intern(search, &centre);
    }
    gram_sweep(search, mids, count);
    for (size_t at = 0u; at < count; at += 1u)
    {
        const GramPoint *const middle = &search->points[mids[at]];
        if (middle->index >= brackets[at].index)
        {
            brackets[at].high = middle->t;
        }
        else
        {
            brackets[at].low = middle->t;
        }
    }
    platform_cell_released(mids, platform_place_g_program_owner);
}
