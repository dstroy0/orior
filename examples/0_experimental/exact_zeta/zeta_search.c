// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_search.c
 * @brief The steering of the zeta zeros. zeta_search.h states the rules.
 *
 * @note The count of a box reads each edge twice: end to end, and through its midpoint. Each half carries two types
 *       of verdict. The first is COMPARE of the smaller |zeta|^2 at its ends against its chord. The second, at each
 *       end, is COMPARE of |zeta|^2 against |zeta'|^2 times the step squared.
 * @note A zero verdict doubles the places that it reads. A negative verdict, or two readings that disagree, puts
 *       the midpoint into the path. An edge is final where the readings agree and every verdict is positive.
 */
#include "zeta_search.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *steering_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief 1 - |COMPARE(value, 0)|: 1 where the value is zero, else 0.
 *
 * @param[in] value The value.
 * @return          The verdict.
 */
static embed_i64 verdict_not(embed_i64 value)
{
    return (value == 0) ? 1 : 0;
}

/** @brief The index that no record holds, for a point that the order does not hold. */
#define STEERING_NONE (~(embed_word)0u)

/** @brief A point that a round asks for, and its place among the points of the round. */
typedef struct
{
    const ZetaPoint *point; /**< The point [BORROWS]. */
    embed_word at;          /**< Its place in the round. */
} SteeringAsked;

/** @brief A point new to the table: its index, and the place in the old order that it goes before. */
typedef struct
{
    embed_word place; /**< The place in the old order. */
    embed_word index; /**< The index of the record. */
} SteeringFresh;

/**
 * @brief The order of two points: by sigma, and then by t, each as pair_order reads it.
 *
 * @param[in] left  The first point [BORROWS].
 * @param[in] right The second point [BORROWS].
 * @return          -1, 0 or 1.
 */
static int point_order(const ZetaPoint *left, const ZetaPoint *right)
{
    const int sigma = pair_order(&left->sigma, &right->sigma);
    return (sigma != 0) ? sigma : pair_order(&left->t, &right->t);
}

/** @brief The order of two points that a round asks for, for memor.sort. */
static int steering_asked_order(const void *left, const void *right)
{
    return point_order(((const SteeringAsked *)left)->point, ((const SteeringAsked *)right)->point);
}

void steering_begin(Steering *steering)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = steering, .bytes = EMBED_SIZEOF(*steering), .val = 0);
    // The records and their order grow across the rounds and last until steering_free: the movable tier
    platform_array_begun(&steering->records, EMBED_SIZEOF(PointRecord), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    platform_array_begun(&steering->order, EMBED_SIZEOF(embed_word), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
}

void steering_free(Steering *steering)
{
    platform_array_ended(&steering->records);
    platform_array_ended(&steering->order);
    for (embed_word at = 0u; at < steering->last_count; at += 1u)
    {
        point_list_free(&steering->last_paths[at]);
    }
    platform_cell_released(steering->last_paths, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = steering, .bytes = EMBED_SIZEOF(*steering), .val = 0);
}

void steering_record(const Steering *steering, embed_word index, PointRecord *record)
{
    if (platform_array_read(&steering->records, index, record) == 0)
    {
        zeta_stop("a record of the steering did not read");
    }
}

/**
 * @brief Writes the record at an index of the table.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     index    The index.
 * @param[in]     record   The record [BORROWS].
 */
static void steering_record_written(Steering *steering, embed_word index, const PointRecord *record)
{
    if (platform_array_written(&steering->records, index, record) == 0)
    {
        zeta_stop("a record of the steering did not write");
    }
}

/**
 * @brief The index of the record at a place of the order.
 *
 * @param[in] order The order [BORROWS].
 * @param[in] place The place.
 * @return          The index.
 */
static embed_word steering_order_at(const PlatformArray *order, embed_word place)
{
    embed_word index = 0u;
    if (platform_array_read(order, place, &index) == 0)
    {
        zeta_stop("the order of the steering did not read");
    }
    return index;
}

/**
 * @brief The first place of the order whose point is not below a point, by halves of the order.
 *
 * @param[in]  steering The steering [BORROWS].
 * @param[in]  point    The point [BORROWS].
 * @param[out] found    The index of the record of the point, or STEERING_NONE where the order holds none [BORROWS].
 * @return              The place.
 */
static embed_word steering_order_place(const Steering *steering, const ZetaPoint *point, embed_word *found)
{
    // The order holds the records of the steering, which fit the memory of the machine.
    const embed_word count = (embed_word)steering->order.count;
    embed_word low = 0u;
    embed_word high = count;
    PointRecord record;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        steering_record(steering, steering_order_at(&steering->order, middle), &record);
        if (point_order(&record.point, point) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *found = STEERING_NONE;
    if (low < count)
    {
        const embed_word index = steering_order_at(&steering->order, low);
        steering_record(steering, index, &record);
        *found = (point_order(&record.point, point) == 0) ? index : STEERING_NONE;
    }
    return low;
}

/**
 * @brief Merges the new records of a round into the order, in one new cell at the count of the two.
 *
 * @param[in,out] steering    The steering [BORROWS].
 * @param[in]     fresh       The new records, in their order [BORROWS].
 * @param[in]     fresh_count How many.
 */
static void steering_order_merged(Steering *steering, const SteeringFresh *fresh, embed_word fresh_count)
{
    if (fresh_count == 0u)
    {
        return;
    }
    // The order holds the records of the steering, which fit the memory of the machine.
    const embed_word old_count = (embed_word)steering->order.count;
    PlatformArray merged;
    platform_array_begun(&merged, EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    if (platform_array_counted(&merged, (unsigned long long)(old_count + fresh_count)) == 0)
    {
        zeta_stop("out of memory");
    }
    embed_word from = 0u;
    embed_word to = 0u;
    for (embed_word at = 0u; at <= fresh_count; at += 1u)
    {
        const embed_word until = (at < fresh_count) ? fresh[at].place : old_count;
        while (from < until)
        {
            const embed_word index = steering_order_at(&steering->order, from);
            if (platform_array_written(&merged, to, &index) == 0)
            {
                zeta_stop("the order of the steering did not write");
            }
            from += 1u;
            to += 1u;
        }
        if ((at < fresh_count) && (platform_array_written(&merged, to, &fresh[at].index) == 0))
        {
            zeta_stop("the order of the steering did not write");
        }
        to += 1u;
    }
    platform_array_ended(&steering->order);
    steering->order = merged;
}

void steering_interned(Steering *steering, const ZetaPoint *asked, embed_word count, embed_word *indices)
{
    if (count == 0u)
    {
        return;
    }
    // The points of the round, their sort and the new records last for this call alone: the temporary tier
    SteeringAsked *const entries = (SteeringAsked *)steering_memory(platform_cell_taken(
        count * EMBED_SIZEOF(SteeringAsked), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        entries[at].point = &asked[at];
        entries[at].at = at;
    }
    void *const sort_room = steering_memory(platform_cell_taken(
        count * EMBED_SIZEOF(SteeringAsked), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = entries, .bytes = EMBED_SIZEOF(SteeringAsked), .scratch = sort_room,
                     .count = count, .order = steering_asked_order);
    platform_cell_released(sort_room, platform_place_g_program_owner);
    SteeringFresh *const fresh = (SteeringFresh *)steering_memory(platform_cell_taken(
        count * EMBED_SIZEOF(SteeringFresh), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word fresh_count = 0u;
    embed_word run = 0u;
    while (run < count)
    {
        embed_word end = run + 1u;
        while ((end < count) && (point_order(entries[end].point, entries[run].point) == 0))
        {
            end += 1u;
        }
        embed_word index = STEERING_NONE;
        const embed_word place = steering_order_place(steering, entries[run].point, &index);
        if (index == STEERING_NONE)
        {
            PointRecord record;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
            record.point = *entries[run].point;
            record.n_sum = 1;
            if (platform_array_appended(&steering->records, &record) == 0)
            {
                zeta_stop("out of memory");
            }
            // The records fit the memory of the machine.
            index = (embed_word)steering->records.count - 1u;
            fresh[fresh_count].place = place;
            fresh[fresh_count].index = index;
            fresh_count += 1u;
        }
        for (embed_word at = run; at < end; at += 1u)
        {
            indices[entries[at].at] = index;
        }
        run = end;
    }
    steering_order_merged(steering, fresh, fresh_count);
    platform_cell_released(fresh, platform_place_g_program_owner);
    platform_cell_released(entries, platform_place_g_program_owner);
}

void point_list_taken(PointList *list, embed_word capacity, int tier)
{
    list->at = (embed_word *)steering_memory(
        platform_cell_taken((capacity + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, tier));
    list->count = 0u;
    list->capacity = capacity;
}

void point_list_push(PointList *list, embed_word index)
{
    if (list->count >= list->capacity)
    {
        zeta_stop("a list of points passed the count that it took");
    }
    list->at[list->count] = index;
    list->count += 1u;
}

void point_list_free(PointList *list)
{
    platform_cell_released(list->at, platform_place_g_program_owner);
    list->at = EMBED_NULL;
    list->count = 0u;
    list->capacity = 0u;
}

void box_list_taken(BoxList *list, embed_word capacity, int tier)
{
    list->boxes = (ZetaBox *)steering_memory(
        platform_cell_taken((capacity + 1u) * EMBED_SIZEOF(ZetaBox), platform_place_g_program_owner, tier));
    list->count = 0u;
    list->capacity = capacity;
}

void box_list_push(BoxList *list, const ZetaBox *box)
{
    if (list->count >= list->capacity)
    {
        zeta_stop("a list of boxes passed the count that it took");
    }
    list->boxes[list->count] = *box;
    list->count += 1u;
}

void box_list_free(BoxList *list)
{
    platform_cell_released(list->boxes, platform_place_g_program_owner);
    list->boxes = EMBED_NULL;
    list->count = 0u;
    list->capacity = 0u;
}

/** @brief A point still open in a sweep, with the places and the cut to ask at. */
typedef struct
{
    embed_word index; /**< The point. */
    embed_i32 places; /**< The places to ask at. */
    embed_i64 n_sum;  /**< The cut N to ask at. */
} OpenPoint;

void steering_sweep(Steering *steering, const PointList *points)
{
    // The points in their first order, each once.
    // The records of the steering fit the memory of the machine.
    unsigned char *const seen = (unsigned char *)steering_memory(platform_cell_cleared(
        (embed_word)steering->records.count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OpenPoint *open = (OpenPoint *)steering_memory(platform_cell_taken(
        (points->count + 1u) * EMBED_SIZEOF(OpenPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word open_count = 0u;
    PointRecord record;
    for (embed_word at = 0u; at < points->count; at += 1u)
    {
        const embed_word index = points->at[at];
        if (seen[index])
        {
            continue;
        }
        seen[index] = 1u;
        steering_record(steering, index, &record);
        const embed_i32 held = record.has_values ? record.places : 0;
        const embed_i32 wanted = record.has_wanted ? record.wanted : 1;
        if (held < wanted)
        {
            open[open_count].index = index;
            open[open_count].places = wanted;
            open[open_count].n_sum = record.has_values ? record.n_sum : 1;
            open_count += 1u;
        }
    }
    platform_cell_released(seen, platform_place_g_program_owner);
    while (open_count > 0u)
    {
        embed_word next_count = 0u;
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            const OpenPoint asked = open[at];
            steering->asked += 1u;
            OriorExactInteger values[8];
            steering_record(steering, asked.index, &record);
            zeta_routes(&record.point, asked.places, asked.n_sum, 1, values);
            if (asked.places > ZETA_SCALE_DIGITS)
            {
                zeta_stop("a point asks for more places than a value holds");
            }
            const embed_i64 agree =
                verdict_not(z_cmp(&values[0], &values[4]) != 0) * verdict_not(z_cmp(&values[1], &values[5]) != 0);
            const embed_i64 sign_re = values[0].sign;
            const embed_i64 sign_im = values[1].sign;
            OriorExactInteger size_re;
            OriorExactInteger size_im;
            z_abs(&values[0], &size_re);
            z_abs(&values[1], &size_im);
            const embed_i64 sign_size = z_cmp(&size_re, &size_im);
            const embed_i64 decided =
                agree * ((sign_re != 0) ? 1 : 0) * ((sign_im != 0) ? 1 : 0) * ((sign_size != 0) ? 1 : 0);
            if (decided)
            {
                const embed_i64 quadrant = (1 - sign_im) + ((1 - (sign_re * sign_im)) / 2);
                record.decided = (int)((2 * quadrant) + ((((1 - sign_size) / 2) + quadrant) % 2));
                record.has_decided = 1;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record.value, .src = values,
                           .bytes = EMBED_SIZEOF(record.value));
                record.places = asked.places;
                record.n_sum = asked.n_sum;
                record.has_values = 1;
                steering_record_written(steering, asked.index, &record);
                steering->deepest = (asked.places > steering->deepest) ? asked.places : steering->deepest;
                steering->widest = (asked.n_sum > steering->widest) ? asked.n_sum : steering->widest;
                continue;
            }
            // The kept list writes over entries already read, and never over one still unread.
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
 * @brief The eighth turns of zeta from one point to another, read as the shorter way round.
 *
 * @param[in] steering The steering [BORROWS].
 * @param[in] from     The first point.
 * @param[in] to       The second point.
 * @return             The turns, -4 to 3.
 */
static embed_i64 steering_turn(const Steering *steering, embed_word from, embed_word to)
{
    PointRecord first;
    PointRecord second;
    steering_record(steering, from, &first);
    steering_record(steering, to, &second);
    const embed_i64 difference = (embed_i64)second.decided - first.decided + 4;
    // The difference is at least -3, thus the remainder of C equals the floor remainder after one turn.
    return (((difference % 8) + 8) % 8) - 4;
}

/**
 * @brief Two verdicts on a chord: its ends at the same places, and COMPARE(smaller |zeta|^2, chord^2).
 *
 * @param[in]  steering The steering [BORROWS].
 * @param[in]  from     The first end.
 * @param[in]  to       The second end.
 * @param[out] chord    COMPARE(smaller |zeta|^2, chord^2) [BORROWS].
 * @return              1 where the ends hold the same places.
 * @note The second is positive where the chord |zeta(c) - zeta(a)| is under the smaller of |zeta(a)| and
 *       |zeta(c)|. That keeps the angle between them under a sixth of a turn. It is negative where it is not, and
 *       zero where the places cannot tell.
 */
static embed_i64 steering_short(const Steering *steering, embed_word from, embed_word to, embed_i64 *chord)
{
    PointRecord first_record;
    PointRecord second_record;
    steering_record(steering, from, &first_record);
    steering_record(steering, to, &second_record);
    const PointRecord *const first = &first_record;
    const PointRecord *const second = &second_record;
    OriorExactInteger first_size;
    OriorExactInteger second_size;
    OriorExactInteger product;
    z_mul(&first->value[0], &first->value[0], &first_size);
    z_mul(&first->value[1], &first->value[1], &product);
    z_add(&first_size, &product, &first_size);
    z_mul(&second->value[0], &second->value[0], &second_size);
    z_mul(&second->value[1], &second->value[1], &product);
    z_add(&second_size, &product, &second_size);
    const OriorExactInteger *const smaller = (z_cmp(&first_size, &second_size) <= 0) ? &first_size : &second_size;
    OriorExactInteger across;
    OriorExactInteger part;
    z_sub(&second->value[0], &first->value[0], &part);
    z_mul(&part, &part, &across);
    z_sub(&second->value[1], &first->value[1], &part);
    z_mul(&part, &part, &part);
    z_add(&across, &part, &across);
    *chord = z_cmp(smaller, &across);
    return verdict_not(first->places - second->places);
}

/**
 * @brief COMPARE(|zeta|^2, |zeta'|^2 |c - a|^2) at one end of the step from a to c.
 *
 * @param[in] steering The steering [BORROWS].
 * @param[in] from     The point a.
 * @param[in] to       The point c.
 * @param[in] end      The end that gives zeta and zeta'.
 * @return             The verdict.
 * @note Positive where the step moves zeta less than its own size, read from the derivative at that end. Two
 *       values alone cannot see zeta wind once between them and land where it began. The derivative sees how fast
 *       it turns.
 */
embed_i64 steering_step(const Steering *steering, embed_word from, embed_word to, embed_word end)
{
    PointRecord end_record;
    PointRecord from_record;
    PointRecord to_record;
    steering_record(steering, end, &end_record);
    steering_record(steering, from, &from_record);
    steering_record(steering, to, &to_record);
    const PointRecord *const record = &end_record;
    DecimalPair across_sigma;
    DecimalPair across_t;
    pair_minus(&to_record.point.sigma, &from_record.point.sigma, &across_sigma);
    pair_minus(&to_record.point.t, &from_record.point.t, &across_t);
    OriorExactInteger x;
    OriorExactInteger y;
    const embed_i32 places = pair_common(&across_sigma, &across_t, &x, &y);
    OriorExactInteger size;
    OriorExactInteger product;
    z_mul(&record->value[0], &record->value[0], &size);
    z_mul(&record->value[1], &record->value[1], &product);
    z_add(&size, &product, &size);
    zeta_require(orior_exact_scale_by_ten(&size, (embed_u32)(2 * places)), "scale");
    OriorExactInteger speed;
    z_mul(&record->value[2], &record->value[2], &speed);
    z_mul(&record->value[3], &record->value[3], &product);
    z_add(&speed, &product, &speed);
    OriorExactInteger length;
    z_mul(&x, &x, &length);
    z_mul(&y, &y, &product);
    z_add(&length, &product, &length);
    z_mul(&speed, &length, &speed);
    return z_cmp(&size, &speed);
}

/**
 * @brief Asks a point again at the places given.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     index    The point.
 * @param[in]     places   The places.
 */
static void steering_deeper(Steering *steering, embed_word index, embed_i32 places)
{
    PointRecord record;
    steering_record(steering, index, &record);
    record.wanted = places;
    record.has_wanted = 1;
    steering_record_written(steering, index, &record);
}

/**
 * @brief The places of the values at a point of the table.
 *
 * @param[in] steering The steering [BORROWS].
 * @param[in] index    The point.
 * @return             The places.
 */
static embed_i32 steering_places(const Steering *steering, embed_word index)
{
    PointRecord record;
    steering_record(steering, index, &record);
    return record.places;
}

void steering_middle(const Steering *steering, embed_word from, embed_word to, ZetaPoint *middle)
{
    PointRecord first;
    PointRecord second;
    steering_record(steering, from, &first);
    steering_record(steering, to, &second);
    pair_middle(&first.point.sigma, &second.point.sigma, &middle->sigma);
    pair_middle(&first.point.t, &second.point.t, &middle->t);
}

void box_corners(const ZetaBox *box, ZetaPoint corners[4])
{
    corners[0].sigma = box->left;
    corners[0].t = box->low;
    corners[1].sigma = box->right;
    corners[1].t = box->low;
    corners[2].sigma = box->right;
    corners[2].t = box->high;
    corners[3].sigma = box->left;
    corners[3].t = box->high;
}

/** @brief One edge of a path: its two ends and its midpoint. */
typedef struct
{
    embed_word from;   /**< The first end. */
    embed_word middle; /**< The midpoint. */
    embed_word to;     /**< The second end. */
} PathEdge;

void steering_count(Steering *steering, const BoxList *boxes, embed_i64 *counts)
{
    const embed_word total = boxes->count;
    // The paths last in the steering until the next count or steering_free: the persistent tier
    PointList *const paths = (PointList *)steering_memory(platform_cell_cleared(
        total + 1u, EMBED_SIZEOF(PointList), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    {
        // The corners of the boxes and their indices last for this round alone: the temporary tier
        ZetaPoint *const corners = (ZetaPoint *)steering_memory(platform_cell_taken(
            (4u * total + 1u) * EMBED_SIZEOF(ZetaPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const indices = (embed_word *)steering_memory(platform_cell_taken(
            (4u * total + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word at = 0u; at < total; at += 1u)
        {
            box_corners(&boxes->boxes[at], &corners[4u * at]);
        }
        steering_interned(steering, corners, 4u * total, indices);
        for (embed_word at = 0u; at < total; at += 1u)
        {
            point_list_taken(&paths[at], 4u, PLATFORM_TIER_PERSISTENT);
            for (unsigned corner = 0u; corner < 4u; corner += 1u)
            {
                point_list_push(&paths[at], indices[(4u * at) + corner]);
            }
            counts[at] = 0;
        }
        platform_cell_released(indices, platform_place_g_program_owner);
        platform_cell_released(corners, platform_place_g_program_owner);
    }
    embed_word *active = (embed_word *)steering_memory(platform_cell_taken(
        (total + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word active_count = total;
    for (embed_word at = 0u; at < total; at += 1u)
    {
        active[at] = at;
    }
    while (active_count > 0u)
    {
        PathEdge **const edges = (PathEdge **)steering_memory(platform_cell_cleared(
            active_count, EMBED_SIZEOF(PathEdge *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word edge_total = 0u;
        for (embed_word which = 0u; which < active_count; which += 1u)
        {
            edge_total += paths[active[which]].count;
        }
        // The midpoints of the round and their indices last for this round alone: the temporary tier
        ZetaPoint *const middles = (ZetaPoint *)steering_memory(platform_cell_taken(
            (edge_total + 1u) * EMBED_SIZEOF(ZetaPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const middle_indices = (embed_word *)steering_memory(platform_cell_taken(
            (edge_total + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word edge_at = 0u;
        for (embed_word which = 0u; which < active_count; which += 1u)
        {
            const PointList *const path = &paths[active[which]];
            edges[which] = (PathEdge *)steering_memory(platform_cell_taken(
                path->count * EMBED_SIZEOF(PathEdge), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
            for (embed_word at = 0u; at < path->count; at += 1u)
            {
                edges[which][at].from = path->at[at];
                edges[which][at].to = path->at[(at + 1u) % path->count];
                steering_middle(steering, edges[which][at].from, edges[which][at].to, &middles[edge_at]);
                edge_at += 1u;
            }
        }
        steering_interned(steering, middles, edge_total, middle_indices);
        PointList asked;
        point_list_taken(&asked, 3u * edge_total, PLATFORM_TIER_TEMPORARY);
        edge_at = 0u;
        for (embed_word which = 0u; which < active_count; which += 1u)
        {
            for (embed_word at = 0u; at < paths[active[which]].count; at += 1u)
            {
                edges[which][at].middle = middle_indices[edge_at];
                edge_at += 1u;
                point_list_push(&asked, edges[which][at].from);
                point_list_push(&asked, edges[which][at].middle);
                point_list_push(&asked, edges[which][at].to);
            }
        }
        platform_cell_released(middle_indices, platform_place_g_program_owner);
        platform_cell_released(middles, platform_place_g_program_owner);
        steering_sweep(steering, &asked);
        point_list_free(&asked);

        embed_word next_count = 0u;
        for (embed_word which = 0u; which < active_count; which += 1u)
        {
            const embed_word box = active[which];
            PointList *const path = &paths[box];
            const embed_word edge_count = path->count;
            embed_i64 turns = 0;
            embed_i64 least_settled = 1;
            // Each edge gives its first end and at most its midpoint. The path lasts in the steering until the next
            // count or steering_free: the persistent tier
            PointList next_path;
            point_list_taken(&next_path, 2u * edge_count, PLATFORM_TIER_PERSISTENT);
            for (embed_word at = 0u; at < edge_count; at += 1u)
            {
                const PathEdge edge = edges[which][at];
                const embed_i64 first_half = steering_turn(steering, edge.from, edge.middle);
                const embed_i64 second_half = steering_turn(steering, edge.middle, edge.to);
                turns += first_half + second_half;
                const embed_i64 agree =
                    verdict_not(steering_turn(steering, edge.from, edge.to) - first_half - second_half);
                embed_i64 positive = agree;
                embed_i64 retained = agree;
                const embed_word halves[2][2] = {{edge.from, edge.middle}, {edge.middle, edge.to}};
                for (unsigned half = 0u; half < 2u; half += 1u)
                {
                    const embed_word x = halves[half][0];
                    const embed_word y = halves[half][1];
                    embed_i64 chord = 0;
                    const embed_i64 same = steering_short(steering, x, y, &chord);
                    const embed_i32 x_places = steering_places(steering, x);
                    const embed_i32 y_places = steering_places(steering, y);
                    const embed_i32 places = (x_places > y_places) ? x_places : y_places;
                    if (verdict_not(same))
                    {
                        steering_deeper(steering, x, places);
                        steering_deeper(steering, y, places);
                    }
                    if ((same * verdict_not(chord)) != 0)
                    {
                        steering_deeper(steering, x, 2 * places);
                        steering_deeper(steering, y, 2 * places);
                    }
                    const embed_i64 from_x = steering_step(steering, x, y, x);
                    const embed_i64 from_y = steering_step(steering, x, y, y);
                    if (verdict_not(from_x))
                    {
                        steering_deeper(steering, x, 2 * steering_places(steering, x));
                    }
                    if (verdict_not(from_y))
                    {
                        steering_deeper(steering, y, 2 * steering_places(steering, y));
                    }
                    positive *= same * ((1 + chord) / 2) * ((1 + from_x) / 2) * ((1 + from_y) / 2);
                    retained *= (1 - (same * ((1 - chord) / 2))) * (1 - ((1 - from_x) / 2)) * (1 - ((1 - from_y) / 2));
                }
                least_settled = (positive < least_settled) ? positive : least_settled;
                point_list_push(&next_path, edge.from);
                if (1 - retained)
                {
                    point_list_push(&next_path, edge.middle);
                }
            }
            // The winding is a whole count of turns, at least zero. Floor and truncation agree on it.
            counts[box] = (turns >= 0) ? (turns / 8) : -((-turns + 7) / 8);
            point_list_free(path);
            *path = next_path;
            if (verdict_not(least_settled))
            {
                active[next_count] = box;
                next_count += 1u;
            }
            platform_cell_released(edges[which], platform_place_g_program_owner);
        }
        platform_cell_released(edges, platform_place_g_program_owner);
        active_count = next_count;
    }
    platform_cell_released(active, platform_place_g_program_owner);
    for (embed_word at = 0u; at < steering->last_count; at += 1u)
    {
        point_list_free(&steering->last_paths[at]);
    }
    platform_cell_released(steering->last_paths, platform_place_g_program_owner);
    steering->last_paths = paths;
    steering->last_count = total;
}

/**
 * @brief The two halves of a box, split at the midpoint of t.
 *
 * @param[in]  box    The box [BORROWS].
 * @param[out] halves The lower half, then the upper half [BORROWS].
 */
static void box_halves(const ZetaBox *box, ZetaBox halves[2])
{
    DecimalPair centre;
    pair_middle(&box->low, &box->high, &centre);
    halves[0] = *box;
    halves[0].high = centre;
    halves[1] = *box;
    halves[1].low = centre;
}

/** @brief The order of two boxes by the lower end of t, for memor.sort. */
static int box_low_order(const void *left, const void *right)
{
    const DecimalPair *const first = &((const ZetaBox *)left)->low;
    const DecimalPair *const second = &((const ZetaBox *)right)->low;
    return pair_below(first, second) ? -1 : (pair_below(second, first) ? 1 : 0);
}

void steering_walk(Steering *steering, const DecimalPair *height, BoxList *found)
{
    BoxList boxes = {EMBED_NULL, 0u, 0u};
    DecimalPair low;
    DecimalPair step;
    pair_small(1, 0, &low);
    pair_small(1, 0, &step);
    // The boxes of one zero grow across the passes of the walk, and their count comes only at its end: the movable
    // tier
    PlatformArray gathered;
    platform_array_begun(&gathered, EMBED_SIZEOF(ZetaBox), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    while (pair_below(&low, height) || (boxes.count > 0u))
    {
        const int top = pair_below(&low, height);
        DecimalPair reach;
        pair_plus(&low, &step, &reach);
        const DecimalPair high = pair_below(&reach, height) ? reach : *height;
        // The boxes of the pass last for this pass alone: the temporary tier
        BoxList asked;
        box_list_taken(&asked, boxes.count + 1u, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < boxes.count; at += 1u)
        {
            box_list_push(&asked, &boxes.boxes[at]);
        }
        if (top)
        {
            ZetaBox fresh;
            pair_small(0, 0, &fresh.left);
            pair_small(1, 0, &fresh.right);
            fresh.low = low;
            fresh.high = high;
            box_list_push(&asked, &fresh);
        }
        embed_i64 *const counts = (embed_i64 *)steering_memory(platform_cell_taken(
            (asked.count + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        steering_count(steering, &asked, counts);
        box_list_free(&boxes);
        // Each box of the pass gives two halves at most. The halves last into the next pass of this call alone: the
        // temporary tier
        box_list_taken(&boxes, 2u * asked.count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < asked.count; at += 1u)
        {
            if (counts[at] == 1)
            {
                if (platform_array_appended(&gathered, &asked.boxes[at]) == 0)
                {
                    zeta_stop("out of memory");
                }
            }
            else if (counts[at] > 1)
            {
                ZetaBox halves[2];
                box_halves(&asked.boxes[at], halves);
                box_list_push(&boxes, &halves[0]);
                box_list_push(&boxes, &halves[1]);
            }
        }
        const embed_i64 last = counts[asked.count - 1u] * top;
        platform_cell_released(counts, platform_place_g_program_owner);
        box_list_free(&asked);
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
    box_list_free(&boxes);
    // The boxes fit the memory of the machine. They last past this call until the caller gives them back. No call
    // below the caller holds that life: the persistent tier
    const embed_word found_count = (embed_word)gathered.count;
    box_list_taken(found, found_count, PLATFORM_TIER_PERSISTENT);
    ZetaBox box;
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        if (platform_array_read(&gathered, at, &box) == 0)
        {
            zeta_stop("a box of the walk did not read");
        }
        box_list_push(found, &box);
    }
    platform_array_ended(&gathered);
    if (found_count > 1u)
    {
        // The sort keeps two boxes of one lower end in the order that the walk found them
        void *const sort_room = steering_memory(platform_cell_taken(
            found_count * EMBED_SIZEOF(ZetaBox), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = found->boxes, .bytes = EMBED_SIZEOF(ZetaBox),
                         .scratch = sort_room, .count = found_count, .order = box_low_order);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
}

void steering_place(Steering *steering, const BoxList *found, int bits, DecimalPair *lows, DecimalPair *highs,
                    char **paths)
{
    const embed_word count = found->count;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        lows[at] = found->boxes[at].low;
        highs[at] = found->boxes[at].high;
        // The path lasts past this call until the caller gives it back. No call below the caller holds that life:
        // the persistent tier
        paths[at] = (char *)steering_memory(
            platform_cell_cleared((embed_word)bits + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    }
    DecimalPair line;
    pair_small(5, 1, &line);
    embed_i64 *const counts = (embed_i64 *)steering_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (int bit = 0; bit < bits; bit += 1)
    {
        // The squares of the pass last for this pass alone: the temporary tier
        BoxList squares;
        box_list_taken(&squares, count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < count; at += 1u)
        {
            DecimalPair centre;
            pair_middle(&lows[at], &highs[at], &centre);
            DecimalPair span;
            pair_minus(&centre, &lows[at], &span);
            DecimalPair reach;
            pair_half(&span, &reach);
            ZetaBox square;
            pair_minus(&line, &reach, &square.left);
            pair_plus(&line, &reach, &square.right);
            square.low = lows[at];
            square.high = centre;
            box_list_push(&squares, &square);
        }
        steering_count(steering, &squares, counts);
        box_list_free(&squares);
        for (embed_word at = 0u; at < count; at += 1u)
        {
            const int lower = counts[at] == 1;
            DecimalPair centre;
            pair_middle(&lows[at], &highs[at], &centre);
            if (lower)
            {
                highs[at] = centre;
            }
            else
            {
                lows[at] = centre;
            }
            paths[at][bit] = lower ? '0' : '1';
        }
    }
    platform_cell_released(counts, platform_place_g_program_owner);
}
