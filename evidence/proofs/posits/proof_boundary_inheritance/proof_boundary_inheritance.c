// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRF-x-010
/**
 * @file proof_boundary_inheritance.c
 * @brief The boundary function, defined by probes, run on the sets of Fefferman, with each inheritance checked.
 *
 * @note This asks the boundary function to define itself. It then runs the function over the sets that the
 *       Navier-Stokes statement of Fefferman names. It checks in exact integer arithmetic how each boundary type
 *       passes through the constructors. It claims nothing about any open problem. It presents the rigor and
 *       stops.
 * @note Run proof_boundary_inheritance.sh, beside this file. It builds this program into build/ and runs it.
 * @note proof_domain_boundaries.py names three types of boundary from a survey, and proves each on a case built
 *       to have it. A survey assigns the type by judgment, and the discipline forbids judgment. Here nobody
 *       assigns the type. Two probes read it off the object, and the object answers:
 *
 *           FORMAT        A higher scale (the format) moves what we reach.
 *           COMPLETENESS  A higher horizon (the computation) moves what we reach.
 *           MEASUREMENT   A gap to the target exists, and neither probe moves it. The floor is not on our side.
 *           NONE          No gap exists: the program reaches the target exactly.
 *
 * @note Thus "measurement" means exactly "unmoved by both of our probes". From this side, "external" means the
 *       same. The verdict is only as good as the probes: a probe that cannot move an object is no probe of it.
 *       This file states that limit, and does not hide it.
 * @note The classifier runs first on four cases of a type known by construction: the positive controls of
 *       proof_domain_boundaries.py. Only then does it run on the Navier-Stokes objects. Those come from the
 *       ring of examples/0_experimental/exact_navier_stokes, the same ring that its two reports read.
 * @note The arithmetic is exact integers of includes/base/exact_types, and truth values. A value that is not a
 *       decimal is a pair of integers, numerator over denominator, reduced by their common divisor. Where a
 *       decimal report needs pi, pi is a scaled integer by the formula of Machin.
 * @note Their sets, run here. First, the Taylor coefficients of a solution of (1)-(3) on the unit torus, in
 *       decimals and in the exact ring. A coefficient that carries pi has no last digit in decimals. The ring
 *       has no scale at all. Second, an amplitude deposited to six places, a stand-in for a measured datum.
 *       Third, the ratio in which that amplitude cancels.
 * @note Then inheritance: does the chain of constructors datum -> u_1 -> u_2 -> u_3 carry each type forward?
 *       The measurement: the format type is absent at every order in the ring. In a decimal report it is absent
 *       at the rational datum, and present from the first derivative on, because the derivative brings pi in.
 *       The measurement type passes to every order, and only a ratio cancels it. The completeness type passes
 *       forward and grows.
 * @note The last part is the algebra of one constructor. The millennium research paper reads it in its
 *       Navier-Stokes chapter, theory/theory/millennium/chapters/chapter_navier_stokes.tex. That chapter gives
 *       an account of Corollary 10.6 of the 2026 paper that it reviews. The constructor builds a periodic field as a
 * sum of integer translates of a field with compact support, with disjoint supports.
 * @note What that constructor inherits from its pieces rests on one exact fact. The bilinear term of a sum
 *       splits into the bilinear terms of the pieces when the supports are disjoint. This shows that fact on
 *       piecewise polynomials with integer coefficients on a lattice of eighths, by two routes. The case with
 *       overlap is the null. The construction is theirs; this runs only the algebra.
 * @note Prior art and language, named with respect. The problem statement and its numbered conditions are by
 *       Charles Fefferman (Clay Mathematics Institute, read in full). The probes are the ordinary idea of a test
 *       of sensitivity, and not the idea of this work. The Moore closure and the diagonal of Cantor are in
 *       proof_set_theory.py, with their credits. Pi is by the formula of Machin (1706).
 * @note The Taylor coefficients of a solution follow from the derivatives of the equation at t = 0, by the
 *       classical method of power series. No bound: each comparison is an exact equality on integers, on pairs
 *       of integers, or on sets.
 */
#include "../../../../examples/0_experimental/exact_navier_stokes/torus_fields.h"
#include "base/error_frame/error_note.h"
#include "platform/platform.h"
#include "embed_types.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The viscosity, 0.1, as the decimal text reads it. */
static const Viscosity VISCOSITY = {1, 1u};

/** @brief The deposit 1.234567, as a numerator at decimal places. */
static const embed_i64 DEPOSIT_TOP = 1234567;

/** @brief The places of the deposit. */
static const embed_u32 DEPOSIT_PLACES = 6u;

/** @brief The stand-in for the true value that the deposit cuts, 1.2345671234567, as a numerator. */
static const embed_i64 TRUTH_TOP = 12345671234567;

/** @brief The places of the stand-in. */
static const embed_u32 TRUTH_PLACES = 13u;

/* ---------------------------------------------------------------- text, the canonical form of a reach */

/** @brief The bytes that a reach text grows to at most. */
#define REACH_TEXT_MAX (1ULL << 26u)

/** @brief A text that grows, the canonical form of the value that a probe reaches. */
typedef PlatformText ReachText;

/**
 * @brief An empty text, on the temporary tier: the call that begins it ends it.
 *
 * @param[out] text The text [BORROWS].
 */
static void text_begin(ReachText *text)
{
    platform_text_begun(text, REACH_TEXT_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

/**
 * @brief The bytes of a text, terminated. A text that passed its bound stops the proof.
 *
 * @param[in,out] text The text [BORROWS].
 * @return            The bytes [BORROWS].
 */
static const char *text_read(ReachText *text)
{
    const char *const bytes = mmgr_line_ok(&text->line) ? platform_text_bytes(text) : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  a reach text passed its bound");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        platform_process_ended(2);
    }
    return bytes;
}

/**
 * @brief Appends the decimal text of an exact integer.
 *
 * @param[in,out] text  The text [BORROWS].
 * @param[in]     value The integer [BORROWS].
 */
static void text_big(ReachText *text, const OriorExactInteger *value)
{
    static char digits[40000];
    big_text(value, digits, EMBED_SIZEOF(digits));
    mmgr_line_put(&text->line, digits);
}

/**
 * @brief Frees a text.
 *
 * @param[in,out] text The text [BORROWS].
 */
static void text_free(ReachText *text)
{
    platform_text_ended(text);
}

/* ---------------------------------------------------------------- exact pairs */

/** @brief A rational number as a reduced pair: the denominator is positive and shares no divisor with the top. */
typedef struct
{
    OriorExactInteger top;   /**< The numerator. */
    OriorExactInteger under; /**< The denominator, positive. */
} ExactPair;

/**
 * @brief The quotient of a division rounded toward minus infinity, as the floor division of Python rounds.
 *
 * @param[in]  numerator The dividend [BORROWS].
 * @param[in]  divisor   The divisor, not zero [BORROWS].
 * @param[out] quotient  The quotient [BORROWS].
 */
static void floor_divide(const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                         OriorExactInteger *quotient)
{
    OriorExactInteger remainder;
    ring_require(orior_exact_divide(numerator, divisor, quotient, &remainder), "division");
    if ((remainder.sign != 0) && ((numerator->sign * divisor->sign) < 0))
    {
        OriorExactInteger one;
        big_set(&one, 1);
        ring_require(orior_exact_subtract(quotient, &one, quotient), "subtract");
    }
}

/**
 * @brief The reduced pair of a numerator and a denominator.
 *
 * @param[in]  top   The numerator [BORROWS].
 * @param[in]  under The denominator, not zero [BORROWS].
 * @param[out] pair  The reduced pair [BORROWS].
 */
static void pair_reduced(const OriorExactInteger *top, const OriorExactInteger *under, ExactPair *pair)
{
    OriorExactInteger numerator = *top;
    OriorExactInteger denominator = *under;
    if (denominator.sign < 0)
    {
        numerator.sign = -numerator.sign;
        denominator.sign = 1;
    }
    OriorExactInteger divisor;
    ring_require(orior_exact_gcd(&numerator, &denominator, &divisor), "gcd");
    ring_require(orior_exact_divide_exact(&numerator, &divisor, &pair->top), "exact division");
    ring_require(orior_exact_divide_exact(&denominator, &divisor, &pair->under), "exact division");
}

/**
 * @brief The reduced pair of two machine integers.
 *
 * @param[in]  top   The numerator.
 * @param[in]  under The denominator. It is not zero.
 * @param[out] pair  The reduced pair [BORROWS].
 */
static void pair_small(embed_i64 top, embed_i64 under, ExactPair *pair)
{
    OriorExactInteger numerator;
    OriorExactInteger denominator;
    big_set(&numerator, top);
    big_set(&denominator, under);
    pair_reduced(&numerator, &denominator, pair);
}

/**
 * @brief The sum of two reduced pairs.
 *
 * @param[in]  left  First addend [BORROWS].
 * @param[in]  right Second addend [BORROWS].
 * @param[out] sum   The sum [BORROWS].
 */
static void pair_add(const ExactPair *left, const ExactPair *right, ExactPair *sum)
{
    OriorExactInteger first;
    OriorExactInteger second;
    OriorExactInteger under;
    ring_require(orior_exact_multiply(&left->top, &right->under, &first), "multiply");
    ring_require(orior_exact_multiply(&right->top, &left->under, &second), "multiply");
    ring_require(orior_exact_add(&first, &second, &first), "add");
    ring_require(orior_exact_multiply(&left->under, &right->under, &under), "multiply");
    pair_reduced(&first, &under, sum);
}

/**
 * @brief Appends a pair to a text, as top/under.
 *
 * @param[in,out] text The text [BORROWS].
 * @param[in]     pair The pair [BORROWS].
 */
static void text_pair(ReachText *text, const ExactPair *pair)
{
    text_big(text, &pair->top);
    mmgr_line_put(&text->line, "/");
    text_big(text, &pair->under);
}

/**
 * @brief An exact integer raised to a power of at least zero.
 *
 * @param[in]  base     The base [BORROWS].
 * @param[in]  exponent The power.
 * @param[out] result   The power of the base [BORROWS].
 */
static void big_power(const OriorExactInteger *base, embed_u32 exponent, OriorExactInteger *result)
{
    big_set(result, 1);
    for (embed_u32 step = 0u; step < exponent; step += 1u)
    {
        ring_require(orior_exact_multiply(result, base, result), "multiply");
    }
}

/**
 * @brief Ten raised to a power, as an exact integer.
 *
 * @param[in]  power  The power.
 * @param[out] result The value [BORROWS].
 */
static void ten_to(embed_u32 power, OriorExactInteger *result)
{
    big_set(result, 1);
    ring_require(orior_exact_scale_by_ten(result, power), "scale");
}

/* ---------------------------------------------------------------- the boundary function, by probes */

/**
 * @brief What a probe reaches at a format and a horizon, as canonical text.
 *
 * @param[in]  context       The object of the probe [BORROWS].
 * @param[in]  format_level  The scale.
 * @param[in]  horizon_level The horizon.
 * @param[out] reached       The canonical text [BORROWS].
 */
typedef void (*ReachFunction)(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached);

/** @brief The verdict of the probes on one object. */
typedef struct
{
    const char *type;     /**< The boundary type. */
    int gap;              /**< Whether a gap to the target exists. */
    int moved_by_format;  /**< Whether a higher scale moves the reach. */
    int moved_by_horizon; /**< Whether a higher horizon moves the reach. */
} Verdict;

/**
 * @brief Reads the type off the object: a gap to the target, and what each probe moves.
 *
 * @param[in] reach         What the object holds at a format and a horizon [BORROWS].
 * @param[in] context       The object [BORROWS].
 * @param[in] format_level  The scale.
 * @param[in] horizon_level The horizon.
 * @param[in] target        The canonical text of the target [BORROWS].
 * @return                  The verdict. A probe raises one setting by one.
 */
static Verdict boundary_type(ReachFunction reach, const void *context, embed_i64 format_level, embed_i64 horizon_level,
                             ReachText *target)
{
    ReachText here;
    ReachText by_format;
    ReachText by_horizon;
    text_begin(&here);
    text_begin(&by_format);
    text_begin(&by_horizon);
    reach(context, format_level, horizon_level, &here);
    reach(context, format_level + 1, horizon_level, &by_format);
    reach(context, format_level, horizon_level + 1, &by_horizon);
    Verdict verdict;
    verdict.gap = !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text_read(&here), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = text_read(target), .ci = EMBED_FALSE);
    verdict.moved_by_format =
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text_read(&by_format), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = text_read(&here), .ci = EMBED_FALSE);
    verdict.moved_by_horizon =
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text_read(&by_horizon), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = text_read(&here), .ci = EMBED_FALSE);
    if (!verdict.gap)
    {
        verdict.type = "none";
    }
    else if (verdict.moved_by_format && verdict.moved_by_horizon)
    {
        verdict.type = "format and completeness";
    }
    else if (verdict.moved_by_format)
    {
        verdict.type = "format";
    }
    else if (verdict.moved_by_horizon)
    {
        verdict.type = "completeness";
    }
    else
    {
        verdict.type = "measurement";
    }
    text_free(&here);
    text_free(&by_format);
    text_free(&by_horizon);
    return verdict;
}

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
 * @brief Writes one verdict on one line.
 *
 * @param[in] out     The stream [BORROWS].
 * @param[in] name    The name of the object [BORROWS].
 * @param[in] verdict The verdict.
 */
static void describe(PlatformFile *out, const char *name, Verdict verdict)
{
    mmgr_line_put(platform_file_line(out), "    ");
    mmgr_line_put_columns(platform_file_line(out), name, 48u);
    mmgr_line_put(platform_file_line(out), " gap ");
    mmgr_line_put_columns(platform_file_line(out), truth(verdict.gap), 5u);
    mmgr_line_put(platform_file_line(out), " format ");
    mmgr_line_put_columns(platform_file_line(out), truth(verdict.moved_by_format), 5u);
    mmgr_line_put(platform_file_line(out), " horizon ");
    mmgr_line_put_columns(platform_file_line(out), truth(verdict.moved_by_horizon), 5u);
    mmgr_line_put(platform_file_line(out), " -> ");
    mmgr_line_put(platform_file_line(out), verdict.type);
    mmgr_line_put(platform_file_line(out), "\n");
}

/**
 * @brief Writes a list of truth values as Python prints a list.
 *
 * @param[in] out    The stream [BORROWS].
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 */
static void print_truths(PlatformFile *out, const int *values, embed_word count)
{
    platform_file_text_put("[", out);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(platform_file_line(out), (at > 0u) ? ", " : "");
        mmgr_line_put(platform_file_line(out), truth(values[at]));
    }
    platform_file_text_put("]", out);
}

/* ---------------------------------------------------------------- positive controls, type known by construction */

/** @brief A prime for a number-theoretic transform, with the 2-adic order of p - 1 and a primitive root. */
typedef struct
{
    embed_u64 prime;     /**< The prime. */
    embed_u64 order;     /**< The 2-adic order of p - 1. */
    embed_u64 generator; /**< A primitive root. */
} FormatPrime;

/** @brief The two formats: 119 * 2^23 + 1, and 15 * 2^27 + 1. */
static const FormatPrime FORMAT_PRIMES[2] = {{998244353u, 23u, 3u}, {2013265921u, 27u, 31u}};

/**
 * @brief A power modulo a prime below 2^31. Each product is below 2^62, and fits 64 bits.
 *
 * @param[in] base     The base.
 * @param[in] exponent The power.
 * @param[in] prime    The modulus.
 * @return             base^exponent mod prime.
 */
static embed_u64 power_mod(embed_u64 base, embed_u64 exponent, embed_u64 prime)
{
    embed_u64 result = 1u;
    embed_u64 square = base % prime;
    while (exponent > 0u)
    {
        if ((exponent & 1u) != 0u)
        {
            result = (result * square) % prime;
        }
        square = (square * square) % prime;
        exponent >>= 1u;
    }
    return result;
}

/**
 * @brief Whether a prime has a root of unity of an exact order.
 *
 * @param[in] prime     The prime.
 * @param[in] generator A primitive root.
 * @param[in] length    The order.
 * @return              1 where a root of exactly that order exists.
 */
static int has_root_of_order(embed_u64 prime, embed_u64 generator, embed_u64 length)
{
    if (((prime - 1u) % length) != 0u)
    {
        return 0;
    }
    const embed_u64 root = power_mod(generator, (prime - 1u) / length, prime);
    return (power_mod(root, length, prime) == 1u) && (power_mod(root, length / 2u, prime) != 1u);
}

/**
 * @brief The power-of-two exponents up to the horizon whose length has a root modulo the prime of the format.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  The format, which picks the prime.
 * @param[in]  horizon_level The highest exponent.
 * @param[out] reached       The exponents [BORROWS].
 */
static void ntt_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    const FormatPrime *const format = &FORMAT_PRIMES[(format_level < 1) ? 0 : 1];
    mmgr_line_put(&reached->line, "N:");
    for (embed_i64 exponent = 1; exponent <= horizon_level; exponent += 1)
    {
        if (has_root_of_order(format->prime, format->generator, (embed_u64)1u << (embed_u64)exponent))
        {
            mmgr_line_decimal_signed(&reached->line, (long long)exponent);
            mmgr_line_put(&reached->line, ",");
        }
    }
}

/**
 * @brief The set {1..count} in the canonical form of ntt_reach.
 *
 * @param[in]  count The largest member.
 * @param[out] text  The text [BORROWS].
 */
static void ntt_target(embed_i64 count, ReachText *text)
{
    mmgr_line_put(&text->line, "N:");
    for (embed_i64 exponent = 1; exponent <= count; exponent += 1)
    {
        mmgr_line_decimal_signed(&text->line, (long long)exponent);
        mmgr_line_put(&text->line, ",");
    }
}

/**
 * @brief The leaves of a full 3-ary tree of depth 12 within the horizon. The scale plays no part.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  Unused.
 * @param[in]  horizon_level The horizon.
 * @param[out] reached       The count [BORROWS].
 */
static void tree_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    (void)format_level;
    embed_i64 count = 1;
    for (embed_i64 depth = 0; depth < ((horizon_level < 12) ? horizon_level : 12); depth += 1)
    {
        count *= 3;
    }
    {
        mmgr_line_put(&reached->line, "T:");
        mmgr_line_decimal_signed(&reached->line, (long long)count);
    }
}

/**
 * @brief The fixed count 3^7, a probe with the horizon cut: the null for the classifier.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  Unused.
 * @param[in]  horizon_level Unused.
 * @param[out] reached       The count [BORROWS].
 */
static void blind_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    (void)format_level;
    (void)horizon_level;
    {
        mmgr_line_put(&reached->line, "T:");
        mmgr_line_decimal_signed(&reached->line, 2187LL);
    }
}

/**
 * @brief The deposit read at a count of decimal places, at least its own six, as a reduced pair.
 *
 * @param[in]  places The places.
 * @param[out] pair   The value [BORROWS].
 */
static void deposit_at(embed_i64 places, ExactPair *pair)
{
    // The places are small, and fit an embed_u32: a probe raises them by one from six or thirty.
    const embed_u32 digits = (places > (embed_i64)DEPOSIT_PLACES) ? (embed_u32)places : DEPOSIT_PLACES;
    OriorExactInteger top;
    big_set(&top, DEPOSIT_TOP);
    ring_require(orior_exact_scale_by_ten(&top, digits - DEPOSIT_PLACES), "scale");
    OriorExactInteger under;
    ten_to(digits, &under);
    pair_reduced(&top, &under, pair);
}

/**
 * @brief The stand-in true value, as a reduced pair.
 *
 * @param[out] pair The value [BORROWS].
 */
static void truth_value(ExactPair *pair)
{
    OriorExactInteger top;
    big_set(&top, TRUTH_TOP);
    OriorExactInteger under;
    ten_to(TRUTH_PLACES, &under);
    pair_reduced(&top, &under, pair);
}

/**
 * @brief The deposit at the scale of the format. The horizon plays no part.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  The scale.
 * @param[in]  horizon_level Unused.
 * @param[out] reached       The value [BORROWS].
 */
static void deposit_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    (void)horizon_level;
    ExactPair pair;
    deposit_at(format_level, &pair);
    mmgr_line_put(&reached->line, "P:");
    text_pair(reached, &pair);
}

/**
 * @brief The rational 22/7, the same at every setting.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  Unused.
 * @param[in]  horizon_level Unused.
 * @param[out] reached       The value [BORROWS].
 */
static void rational_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    (void)format_level;
    (void)horizon_level;
    ExactPair pair;
    pair_small(22, 7, &pair);
    mmgr_line_put(&reached->line, "P:");
    text_pair(reached, &pair);
}

/**
 * @brief Four objects whose type the construction fixes, and the null that shows the limit of the probes.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where each object has its forced type.
 */
static int report_controls(PlatformFile *out)
{
    platform_file_text_put("  positive controls: four objects whose type is fixed by construction\n", out);
    ReachText target;
    text_begin(&target);
    ntt_target(25, &target);
    const Verdict ntt = boundary_type(ntt_reach, EMBED_NULL, 0, 25, &target);
    text_free(&target);

    text_begin(&target);
    {
        mmgr_line_put(&target.line, "T:");
        mmgr_line_decimal_signed(&target.line, 531441LL);
    }
    const Verdict tree = boundary_type(tree_reach, EMBED_NULL, 0, 7, &target);
    const Verdict blind = boundary_type(blind_reach, EMBED_NULL, 0, 7, &target);
    text_free(&target);

    ExactPair truth_pair;
    truth_value(&truth_pair);
    text_begin(&target);
    mmgr_line_put(&target.line, "P:");
    text_pair(&target, &truth_pair);
    const Verdict deposit = boundary_type(deposit_reach, EMBED_NULL, 6, 0, &target);
    text_free(&target);

    text_begin(&target);
    rational_reach(EMBED_NULL, 0, 0, &target);
    const Verdict exact_value = boundary_type(rational_reach, EMBED_NULL, 0, 0, &target);
    text_free(&target);

    describe(out, "NTT length, prime 119*2^23+1, horizon 2^25", ntt);
    describe(out, "3-ary tree count at horizon 7 of 12", tree);
    describe(out, "a deposit of 6 places against its true value", deposit);
    describe(out, "the rational 22/7 against itself", exact_value);
    // The null for the classifier: a probe that cannot move the object reports measurement.
    describe(out, "null: the tree count with the horizon probe cut", blind);
    platform_file_text_put("    the null shows the limit: measurement means unmoved by OUR probes, and only that\n\n",
                           out);
    return (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ntt.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "format", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tree.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "completeness", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = deposit.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "measurement", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = exact_value.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "none", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = blind.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "measurement", .ci = EMBED_FALSE));
}

/* ---------------------------------------------------------------- pi as a scaled integer, Machin 1706 */

/**
 * @brief arctan(1 / whole) times the scale, by its series, each term cut toward zero.
 *
 * @param[in]  whole  The reciprocal of the argument.
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The scaled arctangent [BORROWS].
 */
static void arctan_reciprocal(embed_i64 whole, const OriorExactInteger *scale, OriorExactInteger *result)
{
    orior_exact_zero(result);
    OriorExactInteger power;
    big_set(&power, whole);
    OriorExactInteger whole_squared;
    big_set(&whole_squared, whole * whole);
    int sign = 1;
    for (embed_i64 index = 0;; index += 1)
    {
        OriorExactInteger divisor;
        OriorExactInteger odd;
        big_set(&odd, (2 * index) + 1);
        ring_require(orior_exact_multiply(&odd, &power, &divisor), "multiply");
        OriorExactInteger term;
        OriorExactInteger remainder;
        ring_require(orior_exact_divide(scale, &divisor, &term, &remainder), "division");
        if (term.sign == 0)
        {
            return;
        }
        if (sign > 0)
        {
            ring_require(orior_exact_add(result, &term, result), "add");
        }
        else
        {
            ring_require(orior_exact_subtract(result, &term, result), "subtract");
        }
        sign = -sign;
        ring_require(orior_exact_multiply(&power, &whole_squared, &power), "multiply");
    }
}

/**
 * @brief floor(pi * 10^digits), by the formula of Machin: pi = 16 arctan(1/5) - 4 arctan(1/239).
 *
 * @param[in]  digits The decimal places.
 * @param[out] result The scaled pi [BORROWS].
 */
static void pi_scaled(embed_u32 digits, OriorExactInteger *result)
{
    // The last value, kept. Every call of a run asks for the same few places.
    static embed_u32 cached_digits = 0u;
    static OriorExactInteger cached;
    if (cached_digits == digits)
    {
        *result = cached;
        return;
    }
    const embed_u32 guard = 10u;
    OriorExactInteger scale;
    ten_to(digits + guard, &scale);
    OriorExactInteger fifth;
    OriorExactInteger part;
    arctan_reciprocal(5, &scale, &fifth);
    arctan_reciprocal(239, &scale, &part);
    OriorExactInteger sixteen;
    OriorExactInteger four;
    big_set(&sixteen, 16);
    big_set(&four, 4);
    ring_require(orior_exact_multiply(&fifth, &sixteen, &fifth), "multiply");
    ring_require(orior_exact_multiply(&part, &four, &part), "multiply");
    OriorExactInteger value;
    ring_require(orior_exact_subtract(&fifth, &part, &value), "subtract");
    OriorExactInteger cut;
    ten_to(guard, &cut);
    floor_divide(&value, &cut, result);
    cached = *result;
    cached_digits = digits;
}

/**
 * @brief floor(10^digits * (sum_p c_p pi^p) / den), for the real (part 0) or imaginary (part 1) integers.
 *
 * @param[in]  poly        The polynomial [BORROWS].
 * @param[in]  denominator The denominator [BORROWS].
 * @param[in]  part        0 for the real parts, 1 for the imaginary parts.
 * @param[in]  digits      The decimal places.
 * @param[out] result      The floor [BORROWS].
 * @note Pi enters as a scaled integer with 20 places past `digits`. The floor is exact, unless the true expansion
 *       runs twenty nines at that place. The probe compares values, and a value with pi in it moves.
 */
static void evaluate_part(const PiPoly *poly, const OriorExactInteger *denominator, unsigned part, embed_u32 digits,
                          OriorExactInteger *result)
{
    const embed_u32 work = digits + 20u;
    OriorExactInteger pi_value;
    pi_scaled(work, &pi_value);
    ExactPair total;
    pair_small(0, 1, &total);
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        const PiTerm *const term = &poly->terms[at];
        const OriorExactInteger *const coefficient = (part == 0u) ? &term->real : &term->imaginary;
        if (coefficient->sign == 0)
        {
            continue;
        }
        // The power is a small count of factors of pi. Its magnitude fits an embed_u32.
        const embed_u32 magnitude = (term->power < 0) ? (embed_u32)(-term->power) : (embed_u32)term->power;
        OriorExactInteger pi_power;
        big_power(&pi_value, magnitude, &pi_power);
        OriorExactInteger ten_power;
        ten_to(work * magnitude, &ten_power);
        OriorExactInteger top;
        ExactPair piece;
        if (term->power >= 0)
        {
            ring_require(orior_exact_multiply(coefficient, &pi_power, &top), "multiply");
            pair_reduced(&top, &ten_power, &piece);
        }
        else
        {
            ring_require(orior_exact_multiply(coefficient, &ten_power, &top), "multiply");
            pair_reduced(&top, &pi_power, &piece);
        }
        ExactPair sum;
        pair_add(&total, &piece, &sum);
        total = sum;
    }
    OriorExactInteger numerator = total.top;
    ring_require(orior_exact_scale_by_ten(&numerator, digits), "scale");
    OriorExactInteger under;
    ring_require(orior_exact_multiply(&total.under, denominator, &under), "multiply");
    floor_divide(&numerator, &under, result);
}

/* ---------------------------------------------------------------- their sets */

/**
 * @brief The modes of a field with |k|_inf at most a radius.
 *
 * @param[in]  vector The field [BORROWS].
 * @param[in]  radius The radius.
 * @param[out] result The field in the box [BORROWS].
 */
static void within(const TorusVector *vector, embed_i64 radius, TorusVector *result)
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_within_box(&vector->axis[axis], radius, &result->axis[axis]);
    }
}

/**
 * @brief The exact rows of a field: axis, mode, denominator and every term of the polynomial, as canonical text.
 *
 * @param[in]  vector The field [BORROWS].
 * @param[out] rows   The rows [BORROWS].
 */
static void exact_rows(const TorusVector *vector, ReachText *rows)
{
    mmgr_line_put(&rows->line, "E|");
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const TorusScalar *const scalar = &vector->axis[axis];
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            const ModeEntry *const entry = &scalar->entries[at];
            {
                mmgr_line_decimal(&rows->line, axis, 1u);
                mmgr_line_put(&rows->line, "(");
                mmgr_line_decimal_signed(&rows->line, (int)entry->mode[0]);
                mmgr_line_put(&rows->line, ",");
                mmgr_line_decimal_signed(&rows->line, (int)entry->mode[1]);
                mmgr_line_put(&rows->line, ",");
                mmgr_line_decimal_signed(&rows->line, (int)entry->mode[2]);
                mmgr_line_put(&rows->line, ")");
            }
            text_big(rows, &scalar->denominator);
            for (embed_word term = 0u; term < entry->poly.count; term += 1u)
            {
                {
                    mmgr_line_put(&rows->line, "[");
                    mmgr_line_decimal_signed(&rows->line, (int)entry->poly.terms[term].power);
                    mmgr_line_put(&rows->line, ":");
                }
                text_big(rows, &entry->poly.terms[term].real);
                mmgr_line_put(&rows->line, ",");
                text_big(rows, &entry->poly.terms[term].imaginary);
                mmgr_line_put(&rows->line, "]");
            }
            mmgr_line_put(&rows->line, ";");
        }
    }
}

/**
 * @brief The coefficients of a field within the horizon, each read as two decimals cut at the scale.
 *
 * @param[in]  context       The field [BORROWS].
 * @param[in]  format_level  The decimal places.
 * @param[in]  horizon_level The radius.
 * @param[out] reached       The rows [BORROWS].
 * @note A cut decimal is a reduced pair. 1/2 read at one place and at two places is the same value. Only a value
 *       whose expansion goes on moves with the scale.
 */
static void decimal_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    const TorusVector *const vector = (const TorusVector *)context;
    TorusVector held;
    within(vector, horizon_level, &held);
    // The scale is thirty or thirty-one places here, and fits an embed_u32.
    const embed_u32 digits = (embed_u32)format_level;
    OriorExactInteger scale;
    ten_to(digits, &scale);
    mmgr_line_put(&reached->line, "D|");
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const TorusScalar *const scalar = &held.axis[axis];
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            const ModeEntry *const entry = &scalar->entries[at];
            {
                mmgr_line_decimal(&reached->line, axis, 1u);
                mmgr_line_put(&reached->line, "(");
                mmgr_line_decimal_signed(&reached->line, (int)entry->mode[0]);
                mmgr_line_put(&reached->line, ",");
                mmgr_line_decimal_signed(&reached->line, (int)entry->mode[1]);
                mmgr_line_put(&reached->line, ",");
                mmgr_line_decimal_signed(&reached->line, (int)entry->mode[2]);
                mmgr_line_put(&reached->line, ")");
            }
            for (unsigned part = 0u; part < 2u; part += 1u)
            {
                OriorExactInteger value;
                evaluate_part(&entry->poly, &scalar->denominator, part, digits, &value);
                ExactPair pair;
                pair_reduced(&value, &scale, &pair);
                mmgr_line_put(&reached->line, " ");
                text_pair(reached, &pair);
            }
            mmgr_line_put(&reached->line, ";");
        }
    }
    vec_free(&held);
}

/**
 * @brief The coefficients of a field within the horizon, exact. The scale is not part of the representation.
 *
 * @param[in]  context       The field [BORROWS].
 * @param[in]  format_level  Unused.
 * @param[in]  horizon_level The radius.
 * @param[out] reached       The rows [BORROWS].
 */
static void ring_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)format_level;
    TorusVector held;
    within((const TorusVector *)context, horizon_level, &held);
    exact_rows(&held, reached);
    vec_free(&held);
}

/**
 * @brief The ABC datum with A as a reduced pair, and B = 2, C = 3.
 *
 * @param[in]  amplitude The amplitude A [BORROWS].
 * @param[out] vector    The field [BORROWS].
 */
static void abc_with_amplitude(const ExactPair *amplitude, TorusVector *vector)
{
    // The amplitudes here have at most thirteen places, and the pair fits embed_i64.
    const embed_i64 top = (embed_i64)amplitude->top.limb[0] | ((embed_i64)amplitude->top.limb[1] << 32);
    const embed_i64 under = (embed_i64)amplitude->under.limb[0] | ((embed_i64)amplitude->under.limb[1] << 32);
    abc_field_fraction(amplitude->top.sign * top, under, 2, 3, vector);
}

/**
 * @brief The generic datum with the amplitude of its first sine as a reduced pair.
 *
 * @param[in]  amplitude The amplitude [BORROWS].
 * @param[out] vector    The field [BORROWS].
 */
static void generic_with_amplitude(const ExactPair *amplitude, TorusVector *vector)
{
    // The amplitudes here have at most thirteen places, and the pair fits embed_i64.
    const embed_i64 top = (embed_i64)amplitude->top.limb[0] | ((embed_i64)amplitude->top.limb[1] << 32);
    const embed_i64 under = (embed_i64)amplitude->under.limb[0] | ((embed_i64)amplitude->under.limb[1] << 32);
    generic_field_fraction(amplitude->top.sign * top, under, vector);
}

/**
 * @brief Frees a list of vector fields.
 *
 * @param[in,out] vectors The fields [BORROWS].
 * @param[in]     count   How many.
 */
static void vectors_free(TorusVector *vectors, embed_word count)
{
    for (embed_word at = 0u; at < count; at += 1u)
    {
        vec_free(&vectors[at]);
    }
}

/**
 * @brief u_2 of the ABC datum with A deposited at the scale, within the horizon.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  The decimal places of the deposit.
 * @param[in]  horizon_level The radius.
 * @param[out] reached       The rows [BORROWS].
 */
static void measured_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    ExactPair amplitude;
    deposit_at(format_level, &amplitude);
    TorusVector datum;
    abc_with_amplitude(&amplitude, &datum);
    TorusVector held[3];
    taylor_velocity(&datum, VISCOSITY, 2u, held, EMBED_NULL);
    TorusVector boxed;
    within(&held[2], horizon_level, &boxed);
    exact_rows(&boxed, reached);
    vec_free(&boxed);
    vectors_free(held, 3u);
    vec_free(&datum);
}

/**
 * @brief Whether u_1 = -4 nu pi^2 u_0 holds per axis, as one row per mode of u_0.
 *
 * @param[in]  coefficients The coefficients u_0 and u_1 [BORROWS].
 * @param[out] rows         The rows [BORROWS].
 */
static void ratio_rows(const TorusVector *coefficients, ReachText *rows)
{
    RingRatio rate;
    decay_rate(VISCOSITY, -4, &rate);
    TorusVector expected;
    vec_times(&coefficients[0], &rate, &expected);
    ratio_free(&rate);
    mmgr_line_put(&rows->line, "R|");
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        const int same = scalar_equal(&coefficients[1].axis[axis], &expected.axis[axis]);
        const TorusScalar *const scalar = &coefficients[0].axis[axis];
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            const embed_i32 *const mode = scalar->entries[at].mode;
            {
                mmgr_line_decimal(&rows->line, axis, 1u);
                mmgr_line_put(&rows->line, "(");
                mmgr_line_decimal_signed(&rows->line, (int)mode[0]);
                mmgr_line_put(&rows->line, ",");
                mmgr_line_decimal_signed(&rows->line, (int)mode[1]);
                mmgr_line_put(&rows->line, ",");
                mmgr_line_decimal_signed(&rows->line, (int)mode[2]);
                mmgr_line_put(&rows->line, ")");
                mmgr_line_put(&rows->line, truth(same));
                mmgr_line_put(&rows->line, ";");
            }
        }
    }
    vec_free(&expected);
}

/**
 * @brief The ratio rows of the ABC datum with A deposited at the scale.
 *
 * @param[in]  context       Unused [BORROWS].
 * @param[in]  format_level  The decimal places of the deposit.
 * @param[in]  horizon_level Unused.
 * @param[out] reached       The rows [BORROWS].
 */
static void ratio_reach(const void *context, embed_i64 format_level, embed_i64 horizon_level, ReachText *reached)
{
    (void)context;
    (void)horizon_level;
    ExactPair amplitude;
    deposit_at(format_level, &amplitude);
    TorusVector datum;
    abc_with_amplitude(&amplitude, &datum);
    TorusVector held[2];
    taylor_velocity(&datum, VISCOSITY, 1u, held, EMBED_NULL);
    ratio_rows(held, reached);
    vectors_free(held, 2u);
    vec_free(&datum);
}

/**
 * @brief Their sets: the Taylor coefficients of (1)-(3) on the unit torus, read by the probes.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where each object has its forced type.
 */
static int report_their_sets(PlatformFile *out)
{
    platform_file_text_put("  their sets: Taylor coefficients of (1)-(3) on the unit torus, read by the probes\n", out);
    TorusVector generic;
    generic_field(&generic);
    TorusVector velocities[4];
    taylor_velocity(&generic, VISCOSITY, 3u, velocities, EMBED_NULL);
    // Its modes reach |k|_inf = 2.
    const TorusVector *const second = &velocities[2];

    ReachText target;
    text_begin(&target);
    exact_rows(second, &target);
    const Verdict decimal_narrow = boundary_type(decimal_reach, second, 30, 1, &target);
    const Verdict decimal_full = boundary_type(decimal_reach, second, 30, 2, &target);
    const Verdict ring_narrow = boundary_type(ring_reach, second, 30, 1, &target);
    const Verdict ring_full = boundary_type(ring_reach, second, 30, 2, &target);
    text_free(&target);
    describe(out, "u_2 in decimals, 30 places, modes |k|_inf <= 1", decimal_narrow);
    describe(out, "u_2 in decimals, 30 places, modes |k|_inf <= 2", decimal_full);
    describe(out, "u_2 in the ring, modes |k|_inf <= 1", ring_narrow);
    describe(out, "u_2 in the ring, modes |k|_inf <= 2", ring_full);

    // A measured amplitude: the ABC datum with A deposited to 6 places, against a stand-in true value.
    ExactPair truth_pair;
    truth_value(&truth_pair);
    TorusVector true_datum;
    abc_with_amplitude(&truth_pair, &true_datum);
    TorusVector true_velocities[3];
    taylor_velocity(&true_datum, VISCOSITY, 2u, true_velocities, EMBED_NULL);
    text_begin(&target);
    exact_rows(&true_velocities[2], &target);
    const Verdict measured = boundary_type(measured_reach, EMBED_NULL, 6, 1, &target);
    text_free(&target);
    describe(out, "u_2 from A deposited to 6 places, against true A", measured);

    // The ratio in which the amplitude cancels: u_1 / u_0 mode by mode is -4 nu pi^2 for either A.
    text_begin(&target);
    ratio_rows(true_velocities, &target);
    const Verdict ratio = boundary_type(ratio_reach, EMBED_NULL, 6, 1, &target);
    const int ratio_all_true =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text_read(&target), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "False", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == EMBED_NULL;
    text_free(&target);
    describe(out, "u_1/u_0 = -4 nu pi^2, deposit against true A", ratio);
    {
        mmgr_line_put(platform_file_line(out), "    the ratio identity holds at every mode for the true amplitude: ");
        mmgr_line_put(platform_file_line(out), truth(ratio_all_true));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }

    vectors_free(true_velocities, 3u);
    vec_free(&true_datum);
    vectors_free(velocities, 4u);
    vec_free(&generic);
    return (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = decimal_narrow.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "format and completeness", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = decimal_full.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "format", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ring_narrow.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "completeness", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ring_full.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "none", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = measured.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "measurement", .ci = EMBED_FALSE)) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = ratio.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "none", .ci = EMBED_FALSE)) &&
           ratio_all_true;
}

/* ---------------------------------------------------------------- inheritance through the chain of constructors */

/**
 * @brief Whether the difference of two fields is zero.
 *
 * @param[in] left  First field [BORROWS].
 * @param[in] right Second field [BORROWS].
 * @return          1 where they differ.
 */
static int differ(const TorusVector *left, const TorusVector *right)
{
    TorusVector difference;
    vec_sub(left, right, &difference);
    const int nonzero = !vec_is_zero(&difference);
    vec_free(&difference);
    return nonzero;
}

/**
 * @brief Which types the chain datum -> u_1 -> u_2 -> u_3 carries forward.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where each inheritance has its forced outcome.
 */
static int report_inheritance(PlatformFile *out)
{
    platform_file_text_put("  inheritance: which types the chain datum -> u_1 -> u_2 -> u_3 carries forward\n", out);
    enum
    {
        DEPTH = 3
    };
    TorusVector generic;
    generic_field(&generic);
    TorusVector velocities[DEPTH + 1];
    taylor_velocity(&generic, VISCOSITY, DEPTH, velocities, EMBED_NULL);

    // Format: in the ring, the scale probe is silent at every order. In decimals, it moves once pi enters.
    int ring_silent[DEPTH + 1];
    int decimal_moves[DEPTH + 1];
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        const TorusVector *const held = &velocities[step];
        const embed_i64 radius = vec_mode_radius(held);
        ReachText target;
        text_begin(&target);
        exact_rows(held, &target);
        ring_silent[step] = !boundary_type(ring_reach, held, 30, radius, &target).moved_by_format;
        decimal_moves[step] = boundary_type(decimal_reach, held, 30, radius, &target).moved_by_format;
        text_free(&target);
    }
    int decimal_pattern = !decimal_moves[0];
    for (unsigned step = 1u; step <= DEPTH; step += 1u)
    {
        decimal_pattern = decimal_pattern && decimal_moves[step];
    }
    {
        mmgr_line_put(platform_file_line(out), "    format, ring:     scale probe silent at orders 0..");
        mmgr_line_decimal_signed(platform_file_line(out), DEPTH);
        mmgr_line_put(platform_file_line(out), ": ");
    }
    print_truths(out, ring_silent, DEPTH + 1u);
    {
        mmgr_line_put(platform_file_line(out), "\n    format, decimals: scale probe moves at orders 0..");
        mmgr_line_decimal_signed(platform_file_line(out), DEPTH);
        mmgr_line_put(platform_file_line(out), ":  ");
    }
    print_truths(out, decimal_moves, DEPTH + 1u);
    platform_file_text_put(
        "\n      silent at the datum, whose coefficients are rational, and moving from order 1 on: the\n", out);
    {
        mmgr_line_put(platform_file_line(out),
                      "      derivative brings pi in, and a coefficient with pi has no last digit: ");
        mmgr_line_put(platform_file_line(out), truth(decimal_pattern));
        mmgr_line_put(platform_file_line(out), "\n");
    }

    // Measurement: the gap of a deposit passes to every order. On the linear ABC solution it passes exactly,
    // gap_m = (-4 nu pi^2)^m gap_0. On the generic datum it is nonzero at every order.
    ExactPair truth_pair;
    truth_value(&truth_pair);
    ExactPair deposit;
    deposit_at(6, &deposit);
    TorusVector datum;
    TorusVector abc_dep[DEPTH + 1];
    TorusVector abc_true[DEPTH + 1];
    abc_with_amplitude(&deposit, &datum);
    taylor_velocity(&datum, VISCOSITY, DEPTH, abc_dep, EMBED_NULL);
    vec_free(&datum);
    abc_with_amplitude(&truth_pair, &datum);
    taylor_velocity(&datum, VISCOSITY, DEPTH, abc_true, EMBED_NULL);
    vec_free(&datum);
    RingRatio rate;
    decay_rate(VISCOSITY, -4, &rate);
    TorusVector gap_0;
    vec_sub(&abc_true[0], &abc_dep[0], &gap_0);
    int abc_gaps[DEPTH + 1];
    int abc_exact = 1;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        abc_gaps[step] = differ(&abc_true[step], &abc_dep[step]);
        TorusVector gap;
        vec_sub(&abc_true[step], &abc_dep[step], &gap);
        RingRatio power;
        ratio_power(&rate, step, &power);
        TorusVector expected;
        vec_times(&gap_0, &power, &expected);
        abc_exact = abc_exact && vec_equal(&gap, &expected);
        vec_free(&gap);
        vec_free(&expected);
        ratio_free(&power);
    }
    ratio_free(&rate);
    vec_free(&gap_0);

    TorusVector gen_dep[DEPTH + 1];
    TorusVector gen_true[DEPTH + 1];
    generic_with_amplitude(&deposit, &datum);
    taylor_velocity(&datum, VISCOSITY, DEPTH, gen_dep, EMBED_NULL);
    vec_free(&datum);
    generic_with_amplitude(&truth_pair, &datum);
    taylor_velocity(&datum, VISCOSITY, DEPTH, gen_true, EMBED_NULL);
    vec_free(&datum);
    int gen_gaps[DEPTH + 1];
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        gen_gaps[step] = differ(&gen_true[step], &gen_dep[step]);
    }
    {
        mmgr_line_put(platform_file_line(out), "    measurement, ABC:     gap nonzero at orders 0..");
        mmgr_line_decimal_signed(platform_file_line(out), DEPTH);
        mmgr_line_put(platform_file_line(out), ": ");
    }
    print_truths(out, abc_gaps, DEPTH + 1u);
    {
        mmgr_line_put(platform_file_line(out), " ; gap_m = (-4 nu pi^2)^m gap_0 exactly: ");
        mmgr_line_put(platform_file_line(out), truth(abc_exact));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    measurement, generic: gap nonzero at orders 0..");
        mmgr_line_decimal_signed(platform_file_line(out), DEPTH);
        mmgr_line_put(platform_file_line(out), ": ");
    }
    print_truths(out, gen_gaps, DEPTH + 1u);
    platform_file_text_put(" (carried, not lowered by any order)\n", out);

    // Completeness: the modes outside a fixed horizon, per order, pass forward and grow.
    embed_word outside[DEPTH + 1];
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        outside[step] = vec_modes_outside(&velocities[step], 1);
    }
    int growing = outside[DEPTH] > outside[0];
    for (unsigned step = 0u; step < DEPTH; step += 1u)
    {
        growing = growing && (outside[step + 1u] >= outside[step]);
    }
    {
        mmgr_line_put(platform_file_line(out), "    completeness: modes outside |k|_inf <= 1 at orders 0..");
        mmgr_line_decimal_signed(platform_file_line(out), DEPTH);
        mmgr_line_put(platform_file_line(out), ": [");
    }
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        mmgr_line_put(platform_file_line(out), (step > 0u) ? ", " : "");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)outside[step], 1u);
    }
    {
        mmgr_line_put(platform_file_line(out), "] ; carried and growing: ");
        mmgr_line_put(platform_file_line(out), truth(growing));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }

    int all_ring_silent = 1;
    int all_abc_gaps = 1;
    int all_gen_gaps = 1;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        all_ring_silent = all_ring_silent && ring_silent[step];
        all_abc_gaps = all_abc_gaps && abc_gaps[step];
        all_gen_gaps = all_gen_gaps && gen_gaps[step];
    }
    vectors_free(gen_true, DEPTH + 1u);
    vectors_free(gen_dep, DEPTH + 1u);
    vectors_free(abc_true, DEPTH + 1u);
    vectors_free(abc_dep, DEPTH + 1u);
    vectors_free(velocities, DEPTH + 1u);
    vec_free(&generic);
    return all_ring_silent && decimal_pattern && all_abc_gaps && abc_exact && all_gen_gaps && growing;
}

/* ---------------------------------------------------------------- the constructor of disjoint translates, its algebra
 *
 * Polynomials in y = 8 x with integer coefficients, lowest power first. The unit interval is y in [0, 8]. A
 * piecewise polynomial is a list of (lower, upper, polynomial) on integer cells, and zero off its pieces. */

/** @brief A polynomial in y with exact integer coefficients, lowest power first. */
typedef struct
{
    OriorExactInteger *values; /**< The coefficients [OWNS]. */
    embed_word count;          /**< How many coefficients. At least one. */
} LinePoly;

/** @brief One piece of a piecewise polynomial: a polynomial on the cell [lower, upper]. */
typedef struct
{
    embed_i64 lower; /**< The lower end of the cell. */
    embed_i64 upper; /**< The upper end of the cell. */
    LinePoly poly;   /**< The polynomial on the cell. */
} LinePiece;

/** @brief A piecewise polynomial: pieces on integer cells. */
typedef struct
{
    LinePiece *pieces;   /**< The pieces [OWNS]. */
    embed_word count;    /**< How many pieces. */
    embed_word capacity; /**< How many pieces the cell holds, a count known before it fills. */
} Piecewise;

/**
 * @brief A polynomial of a count of zero coefficients.
 *
 * @param[in]  count The count, at least one.
 * @param[out] poly  The polynomial [BORROWS].
 */
static void line_zero(embed_word count, LinePoly *poly)
{
    // the pieces keep their polynomials past this call: the persistent tier
    poly->values = (OriorExactInteger *)platform_cell_cleared(count, EMBED_SIZEOF(OriorExactInteger),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (poly->values == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  out of memory");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    poly->count = count;
}

/**
 * @brief A polynomial from machine integers.
 *
 * @param[in]  values The coefficients, lowest power first [BORROWS].
 * @param[in]  count  How many.
 * @param[out] poly   The polynomial [BORROWS].
 */
static void line_from(const embed_i64 *values, embed_word count, LinePoly *poly)
{
    line_zero(count, poly);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        big_set(&poly->values[at], values[at]);
    }
}

/**
 * @brief A copy of a polynomial.
 *
 * @param[in]  source The polynomial [BORROWS].
 * @param[out] copy   The copy [BORROWS].
 */
static void line_copy(const LinePoly *source, LinePoly *copy)
{
    line_zero(source->count, copy);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy->values, .src = source->values,
               .bytes = source->count * EMBED_SIZEOF(OriorExactInteger));
}

/**
 * @brief Frees a polynomial.
 *
 * @param[in,out] poly The polynomial [BORROWS].
 */
static void line_free(LinePoly *poly)
{
    platform_cell_released(poly->values, platform_place_g_program_owner);
    poly->values = EMBED_NULL;
    poly->count = 0u;
}

/**
 * @brief The product of two polynomials.
 *
 * @param[in]  left    First factor [BORROWS].
 * @param[in]  right   Second factor [BORROWS].
 * @param[out] product The product [BORROWS].
 */
static void line_mul(const LinePoly *left, const LinePoly *right, LinePoly *product)
{
    line_zero(left->count + right->count - 1u, product);
    for (embed_word left_at = 0u; left_at < left->count; left_at += 1u)
    {
        for (embed_word right_at = 0u; right_at < right->count; right_at += 1u)
        {
            OriorExactInteger term;
            ring_require(orior_exact_multiply(&left->values[left_at], &right->values[right_at], &term), "multiply");
            OriorExactInteger *const into = &product->values[left_at + right_at];
            ring_require(orior_exact_add(into, &term, into), "add");
        }
    }
}

/**
 * @brief Adds a polynomial into a running sum.
 *
 * @param[in,out] total The running sum [BORROWS].
 * @param[in]     poly  The polynomial to add [BORROWS].
 */
static void line_accumulate(LinePoly *total, const LinePoly *poly)
{
    if (poly->count > total->count)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  a sum holds fewer coefficients than a term that it adds");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        ring_require(orior_exact_add(&total->values[at], &poly->values[at], &total->values[at]), "add");
    }
}

/**
 * @brief The derivative d/dx = 8 d/dy, on the lattice of eighths.
 *
 * @param[in]  poly   The polynomial [BORROWS].
 * @param[out] result The derivative [BORROWS].
 */
static void line_derivative(const LinePoly *poly, LinePoly *result)
{
    if (poly->count < 2u)
    {
        line_zero(1u, result);
        return;
    }
    line_zero(poly->count - 1u, result);
    for (embed_word at = 1u; at < poly->count; at += 1u)
    {
        OriorExactInteger factor;
        big_set(&factor, 8 * (embed_i64)at);
        ring_require(orior_exact_multiply(&poly->values[at], &factor, &result->values[at - 1u]), "multiply");
    }
}

/**
 * @brief Whether every coefficient of a polynomial is zero.
 *
 * @param[in] poly The polynomial [BORROWS].
 * @return         1 where it is zero.
 */
static int line_is_zero(const LinePoly *poly)
{
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        if (poly->values[at].sign != 0)
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief The exact integral of a polynomial over [lower, upper] in y, as a reduced pair.
 *
 * @param[in]  poly  The polynomial [BORROWS].
 * @param[in]  lower The lower end.
 * @param[in]  upper The upper end.
 * @param[out] total The integral [BORROWS].
 */
static void line_integral(const LinePoly *poly, embed_i64 lower, embed_i64 upper, ExactPair *total)
{
    pair_small(0, 1, total);
    OriorExactInteger low;
    OriorExactInteger high;
    big_set(&low, lower);
    big_set(&high, upper);
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        // The exponent is at + 1, a count of coefficients, and fits an embed_u32.
        OriorExactInteger high_power;
        OriorExactInteger low_power;
        big_power(&high, (embed_u32)(at + 1u), &high_power);
        big_power(&low, (embed_u32)(at + 1u), &low_power);
        OriorExactInteger span;
        ring_require(orior_exact_subtract(&high_power, &low_power, &span), "subtract");
        OriorExactInteger top;
        ring_require(orior_exact_multiply(&poly->values[at], &span, &top), "multiply");
        OriorExactInteger under;
        big_set(&under, (embed_i64)at + 1);
        ExactPair piece;
        pair_reduced(&top, &under, &piece);
        ExactPair sum;
        pair_add(total, &piece, &sum);
        *total = sum;
    }
}

/**
 * @brief Frees a piecewise polynomial.
 *
 * @param[in,out] pieces The piecewise polynomial [BORROWS].
 */
static void piecewise_free(Piecewise *pieces)
{
    for (embed_word at = 0u; at < pieces->count; at += 1u)
    {
        line_free(&pieces->pieces[at].poly);
    }
    platform_cell_released(pieces->pieces, platform_place_g_program_owner);
    pieces->pieces = EMBED_NULL;
    pieces->count = 0u;
    pieces->capacity = 0u;
}

/**
 * @brief An empty piecewise polynomial, its cell taken once at the count of pieces that it can hold.
 *
 * @param[out] pieces   The piecewise polynomial [BORROWS].
 * @param[in]  capacity The most pieces that it holds.
 * @param[in]  tier     PLATFORM_TIER_TEMPORARY where the call that takes it gives it back, else the persistent tier.
 */
static void piecewise_taken(Piecewise *pieces, embed_word capacity, int tier)
{
    pieces->pieces = (LinePiece *)platform_cell_taken((capacity + 1u) * EMBED_SIZEOF(LinePiece),
                                                      platform_place_g_program_owner, tier);
    if (pieces->pieces == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  out of memory");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    pieces->count = 0u;
    pieces->capacity = capacity;
}

/**
 * @brief Appends a piece, and takes its polynomial.
 *
 * @param[in,out] pieces The piecewise polynomial, taken at a count that holds the piece [BORROWS].
 * @param[in]     lower  The lower end.
 * @param[in]     upper  The upper end.
 * @param[in,out] poly   The polynomial. The pieces own it after the call [OWNS].
 */
static void piecewise_push(Piecewise *pieces, embed_i64 lower, embed_i64 upper, LinePoly *poly)
{
    if (pieces->count >= pieces->capacity)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  a piecewise polynomial passed the count that it took");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    pieces->pieces[pieces->count].lower = lower;
    pieces->pieces[pieces->count].upper = upper;
    pieces->pieces[pieces->count].poly = *poly;
    poly->values = EMBED_NULL;
    poly->count = 0u;
    pieces->count += 1u;
}

/**
 * @brief The order of two integers, for qsort.
 *
 * @param[in] left  First integer [BORROWS].
 * @param[in] right Second integer [BORROWS].
 * @return          -1, 0 or 1.
 */
static int point_order(const void *left, const void *right)
{
    const embed_i64 first = *(const embed_i64 *)left;
    const embed_i64 second = *(const embed_i64 *)right;
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

/**
 * @brief Splits on every breakpoint, adds the polynomials that cover each cell, and drops the zero cells.
 *
 * @param[in]  pieces The pieces, in any order [BORROWS].
 * @param[out] result The canonical form [BORROWS].
 */
static void piecewise_canonical(const Piecewise *pieces, Piecewise *result)
{
    result->pieces = EMBED_NULL;
    result->count = 0u;
    result->capacity = 0u;
    const embed_word total = pieces->count * 2u;
    if (total == 0u)
    {
        return;
    }
    embed_i64 *const points = (embed_i64 *)platform_cell_taken(total * EMBED_SIZEOF(embed_i64),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (points == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  out of memory");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    for (embed_word at = 0u; at < pieces->count; at += 1u)
    {
        points[2u * at] = pieces->pieces[at].lower;
        points[(2u * at) + 1u] = pieces->pieces[at].upper;
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(total) * (EMBED_SIZEOF(embed_i64)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = points, .bytes = EMBED_SIZEOF(embed_i64),
                         .scratch = sort_scratch, .count = total, .order = point_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    embed_word distinct = 0u;
    for (embed_word at = 0u; at < total; at += 1u)
    {
        if ((distinct == 0u) || (points[distinct - 1u] != points[at]))
        {
            points[distinct] = points[at];
            distinct += 1u;
        }
    }
    // The result lasts past this call until the caller gives it back. No call below the caller holds that life: the
    // persistent tier. Each pair of next points bounds one piece at most
    piecewise_taken(result, distinct - 1u, PLATFORM_TIER_PERSISTENT);
    for (embed_word at = 0u; (at + 1u) < distinct; at += 1u)
    {
        const embed_i64 lower = points[at];
        const embed_i64 upper = points[at + 1u];
        // The sum takes the coefficients of the widest piece over the cell, and one where no piece covers it.
        embed_word widest = 1u;
        for (embed_word which = 0u; which < pieces->count; which += 1u)
        {
            if ((pieces->pieces[which].lower <= lower) && (upper <= pieces->pieces[which].upper) &&
                (pieces->pieces[which].poly.count > widest))
            {
                widest = pieces->pieces[which].poly.count;
            }
        }
        LinePoly sum;
        line_zero(widest, &sum);
        for (embed_word which = 0u; which < pieces->count; which += 1u)
        {
            if ((pieces->pieces[which].lower <= lower) && (upper <= pieces->pieces[which].upper))
            {
                line_accumulate(&sum, &pieces->pieces[which].poly);
            }
        }
        if (line_is_zero(&sum))
        {
            line_free(&sum);
            continue;
        }
        piecewise_push(result, lower, upper, &sum);
    }
    platform_cell_released(points, platform_place_g_program_owner);
}

/**
 * @brief The pieces of two piecewise polynomials, joined into one list, then in canonical form.
 *
 * @param[in]  left  First addend [BORROWS].
 * @param[in]  right Second addend [BORROWS].
 * @param[out] sum   The sum [BORROWS].
 */
static void piecewise_add(const Piecewise *left, const Piecewise *right, Piecewise *sum)
{
    // The joined pieces last for this call alone: the temporary tier
    Piecewise joined;
    piecewise_taken(&joined, left->count + right->count, PLATFORM_TIER_TEMPORARY);
    for (embed_word at = 0u; at < left->count; at += 1u)
    {
        LinePoly copy;
        line_copy(&left->pieces[at].poly, &copy);
        piecewise_push(&joined, left->pieces[at].lower, left->pieces[at].upper, &copy);
    }
    for (embed_word at = 0u; at < right->count; at += 1u)
    {
        LinePoly copy;
        line_copy(&right->pieces[at].poly, &copy);
        piecewise_push(&joined, right->pieces[at].lower, right->pieces[at].upper, &copy);
    }
    piecewise_canonical(&joined, sum);
    piecewise_free(&joined);
}

/**
 * @brief The negative of a piecewise polynomial.
 *
 * @param[in]  pieces The piecewise polynomial [BORROWS].
 * @param[out] result The negative [BORROWS].
 */
static void piecewise_neg(const Piecewise *pieces, Piecewise *result)
{
    // The result lasts past this call until the caller gives it back: the persistent tier
    piecewise_taken(result, pieces->count, PLATFORM_TIER_PERSISTENT);
    for (embed_word at = 0u; at < pieces->count; at += 1u)
    {
        LinePoly copy;
        line_copy(&pieces->pieces[at].poly, &copy);
        for (embed_word index = 0u; index < copy.count; index += 1u)
        {
            copy.values[index].sign = -copy.values[index].sign;
        }
        piecewise_push(result, pieces->pieces[at].lower, pieces->pieces[at].upper, &copy);
    }
}

/**
 * @brief The product of two piecewise polynomials, cell by cell.
 *
 * @param[in]  left    First factor [BORROWS].
 * @param[in]  right   Second factor [BORROWS].
 * @param[out] product The product [BORROWS].
 */
static void piecewise_mul(const Piecewise *left, const Piecewise *right, Piecewise *product)
{
    // The raw products last for this call alone: the temporary tier. Each pair of pieces gives one product at most
    Piecewise raw;
    piecewise_taken(&raw, left->count * right->count, PLATFORM_TIER_TEMPORARY);
    for (embed_word left_at = 0u; left_at < left->count; left_at += 1u)
    {
        for (embed_word right_at = 0u; right_at < right->count; right_at += 1u)
        {
            const LinePiece *const one = &left->pieces[left_at];
            const LinePiece *const other = &right->pieces[right_at];
            const embed_i64 lower = (one->lower > other->lower) ? one->lower : other->lower;
            const embed_i64 upper = (one->upper < other->upper) ? one->upper : other->upper;
            if (lower < upper)
            {
                LinePoly poly;
                line_mul(&one->poly, &other->poly, &poly);
                piecewise_push(&raw, lower, upper, &poly);
            }
        }
    }
    piecewise_canonical(&raw, product);
    piecewise_free(&raw);
}

/**
 * @brief The derivative of a piecewise polynomial.
 *
 * @param[in]  pieces The piecewise polynomial [BORROWS].
 * @param[out] result The derivative [BORROWS].
 */
static void piecewise_derivative(const Piecewise *pieces, Piecewise *result)
{
    // The raw derivatives last for this call alone: the temporary tier
    Piecewise raw;
    piecewise_taken(&raw, pieces->count, PLATFORM_TIER_TEMPORARY);
    for (embed_word at = 0u; at < pieces->count; at += 1u)
    {
        LinePoly poly;
        line_derivative(&pieces->pieces[at].poly, &poly);
        piecewise_push(&raw, pieces->pieces[at].lower, pieces->pieces[at].upper, &poly);
    }
    piecewise_canonical(&raw, result);
    piecewise_free(&raw);
}

/**
 * @brief Whether a piecewise polynomial is zero.
 *
 * @param[in] pieces The piecewise polynomial [BORROWS].
 * @return           1 where its canonical form has no piece.
 */
static int piecewise_is_zero(const Piecewise *pieces)
{
    Piecewise canonical;
    piecewise_canonical(pieces, &canonical);
    const int zero = canonical.count == 0u;
    piecewise_free(&canonical);
    return zero;
}

/**
 * @brief The exact integral of a piecewise polynomial.
 *
 * @param[in]  pieces The piecewise polynomial [BORROWS].
 * @param[out] total  The integral [BORROWS].
 */
static void piecewise_integral(const Piecewise *pieces, ExactPair *total)
{
    pair_small(0, 1, total);
    for (embed_word at = 0u; at < pieces->count; at += 1u)
    {
        ExactPair piece;
        line_integral(&pieces->pieces[at].poly, pieces->pieces[at].lower, pieces->pieces[at].upper, &piece);
        ExactPair sum;
        pair_add(total, &piece, &sum);
        *total = sum;
    }
}

/**
 * @brief left * right', the shape of the transport term (u . grad) v in one variable.
 *
 * @param[in]  left   First field [BORROWS].
 * @param[in]  right  Second field [BORROWS].
 * @param[out] result The product [BORROWS].
 */
static void bilinear(const Piecewise *left, const Piecewise *right, Piecewise *result)
{
    Piecewise slope;
    piecewise_derivative(right, &slope);
    piecewise_mul(left, &slope, result);
    piecewise_free(&slope);
}

/**
 * @brief (y - lower)^2 (upper - y)^2 on [lower, upper]: a piece with compact support and integer coefficients.
 *
 * @param[in]  lower  The lower end.
 * @param[in]  upper  The upper end.
 * @param[out] pieces The piece [BORROWS].
 */
static void bump(embed_i64 lower, embed_i64 upper, Piecewise *pieces)
{
    const embed_i64 rising_values[2] = {-lower, 1};
    const embed_i64 falling_values[2] = {upper, -1};
    LinePoly rising;
    LinePoly falling;
    line_from(rising_values, 2u, &rising);
    line_from(falling_values, 2u, &falling);
    LinePoly rising_square;
    LinePoly falling_square;
    line_mul(&rising, &rising, &rising_square);
    line_mul(&falling, &falling, &falling_square);
    LinePoly poly;
    line_mul(&rising_square, &falling_square, &poly);
    line_free(&rising);
    line_free(&falling);
    line_free(&rising_square);
    line_free(&falling_square);
    // The piece lasts past this call until the caller gives it back: the persistent tier
    piecewise_taken(pieces, 1u, PLATFORM_TIER_PERSISTENT);
    piecewise_push(pieces, lower, upper, &poly);
}

/** @brief The three outcomes of the split test on one pair of pieces. */
typedef struct
{
    int by_coefficients;  /**< Whether every coefficient of the difference is zero. */
    int by_integral;      /**< Whether the integral of the square of the difference is zero. */
    ExactPair cross_mass; /**< The integral of the square of the cross terms. */
} SplitTest;

/**
 * @brief The split test: the bilinear term of a sum, against the sum of the bilinear terms of the pieces.
 *
 * @param[in] first  First piece [BORROWS].
 * @param[in] second Second piece [BORROWS].
 * @return           The outcomes by two routes, and the mass of the cross terms.
 */
static SplitTest split_holds(const Piecewise *first, const Piecewise *second)
{
    Piecewise whole;
    piecewise_add(first, second, &whole);
    Piecewise of_sum;
    bilinear(&whole, &whole, &of_sum);
    Piecewise first_term;
    Piecewise second_term;
    bilinear(first, first, &first_term);
    bilinear(second, second, &second_term);
    Piecewise of_parts;
    piecewise_add(&first_term, &second_term, &of_parts);
    Piecewise negative;
    piecewise_neg(&of_parts, &negative);
    Piecewise difference;
    piecewise_add(&of_sum, &negative, &difference);

    SplitTest test;
    // Route one: every coefficient on every cell is zero. Route two: the exact integral of the square is zero.
    test.by_coefficients = piecewise_is_zero(&difference);
    Piecewise square;
    piecewise_mul(&difference, &difference, &square);
    ExactPair mass;
    piecewise_integral(&square, &mass);
    test.by_integral = mass.top.sign == 0;
    piecewise_free(&square);

    Piecewise forward;
    Piecewise backward;
    bilinear(first, second, &forward);
    bilinear(second, first, &backward);
    Piecewise cross;
    piecewise_add(&forward, &backward, &cross);
    piecewise_mul(&cross, &cross, &square);
    piecewise_integral(&square, &test.cross_mass);

    piecewise_free(&square);
    piecewise_free(&cross);
    piecewise_free(&forward);
    piecewise_free(&backward);
    piecewise_free(&difference);
    piecewise_free(&negative);
    piecewise_free(&of_parts);
    piecewise_free(&first_term);
    piecewise_free(&second_term);
    piecewise_free(&of_sum);
    piecewise_free(&whole);
    return test;
}

/**
 * @brief The constructor of disjoint translates: the bilinear term of a sum splits exactly with disjoint supports.
 *
 * @param[in] out The stream [BORROWS].
 * @return        1 where each outcome is the forced one.
 */
static int report_constructor(PlatformFile *out)
{
    platform_file_text_put(
        "  the disjoint-translate constructor: the bilinear term of a sum splits exactly when supports are "
        "disjoint\n",
        out);
    Piecewise piece;
    Piecewise apart;
    Piecewise overlapping;
    // In eighths: [0, 1/4], then [1/2, 3/4], then [1/8, 3/8].
    bump(0, 2, &piece);
    bump(4, 6, &apart);
    bump(1, 3, &overlapping);

    const SplitTest disjoint = split_holds(&piece, &apart);
    const SplitTest overlap = split_holds(&piece, &overlapping);

    Piecewise sum;
    piecewise_add(&piece, &apart, &sum);
    Piecewise sum_slope;
    piecewise_derivative(&sum, &sum_slope);
    Piecewise piece_slope;
    Piecewise apart_slope;
    piecewise_derivative(&piece, &piece_slope);
    piecewise_derivative(&apart, &apart_slope);
    Piecewise slopes;
    piecewise_add(&piece_slope, &apart_slope, &slopes);
    Piecewise negative;
    piecewise_neg(&slopes, &negative);
    Piecewise difference;
    piecewise_add(&sum_slope, &negative, &difference);
    const int linear_inherits = piecewise_is_zero(&difference);

    platform_file_text_put(
        "    pieces in eighths: (y-a)^2 (b-y)^2 on [0,2] and on [4,6] (disjoint), on [1,3] (overlapping)\n", out);
    ReachText line;
    text_begin(&line);
    {
        mmgr_line_put(&line.line, "    disjoint: split holds by coefficients ");
        mmgr_line_put(&line.line, truth(disjoint.by_coefficients));
        mmgr_line_put(&line.line, ", by integral ");
        mmgr_line_put(&line.line, truth(disjoint.by_integral));
        mmgr_line_put(&line.line, " ; int (cross)^2 dy = ");
    }
    text_pair(&line, &disjoint.cross_mass);
    {
        mmgr_line_put(platform_file_line(out), text_read(&line));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    text_free(&line);
    text_begin(&line);
    {
        mmgr_line_put(&line.line, "    overlap (the null): split holds by coefficients ");
        mmgr_line_put(&line.line, truth(overlap.by_coefficients));
        mmgr_line_put(&line.line, ", by integral ");
        mmgr_line_put(&line.line, truth(overlap.by_integral));
        mmgr_line_put(&line.line, " ; int (cross)^2 dy = ");
    }
    text_pair(&line, &overlap.cross_mass);
    {
        mmgr_line_put(platform_file_line(out), text_read(&line));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    text_free(&line);
    {
        mmgr_line_put(platform_file_line(out), "    the linear terms split regardless (derivative of the sum): ");
        mmgr_line_put(platform_file_line(out), truth(linear_inherits));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put(
        "   , a sum of disjoint translates inherits the equation from its pieces through the bilinear\n", out);
    platform_file_text_put(
        "    term only because the cross terms vanish; the construction is theirs, this is its algebra.\n\n", out);

    piecewise_free(&difference);
    piecewise_free(&negative);
    piecewise_free(&slopes);
    piecewise_free(&piece_slope);
    piecewise_free(&apart_slope);
    piecewise_free(&sum_slope);
    piecewise_free(&sum);
    piecewise_free(&piece);
    piecewise_free(&apart);
    piecewise_free(&overlapping);
    return disjoint.by_coefficients && disjoint.by_integral && (disjoint.cross_mass.top.sign == 0) &&
           !overlap.by_coefficients && !overlap.by_integral && (overlap.cross_mass.top.sign > 0) && linear_inherits;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    PlatformFile *const out = platform_file_output();
    platform_file_text_put(
        "  PROOF: the boundary function defined by probes, run on their sets, inheritance checked\n\n", out);
    const int controls = report_controls(out);
    const int sets = report_their_sets(out);
    const int inheritance = report_inheritance(out);
    const int constructor = report_constructor(out);
    const int all = controls && sets && inheritance && constructor;
    if (all)
    {
        platform_file_text_put(
            "  every part lands: the probes recover the known types, read their sets, and the chain carries\n", out);
        platform_file_text_put(
            "  the measurement and completeness types forward while the ring carries no format type at all.\n", out);
        platform_file_text_put("  nothing here bears on whether (A), (B), (C) or (D) holds.\n", out);
    }
    else
    {
        platform_file_text_put("  a part missed its forced outcome: refuted as stated.\n", out);
    }
    platform_file_flush(out);
    return all ? 0 : 1;
}
