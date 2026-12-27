// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-033
/**
 * @file exact_zeta_demon.c
 * @brief The arms of the demon over the zeros that the machine of Turing certifies, in exact integers.
 *
 * @note The arms are the permutation of identity against null, run on the curves that the zeros draw.
 *
 * @note Each cell runs once on the device with every point listed, with its theta / pi less and more its bound, the
 *       listing word 3. A zero lies between two certified points of opposite sign.
 * @note theta / pi rises. Its u = theta / pi + 1 lies between the theta / pi of the first point less its bound and
 *       that of the second more its bound, plus 1. That is an exact interval of integers at 2^-62.
 * @note A close pair with no point between shows where |Z| dips and keeps its sign. The code lists it again 64 times
 *       finer by pairs with the same brackets. The zeros placed must number the difference of N between two F. The
 *       method of Turing certifies N, or the caller gives it where a run of the machine closes over them.
 * @note Each pair of zeros within 8 has its difference as the interval that the two intervals of the zeros give. Each
 *       eighth of u counts its pairs whose interval lies in it, and those whose interval meets it and another.
 * @note Those verdicts steer. A zero in a pair that meets two eighths lists again 16 times finer between its two
 *       certified points. The code lists it by pairs with the brackets. It takes the interval about its one change of
 *       sign there, for up to three rounds. A zero whose two points are in different cells keeps its interval.
 * @note Run build_exact_zeta.sh demon <binary> <first> <last> [extra] [N at the F of first] [N at the F of last],
 *       beside this file.
 * @note Each zero is at the midpoint of its interval, an integer at 2^-64. The code reads every curve from those
 *       integers with no rounding. S between zeros is n - u at the midpoint of the n-th zero and the next.
 * @note The curves are the correlation of S over k zeros, and the pull of S back each zero. They are also the
 *       correlation of the gaps with their neighbors. They are also the number variance of windows of L on u, from
 *       windows that start every half unit. They are also the pair counts: every pair of zeros within 8 of each other,
 *       by eighths.
 * @note The arms: the permutation of identity against null, 31 draws an arm. Arm a shuffles the order of the gaps,
 *       with every gap kept. Arm b shuffles them within each run of 64 gaps, which keeps S at every 64th zero.
 * @note A point of a curve is above background where no draw reaches it. Then the real value is past the value of every
 *       draw on one side. Its reach is the fewer of the draws at or above it and at or below it. The verdict is whether
 *       the reach is 0.
 * @note The code marks a bin of a pair count where no draw reaches any count that the intervals allow. The code
 *       chooses no number. The permutation of identity gives back every real value, and every draw keeps the gaps of
 *       each run. The code checks both.
 * @note It sits in 0_experimental, and is an entry in the workbook of analytic number theory, on its rail. It proves
 *       nothing. It reads which curves of the zeros their gaps alone draw, and which only their order draws.
 */
#include "../../../includes/base/error_frame/error_note.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_machine.h"
#include "zeta_shuffle.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The draws of each arm, the lags, and the bits by which a dip and a narrowing list finer. */
#define DRAWS 31
#define LAGS 48
#define FINER 6
#define DIPS 200
#define NARROW 4

/** @brief The lengths of the windows, in units of u. */
#define LENGTH_COUNT 9
static const embed_i64 LENGTHS[LENGTH_COUNT] = {1, 2, 4, 8, 16, 32, 64, 128, 256};

/** @brief The reach of the pairs, their bins a unit, the run of arm b, and the rounds of the narrowing. */
#define REACH 8
#define BINS 8
#define BLOCK 64
#define ROUNDS 3

/** @brief The seed of the draws. */
#define DEMON_SEED 20261004u

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *demon_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief num / den in decimal, cut toward zero at the places, for the page alone.
 *
 * @param[in]  num      The numerator [BORROWS].
 * @param[in]  den      The denominator [BORROWS].
 * @param[in]  places   The places.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
static void show(const OriorExactInteger *num, const OriorExactInteger *den, int places, char *text,
                 embed_word capacity)
{
    const int negative = ((num->sign < 0) != (den->sign < 0)) && (num->sign != 0);
    OriorExactInteger top;
    OriorExactInteger under;
    z_abs(num, &top);
    z_abs(den, &under);
    zeta_require(orior_exact_scale_by_ten(&top, (embed_u32)places), "scale");
    z_floor_div(&top, &under, &top);
    DecimalPair pair;
    pair.numerator = top;
    pair.places = places;
    text[0] = '-';
    const embed_word skip = negative ? 1u : 0u;
    pair_text(&pair, places, text + skip, capacity - skip);
}

/**
 * @brief num / den for machine integers, shown.
 *
 * @param[in]  num      The numerator.
 * @param[in]  den      The denominator.
 * @param[in]  places   The places.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
static void show_small(embed_i64 num, embed_i64 den, int places, char *text, embed_word capacity)
{
    OriorExactInteger top;
    OriorExactInteger under;
    z_set(&top, num);
    z_set(&under, den);
    show(&top, &under, places, text, capacity);
}

/** @brief A listed point: its cell, its lane, its certified sign, Z, and theta / pi less and more its bound. */
typedef struct
{
    embed_i64 nu;           /**< The cell. */
    embed_i64 lane_index;   /**< The lane. */
    int sign;               /**< The certified sign. */
    OriorExactInteger z;    /**< Z. */
    OriorExactInteger low;  /**< theta / pi less its bound. */
    OriorExactInteger high; /**< theta / pi more its bound. */
} BracketedPoint;

/** @brief A zero: its interval of u at 2^-62, and the cell, lattice and two lanes of the certified points about it. */
typedef struct
{
    OriorExactInteger low;  /**< The lower end. */
    OriorExactInteger high; /**< The upper end. */
    embed_i64 nu;           /**< The cell. */
    embed_i64 p;            /**< The lattice, or -1 where the two points are in different cells. */
    embed_i64 ja;           /**< The lane of the first point. */
    embed_i64 jb;           /**< The lane of the second point. */
} ZeroRecord;

/**
 * @brief Every listed point of the cells, in order.
 *
 * @param[in]  binary    The device program [BORROWS].
 * @param[in]  constants The constants [BORROWS].
 * @param[in]  first     The first cell.
 * @param[in]  last      The last cell.
 * @param[in]  extra     The steps finer than four points a zero.
 * @param[out] cells     The cells, by nu [BORROWS].
 * @param[out] points    The points [BORROWS]. Allocated.
 * @return               How many.
 */
static embed_word bracketed_points(const char *binary, const TuringConstants *constants, embed_i64 first,
                                   embed_i64 last, embed_i64 extra, TuringCell *cells, BracketedPoint **points)
{
    // Each cell runs, and the first walk counts the points of its listing. The second walk takes the table once at
    // their sum
    embed_word capacity = 0u;
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        const embed_i64 p = turing_lattice(nu, 4) + extra;
        OriorExactInteger bound;
        turing_run_cell(binary, constants, nu, p, TURING_TRANSFORM, 0, 3, &cells[nu], &bound);
        embed_word size = 0u;
        embed_word listed = 0u;
        platform_cell_released(turing_listing_read(cells[nu].path, &size, &listed), platform_place_g_program_owner);
        capacity += listed;
    }
    embed_word count = 0u;
    // The points last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    *points = (BracketedPoint *)demon_memory(platform_cell_taken(
        (capacity + 1u) * EMBED_SIZEOF(BracketedPoint), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        embed_word size = 0u;
        embed_word listed = 0u;
        char *const text = turing_listing_read(cells[nu].path, &size, &listed);
        embed_i64 lane_index = 0;
        embed_word at = 0u;
        for (char *line = turing_listing_line(text, size, &at); line != EMBED_NULL;
             line = turing_listing_line(text, size, &at))
        {
            if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "point", .ci = EMBED_FALSE))
            {
                continue;
            }
            char *words[16];
            embed_word found = 0u;
            // each word of the line after its tag, a terminator written past each as the walk reaches it
            char *cursor = line + 5;
            while (found < 16u)
            {
                cursor += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = cursor, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = " \r\n");
                if (*cursor == '\0')
                {
                    break;
                }
                words[found] = cursor;
                found += 1u;
                cursor += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = cursor,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \r\n");
                if (*cursor != '\0')
                {
                    *cursor = '\0';
                    cursor += 1;
                }
            }
            if (found < 7u)
            {
                continue;
            }
            BracketedPoint *const point = &(*points)[count];
            point->nu = nu;
            point->lane_index = lane_index;
            OriorExactInteger value;
            turing_parse_hex(words[0], &value);
            point->sign = (int)z_small(&value);
            turing_parse_hex(words[2], &point->z);
            turing_parse_hex(words[5], &point->low);
            turing_parse_hex(words[6], &point->high);
            count += 1u;
            lane_index += 1;
        }
        platform_cell_released(text, platform_place_g_program_owner);
        (void)platform_file_removed(cells[nu].path);
    }
    return count;
}

/** @brief A dip: the size of Z and its point. */
typedef struct
{
    OriorExactInteger size; /**< |Z|. */
    embed_word at;          /**< The point. */
} ExactDip;

/**
 * @brief Orders two dips by |Z|, then by point.
 *
 * @param[in] left  First dip [BORROWS].
 * @param[in] right Second dip [BORROWS].
 * @return          -1, 0 or 1.
 */
static int dip_order(const void *left, const void *right)
{
    const ExactDip *const a = (const ExactDip *)left;
    const ExactDip *const b = (const ExactDip *)right;
    const int order = z_cmp(&a->size, &b->size);
    if (order != 0)
    {
        return order;
    }
    return (a->at < b->at) ? -1 : ((a->at > b->at) ? 1 : 0);
}

/**
 * @brief Orders two zeros by their lower end, then by their upper end.
 *
 * @param[in] left  First zero [BORROWS].
 * @param[in] right Second zero [BORROWS].
 * @return          -1, 0 or 1.
 */
static int record_order(const void *left, const void *right)
{
    const ZeroRecord *const a = (const ZeroRecord *)left;
    const ZeroRecord *const b = (const ZeroRecord *)right;
    const int order = z_cmp(&a->low, &b->low);
    return (order != 0) ? order : z_cmp(&a->high, &b->high);
}

/**
 * @brief Each zero between two points, until they number the count wanted.
 *
 * @note The zeros come at every change of certified sign. Then they come in the deepest dips that keep their sign,
 *       listed again finer.
 *
 * @param[in]  binary    The device program [BORROWS].
 * @param[in]  constants The constants [BORROWS].
 * @param[in]  points    The points [BORROWS].
 * @param[in]  start     The first point.
 * @param[in]  end       The last point.
 * @param[in]  wanted    The count wanted.
 * @param[in]  extra     The steps finer than four points a zero.
 * @param[out] records   The zeros, in order [BORROWS]. Allocated.
 * @param[out] failed    The failed host checks [BORROWS].
 * @return               How many.
 */
static embed_word zero_records(const char *binary, const TuringConstants *constants, const BracketedPoint *points,
                               embed_word start, embed_word end, embed_i64 wanted, embed_i64 extra,
                               ZeroRecord **records, embed_i64 *failed)
{
    OriorExactInteger one;
    z_two_to(TURING_SCALE_BITS, &one);
    // The crossings number at most the points' span. Each of at most DIPS dips adds fewer zeros than its finer points
    const embed_word capacity = (end - start) + ((embed_word)DIPS * ((embed_word)2 << FINER)) + 1u;
    // The records last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    *records = (ZeroRecord *)demon_memory(platform_cell_taken(
        capacity * EMBED_SIZEOF(ZeroRecord), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    embed_word count = 0u;
    embed_i64 previous = -1;
    for (embed_word i = start; i <= end; i += 1u)
    {
        if (points[i].sign == 0)
        {
            continue;
        }
        if ((previous >= 0) && (points[previous].sign != points[i].sign))
        {
            const BracketedPoint *const a = &points[previous];
            const BracketedPoint *const b = &points[i];
            ZeroRecord *const record = &(*records)[count];
            z_add(&a->low, &one, &record->low);
            z_add(&b->high, &one, &record->high);
            record->nu = a->nu;
            record->p = (a->nu == b->nu) ? (turing_lattice(a->nu, 4) + extra) : -1;
            record->ja = a->lane_index;
            record->jb = b->lane_index;
            count += 1u;
        }
        // The index of a point fits a machine integer.
        previous = (embed_i64)i;
    }
    const embed_word crossings = count;
    ExactDip *const dips = (ExactDip *)demon_memory(platform_cell_taken(
        ((end - start) + 1u) * EMBED_SIZEOF(ExactDip), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word dip_count = 0u;
    for (embed_word i = start + 1u; i < end; i += 1u)
    {
        const int before = points[i - 1u].z.sign > 0;
        const int here = points[i].z.sign > 0;
        const int after = points[i + 1u].z.sign > 0;
        OriorExactInteger size;
        OriorExactInteger left;
        OriorExactInteger right;
        z_abs(&points[i].z, &size);
        z_abs(&points[i - 1u].z, &left);
        z_abs(&points[i + 1u].z, &right);
        if ((before == here) && (here == after) && (z_cmp(&size, &left) < 0) && (z_cmp(&size, &right) < 0))
        {
            dips[dip_count].size = size;
            dips[dip_count].at = i;
            dip_count += 1u;
        }
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(dip_count) * (EMBED_SIZEOF(ExactDip)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = dips, .bytes = EMBED_SIZEOF(ExactDip), .scratch = sort_scratch,
                         .count = dip_count, .order = dip_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    embed_word added = 0u;
    embed_i64 listed = 0;
    *failed = 0;
    for (embed_word at = 0u; (at < dip_count) && (at < DIPS); at += 1u)
    {
        // The counts of zeros fit a machine integer.
        if ((embed_i64)count >= wanted)
        {
            break;
        }
        const BracketedPoint *const point = &points[dips[at].at];
        const embed_i64 p = turing_lattice(point->nu, 4) + extra;
        if ((point->lane_index == 0) || ((point->lane_index + 1) >= ((embed_i64)1 << p)))
        {
            continue;
        }
        const embed_word total = (embed_word)2 << FINER;
        embed_i64 *const js = (embed_i64 *)demon_memory(platform_cell_taken(
            total * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word k = 0u; k < total; k += 1u)
        {
            // k is below 128.
            js[k] = ((point->lane_index - 1) << FINER) + (embed_i64)k;
        }
        TuringPoint *const rows = (TuringPoint *)demon_memory(platform_cell_cleared(
            total, EMBED_SIZEOF(TuringPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        *failed += turing_run_points(binary, constants, point->nu, p + FINER, js, total, 1, rows);
        listed += 1;
        embed_i64 last = -1;
        for (embed_word k = 0u; k < total; k += 1u)
        {
            if (rows[k].sign.sign == 0)
            {
                continue;
            }
            if ((last >= 0) && !orior_exact_equal(&rows[last].sign, &rows[k].sign))
            {
                ZeroRecord *const record = &(*records)[count];
                z_add(&rows[last].extra[0], &one, &record->low);
                z_add(&rows[k].extra[1], &one, &record->high);
                record->nu = point->nu;
                record->p = p + FINER;
                record->ja = js[last];
                record->jb = js[k];
                count += 1u;
                added += 1u;
            }
            // k is below 128.
            last = (embed_i64)k;
        }
        platform_cell_released(rows, platform_place_g_program_owner);
        platform_cell_released(js, platform_place_g_program_owner);
    }
    platform_cell_released(dips, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  zeros at a change of certified sign ");
        mmgr_line_decimal(output_line, (unsigned long long)crossings, 1u);
        mmgr_line_put(output_line, ", dips listed again ");
        mmgr_line_decimal_signed(output_line, (long long)listed);
        mmgr_line_put(output_line, ", zeros found in them ");
        mmgr_line_decimal(output_line, (unsigned long long)added, 1u);
        mmgr_line_put(output_line, ", host checks failed ");
        mmgr_line_decimal_signed(output_line, (long long)*failed);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(count) * (EMBED_SIZEOF(ZeroRecord)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = *records, .bytes = EMBED_SIZEOF(ZeroRecord),
                         .scratch = sort_scratch, .count = count, .order = record_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    return count;
}

/**
 * @brief The zeros in the list again 2^4 times finer between their two certified points, by pairs with the brackets.
 *
 * @param[in]     binary    The device program [BORROWS].
 * @param[in]     constants The constants [BORROWS].
 * @param[in,out] records   The zeros [BORROWS].
 * @param[in]     which     The zeros to narrow, ascending [BORROWS].
 * @param[in]     count     How many.
 * @param[out]    failed    The failed host checks [BORROWS].
 * @return                  How many kept their interval.
 * @note Each takes the interval between the certified points about its one change of sign there. A zero whose two
 *       points are in different cells, or whose finer points change sign other than once, keeps its interval.
 */
static embed_i64 narrowed(const char *binary, const TuringConstants *constants, ZeroRecord *records,
                          const embed_word *which, embed_word count, embed_i64 *failed)
{
    OriorExactInteger one;
    z_two_to(TURING_SCALE_BITS, &one);
    *failed = 0;
    embed_i64 retained = 0;
    unsigned char *const grouped = (unsigned char *)demon_memory(
        platform_cell_cleared(count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    // The original records stay as the source of every group, as the list of Python keeps them.
    ZeroRecord *const before = (ZeroRecord *)demon_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(ZeroRecord), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        before[at] = records[which[at]];
    }
    for (embed_word lead = 0u; lead < count; lead += 1u)
    {
        if (grouped[lead] || (before[lead].p < 0))
        {
            continue;
        }
        const embed_i64 nu = before[lead].nu;
        const embed_i64 p = before[lead].p;
        embed_word total = 0u;
        for (embed_word at = lead; at < count; at += 1u)
        {
            if ((before[at].p == p) && (before[at].nu == nu))
            {
                total += (embed_word)(((before[at].jb - before[at].ja) << NARROW) + 1);
            }
        }
        embed_i64 *const js = (embed_i64 *)demon_memory(platform_cell_taken(
            (total + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const members = (embed_word *)demon_memory(platform_cell_taken(
            (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const starts = (embed_word *)demon_memory(platform_cell_taken(
            (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const spans = (embed_word *)demon_memory(platform_cell_taken(
            (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word member_count = 0u;
        embed_word filled = 0u;
        for (embed_word at = lead; at < count; at += 1u)
        {
            if ((before[at].p != p) || (before[at].nu != nu))
            {
                continue;
            }
            grouped[at] = 1u;
            members[member_count] = at;
            starts[member_count] = filled;
            spans[member_count] = (embed_word)(((before[at].jb - before[at].ja) << NARROW) + 1);
            for (embed_i64 j = before[at].ja << NARROW; j <= (before[at].jb << NARROW); j += 1)
            {
                js[filled] = j;
                filled += 1u;
            }
            member_count += 1u;
        }
        TuringPoint *const rows = (TuringPoint *)demon_memory(platform_cell_cleared(
            total + 1u, EMBED_SIZEOF(TuringPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        *failed += turing_run_points(binary, constants, nu, p + NARROW, js, total, 1, rows);
        for (embed_word m = 0u; m < member_count; m += 1u)
        {
            embed_word changes = 0u;
            embed_word change_a = 0u;
            embed_word change_b = 0u;
            embed_i64 last = -1;
            for (embed_word i = 0u; i < spans[m]; i += 1u)
            {
                const embed_word at = starts[m] + i;
                if (rows[at].sign.sign == 0)
                {
                    continue;
                }
                if ((last >= 0) && !orior_exact_equal(&rows[last].sign, &rows[at].sign))
                {
                    changes += 1u;
                    // The place of a row fits a machine integer.
                    change_a = (embed_word)last;
                    change_b = at;
                }
                last = (embed_i64)at;
            }
            const int single = changes == 1u;
            retained += single ? 0 : 1;
            if (single)
            {
                ZeroRecord *const record = &records[which[members[m]]];
                z_add(&rows[change_a].extra[0], &one, &record->low);
                z_add(&rows[change_b].extra[1], &one, &record->high);
                record->nu = nu;
                record->p = p + NARROW;
                record->ja = js[change_a];
                record->jb = js[change_b];
            }
        }
        platform_cell_released(rows, platform_place_g_program_owner);
        platform_cell_released(js, platform_place_g_program_owner);
        platform_cell_released(members, platform_place_g_program_owner);
        platform_cell_released(starts, platform_place_g_program_owner);
        platform_cell_released(spans, platform_place_g_program_owner);
    }
    platform_cell_released(grouped, platform_place_g_program_owner);
    platform_cell_released(before, platform_place_g_program_owner);
    return retained;
}

/** @brief Every curve over the zeros at their positions, integers at 2^-64. */
typedef struct
{
    OriorExactInteger covariance[LAGS + 1];    /**< The covariance of S at each lag. */
    OriorExactInteger pull[2];                 /**< The pull, as a numerator and a denominator. */
    OriorExactInteger neighbors;               /**< The correlation of the gaps with their neighbors, its numerator. */
    OriorExactInteger variances[LENGTH_COUNT]; /**< The number variance at each length, its numerator. */
    embed_i64 bins[REACH * BINS];              /**< The pair counts by eighths. */
    embed_i64 windows;                         /**< The windows a length. */
    embed_i64 n;                               /**< The values of S. */
} Curves;

/**
 * @brief The first place whose value reaches x in an ascending list, as bisect_left finds it.
 *
 * @param[in] values The list [BORROWS].
 * @param[in] count  How many.
 * @param[in] x      The value [BORROWS].
 * @return           The place.
 */
static embed_word bisect_left(const OriorExactInteger *values, embed_word count, const OriorExactInteger *x)
{
    embed_word low = 0u;
    embed_word high = count;
    while (low < high)
    {
        const embed_word middle = (low + high) / 2u;
        if (z_cmp(&values[middle], x) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

/**
 * @brief Every curve over the zeros at the positions, the first zero the N_start + 1-th of N.
 *
 * @param[in]  positions The positions [BORROWS].
 * @param[in]  count     How many.
 * @param[in]  n_start   N at the first F.
 * @param[out] curves    The curves [BORROWS].
 */
static void curves_of(const OriorExactInteger *positions, embed_word count, embed_i64 n_start, Curves *curves)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = curves, .bytes = EMBED_SIZEOF(*curves), .val = 0);
    const embed_word n = count - 1u;
    // The count of zeros fits a machine integer.
    curves->n = (embed_i64)n;
    OriorExactInteger wide;
    z_two_to(TURING_SCALE_BITS + 2, &wide);
    OriorExactInteger *const x = (OriorExactInteger *)demon_memory(platform_cell_taken(
        (n + 1u) * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger total;
    orior_exact_zero(&total);
    for (embed_word k = 0u; k < n; k += 1u)
    {
        // k fits a machine integer.
        z_mul_small(&wide, 2 * (n_start + (embed_i64)k + 1), &x[k]);
        z_sub(&x[k], &positions[k], &x[k]);
        z_sub(&x[k], &positions[k + 1u], &x[k]);
        z_add(&total, &x[k], &total);
    }
    for (embed_word k = 0u; k < n; k += 1u)
    {
        z_mul_small(&x[k], curves->n, &x[k]);
        z_sub(&x[k], &total, &x[k]);
    }
    for (embed_word lag = 0u; lag <= LAGS; lag += 1u)
    {
        orior_exact_zero(&curves->covariance[lag]);
        for (embed_word i = 0u; (i + lag) < n; i += 1u)
        {
            OriorExactInteger product;
            z_mul(&x[i], &x[i + lag], &product);
            z_add(&curves->covariance[lag], &product, &curves->covariance[lag]);
        }
    }
    OriorExactInteger last_square;
    z_mul(&x[n - 1u], &x[n - 1u], &last_square);
    OriorExactInteger adjacent;
    orior_exact_zero(&adjacent);
    for (embed_word i = 0u; (i + 1u) < n; i += 1u)
    {
        OriorExactInteger product;
        z_mul(&x[i], &x[i + 1u], &product);
        z_add(&adjacent, &product, &adjacent);
    }
    z_sub(&adjacent, &curves->covariance[0], &curves->pull[0]);
    z_add(&curves->pull[0], &last_square, &curves->pull[0]);
    z_sub(&curves->covariance[0], &last_square, &curves->pull[1]);
    OriorExactInteger gap_total;
    z_sub(&positions[n], &positions[0], &gap_total);
    OriorExactInteger previous;
    orior_exact_zero(&curves->neighbors);
    for (embed_word k = 0u; k < n; k += 1u)
    {
        OriorExactInteger y;
        z_sub(&positions[k + 1u], &positions[k], &y);
        z_mul_small(&y, curves->n, &y);
        z_sub(&y, &gap_total, &y);
        if (k > 0u)
        {
            OriorExactInteger product;
            z_mul(&previous, &y, &product);
            z_add(&curves->neighbors, &product, &curves->neighbors);
        }
        previous = y;
    }
    OriorExactInteger stop;
    z_mul_small(&wide, LENGTHS[LENGTH_COUNT - 1], &stop);
    z_sub(&positions[n], &stop, &stop);
    OriorExactInteger step;
    z_two_to(TURING_SCALE_BITS + 1, &step);
    // The walk counts the windows first, and the starts take one cell at that count
    embed_word window_capacity = 0u;
    OriorExactInteger at = positions[0];
    while (z_cmp(&at, &stop) < 0)
    {
        window_capacity += 1u;
        z_add(&at, &step, &at);
    }
    OriorExactInteger *const starts =
        (OriorExactInteger *)demon_memory(platform_cell_taken((window_capacity + 1u) * EMBED_SIZEOF(OriorExactInteger),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word window_count = 0u;
    at = positions[0];
    while (window_count < window_capacity)
    {
        starts[window_count] = at;
        window_count += 1u;
        z_add(&at, &step, &at);
    }
    // The count of windows fits a machine integer.
    curves->windows = (embed_i64)window_count;
    for (int length = 0; length < LENGTH_COUNT; length += 1)
    {
        OriorExactInteger reach;
        z_mul_small(&wide, LENGTHS[length], &reach);
        embed_i64 sum = 0;
        OriorExactInteger squares;
        orior_exact_zero(&squares);
        for (embed_word w = 0u; w < window_count; w += 1u)
        {
            OriorExactInteger end;
            z_add(&starts[w], &reach, &end);
            // The counts of zeros fit a machine integer.
            const embed_i64 c =
                (embed_i64)bisect_left(positions, count, &end) - (embed_i64)bisect_left(positions, count, &starts[w]);
            sum += c;
            OriorExactInteger square;
            z_set(&square, c * c);
            z_add(&squares, &square, &squares);
        }
        z_mul_small(&squares, curves->windows, &curves->variances[length]);
        OriorExactInteger sum_square;
        z_set(&sum_square, sum);
        z_mul(&sum_square, &sum_square, &sum_square);
        z_sub(&curves->variances[length], &sum_square, &curves->variances[length]);
    }
    platform_cell_released(starts, platform_place_g_program_owner);
    OriorExactInteger span;
    z_mul_small(&wide, REACH, &span);
    for (embed_word i = 0u; i < count; i += 1u)
    {
        OriorExactInteger end;
        z_add(&positions[i], &span, &end);
        const embed_word top = bisect_left(positions, count, &end);
        for (embed_word j = i + 1u; j < top; j += 1u)
        {
            OriorExactInteger difference;
            z_sub(&positions[j], &positions[i], &difference);
            z_mul_small(&difference, BINS, &difference);
            z_floor_div(&difference, &wide, &difference);
            curves->bins[z_small(&difference)] += 1;
        }
    }
    platform_cell_released(x, platform_place_g_program_owner);
}

/**
 * @brief Whether two sets of curves are equal.
 *
 * @param[in] a First [BORROWS].
 * @param[in] b Second [BORROWS].
 * @return      1 where they are.
 */
static int curves_equal(const Curves *a, const Curves *b)
{
    int equal = (a->n == b->n) && (a->windows == b->windows);
    for (int at = 0; at <= LAGS; at += 1)
    {
        equal = equal && orior_exact_equal(&a->covariance[at], &b->covariance[at]);
    }
    equal = equal && orior_exact_equal(&a->pull[0], &b->pull[0]) && orior_exact_equal(&a->pull[1], &b->pull[1]);
    equal = equal && orior_exact_equal(&a->neighbors, &b->neighbors);
    for (int at = 0; at < LENGTH_COUNT; at += 1)
    {
        equal = equal && orior_exact_equal(&a->variances[at], &b->variances[at]);
    }
    for (int at = 0; at < (REACH * BINS); at += 1)
    {
        equal = equal && (a->bins[at] == b->bins[at]);
    }
    return equal;
}

/**
 * @brief The zeros again with the order of their gaps shuffled within each run of a block of gaps, every gap kept.
 *
 * @param[in]     positions The positions [BORROWS].
 * @param[in]     count     How many.
 * @param[in,out] twister   The generator, or EMBED_NULL for the identity [BORROWS].
 * @param[in]     block     The run.
 * @param[out]    out       The positions drawn [BORROWS].
 */
static void permuted(const OriorExactInteger *positions, embed_word count, ZetaTwister *twister, embed_word block,
                     OriorExactInteger *out)
{
    const embed_word gap_count = count - 1u;
    OriorExactInteger *const gaps = (OriorExactInteger *)demon_memory(platform_cell_taken(
        gap_count * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word k = 0u; k < gap_count; k += 1u)
    {
        z_sub(&positions[k + 1u], &positions[k], &gaps[k]);
    }
    if (twister != EMBED_NULL)
    {
        for (embed_word at = 0u; at < gap_count; at += block)
        {
            const embed_word length = ((at + block) < gap_count) ? block : (gap_count - at);
            for (embed_word i = length - 1u; (length > 1u) && (i > 0u); i -= 1u)
            {
                // The run is small, and the index fits an embed_u32.
                const embed_word other = twister_below(twister, (embed_u32)(i + 1u));
                const OriorExactInteger held = gaps[at + i];
                gaps[at + i] = gaps[at + other];
                gaps[at + other] = held;
            }
        }
    }
    out[0] = positions[0];
    for (embed_word k = 0u; k < gap_count; k += 1u)
    {
        z_add(&out[k], &gaps[k], &out[k + 1u]);
    }
    platform_cell_released(gaps, platform_place_g_program_owner);
}

/**
 * @brief Orders two exact integers.
 *
 * @param[in] left  First [BORROWS].
 * @param[in] right Second [BORROWS].
 * @return          -1, 0 or 1.
 */
static int exact_order(const void *left, const void *right)
{
    return z_cmp((const OriorExactInteger *)left, (const OriorExactInteger *)right);
}

/**
 * @brief Whether each run of the drawn positions holds the same gaps as the run of the real positions.
 *
 * @param[in] positions The real positions [BORROWS].
 * @param[in] drawn     The drawn positions [BORROWS].
 * @param[in] count     How many.
 * @param[in] block     The run.
 * @return              1 where every run keeps its gaps.
 */
static int runs_hold_gaps(const OriorExactInteger *positions, const OriorExactInteger *drawn, embed_word count,
                          embed_word block)
{
    OriorExactInteger *const one = (OriorExactInteger *)demon_memory(platform_cell_taken(
        (block + 1u) * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger *const two = (OriorExactInteger *)demon_memory(platform_cell_taken(
        (block + 1u) * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int stored = 1;
    for (embed_word at = 0u; (at + 1u) < count; at += block)
    {
        const embed_word end = ((at + block + 1u) < count) ? (at + block + 1u) : count;
        const embed_word length = end - at - 1u;
        for (embed_word k = 0u; k < length; k += 1u)
        {
            z_sub(&positions[at + k + 1u], &positions[at + k], &one[k]);
            z_sub(&drawn[at + k + 1u], &drawn[at + k], &two[k]);
        }
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)(length) * (EMBED_SIZEOF(OriorExactInteger)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = one, .bytes = EMBED_SIZEOF(OriorExactInteger),
                             .scratch = sort_scratch, .count = length, .order = exact_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)(length) * (EMBED_SIZEOF(OriorExactInteger)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = two, .bytes = EMBED_SIZEOF(OriorExactInteger),
                             .scratch = sort_scratch, .count = length, .order = exact_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        for (embed_word k = 0u; k < length; k += 1u)
        {
            stored = stored && orior_exact_equal(&one[k], &two[k]);
        }
    }
    platform_cell_released(one, platform_place_g_program_owner);
    platform_cell_released(two, platform_place_g_program_owner);
    return stored;
}

/**
 * @brief The pairs of zeros within the reach by the interval of their difference.
 *
 * @param[in]  intervals The intervals, two values a zero [BORROWS].
 * @param[in]  count     How many zeros.
 * @param[out] decided   By bin, the pairs whose whole interval lies in it [BORROWS].
 * @param[out] across    By bin, the pairs whose interval meets it and another bin besides [BORROWS].
 * @param[out] open      Which zeros belong to such a pair [BORROWS]. count of them.
 * @return               How many zeros belong to such a pair.
 */
static embed_word pair_ranges(const ZeroRecord *intervals, embed_word count, embed_i64 decided[REACH * BINS],
                              embed_i64 across[REACH * BINS], unsigned char *open)
{
    const embed_i64 last = (REACH * BINS) - 1;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = decided, .bytes = (embed_word)(REACH * BINS) * EMBED_SIZEOF(embed_i64),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = across, .bytes = (embed_word)(REACH * BINS) * EMBED_SIZEOF(embed_i64),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = open, .bytes = count, .val = 0);
    OriorExactInteger one;
    z_two_to(TURING_SCALE_BITS, &one);
    OriorExactInteger reach;
    z_mul_small(&one, REACH, &reach);
    OriorExactInteger *const lows = (OriorExactInteger *)demon_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        lows[at] = intervals[at].low;
    }
    for (embed_word i = 0u; i < count; i += 1u)
    {
        OriorExactInteger end;
        z_add(&intervals[i].high, &reach, &end);
        const embed_word top = bisect_left(lows, count, &end);
        for (embed_word j = i + 1u; j < top; j += 1u)
        {
            OriorExactInteger value;
            z_sub(&intervals[j].low, &intervals[i].high, &value);
            if (value.sign < 0)
            {
                orior_exact_zero(&value);
            }
            z_mul_small(&value, BINS, &value);
            z_floor_div(&value, &one, &value);
            const embed_i64 low = z_small(&value);
            z_sub(&intervals[j].high, &intervals[i].low, &value);
            z_mul_small(&value, BINS, &value);
            z_floor_div(&value, &one, &value);
            const embed_i64 high = z_small(&value);
            const int whole = low == high;
            for (embed_i64 at = low; at <= ((high < last) ? high : last); at += 1)
            {
                decided[at] += whole;
                across[at] += 1 - whole;
            }
            if (!whole && (low <= last))
            {
                open[i] = 1u;
                open[j] = 1u;
            }
        }
    }
    platform_cell_released(lows, platform_place_g_program_owner);
    embed_word total = 0u;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        total += open[at];
    }
    return total;
}

/** @brief The arms of the demon: their names, and the curves of each draw. */
typedef struct
{
    const char *name; /**< The name. */
    Curves *draws;    /**< The curves of each draw [OWNS]. */
} Arm;

/**
 * @brief The reach of the real among the draws, by a comparison: the fewer of the draws at or past it on each side.
 *
 * @param[in]  real    The real curves [BORROWS].
 * @param[in]  draws   The draws [BORROWS].
 * @param[in]  above   1 where its first argument is above its second.
 * @param[in]  context The point of the curve.
 * @param[out] side    '+' where the real is above most of the draws, else '-' [BORROWS].
 * @return             The reach.
 */
static int reach_of(const Curves *real, const Curves *draws, int (*above)(const Curves *, const Curves *, int),
                    int context, char *side)
{
    int up = 0;
    int down = 0;
    for (int at = 0; at < DRAWS; at += 1)
    {
        up += 1 - above(real, &draws[at], context);
        down += 1 - above(&draws[at], real, context);
    }
    *side = (up < down) ? '+' : '-';
    return (up < down) ? up : down;
}

/** @brief The comparisons of the curves, each at a point of the curve. */
static int above_lag(const Curves *a, const Curves *b, int lag)
{
    OriorExactInteger left;
    OriorExactInteger right;
    z_mul(&a->covariance[lag], &b->covariance[0], &left);
    z_mul(&b->covariance[lag], &a->covariance[0], &right);
    return z_cmp(&left, &right) > 0;
}

static int above_pull(const Curves *a, const Curves *b, int unused)
{
    (void)unused;
    OriorExactInteger left;
    OriorExactInteger right;
    z_mul(&a->pull[0], &b->pull[1], &left);
    z_mul(&b->pull[0], &a->pull[1], &right);
    return z_cmp(&left, &right) > 0;
}

static int above_neighbors(const Curves *a, const Curves *b, int unused)
{
    (void)unused;
    return z_cmp(&a->neighbors, &b->neighbors) > 0;
}

static int above_variance(const Curves *a, const Curves *b, int at)
{
    return z_cmp(&a->variances[at], &b->variances[at]) > 0;
}

static int above_bin(const Curves *a, const Curves *b, int at)
{
    return a->bins[at] > b->bins[at];
}

/**
 * @brief The mean of rationals, as a numerator and a denominator: their reduced sum over the count.
 *
 * @param[in]  values The rationals [BORROWS].
 * @param[in]  count  How many.
 * @param[out] num    The numerator [BORROWS].
 * @param[out] den    The denominator [BORROWS].
 */
static void mean_of(const ZetaRational *values, int count, OriorExactInteger *num, OriorExactInteger *den)
{
    ZetaRational total;
    rational_small(0, 1, &total);
    for (int at = 0; at < count; at += 1)
    {
        rational_add(&total, &values[at], &total);
    }
    *num = total.top;
    z_mul_small(&total.under, count, den);
}

/**
 * @brief The real value of each curve beside the mean of the draws of each arm, with the reach and the side.
 *
 * @param[in] real      The real curves [BORROWS].
 * @param[in] arms      The arms [BORROWS].
 * @param[in] positions The positions [BORROWS].
 * @param[in] count     How many positions.
 * @param[in] decided   The pairs in one bin [BORROWS].
 * @param[in] across    The pairs across bins [BORROWS].
 */
static void report(const Curves *real, const Arm arms[2], const OriorExactInteger *positions, embed_word count,
                   const embed_i64 *decided, const embed_i64 *across)
{
    const embed_i64 n = real->n;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the arms: a, ");
        mmgr_line_put(output_line, arms[0].name);
        mmgr_line_put(output_line, "; b, ");
        mmgr_line_put(output_line, arms[1].name);
        mmgr_line_put(output_line, ". Each column: the draws' mean, the reach, the side");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  S's correlation over k zeros: k, the real, then each arm:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static char outside[2][LAGS * 8];
    outside[0][0] = '\0';
    outside[1][0] = '\0';
    for (int lag = 1; lag <= LAGS; lag += 1)
    {
        ZetaRational ratio;
        rational_small(n, n - lag, &ratio);
        ZetaRational value;
        rational_make(&real->covariance[lag], &real->covariance[0], &value);
        ZetaRational rho;
        rational_mul(&ratio, &value, &rho);
        char rho_text[64];
        show(&rho.top, &rho.under, 4, rho_text, EMBED_SIZEOF(rho_text));
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    k ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)(lag);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 2u);
            }
            mmgr_line_put(output_line, ": ");
            mmgr_line_put_right(output_line, rho_text, 8u);
            mmgr_line_put(output_line, "   ");
            platform_line_out_ended();
        }
        for (int arm = 0; arm < 2; arm += 1)
        {
            ZetaRational values[DRAWS];
            for (int d = 0; d < DRAWS; d += 1)
            {
                rational_make(&arms[arm].draws[d].covariance[lag], &arms[arm].draws[d].covariance[0], &value);
                rational_mul(&ratio, &value, &values[d]);
            }
            OriorExactInteger num;
            OriorExactInteger den;
            mean_of(values, DRAWS, &num, &den);
            char side = '-';
            const int reach = reach_of(real, arms[arm].draws, above_lag, lag, &side);
            if (reach == 0)
            {
                char mark[16];
                {
                    VerbaLinea buffer_line = mmgr_line_over(mark, EMBED_SIZEOF(mark));
                    mmgr_line_put(&buffer_line, (outside[arm][0] != '\0') ? " " : "");
                    mmgr_line_ch(&buffer_line, (char)(side));
                    mmgr_line_decimal_signed(&buffer_line, lag);
                    (void)mmgr_line_finish(&buffer_line);
                }
                // the mark appended where the text ends, cut at the room that the text has
                const embed_word held =
                    EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = outside[arm], .cap = PLATFORM_TEXT_TO_TERMINATOR);
                (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = mark, .cap = EMBED_SIZEOF(outside[arm]) - held,
                                 .dst = &outside[arm][held]);
            }
            char mean_text[64];
            show(&num, &den, 4, mean_text, EMBED_SIZEOF(mean_text));
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, (arm > 0) ? "   " : "");
                mmgr_line_put_right(output_line, mean_text, 8u);
                mmgr_line_put(output_line, " ");
                {
                    char linea_piece[24u];
                    VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                    const embed_i64 linea_value = (embed_i64)(reach);
                    mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                    (void)mmgr_line_finish(&linea_piece_line);
                    mmgr_line_put_right(output_line, linea_piece, 2u);
                }
                mmgr_line_put(output_line, " ");
                mmgr_line_ch(output_line, (char)(side));
                platform_line_out_ended();
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    for (int arm = 0; arm < 2; arm += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  lags no draw of ");
        mmgr_line_ch(output_line, (char)('a' + arm));
        mmgr_line_put(output_line, " reaches, with their side: ");
        mmgr_line_put(output_line, outside[arm]);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    char text[128];
    show(&real->pull[0], &real->pull[1], 4, text, EMBED_SIZEOF(text));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  S's pull back each zero ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, ";   ");
        platform_line_out_ended();
    }
    for (int arm = 0; arm < 2; arm += 1)
    {
        ZetaRational values[DRAWS];
        for (int d = 0; d < DRAWS; d += 1)
        {
            rational_make(&arms[arm].draws[d].pull[0], &arms[arm].draws[d].pull[1], &values[d]);
        }
        OriorExactInteger num;
        OriorExactInteger den;
        mean_of(values, DRAWS, &num, &den);
        char side = '-';
        const int reach = reach_of(real, arms[arm].draws, above_pull, 0, &side);
        show(&num, &den, 4, text, EMBED_SIZEOF(text));
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (arm > 0) ? "   " : "");
            mmgr_line_put(output_line, text);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, reach);
            mmgr_line_put(output_line, " ");
            mmgr_line_ch(output_line, (char)(side));
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    OriorExactInteger square;
    orior_exact_zero(&square);
    OriorExactInteger span;
    z_sub(&positions[count - 1u], &positions[0], &span);
    for (embed_word k = 0u; (k + 1u) < count; k += 1u)
    {
        OriorExactInteger gap;
        z_sub(&positions[k + 1u], &positions[k], &gap);
        z_mul_small(&gap, n, &gap);
        z_sub(&gap, &span, &gap);
        z_mul(&gap, &gap, &gap);
        z_add(&square, &gap, &square);
    }
    z_mul_small(&square, n - 1, &square);
    OriorExactInteger value;
    z_mul_small(&real->neighbors, n, &value);
    show(&value, &square, 4, text, EMBED_SIZEOF(text));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the gaps' neighbors' correlation ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, ";   ");
        platform_line_out_ended();
    }
    for (int arm = 0; arm < 2; arm += 1)
    {
        OriorExactInteger total;
        orior_exact_zero(&total);
        for (int d = 0; d < DRAWS; d += 1)
        {
            z_add(&total, &arms[arm].draws[d].neighbors, &total);
        }
        z_mul_small(&total, n, &total);
        OriorExactInteger under;
        z_mul_small(&square, DRAWS, &under);
        char side = '-';
        const int reach = reach_of(real, arms[arm].draws, above_neighbors, 0, &side);
        show(&total, &under, 4, text, EMBED_SIZEOF(text));
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (arm > 0) ? "   " : "");
            mmgr_line_put(output_line, text);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, reach);
            mmgr_line_put(output_line, " ");
            mmgr_line_ch(output_line, (char)(side));
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const embed_i64 windows = real->windows;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  number variance over windows of L on u, ");
        mmgr_line_decimal_signed(output_line, (long long)windows);
        mmgr_line_put(output_line, " windows a length: L, the real, then each arm:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int at = 0; at < LENGTH_COUNT; at += 1)
    {
        OriorExactInteger under;
        z_set(&under, windows * windows);
        show(&real->variances[at], &under, 4, text, EMBED_SIZEOF(text));
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    L ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)LENGTHS[at]);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 3u);
            }
            mmgr_line_put(output_line, ": ");
            mmgr_line_put_right(output_line, text, 9u);
            mmgr_line_put(output_line, "   ");
            platform_line_out_ended();
        }
        for (int arm = 0; arm < 2; arm += 1)
        {
            OriorExactInteger total;
            orior_exact_zero(&total);
            for (int d = 0; d < DRAWS; d += 1)
            {
                z_add(&total, &arms[arm].draws[d].variances[at], &total);
            }
            z_set(&under, windows * windows * DRAWS);
            char side = '-';
            const int reach = reach_of(real, arms[arm].draws, above_variance, at, &side);
            show(&total, &under, 4, text, EMBED_SIZEOF(text));
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, (arm > 0) ? "   " : "");
                mmgr_line_put_right(output_line, text, 9u);
                mmgr_line_put(output_line, " ");
                {
                    char linea_piece[24u];
                    VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                    const embed_i64 linea_value = (embed_i64)(reach);
                    mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                    (void)mmgr_line_finish(&linea_piece_line);
                    mmgr_line_put_right(output_line, linea_piece, 2u);
                }
                mmgr_line_put(output_line, " ");
                mmgr_line_ch(output_line, (char)(side));
                platform_line_out_ended();
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    int held = 1;
    for (int b = 0; b < (REACH * BINS); b += 1)
    {
        held = held && (decided[b] <= real->bins[b]) && (real->bins[b] <= (decided[b] + across[b]));
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  pair counts a zero over differences of u by eighths: the bin, the real, the "
                                   "pairs whose difference's interval lies in the bin and those meeting it and "
                                   "another, then each arm. Every real count between the two: ");
        mmgr_line_put(output_line, held ? "True" : "False");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static char marks[2][REACH * BINS][4];
    for (int b = 0; b < (REACH * BINS); b += 1)
    {
        char columns[2][128];
        for (int arm = 0; arm < 2; arm += 1)
        {
            char side = '-';
            const int reach = reach_of(real, arms[arm].draws, above_bin, b, &side);
            int all_below = 1;
            int all_above = 1;
            embed_i64 total = 0;
            for (int d = 0; d < DRAWS; d += 1)
            {
                const embed_i64 count_here = arms[arm].draws[d].bins[b];
                all_below = all_below && (count_here < decided[b]);
                all_above = all_above && (count_here > (decided[b] + across[b]));
                total += count_here;
            }
            const int whole = all_below || all_above;
            {
                VerbaLinea buffer_line = mmgr_line_over(marks[arm][b], EMBED_SIZEOF(marks[arm][b]));
                mmgr_line_ch(&buffer_line, (char)(side));
                mmgr_line_ch(&buffer_line, (char)(whole ? '#' : ((reach == 0) ? '*' : ' ')));
                (void)mmgr_line_finish(&buffer_line);
            }
            show_small(total, n * DRAWS, 4, text, EMBED_SIZEOF(text));
            {
                VerbaLinea buffer_line = mmgr_line_over(columns[arm], EMBED_SIZEOF(columns[arm]));
                mmgr_line_put_max(&buffer_line, text, 100u);
                mmgr_line_put(&buffer_line, " ");
                {
                    char linea_piece[24u];
                    VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                    const embed_i64 linea_value = (embed_i64)(reach);
                    mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                    (void)mmgr_line_finish(&linea_piece_line);
                    mmgr_line_put_right(&buffer_line, linea_piece, 2u);
                }
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_ch(&buffer_line, (char)(side));
                (void)mmgr_line_finish(&buffer_line);
            }
        }
        if ((b < (2 * BINS)) || ((b % BINS) == 0))
        {
            char texts[5][64];
            show_small(b, BINS, 3, texts[0], EMBED_SIZEOF(texts[0]));
            show_small(b + 1, BINS, 3, texts[1], EMBED_SIZEOF(texts[1]));
            show_small(real->bins[b], n, 4, texts[2], EMBED_SIZEOF(texts[2]));
            show_small(decided[b], n, 4, texts[3], EMBED_SIZEOF(texts[3]));
            show_small(across[b], n, 4, texts[4], EMBED_SIZEOF(texts[4]));
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    [");
                mmgr_line_put(output_line, texts[0]);
                mmgr_line_put(output_line, ", ");
                mmgr_line_put(output_line, texts[1]);
                mmgr_line_put(output_line, "): ");
                mmgr_line_put(output_line, texts[2]);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, texts[3]);
                mmgr_line_put(output_line, "  ");
                mmgr_line_put(output_line, texts[4]);
                mmgr_line_put(output_line, "   ");
                mmgr_line_put(output_line, columns[0]);
                mmgr_line_put(output_line, "   ");
                mmgr_line_put(output_line, columns[1]);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    for (int arm = 0; arm < 2; arm += 1)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  every eighth against ");
            mmgr_line_ch(output_line, (char)('a' + arm));
            mmgr_line_put(output_line, ", its side, '*' where no draw reaches the real and '#' where none reaches any "
                                       "count the intervals allow:");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        for (int row = 0; row < REACH; row += 1)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_decimal_signed(output_line, row);
                mmgr_line_put(output_line, " to ");
                mmgr_line_decimal_signed(output_line, row + 1);
                mmgr_line_put(output_line, ":");
                platform_line_out_ended();
            }
            for (int b = row * BINS; b < ((row + 1) * BINS); b += 1)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, " ");
                mmgr_line_put(output_line, marks[arm][b]);
                platform_line_out_ended();
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
}

int program_main(int argument_count, char **arguments)
{
    if (argument_count < 4)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "usage: exact_zeta_demon <binary> <first> <last> [extra] [N at first's F N at last's F]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    const char *const binary = arguments[1];
    const embed_i64 first =
        (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[2], .end = EMBED_NULL);
    const embed_i64 last =
        (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[3], .end = EMBED_NULL);
    const embed_i64 extra = (argument_count > 4) ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg,
                                                                         .src = arguments[4], .end = EMBED_NULL)
                                                 : 2;
    const int has_given = argument_count > 6;
    TuringConstants constants;
    turing_constants(&constants);
    TuringCell *const cells = (TuringCell *)demon_memory(platform_cell_cleared(
        (embed_word)last + 2u, EMBED_SIZEOF(TuringCell), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    BracketedPoint *points = EMBED_NULL;
    const embed_word point_count = bracketed_points(binary, &constants, first, last, extra, cells, &points);
    embed_i64 start_nu = first;
    embed_i64 end_nu = last;
    embed_i64 n_start = 0;
    embed_i64 n_end = 0;
    if (has_given)
    {
        n_start = (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[5], .end = EMBED_NULL);
        n_end = (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[6], .end = EMBED_NULL);
    }
    else
    {
        embed_i64 tight[4096];
        embed_i64 lows[4096];
        embed_word tight_count = 0u;
        for (embed_i64 nu = first + 1; nu < last; nu += 1)
        {
            ZetaRational low;
            ZetaRational high;
            turing_below(&cells[nu], &cells[nu - 1], &low);
            turing_above(&cells[nu], &cells[nu + 1], &high);
            OriorExactInteger low_value;
            OriorExactInteger high_value;
            z_neg(&low.top, &low_value);
            z_floor_div(&low_value, &low.under, &low_value);
            z_neg(&low_value, &low_value);
            z_floor_div(&high.top, &high.under, &high_value);
            if (orior_exact_equal(&low_value, &high_value) && (tight_count < 4096u))
            {
                tight[tight_count] = nu;
                lows[tight_count] = z_small(&low_value);
                tight_count += 1u;
            }
        }
        if (tight_count < 2u)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line,
                              "  N is not held to one value at two F's; give N at the first and last cells' F");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 1;
        }
        start_nu = tight[0];
        end_nu = tight[tight_count - 1u];
        n_start = lows[0];
        n_end = lows[tight_count - 1u];
    }
    embed_word start = 0u;
    embed_word end = 0u;
    for (embed_word at = 0u; at < point_count; at += 1u)
    {
        if ((points[at].nu == start_nu) && (points[at].lane_index == cells[start_nu].first))
        {
            start = at;
            break;
        }
    }
    for (embed_word at = 0u; at < point_count; at += 1u)
    {
        if ((points[at].nu == end_nu) && (points[at].lane_index == cells[end_nu].first))
        {
            end = at;
            break;
        }
    }
    ZeroRecord *records = EMBED_NULL;
    embed_i64 failed = 0;
    const embed_word count =
        zero_records(binary, &constants, points, start, end, n_end - n_start, extra, &records, &failed);
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        failed += cells[nu].failed;
    }
    // The count of zeros fits a machine integer.
    if ((embed_i64)count != (n_end - n_start))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the zeros placed, ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)count, 1u);
            mmgr_line_put(&engine_note.line, ", do not number N's difference, ");
            mmgr_line_decimal_signed(&engine_note.line, (long long)(n_end - n_start));
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    static embed_i64 decided[REACH * BINS];
    static embed_i64 across[REACH * BINS];
    unsigned char *const open = (unsigned char *)demon_memory(
        platform_cell_cleared(count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word *const which = (embed_word *)demon_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (int turn = 0; turn <= ROUNDS; turn += 1)
    {
        const embed_word open_count = pair_ranges(records, count, decided, across, open);
        embed_i64 decided_total = 0;
        for (int b = 0; b < (REACH * BINS); b += 1)
        {
            decided_total += decided[b];
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  round ");
            mmgr_line_decimal_signed(output_line, turn);
            mmgr_line_put(output_line, ": pairs within ");
            mmgr_line_decimal_signed(output_line, REACH);
            mmgr_line_put(output_line, " whose difference lies in one eighth ");
            mmgr_line_decimal_signed(output_line, (long long)decided_total);
            mmgr_line_put(output_line, "; zeros in a pair meeting two ");
            mmgr_line_decimal(output_line, (unsigned long long)open_count, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_line_flushed();
        if ((turn == ROUNDS) || (open_count == 0u))
        {
            break;
        }
        embed_word which_count = 0u;
        for (embed_word at = 0u; at < count; at += 1u)
        {
            if (open[at])
            {
                which[which_count] = at;
                which_count += 1u;
            }
        }
        embed_i64 bad = 0;
        const embed_i64 retained = narrowed(binary, &constants, records, which, which_count, &bad);
        failed += bad;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    listed again ");
            mmgr_line_decimal_signed(output_line, 1 << NARROW);
            mmgr_line_put(output_line, " times finer: ");
            mmgr_line_decimal(output_line, (unsigned long long)open_count, 1u);
            mmgr_line_put(output_line, " zeros, ");
            mmgr_line_decimal_signed(output_line, (long long)retained);
            mmgr_line_put(output_line, " retained their interval, host checks failed ");
            mmgr_line_decimal_signed(output_line, (long long)bad);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_line_flushed();
    }
    OriorExactInteger one;
    z_two_to(TURING_SCALE_BITS, &one);
    OriorExactInteger widest;
    orior_exact_zero(&widest);
    int ordered = 1;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger width;
        z_sub(&records[at].high, &records[at].low, &width);
        widest = ((at == 0u) || (z_cmp(&width, &widest) > 0)) ? width : widest;
        if ((at + 1u) < count)
        {
            ordered = ordered && (z_cmp(&records[at].low, &records[at + 1u].low) < 0) &&
                      (z_cmp(&records[at].high, &records[at + 1u].high) < 0);
        }
    }
    char widest_text[64];
    show(&widest, &one, 6, widest_text, EMBED_SIZEOF(widest_text));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  from cell ");
        mmgr_line_decimal_signed(output_line, (long long)start_nu);
        mmgr_line_put(output_line, "'s F, N = ");
        mmgr_line_decimal_signed(output_line, (long long)n_start);
        mmgr_line_put(output_line, ", to cell ");
        mmgr_line_decimal_signed(output_line, (long long)end_nu);
        mmgr_line_put(output_line, "'s, N = ");
        mmgr_line_decimal_signed(output_line, (long long)n_end);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, (unsigned long long)count, 1u);
        mmgr_line_put(output_line, " zeros, each an interval of u, the widest ");
        mmgr_line_put(output_line, widest_text);
        mmgr_line_put(output_line, ", both ends rising from each to the next: ");
        mmgr_line_put(output_line, ordered ? "True" : "False");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    OriorExactInteger *const positions = (OriorExactInteger *)demon_memory(platform_cell_taken(
        count * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        z_add(&records[at].low, &records[at].high, &positions[at]);
        z_mul_small(&positions[at], 2, &positions[at]);
    }
    static Curves real;
    curves_of(positions, count, n_start, &real);
    OriorExactInteger *const drawn = (OriorExactInteger *)demon_memory(platform_cell_taken(
        count * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    permuted(positions, count, EMBED_NULL, 1u, drawn);
    static Curves identity_curves;
    curves_of(drawn, count, n_start, &identity_curves);
    const int identity = curves_equal(&identity_curves, &real);
    ZetaTwister twister;
    twister_seed(&twister, DEMON_SEED);
    Arm arms[2];
    arms[0].name = "the gaps shuffled";
    arms[1].name = "the gaps shuffled within runs of 64";
    const embed_word blocks[2] = {count, BLOCK};
    int retained = 1;
    for (int arm = 0; arm < 2; arm += 1)
    {
        arms[arm].draws = (Curves *)demon_memory(
            platform_cell_taken(DRAWS * EMBED_SIZEOF(Curves), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (int d = 0; d < DRAWS; d += 1)
        {
            permuted(positions, count, &twister, blocks[arm], drawn);
            retained = retained && runs_hold_gaps(positions, drawn, count, blocks[arm]);
            curves_of(drawn, count, n_start, &arms[arm].draws[d]);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the identity permutation gives back every real value: ");
        mmgr_line_put(output_line, identity ? "True" : "False");
        mmgr_line_put(output_line, "; every draw retains each run's gaps: ");
        mmgr_line_put(output_line, retained ? "True" : "False");
        mmgr_line_put(output_line, "; ");
        mmgr_line_decimal_signed(output_line, DRAWS);
        mmgr_line_put(output_line, " draws an arm");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    report(&real, arms, positions, count, decided, across);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  host checks failed: ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(arms[0].draws, platform_place_g_program_owner);
    platform_cell_released(arms[1].draws, platform_place_g_program_owner);
    platform_cell_released(positions, platform_place_g_program_owner);
    platform_cell_released(drawn, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
    platform_cell_released(points, platform_place_g_program_owner);
    platform_cell_released(cells, platform_place_g_program_owner);
    platform_cell_released(open, platform_place_g_program_owner);
    platform_cell_released(which, platform_place_g_program_owner);
    return ((failed != 0) || !identity || !retained) ? 1 : 0;
}
