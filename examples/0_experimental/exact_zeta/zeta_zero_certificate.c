// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-025
/**
 * @file zeta_zero_certificate.c
 * @brief A counted zero of the Riemann zeta function, as a certificate that a second reader checks in one pass.
 *
 * @note The second reader does not repeat the search. The theorem of Proth gives a prime the same shape.
 * @note Run build_exact_zeta.sh certificate [low] [high], beside this file.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number
 *       theory, on its rail: it claims nothing about the Riemann hypothesis. It certifies the zeros that it reaches
 *       inside the boxes that it asks for, and stops there.
 * @note The two costs: exact_zeta_zeros.c counts a zero by a walk around a box, and sums the eighth turns of zeta.
 *       It splits an edge wherever a chord or a step verdict is not yet positive. That walk is a search: it decides
 *       for itself how deep to read each point and how far to subdivide. The search is the expensive half. The check
 *       of its answer is the cheap half, and this file keeps the two apart.
 * @note A certificate is the settled path, and for each of its points, the places and the N at which the routes
 *       agreed. It records where to read and how deep, never the value found. The checker reads each point once at
 *       that depth, and derives the eighth of a turn from the exact value again.
 * @note The checker confirms three things. The two routes agree. The turns close to a whole number of circles.
 *       Every chord and step verdict is positive. It reads no point twice, and subdivides nothing. The count follows
 *       from the turns.
 * @note Why the check is a proof: this is the division that the theorem of Proth draws for a prime N = k 2^n + 1.
 *       A witness a is hard to find, and proves nothing until a^((N-1)/2) == -1 settles it in one power.
 * @note The eighth turns are the eighth roots of unity. The turn from point to point is subtraction in that group,
 *       the same group as the twiddle table of a number theoretic transform. The article
 *       theory/theory/twiddle_constants_article.tex covers it, in its sections on the theorem of Proth and on the
 *       group law.
 * @note The sum of the turns is the winding. On a box symmetric about Re(s) = 1/2, a winding of one circle holds a
 *       zero on the line. The symmetry s -> 1 - conj(s) brings the mirror of a zero off the line into the same box
 *       (zeta_zero_symmetry.py, EXP-x-015).
 * @note The group law is not enough. The winding alone is the trap of the twiddle table in another form. A root of
 *       half the required order satisfies every relation among the entries of the table. Only the order test, two
 *       powers, catches it. Here, a path too coarse to resolve the turns can sum to a whole circle by luck, with no
 *       chord proved.
 * @note The chord and step verdicts are the order test. A chord holds the angle across an edge under a sixth of a
 *       turn. A step holds the motion under the size. Together they lift the sum from the group Z/8 to the
 *       integers. Prove the steps, then trust the count. The reverse is a fast wrong answer.
 * @note Positive control: the unit tiles from t = 14 to t = 26, edge to edge. Three of them hold one zero each, by
 *       certificate, against the published table of Odlyzko, and the rest hold none. The null: the four corners
 *       alone. Their winding is already one circle, and the checker refuses their chords.
 */
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "zeta_search.h"

#include "memoria_operor/memoria_operor.h"

/** @brief One entry of a certificate: a point, and the places and the cut at which to read it. */
typedef struct
{
    embed_word point; /**< The point, as an index into the store of points. */
    embed_i32 places; /**< The places. */
    embed_i64 n_sum;  /**< The cut N. */
} CertificateEntry;

/** @brief A certificate: entries in path order, with the midpoints in place. */
typedef struct
{
    CertificateEntry *entries; /**< The entries [OWNS]. */
    embed_word count;          /**< How many. */
} Certificate;

/** @brief The outcome of a check. */
typedef struct
{
    int agree;         /**< Whether the two routes agree at every point. */
    embed_i64 turns;   /**< The sum of the eighth turns. */
    embed_word edges;  /**< How many edges. */
    embed_word chords; /**< How many chord verdicts are positive. */
    embed_word steps;  /**< How many step verdicts are positive. */
    int whole;         /**< Whether the turns close to whole circles. */
    embed_i64 count;   /**< The count, where the turns close. */
    int verified;      /**< Whether every verdict holds. */
} CheckRecord;

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
static const char *truth(int value)
{
    return value ? "True" : "False";
}

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *certificate_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief The eighth of a turn that zeta sits in, from three signs, derived again from the exact value.
 *
 * @param[in] re The real part [BORROWS].
 * @param[in] im The imaginary part [BORROWS].
 * @return       The eighth. A zero sign gives a reading that the checker then refuses at the chord.
 */
static embed_i64 octant(const OriorExactInteger *re, const OriorExactInteger *im)
{
    OriorExactInteger size_re;
    OriorExactInteger size_im;
    z_abs(re, &size_re);
    z_abs(im, &size_im);
    const embed_i64 sign_re = re->sign;
    const embed_i64 sign_im = im->sign;
    const embed_i64 sign_size = z_cmp(&size_re, &size_im);
    const embed_i64 quadrant = (1 - sign_im) + ((1 - (sign_re * sign_im)) / 2);
    return (2 * quadrant) + ((((1 - sign_size) / 2) + quadrant) % 2);
}

/**
 * @brief A path with a midpoint in every edge.
 *
 * @param[in,out] store The store of points [BORROWS].
 * @param[in]     path  The path [BORROWS].
 * @param[out]    out   The refined path [BORROWS].
 */
static void refined(Steering *store, const PointList *path, PointList *out)
{
    // The midpoints and their indices last for this call alone: the temporary tier
    ZetaPoint *const middles = (ZetaPoint *)certificate_memory(platform_cell_taken(
        (path->count + 1u) * EMBED_SIZEOF(ZetaPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word *const indices = (embed_word *)certificate_memory(platform_cell_taken(
        (path->count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < path->count; at += 1u)
    {
        steering_middle(store, path->at[at], path->at[(at + 1u) % path->count], &middles[at]);
    }
    steering_interned(store, middles, path->count, indices);
    // Each edge gives its first end and its midpoint. The refined path outlasts this call: the persistent tier
    point_list_taken(out, 2u * path->count, PLATFORM_TIER_PERSISTENT);
    for (embed_word at = 0u; at < path->count; at += 1u)
    {
        point_list_push(out, path->at[at]);
        point_list_push(out, indices[at]);
    }
    platform_cell_released(indices, platform_place_g_program_owner);
    platform_cell_released(middles, platform_place_g_program_owner);
}

/**
 * @brief The search of exact_zeta_zeros.c, run once over a box, then the settled path and the depth of each point.
 *
 * @param[in]  box         The box [BORROWS].
 * @param[out] store       The steering, which also stores the points of the certificate [BORROWS].
 * @param[out] certificate The certificate, in path order with its midpoints [BORROWS].
 * @param[out] searched    How many values the search asked for [BORROWS].
 * @return                 The count.
 */
static embed_i64 certify(const ZetaBox *box, Steering *store, Certificate *certificate, embed_u64 *searched)
{
    steering_begin(store);
    // The one box lasts for this count alone: the temporary tier
    BoxList boxes;
    box_list_taken(&boxes, 1u, PLATFORM_TIER_TEMPORARY);
    box_list_push(&boxes, box);
    embed_i64 count = 0;
    steering_count(store, &boxes, &count);
    box_list_free(&boxes);
    PointList path;
    refined(store, &store->last_paths[0], &path);
    // The entries last in the certificate until the caller gives them back: the persistent tier
    certificate->entries = (CertificateEntry *)certificate_memory(platform_cell_taken(
        (path.count + 1u) * EMBED_SIZEOF(CertificateEntry), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    certificate->count = path.count;
    PointRecord kept;
    for (embed_word at = 0u; at < path.count; at += 1u)
    {
        steering_record(store, path.at[at], &kept);
        certificate->entries[at].point = path.at[at];
        certificate->entries[at].places = kept.places;
        certificate->entries[at].n_sum = kept.n_sum;
    }
    point_list_free(&path);
    *searched = store->asked;
    return count;
}

/** @brief One reading of a point in a check. */
typedef struct
{
    embed_word point;           /**< The point. */
    embed_i32 places;           /**< The places. */
    OriorExactInteger value[4]; /**< Re, Im, Re', Im'. */
} CheckReading;

/**
 * @brief One pass over the certificate, with no search.
 *
 * @param[in] store       The store of points [BORROWS].
 * @param[in] certificate The certificate [BORROWS].
 * @return                The record of the check.
 * @note The check reads each point once at its recorded depth, derives its octant again, and counts the three
 *       verdicts.
 */
static CheckRecord check(const Steering *store, const Certificate *certificate)
{
    CheckRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    record.agree = 1;
    const embed_word edges = certificate->count;
    CheckReading *const reads = (CheckReading *)certificate_memory(platform_cell_taken(
        (edges + 1u) * EMBED_SIZEOF(CheckReading), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < edges; at += 1u)
    {
        const CertificateEntry *const entry = &certificate->entries[at];
        OriorExactInteger values[8];
        PointRecord kept;
        steering_record(store, entry->point, &kept);
        zeta_routes(&kept.point, entry->places, entry->n_sum, 1, values);
        record.agree =
            record.agree && orior_exact_equal(&values[0], &values[4]) && orior_exact_equal(&values[1], &values[5]);
        reads[at].point = entry->point;
        reads[at].places = entry->places;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = reads[at].value, .src = values,
                   .bytes = EMBED_SIZEOF(reads[at].value));
    }
    record.edges = edges;
    for (embed_word at = 0u; at < edges; at += 1u)
    {
        const CheckReading *const near = &reads[at];
        const CheckReading *const far = &reads[(at + 1u) % edges];
        const embed_i64 difference =
            octant(&far->value[0], &far->value[1]) - octant(&near->value[0], &near->value[1]) + 4;
        record.turns += (((difference % 8) + 8) % 8) - 4;
        OriorExactInteger near_size;
        OriorExactInteger far_size;
        OriorExactInteger product;
        z_mul(&near->value[0], &near->value[0], &near_size);
        z_mul(&near->value[1], &near->value[1], &product);
        z_add(&near_size, &product, &near_size);
        z_mul(&far->value[0], &far->value[0], &far_size);
        z_mul(&far->value[1], &far->value[1], &product);
        z_add(&far_size, &product, &far_size);
        const OriorExactInteger *const smaller = (z_cmp(&near_size, &far_size) <= 0) ? &near_size : &far_size;
        OriorExactInteger across;
        OriorExactInteger part;
        z_sub(&far->value[0], &near->value[0], &part);
        z_mul(&part, &part, &across);
        z_sub(&far->value[1], &near->value[1], &part);
        z_mul(&part, &part, &part);
        z_add(&across, &part, &across);
        record.chords += ((z_cmp(smaller, &across) > 0) && (far->places == near->places)) ? 1u : 0u;
        DecimalPair run_sigma;
        DecimalPair run_t;
        PointRecord near_record;
        PointRecord far_record;
        steering_record(store, near->point, &near_record);
        steering_record(store, far->point, &far_record);
        pair_minus(&far_record.point.sigma, &near_record.point.sigma, &run_sigma);
        pair_minus(&far_record.point.t, &near_record.point.t, &run_t);
        OriorExactInteger run_re;
        OriorExactInteger run_im;
        const embed_i32 run_places = pair_common(&run_sigma, &run_t, &run_re, &run_im);
        OriorExactInteger span;
        z_mul(&run_re, &run_re, &span);
        z_mul(&run_im, &run_im, &product);
        z_add(&span, &product, &span);
        OriorExactInteger unit;
        z_ten_to(2 * run_places, &unit);
        OriorExactInteger left;
        OriorExactInteger right;
        z_mul(&near_size, &unit, &left);
        z_mul(&near->value[2], &near->value[2], &right);
        z_mul(&near->value[3], &near->value[3], &product);
        z_add(&right, &product, &right);
        z_mul(&right, &span, &right);
        const int step_near = z_cmp(&left, &right);
        z_mul(&far_size, &unit, &left);
        z_mul(&far->value[2], &far->value[2], &right);
        z_mul(&far->value[3], &far->value[3], &product);
        z_add(&right, &product, &right);
        z_mul(&right, &span, &right);
        const int step_far = z_cmp(&left, &right);
        record.steps += ((step_near > 0) && (step_far > 0)) ? 1u : 0u;
    }
    platform_cell_released(reads, platform_place_g_program_owner);
    record.whole = (((record.turns % 8) + 8) % 8) == 0;
    record.count = (record.turns >= 0) ? (record.turns / 8) : -((-record.turns + 7) / 8);
    record.verified = record.agree && record.whole && (record.chords == edges) && (record.steps == edges);
    return record;
}

/**
 * @brief A path around a box, refined a fixed number of times, every point at the same depth. No search.
 *
 * @param[in,out] store       The store of points [BORROWS].
 * @param[in]     box         The box [BORROWS].
 * @param[in]     refinements How many times to halve each edge.
 * @param[in]     places      The places of every point.
 * @param[in]     n_sum       The cut of every point.
 * @param[out]    certificate The certificate [BORROWS].
 */
static void fixed_depth(Steering *store, const ZetaBox *box, int refinements, embed_i32 places, embed_i64 n_sum,
                        Certificate *certificate)
{
    ZetaPoint corners[4];
    box_corners(box, corners);
    embed_word indices[4];
    steering_interned(store, corners, 4u, indices);
    // The path outlasts each refinement that reads it: the persistent tier
    PointList path;
    point_list_taken(&path, 4u, PLATFORM_TIER_PERSISTENT);
    for (unsigned corner = 0u; corner < 4u; corner += 1u)
    {
        point_list_push(&path, indices[corner]);
    }
    for (int pass = 0; pass < refinements; pass += 1)
    {
        PointList finer;
        refined(store, &path, &finer);
        point_list_free(&path);
        path = finer;
    }
    // The entries last in the certificate until the caller gives them back: the persistent tier
    certificate->entries = (CertificateEntry *)certificate_memory(platform_cell_taken(
        (path.count + 1u) * EMBED_SIZEOF(CertificateEntry), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    certificate->count = path.count;
    for (embed_word at = 0u; at < path.count; at += 1u)
    {
        certificate->entries[at].point = path.at[at];
        certificate->entries[at].places = places;
        certificate->entries[at].n_sum = n_sum;
    }
    point_list_free(&path);
}

/**
 * @brief A unit box from t = floor to t = floor + 1, symmetric about Re(s) = 1/2.
 *
 * @param[out] box   The box [BORROWS].
 * @param[in]  floor The lower t, a whole number.
 */
static void unit_box(ZetaBox *box, embed_i64 floor)
{
    pair_small(0, 0, &box->left);
    pair_small(1, 0, &box->right);
    pair_small(floor, 0, &box->low);
    pair_small(floor + 1, 0, &box->high);
}

/**
 * @brief Section one: every unit tile from t = low to t = high, searched once and checked in one pass.
 *
 * @param[in] out  The stream [BORROWS].
 * @param[in] low  The lower t.
 * @param[in] high The upper t.
 * @return         1 where every tile passes, and the count matches the table where the table covers the span.
 */
static int report_line(PlatformFile *out, embed_i64 low, embed_i64 high)
{
    {
        mmgr_line_put(platform_file_line(out), "  the line: every unit tile from t = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)low);
        mmgr_line_put(platform_file_line(out), " to t = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)high);
        mmgr_line_put(platform_file_line(out), " searched once and checked in one pass\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "tile", 20u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "count", 6u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "turns", 7u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "searched", 9u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "checked", 8u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "verdict");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    int all_pass = 1;
    embed_i64 total = 0;
    // The queue of tiles lasts for this call alone: the temporary tier
    BoxList pending;
    box_list_taken(&pending, (high > low) ? (embed_word)(high - low) : 0u, PLATFORM_TIER_TEMPORARY);
    for (embed_i64 floor = low; floor < high; floor += 1)
    {
        ZetaBox box;
        unit_box(&box, floor);
        box_list_push(&pending, &box);
    }
    embed_word next = 0u;
    while (next < pending.count)
    {
        const ZetaBox box = pending.boxes[next];
        next += 1u;
        Steering store;
        Certificate certificate;
        embed_u64 searched = 0u;
        const embed_i64 count = certify(&box, &store, &certificate, &searched);
        if (count > 1)
        {
            // The halves go to the front of the queue, before every box not yet read.
            DecimalPair centre;
            pair_middle(&box.low, &box.high, &centre);
            ZetaBox halves[2] = {box, box};
            halves[0].high = centre;
            halves[1].low = centre;
            // The two halves and every box not yet read
            BoxList reordered;
            box_list_taken(&reordered, 2u + (pending.count - next), PLATFORM_TIER_TEMPORARY);
            box_list_push(&reordered, &halves[0]);
            box_list_push(&reordered, &halves[1]);
            for (embed_word at = next; at < pending.count; at += 1u)
            {
                box_list_push(&reordered, &pending.boxes[at]);
            }
            box_list_free(&pending);
            pending = reordered;
            next = 0u;
            platform_cell_released(certificate.entries, platform_place_g_program_owner);
            steering_free(&store);
            continue;
        }
        const CheckRecord record = check(&store, &certificate);
        const int single = record.verified && (record.count == count);
        all_pass = all_pass && single;
        total += count;
        const char *const verdict = single ? ((count == 0) ? "no zero" : "one zero on the line") : "FAIL";
        char low_text[64];
        char high_text[64];
        pair_text(&box.low, 3, low_text, EMBED_SIZEOF(low_text));
        pair_text(&box.high, 3, high_text, EMBED_SIZEOF(high_text));
        {
            mmgr_line_put(platform_file_line(out), "  [");
            mmgr_line_put(platform_file_line(out), low_text);
            mmgr_line_put(platform_file_line(out), ", ");
            mmgr_line_put(platform_file_line(out), high_text);
            mmgr_line_put(platform_file_line(out), "]   ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)count);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 6u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)record.turns);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 7u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)searched), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 9u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)certificate.count), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 8u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), verdict);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_cell_released(certificate.entries, platform_place_g_program_owner);
        steering_free(&store);
    }
    box_list_free(&pending);
    DecimalPair lower;
    DecimalPair upper;
    pair_small(low, 0, &lower);
    pair_small(high, 0, &upper);
    embed_i64 published = 0;
    for (embed_word at = 0u; at < 40u; at += 1u)
    {
        DecimalPair ordinate;
        pair_units(ZETA_PUBLISHED_ZEROS[at], &ordinate);
        published += (pair_below(&lower, &ordinate) && pair_below(&ordinate, &upper)) ? 1 : 0;
    }
    DecimalPair last;
    pair_units(ZETA_PUBLISHED_ZEROS[39], &last);
    const int covered = pair_below(&upper, &last);
    const int matches = !covered || (total == published);
    {
        mmgr_line_put(platform_file_line(out), "\n  ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)total);
        mmgr_line_put(platform_file_line(out), " zeros certified in [");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)low);
        mmgr_line_put(platform_file_line(out), ", ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)high);
        mmgr_line_put(platform_file_line(out), "]; the published table holds ");
    }
    if (covered)
    {
        mmgr_line_decimal_signed(platform_file_line(out), (long long)published);
        mmgr_line_put(platform_file_line(out), " there.\n");
    }
    else
    {
        platform_file_text_put("too few ordinates to say there.\n", out);
    }
    platform_file_text_put(
        "  each tile is symmetric about Re(s) = 1/2, where a winding of one circle holds a zero on the\n", out);
    platform_file_text_put(
        "  line (zeta_zero_symmetry.py) and a winding of none holds no zero. the tiles meet edge to\n", out);
    platform_file_text_put("  edge and every one is checked; no part of the span is read by trust.\n\n", out);
    return all_pass && matches;
}

/**
 * @brief Section two: the checker refuses an understated depth, and the certificate carries nothing to fiddle.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where the searched certificate passes and the shallow one fails.
 */
static int report_rejection(PlatformFile *out)
{
    platform_file_text_put("  rejection: a certificate that understates its depth cannot pass\n", out);
    DecimalPair ordinate;
    pair_units(ZETA_PUBLISHED_ZEROS[2], &ordinate);
    OriorExactInteger whole;
    OriorExactInteger under;
    z_ten_to(ordinate.places, &under);
    z_floor_div(&ordinate.numerator, &under, &whole);
    ZetaBox box;
    unit_box(&box, z_small(&whole));
    Steering store;
    Certificate certificate;
    embed_u64 searched = 0u;
    (void)certify(&box, &store, &certificate, &searched);
    const CheckRecord record = check(&store, &certificate);
    Certificate shallow;
    shallow.count = certificate.count;
    shallow.entries = (CertificateEntry *)certificate_memory(
        platform_cell_taken((shallow.count + 1u) * EMBED_SIZEOF(CertificateEntry), platform_place_g_program_owner,
                            PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < shallow.count; at += 1u)
    {
        shallow.entries[at].point = certificate.entries[at].point;
        shallow.entries[at].places = 1;
        shallow.entries[at].n_sum = 1;
    }
    const CheckRecord shallow_record = check(&store, &shallow);
    char ordinate_text[64];
    pair_text(&ordinate, 3, ordinate_text, EMBED_SIZEOF(ordinate_text));
    {
        mmgr_line_put(platform_file_line(out), "  box around ");
        mmgr_line_put(platform_file_line(out), ordinate_text);
        mmgr_line_put(platform_file_line(out), " at its searched depth: routes agree ");
        mmgr_line_put(platform_file_line(out), truth(record.agree));
        mmgr_line_put(platform_file_line(out), ", verified ");
        mmgr_line_put(platform_file_line(out), truth(record.verified));
        mmgr_line_put(platform_file_line(out), " (count ");
    }
    if (record.whole)
    {
        mmgr_line_decimal_signed(platform_file_line(out), (long long)record.count);
        mmgr_line_put(platform_file_line(out), ")\n");
    }
    else
    {
        platform_file_text_put("None)\n", out);
    }
    {
        mmgr_line_put(platform_file_line(out), "  the same points forced to 1 place and N = 1: routes agree ");
        mmgr_line_put(platform_file_line(out), truth(shallow_record.agree));
        mmgr_line_put(platform_file_line(out), ", verified ");
        mmgr_line_put(platform_file_line(out), truth(shallow_record.verified));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put(
        "\n  a check that cannot fail is not a check. this one fails on a depth that cannot sign the\n", out);
    platform_file_text_put(
        "  value, caught by the two routes drawing apart. the certificate records only where to read\n", out);
    platform_file_text_put(
        "  and how deep, never the value found. a fiddled reading has nothing to fiddle: the checker\n", out);
    platform_file_text_put("  re-derives every octant from zeta itself.\n\n", out);
    platform_cell_released(shallow.entries, platform_place_g_program_owner);
    platform_cell_released(certificate.entries, platform_place_g_program_owner);
    steering_free(&store);
    return !shallow_record.verified && record.verified;
}

/**
 * @brief Section three: the winding closes on a path too coarse to prove, and the chords catch it.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where the corners fail, and the searched path passes with a count of one.
 */
static int report_floor(PlatformFile *out)
{
    platform_file_text_put("  floor: the winding alone closes to one circle before any chord is proved\n", out);
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "path around [14, 15]", 24u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "turns", 7u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "chords+", 10u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "steps+", 10u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "verdict");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    ZetaBox box;
    unit_box(&box, 14);
    static const char *const names[3] = {"4 corners", "8 points", "16 points"};
    int four_corner_verified = 0;
    for (int refinements = 0; refinements < 3; refinements += 1)
    {
        Steering store;
        steering_begin(&store);
        Certificate certificate;
        fixed_depth(&store, &box, refinements, 6, 4, &certificate);
        const CheckRecord record = check(&store, &certificate);
        if (refinements == 0)
        {
            four_corner_verified = record.verified;
        }
        char chords[32];
        char steps[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(chords, EMBED_SIZEOF(chords));
            mmgr_line_decimal(&buffer_line, (unsigned long long)record.chords, 1u);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_decimal(&buffer_line, (unsigned long long)record.edges, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(steps, EMBED_SIZEOF(steps));
            mmgr_line_decimal(&buffer_line, (unsigned long long)record.steps, 1u);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_decimal(&buffer_line, (unsigned long long)record.edges, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            mmgr_line_put(platform_file_line(out), "  ");
            mmgr_line_put_columns(platform_file_line(out), names[refinements], 24u);
            mmgr_line_put(platform_file_line(out), " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)record.turns);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 7u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put_columns(platform_file_line(out), chords, 10u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put_columns(platform_file_line(out), steps, 10u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), "winding only, unproved");
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_cell_released(certificate.entries, platform_place_g_program_owner);
        steering_free(&store);
    }
    Steering store;
    Certificate certificate;
    embed_u64 searched = 0u;
    (void)certify(&box, &store, &certificate, &searched);
    const CheckRecord record = check(&store, &certificate);
    char chords[32];
    char steps[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(chords, EMBED_SIZEOF(chords));
        mmgr_line_decimal(&buffer_line, (unsigned long long)record.chords, 1u);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_decimal(&buffer_line, (unsigned long long)record.edges, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(steps, EMBED_SIZEOF(steps));
        mmgr_line_decimal(&buffer_line, (unsigned long long)record.steps, 1u);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_decimal(&buffer_line, (unsigned long long)record.edges, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "searched and settled", 24u);
        mmgr_line_put(platform_file_line(out), " ");
        {
            char linea_piece[24u];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            const embed_i64 linea_value = (embed_i64)((long long)record.turns);
            mmgr_line_decimal_signed(&linea_piece_line, linea_value);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(platform_file_line(out), linea_piece, 7u);
        }
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), chords, 10u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), steps, 10u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), record.verified ? "certificate" : "FAIL");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put(
        "\n  the four corners already wind one circle, the group law satisfied, and no chord holds: a\n", out);
    platform_file_text_put("  half turn at a corner hides its direction from the two ends. only the chord and step\n",
                           out);
    platform_file_text_put(
        "  verdicts, the order test of the twiddle table, separate a proved count from a lucky one.\n", out);
    platform_cell_released(certificate.entries, platform_place_g_program_owner);
    steering_free(&store);
    return !four_corner_verified && record.verified && record.whole && (record.count == 1);
}

int program_main(int argument_count, char **arguments)
{
    PlatformFile *const out = platform_file_output();
    const embed_i64 low = (argument_count > 1) ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg,
                                                                       .src = arguments[1], .end = EMBED_NULL)
                                               : 14;
    const embed_i64 high = (argument_count > 2) ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg,
                                                                        .src = arguments[2], .end = EMBED_NULL)
                                                : 26;
    platform_file_text_put(
        "  the zero certificate: a counted zero checked in one pass, the shape Proth gives a prime\n", out);
    platform_file_text_put("  it claims nothing about the Riemann hypothesis; it certifies the zeros it reaches\n\n",
                           out);
    const int line = report_line(out, low, high);
    const int rejection = report_rejection(out);
    const int floor_test = report_floor(out);
    platform_file_flush(out);
    return (line && rejection && floor_test) ? 0 : 1;
}
