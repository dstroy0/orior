// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_gram_walk.h
 * @brief The search of the Gram index: the sweep, the walk up from a start, and the cut of a bracket.
 *
 * @note The search reads theta through its phase, at a point in the units of the walk. The walk of
 *       exact_zeta_gram.c is in t. The walk of exact_zeta_riemann_siegel.c is in u, with t = 2pi u^4.
 */
#ifndef ZETA_GRAM_WALK_H
#define ZETA_GRAM_WALK_H

#include "embed_types.h"
#include "zeta_exact.h"

/** @brief The table of the smallest Gram points, g_0 to g_15, in t, from the article on the theta function. */
static const char *const ZETA_GRAM_PUBLISHED[16] = {"17.8455995405", "23.1702827012", "27.6701822178", "31.7179799547",
                                                    "35.4671842971", "38.9992099640", "42.3635503920", "45.5930289815",
                                                    "48.7107766217", "51.7338428133", "54.6752374468", "57.5451651795",
                                                    "60.3518119691", "63.1018679824", "65.8008876380", "68.4535449175"};

/** @brief The same article: Gram's law first fails at index 126. */
#define ZETA_GRAM_FIRST_FAILURE 126

/** @brief What the search knows of one point. */
typedef struct
{
    DecimalPair t;   /**< The point. */
    int has_index;   /**< Nonzero where the point has its Gram index. */
    embed_i64 index; /**< The Gram index. */
} GramPoint;

/**
 * @brief The two routes of theta at a point, at the places and the cut N.
 *
 * @param[in]  point  The point [BORROWS].
 * @param[in]  places The places.
 * @param[in]  n_sum  The cut N.
 * @param[out] one    The first route [BORROWS].
 * @param[out] two    The second route [BORROWS].
 */
typedef void (*GramPhase)(const DecimalPair *point, embed_i32 places, embed_i64 n_sum, OriorExactInteger *one,
                          OriorExactInteger *two);

/**
 * @brief The Gram index decided at each point, and the cost of each decision.
 *
 * @note The points grow across the rounds of the run and last until gram_search_ended. They and their order
 *       take the movable tier, and their old cells leave no holes. A round sorts the points it asks for once,
 *       finds each in the order by halves, and merges the new ones into the order.
 */
typedef struct
{
    GramPhase phase;      /**< The two routes of theta at a point. */
    DecimalPair start;    /**< The first point of the walk. */
    DecimalPair step;     /**< The first step of the walk. */
    PlatformArray points; /**< Each point a GramPoint, in the order the rounds found them. */
    PlatformArray order;  /**< The index of each point, in the order of its places and then its numerator. */
    embed_u64 asked;      /**< How many theta values the search asked for. */
    embed_i32 deepest;    /**< The most places at a decided point. */
    embed_i64 widest;     /**< The largest cut N at a decided point. */
} GramSearch;

/**
 * @brief An empty search, with its phase, its start and its first step.
 *
 * @param[out] search The search [BORROWS].
 * @param[in]  phase  The two routes of theta at a point.
 * @param[in]  start  The first point of the walk [BORROWS].
 * @param[in]  step   The first step of the walk [BORROWS].
 */
void gram_search_begun(GramSearch *search, GramPhase phase, const DecimalPair *start, const DecimalPair *step);

/**
 * @brief Gives back the points and the order of a search.
 *
 * @param[in,out] search The search [BORROWS].
 */
void gram_search_ended(GramSearch *search);

/**
 * @brief The point at an index of the search.
 *
 * @param[in]  search The search [BORROWS].
 * @param[in]  index  The index.
 * @param[out] point  The point [BORROWS].
 */
void gram_point_read(const GramSearch *search, embed_word index, GramPoint *point);

/** @brief A bracket of one Gram point: [low, high] and the index n. */
typedef struct
{
    DecimalPair low;  /**< The lower end. */
    DecimalPair high; /**< The upper end. */
    embed_i64 index;  /**< The index n. */
} GramBracket;

/**
 * @brief The index of each point of a round in the search, with a new record for each point that is new.
 *
 * @param[in,out] search  The search [BORROWS].
 * @param[in]     asked   The points of the round, repeats allowed [BORROWS].
 * @param[in]     count   How many.
 * @param[out]    indices The index of each point, count of them [BORROWS].
 */
void gram_interned(GramSearch *search, const DecimalPair *asked, embed_word count, embed_word *indices);

/**
 * @brief Decides the Gram index of each point, pass by pass, each pass reading the verdicts of the last.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     points The points, as indices, repeats allowed [BORROWS].
 * @param[in]     count  How many.
 */
void gram_sweep(GramSearch *search, const embed_word *points, embed_word count);

/**
 * @brief Up from the start. Each pass reads the indices at the ends of the open cells, and gates the next cells.
 *
 * @param[in,out] search The search [BORROWS].
 * @param[in]     height The height [BORROWS].
 * @param[out]    found  The brackets, in ascending order of index [BORROWS]. Allocated.
 * @return               How many brackets.
 */
embed_word gram_walk(GramSearch *search, const DecimalPair *height, GramBracket **found);

/**
 * @brief Cuts each bracket in half by the Gram index at its midpoint.
 *
 * @param[in,out] search   The search [BORROWS].
 * @param[in,out] brackets The brackets [BORROWS].
 * @param[in]     count    How many.
 */
void gram_cut(GramSearch *search, GramBracket *brackets, embed_word count);

#endif
