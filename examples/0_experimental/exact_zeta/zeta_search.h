// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_search.h
 * @brief The steering of the zeta zeros: points decided pass by pass, boxes counted by winding, zeros placed.
 *
 * @note Every verdict is a field, zero false and nonzero true. AND is a product. NOT is 1 - |COMPARE(v, 0)|. A
 *       pass writes its verdicts, and the next pass reads them. Nothing sets a precision, region, step or term
 *       count in advance.
 * @note A point lives once in the table of the steering. A list of points holds indices into that table.
 */
#ifndef ZETA_SEARCH_H
#define ZETA_SEARCH_H

#include "embed_types.h"
#include "zeta_exact.h"

/** @brief What the steering knows of one point. */
typedef struct
{
    ZetaPoint point;            /**< The point. */
    int has_decided;            /**< Nonzero where the point has its eighth of a turn. */
    int decided;                /**< The eighth of a turn, 0 to 7. */
    int has_values;             /**< Nonzero where the point has values. */
    OriorExactInteger value[4]; /**< Re, Im, Re', Im' of zeta at the point. */
    embed_i32 places;           /**< The places of the values. */
    embed_i64 n_sum;            /**< The cut N of the values. */
    int has_wanted;             /**< Nonzero where a chord asks the point for more places. */
    embed_i32 wanted;           /**< The places asked for. */
} PointRecord;

/** @brief A list of points, as indices into the table of the steering, taken once at a count known before it fills. */
typedef struct
{
    embed_word *at;      /**< The indices [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the list took. */
} PointList;

/** @brief A box [left, right] x [low, high] in the plane of s. */
typedef struct
{
    DecimalPair left;  /**< The least sigma. */
    DecimalPair right; /**< The greatest sigma. */
    DecimalPair low;   /**< The least t. */
    DecimalPair high;  /**< The greatest t. */
} ZetaBox;

/** @brief A list of boxes, taken once at a count known before it fills. */
typedef struct
{
    ZetaBox *boxes;      /**< The boxes [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the list took. */
} BoxList;

/**
 * @brief The points already decided, and what their decision cost.
 *
 * @note The records grow across the rounds of the run and last until steering_free. They and their order take the
 *       movable tier, and their old cells leave no holes. A round sorts the points it asks for once, finds each in
 *       the order by halves, and merges the new ones into the order.
 */
typedef struct
{
    PlatformArray records; /**< Each point a PointRecord, in the order the rounds found them. */
    PlatformArray order;   /**< The index of each record, in the order of sigma and then t, as pair_order reads. */
    embed_u64 asked;       /**< How many values the steering asked for. */
    embed_i32 deepest;     /**< The most places at a decided point. */
    embed_i64 widest;      /**< The largest cut N at a decided point. */
    PointList *last_paths; /**< The paths of the last count, one per box [OWNS]. */
    embed_word last_count; /**< How many paths. */
} Steering;

/**
 * @brief An empty steering.
 *
 * @param[out] steering The steering [BORROWS].
 */
void steering_begin(Steering *steering);

/**
 * @brief Frees a steering and leaves it empty.
 *
 * @param[in,out] steering The steering [BORROWS].
 */
void steering_free(Steering *steering);

/**
 * @brief The index of each point of a round in the table, with a new record for each point that is new.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     asked    The points of the round, repeats allowed [BORROWS].
 * @param[in]     count    How many.
 * @param[out]    indices  The index of each point, count of them [BORROWS].
 */
void steering_interned(Steering *steering, const ZetaPoint *asked, embed_word count, embed_word *indices);

/**
 * @brief The record at an index of the table.
 *
 * @param[in]  steering The steering [BORROWS].
 * @param[in]  index    The index.
 * @param[out] record   The record [BORROWS].
 */
void steering_record(const Steering *steering, embed_word index, PointRecord *record);

/**
 * @brief An empty list, with room for a count of indices that the caller knows before it fills.
 *
 * @param[out] list     The list [BORROWS].
 * @param[in]  capacity How many indices it holds at most.
 * @param[in]  tier     PLATFORM_TIER_PERSISTENT where the list outlasts the call of its caller, else
 *                      PLATFORM_TIER_TEMPORARY.
 */
void point_list_taken(PointList *list, embed_word capacity, int tier);

/**
 * @brief Appends an index to a list.
 *
 * @param[in,out] list  The list [BORROWS].
 * @param[in]     index The index.
 * @note The program stops where the list holds its capacity already.
 */
void point_list_push(PointList *list, embed_word index);

/**
 * @brief Frees a list.
 *
 * @param[in,out] list The list [BORROWS].
 */
void point_list_free(PointList *list);

/**
 * @brief An empty list, with room for a count of boxes that the caller knows before it fills.
 *
 * @param[out] list     The list [BORROWS].
 * @param[in]  capacity How many boxes it holds at most.
 * @param[in]  tier     PLATFORM_TIER_PERSISTENT where the list outlasts the call of its caller, else
 *                      PLATFORM_TIER_TEMPORARY.
 */
void box_list_taken(BoxList *list, embed_word capacity, int tier);

/**
 * @brief Appends a box to a list.
 *
 * @param[in,out] list The list [BORROWS].
 * @param[in]     box  The box [BORROWS].
 * @note The program stops where the list holds its capacity already.
 */
void box_list_push(BoxList *list, const ZetaBox *box);

/**
 * @brief Frees a list of boxes.
 *
 * @param[in,out] list The list [BORROWS].
 */
void box_list_free(BoxList *list);

/**
 * @brief Decides the eighth of a turn of each point, pass by pass, each pass reading the verdicts of the last.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     points   The points, repeats allowed [BORROWS].
 * @note The sweep asks a point again where a chord asks it for more places than it holds.
 */
void steering_sweep(Steering *steering, const PointList *points);

/**
 * @brief The zeros in each box, by the winding of zeta around its edge.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     boxes    The boxes [BORROWS].
 * @param[out]    counts   One count per box [BORROWS].
 */
void steering_count(Steering *steering, const BoxList *boxes, embed_i64 *counts);

/**
 * @brief Up the strip. Each pass counts the open boxes, and its verdicts gate the boxes of the next pass.
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     height   The height to walk to [BORROWS].
 * @param[out]    found    The boxes that hold one zero each, in ascending order of t [BORROWS].
 */
void steering_walk(Steering *steering, const DecimalPair *height, BoxList *found);

/**
 * @brief One bit per pass for every zero at once: does the lower square centred on the line count one?
 *
 * @param[in,out] steering The steering [BORROWS].
 * @param[in]     found    The boxes of the zeros [BORROWS].
 * @param[in]     bits     How many passes.
 * @param[out]    lows     The lower end of each bracket [BORROWS].
 * @param[out]    highs    The upper end of each bracket [BORROWS].
 * @param[out]    paths    The bits of each zero, as text of bits + 1 bytes [BORROWS].
 */
void steering_place(Steering *steering, const BoxList *found, int bits, DecimalPair *lows, DecimalPair *highs,
                    char **paths);

/**
 * @brief COMPARE(|zeta|^2, |zeta'|^2 |c - a|^2) at one end of the step from a to c.
 *
 * @param[in] steering The steering, with values at the end [BORROWS].
 * @param[in] from     The point a.
 * @param[in] to       The point c.
 * @param[in] end      The end that gives zeta and zeta'.
 * @return             The verdict: positive where the step moves zeta less than its own size.
 */
embed_i64 steering_step(const Steering *steering, embed_word from, embed_word to, embed_word end);

/**
 * @brief The midpoint of two points of the table.
 *
 * @param[in]  steering The steering [BORROWS].
 * @param[in]  from     The first point.
 * @param[in]  to       The second point.
 * @param[out] middle   The midpoint [BORROWS].
 * @note steering_interned gives the midpoint its index, in the round of its caller.
 */
void steering_middle(const Steering *steering, embed_word from, embed_word to, ZetaPoint *middle);

/**
 * @brief The four corners of a box, counterclockwise from (left, low).
 *
 * @param[in]  box     The box [BORROWS].
 * @param[out] corners The corners [BORROWS].
 */
void box_corners(const ZetaBox *box, ZetaPoint corners[4]);

#endif
