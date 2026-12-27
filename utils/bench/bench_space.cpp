// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_space.cpp
 * @brief How much space each of the four mix functions of SHA-256 throws away, exactly.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The state functions use rotations alone: Sigma0 is ROTR2 ^ ROTR13 ^ ROTR22, and Sigma1 is
 *       ROTR6 ^ ROTR11 ^ ROTR25. The schedule functions each carry a shift: sigma0 is
 *       ROTR7 ^ ROTR18 ^ SHR3, and sigma1 is ROTR17 ^ ROTR19 ^ SHR10. A rotation is a permutation of
 *       bit positions, and loses nothing. A shift is not, and can.
 * @note All four are GF(2)-linear. Thus this question needs no sample. Each is a 32 by 32 matrix
 *       over GF(2). Its rank is an elimination away, and the size of its image is two to that rank
 *       exactly. Where the rank falls short of 32, the function is not a bijection. Distinct inputs
 *       then collide before anything else in the round runs.
 * @note The file includes the narrowed forms for two reasons. bench_narrow sweeps only the state
 *       functions across widths. A nonce travels through sigma0 and sigma1, and not through Sigma0
 *       and Sigma1.
 */

#include "../../includes/platform/platform.h"
#include "embed_types.h"
#include "verba_scribo/verba_linea.h"

namespace
{

/** @brief Bits in a word of the standard. */
const unsigned WORD_BITS = 32u;

/** @brief Rotates right within a stated width. */
embed_u32 turn_right(embed_u32 value, unsigned by, unsigned width)
{
    const embed_u32 mask = (width >= 32u) ? 0xffffffffu : ((1u << width) - 1u);
    const unsigned amount = by % width;
    if (amount == 0u)
    {
        return value & mask;
    }
    return ((value >> amount) | (value << (width - amount))) & mask;
}

/** @brief Shifts right within a stated width. */
embed_u32 shift_right(embed_u32 value, unsigned by, unsigned width)
{
    const embed_u32 mask = (width >= 32u) ? 0xffffffffu : ((1u << width) - 1u);
    if (by >= width)
    {
        return 0u;
    }
    return (value >> by) & mask;
}

/** @brief One of the four mix functions of SHA-256, named by which it is. */
struct Mixer
{
    const char *name;       ///< The name in the standard.
    unsigned first;         ///< First rotation amount.
    unsigned second;        ///< Second rotation amount.
    unsigned third;         ///< Third amount, a rotation or a shift.
    int third_is_shift;     ///< Nonzero where the third term is a shift instead of a rotation.
    const char *belongs_to; ///< Which half of the function it serves.
};

/**
 * @brief Applies one mix function at a stated width.
 *
 * @param[in] mixer Which function.
 * @param[in] value Input word.
 * @param[in] width Bits per word.
 * @return          The mixed word.
 * @note The function scales the amounts as bench_narrow scales the state functions. Thus a narrowed
 *       sigma is the same type of object as a narrowed Sigma, and the two sweeps are comparable.
 */
embed_u32 apply(const Mixer &mixer, embed_u32 value, unsigned width)
{
    const embed_u32 first = turn_right(value, ((mixer.first * width) + 16u) / 32u, width);
    const embed_u32 second = turn_right(value, ((mixer.second * width) + 16u) / 32u, width);
    const unsigned third_amount = ((mixer.third * width) + 16u) / 32u;
    const embed_u32 third =
        (mixer.third_is_shift != 0) ? shift_right(value, third_amount, width) : turn_right(value, third_amount, width);
    return first ^ second ^ third;
}

/**
 * @brief The amounts that bench_narrow actually uses: clamped, and not raw.
 *
 * @param[in]  mixer   Which function.
 * @param[in]  width   Bits per word.
 * @param[out] amounts Three amounts [BORROWS].
 * @note bench_narrow forces every amount nonzero, and forces the three distinct within a function.
 *       It steps upward and wraps. A raw scale does neither. Thus the two give two different narrowed
 *       SHA-256s, and a rank measured on one says nothing about the other. This reproduces the rule
 *       of bench_narrow exactly. Thus one table can show both objects.
 */
void clamped_amounts(const Mixer &mixer, unsigned width, unsigned *amounts)
{
    const unsigned standard[3] = {mixer.first, mixer.second, mixer.third};
    for (unsigned at = 0u; at < 3u; at += 1u)
    {
        unsigned value = ((standard[at] * width) + 16u) / 32u;
        if (value == 0u)
        {
            value = 1u;
        }
        if (value >= width)
        {
            value = width - 1u;
        }
        amounts[at] = value;
    }

    for (unsigned at = 1u; at < 3u; at += 1u)
    {
        for (unsigned attempt = 0u; attempt < width; attempt += 1u)
        {
            int clashes = 0;
            for (unsigned before = 0u; before < at; before += 1u)
            {
                clashes |= (amounts[at] == amounts[before]) ? 1 : 0;
            }
            if (clashes == 0)
            {
                break;
            }
            amounts[at] = (amounts[at] % (width - 1u)) + 1u;
        }
    }
}

/**
 * @brief Rank over GF(2) of a linear map given by the images of the basis vectors.
 *
 * @param[in] columns One image per input bit [BORROWS].
 * @param[in] width   How many input bits.
 * @return            The rank.
 * @note Plain elimination. The map is linear over GF(2), because every term is a rotation, a shift
 *       or an exclusive-or. Thus the images of the basis vectors determine it completely. Nothing
 *       here is an approximation.
 */
unsigned rank_of(const embed_u32 *columns, unsigned width)
{
    embed_u32 working[32];
    for (unsigned at = 0u; at < width; at += 1u)
    {
        working[at] = columns[at];
    }

    unsigned found = 0u;
    for (unsigned bit = 0u; bit < width; bit += 1u)
    {
        unsigned pivot = found;
        while ((pivot < width) && ((working[pivot] & (1u << bit)) == 0u))
        {
            pivot += 1u;
        }
        if (pivot == width)
        {
            continue;
        }
        const embed_u32 swap = working[found];
        working[found] = working[pivot];
        working[pivot] = swap;

        for (unsigned other = 0u; other < width; other += 1u)
        {
            if ((other != found) && ((working[other] & (1u << bit)) != 0u))
            {
                working[other] ^= working[found];
            }
        }
        found += 1u;
    }
    return found;
}

/**
 * @brief Degree of a polynomial over GF(2), stored as a bit per coefficient.
 *
 * @param[in] polynomial Bit i is the coefficient of x to the i.
 * @return               The degree, or zero for the zero polynomial.
 */
unsigned degree_of(embed_u64 polynomial)
{
    unsigned highest = 0u;
    for (unsigned at = 0u; at < 64u; at += 1u)
    {
        if ((polynomial & ((embed_u64)1u << at)) != 0u)
        {
            highest = at;
        }
    }
    return highest;
}

/**
 * @brief Greatest common divisor of two polynomials over GF(2).
 *
 * @param[in] left  First polynomial.
 * @param[in] right Second.
 * @return          Their gcd.
 * @note Euclid, with remainder by repeated shift-and-exclusive-or. That is division, where the
 *       coefficients are bits and subtraction is exclusive-or.
 */
embed_u64 common_divisor(embed_u64 left, embed_u64 right)
{
    while (right != 0u)
    {
        while ((left != 0u) && (degree_of(left) >= degree_of(right)))
        {
            left ^= (right << (degree_of(left) - degree_of(right)));
        }
        const embed_u64 carry = left;
        left = right;
        right = carry;
    }
    return left;
}

/**
 * @brief The kernel of a rotation-only function, as the polynomial law predicts it.
 *
 * @param[in] mixer Which function. Must be rotation-only for the law to apply.
 * @param[in] width Bits per word.
 * @return          The predicted kernel dimension.
 * @note A rotation right by a on a w-bit word is multiplication by x to the (w-a) in
 *       GF(2)[x]/(x^w + 1). An exclusive-or of three rotations is multiplication by the sum of
 *       three such terms. The kernel of multiplication by p equals the degree of gcd(p, x^w + 1).
 *       Nothing about this is approximate. The bench checks it against the measured rank, and does
 *       not report it alone.
 * @note Two equal amounts cancel, and do not reinforce, because the terms add over GF(2). That is
 *       physical: ROTRa ^ ROTRa is zero, and not 2 ROTRa.
 */
unsigned predicted_kernel(const Mixer &mixer, unsigned width)
{
    const unsigned amounts[3] = {((mixer.first * width) + 16u) / 32u, ((mixer.second * width) + 16u) / 32u,
                                 ((mixer.third * width) + 16u) / 32u};

    embed_u64 polynomial = 0u;
    for (unsigned at = 0u; at < 3u; at += 1u)
    {
        const unsigned exponent = (width - (amounts[at] % width)) % width;
        polynomial ^= ((embed_u64)1u << exponent);
    }
    if (polynomial == 0u)
    {
        return width;
    }

    const embed_u64 cycle = ((embed_u64)1u << width) ^ (embed_u64)1u;
    return degree_of(common_divisor(polynomial, cycle));
}

/**
 * @brief Kernel dimension of a rotation-only function given three amounts directly.
 *
 * @param[in] amounts Three rotation amounts [BORROWS].
 * @param[in] width   Bits per word.
 * @return            The kernel dimension.
 * @note Separate from predicted_kernel. That function scales the amounts of the standard itself.
 *       This one gets the amounts that bench_narrow uses after its clamp.
 */
unsigned kernel_from_amounts(const unsigned *amounts, unsigned width)
{
    embed_u64 polynomial = 0u;
    for (unsigned at = 0u; at < 3u; at += 1u)
    {
        polynomial ^= ((embed_u64)1u << ((width - (amounts[at] % width)) % width));
    }
    if (polynomial == 0u)
    {
        return width;
    }
    const embed_u64 cycle = ((embed_u64)1u << width) ^ (embed_u64)1u;
    return degree_of(common_divisor(polynomial, cycle));
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const Mixer every[4] = {{"Sigma0", 2u, 13u, 22u, 0, "state"},
                            {"Sigma1", 6u, 11u, 25u, 0, "state"},
                            {"sigma0", 7u, 18u, 3u, 1, "schedule"},
                            {"sigma1", 17u, 19u, 10u, 1, "schedule"}};

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  How much space each mixing function throws away\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  All four are GF(2)-linear, so none of this is sampled. Each is a 32 by 32\n");
    mmgr_line_put(platform_line_out(),
                  "  matrix over GF(2), its rank is an elimination away, and the size of its image\n");
    mmgr_line_put(platform_line_out(), "  is two to that rank exactly.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The state functions are rotations only. A rotation permutes bit positions and\n");
    mmgr_line_put(platform_line_out(), "  loses nothing. The schedule functions each carry a shift, which does not.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "function", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "serves", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "terms", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "rank", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "kernel", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "image", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned which = 0u; which < 4u; which += 1u)
    {
        const Mixer &mixer = every[which];
        embed_u32 columns[32];
        for (unsigned bit = 0u; bit < WORD_BITS; bit += 1u)
        {
            columns[bit] = apply(mixer, (embed_u32)1u << bit, WORD_BITS);
        }
        const unsigned rank = rank_of(columns, WORD_BITS);
        const unsigned kernel = WORD_BITS - rank;

        char terms[32];
        {
            VerbaLinea text_line = mmgr_line_over(terms, EMBED_SIZEOF(terms));
            mmgr_line_put(&text_line, "ROTR");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(mixer.first), 1u);
            mmgr_line_put(&text_line, "^ROTR");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(mixer.second), 1u);
            mmgr_line_put(&text_line, "^");
            mmgr_line_put(&text_line, (mixer.third_is_shift != 0) ? "SHR" : "ROTR");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(mixer.third), 1u);
            (void)mmgr_line_finish(&text_line);
        }

        char image[16];
        {
            VerbaLinea text_line = mmgr_line_over(image, EMBED_SIZEOF(image));
            mmgr_line_put(&text_line, "2^");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(rank), 1u);
            (void)mmgr_line_finish(&text_line);
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), mixer.name, 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_columns(platform_line_out(), mixer.belongs_to, 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_columns(platform_line_out(), terms, 18u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rank), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(kernel), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), image, 14u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A kernel of zero is a bijection: every input reaches its own output and nothing\n");
    mmgr_line_put(platform_line_out(),
                  "  has collided yet. A kernel above zero means that many bits of input are already\n");
    mmgr_line_put(platform_line_out(),
                  "  unrecoverable from the output of this one function, before the round it sits in\n");
    mmgr_line_put(platform_line_out(), "  has done anything else.\n");

    // The same four, narrowed. bench_narrow sweeps only the state pair across widths. Also, the
    // amounts move with the width, and their arithmetic relation to it moves with them.
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The same four, narrowed\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Amounts scaled the way bench_narrow scales the state pair, a narrowed sigma\n");
    mmgr_line_put(platform_line_out(),
                  "  is the same type of object as a narrowed Sigma. A rank short of the width is a\n");
    mmgr_line_put(platform_line_out(), "  function that has stopped being a bijection at that width.\n");

    const unsigned WIDTHS = 8u;
    const unsigned width_of[WIDTHS] = {4u, 6u, 8u, 12u, 16u, 20u, 24u, 32u};

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "width", 8u);
    for (unsigned which = 0u; which < 4u; which += 1u)
    {
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), every[which].name, 16u);
    }
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    for (unsigned which = 0u; which < 4u; which += 1u)
    {
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    }
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned at = 0u; at < WIDTHS; at += 1u)
    {
        const unsigned width = width_of[at];
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 8u);
        for (unsigned which = 0u; which < 4u; which += 1u)
        {
            embed_u32 columns[32];
            for (unsigned bit = 0u; bit < width; bit += 1u)
            {
                columns[bit] = apply(every[which], (embed_u32)1u << bit, width);
            }
            const unsigned rank = rank_of(columns, width);

            char cell[24];
            {
                VerbaLinea text_line = mmgr_line_over(cell, EMBED_SIZEOF(cell));
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(rank), 1u);
                mmgr_line_put(&text_line, " of ");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(width), 1u);
                mmgr_line_put(&text_line, (rank < width) ? " lossy" : "");
                (void)mmgr_line_finish(&text_line);
            }
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), cell, 16u);
        }
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A row where the schedule pair loses rank and the state pair does not is the\n");
    mmgr_line_put(platform_line_out(),
                  "  shift doing it, since that is the only structural difference between them.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  These amounts are the raw scaled ones and an amount can come out zero, which\n");
    mmgr_line_put(platform_line_out(),
                  "  makes a term the identity. bench_narrow forces its amounts nonzero and distinct\n");
    mmgr_line_put(platform_line_out(),
                  "  instead, so its narrowed object and this one are not the same object and their\n");
    mmgr_line_put(platform_line_out(), "  rows should not be read against each other.\n");

    // The rank deficit above is not an empirical curiosity. A rotation right by a on a w-bit word
    // is multiplication by x^(w-a) in GF(2)[x]/(x^w + 1). Thus an exclusive-or of three rotations
    // is multiplication by a three-term polynomial. Its kernel equals the degree of its gcd
    // with x^w + 1. That is a closed form for the whole column. The bench checks it here against
    // the elimination that produced the table above, and does not assert it.
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The rank deficit in closed form\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A rotation right by a is multiplication by x^(w-a) in GF(2)[x]/(x^w + 1), so\n");
    mmgr_line_put(platform_line_out(),
                  "  three rotations exclusive-ored is multiplication by a three-term polynomial and\n");
    mmgr_line_put(platform_line_out(),
                  "  the kernel is the degree of its gcd with x^w + 1, exactly. This checks that\n");
    mmgr_line_put(platform_line_out(), "  against the elimination instead of asserting it.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The law covers the state pair, which is rotations only. The schedule pair\n");
    mmgr_line_put(platform_line_out(),
                  "  carries a shift, which is multiplication modulo x^w instead of x^w + 1, so the\n");
    mmgr_line_put(platform_line_out(), "  law does not apply to it and it is not claimed to.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "width", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig0 meas", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig0 pred", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig1 meas", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig1 pred", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "agrees", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    unsigned disagreements = 0u;
    for (unsigned at = 0u; at < WIDTHS; at += 1u)
    {
        const unsigned width = width_of[at];
        unsigned measured[2];
        unsigned predicted[2];
        for (unsigned which = 0u; which < 2u; which += 1u)
        {
            embed_u32 columns[32];
            for (unsigned bit = 0u; bit < width; bit += 1u)
            {
                columns[bit] = apply(every[which], (embed_u32)1u << bit, width);
            }
            measured[which] = width - rank_of(columns, width);
            predicted[which] = predicted_kernel(every[which], width);
        }
        const int agrees = ((measured[0] == predicted[0]) && (measured[1] == predicted[1])) ? 1 : 0;
        disagreements += (agrees == 0) ? 1u : 0u;
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(measured[0]), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(predicted[0]), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(measured[1]), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(predicted[1]), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), (agrees != 0) ? "yes" : "NO", 10u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // The object that bench_narrow actually narrows, which is not this one. Its amounts are
    // nonzero by a clamp, and distinct by force. That may repair the damaged widths, or move the
    // damage elsewhere. That question is about the rows of that bench. Measure it, and do not
    // assume it from these.
    mmgr_line_put(platform_line_out(),
                  "\n  The same widths for the object bench_narrow narrows, whose amounts are clamped\n");
    mmgr_line_put(platform_line_out(),
                  "  nonzero and forced distinct instead of left raw. Its rows are the ones the\n");
    mmgr_line_put(platform_line_out(),
                  "  width sweep reports, so its deficits are the ones that bear on that table.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "width", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig0 amts", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "kernel", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Sig1 amts", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "kernel", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sig0 amts", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "kernel", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sig1 amts", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "kernel", 7u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-----------", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-----------", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-----------", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-----------", 11u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), "\n");

    unsigned damaged_widths = 0u;
    unsigned consecutive_total = 0u;
    unsigned real_consecutive = 0u;
    for (unsigned at = 0u; at < WIDTHS; at += 1u)
    {
        const unsigned width = width_of[at];
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 6u);
        unsigned worst_here = 0u;
        for (unsigned which = 0u; which < 4u; which += 1u)
        {
            unsigned amounts[3];
            clamped_amounts(every[which], width, amounts);

            // The state pair is rotations only. Thus the closed form applies to it. The schedule pair
            // carries a shift. The bench measures it by elimination, on the clamped amounts.
            unsigned kernel = 0u;
            if (every[which].third_is_shift == 0)
            {
                kernel = kernel_from_amounts(amounts, width);
            }
            else
            {
                embed_u32 columns[32];
                for (unsigned bit = 0u; bit < width; bit += 1u)
                {
                    const embed_u32 value = (embed_u32)1u << bit;
                    columns[bit] = turn_right(value, amounts[0], width) ^ turn_right(value, amounts[1], width) ^
                                   shift_right(value, amounts[2], width);
                }
                kernel = width - rank_of(columns, width);
            }
            worst_here = (kernel > worst_here) ? kernel : worst_here;

            // Two amounts one apart is a regularity that none of the four functions of the standard
            // has. The distinct rule creates it: two amounts that scale onto the same value step apart
            // by exactly one. The bench counts it here, and does not rely on the eye. It applies to
            // every narrowed row, and to none of the real ones.
            unsigned adjacent = 0u;
            for (unsigned left = 0u; left < 3u; left += 1u)
            {
                for (unsigned right = left + 1u; right < 3u; right += 1u)
                {
                    const unsigned apart = (amounts[left] > amounts[right]) ? (amounts[left] - amounts[right])
                                                                            : (amounts[right] - amounts[left]);
                    adjacent += (apart == 1u) ? 1u : 0u;
                }
            }
            consecutive_total += (width < 32u) ? adjacent : 0u;
            real_consecutive += (width == 32u) ? adjacent : 0u;

            char text[16];
            {
                VerbaLinea text_line = mmgr_line_over(text, EMBED_SIZEOF(text));
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(amounts[0]), 1u);
                mmgr_line_put(&text_line, ",");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(amounts[1]), 1u);
                mmgr_line_put(&text_line, ",");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(amounts[2]), 1u);
                (void)mmgr_line_finish(&text_line);
            }
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), text, 11u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(kernel), 7u);
        }
        damaged_widths += (worst_here > 0u) ? 1u : 0u;
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(damaged_widths), 1u);
    mmgr_line_put(platform_line_out(), " of ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(WIDTHS), 1u);
    mmgr_line_put(platform_line_out(), " widths carry a kernel in bench_narrow's object.\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(consecutive_total), 1u);
    mmgr_line_put(platform_line_out(), " pairs of amounts sit one apart across the narrowed widths, against ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(real_consecutive), 1u);
    mmgr_line_put(platform_line_out(), " at\n");
    mmgr_line_put(platform_line_out(),
                  "  width 32. Two amounts one apart is a regularity the standard has at none of its\n");
    mmgr_line_put(platform_line_out(),
                  "  four functions, and the distinctness rule manufactures it whenever two amounts\n");
    mmgr_line_put(platform_line_out(),
                  "  scale onto the same value. Every narrowed row therefore carries structure the\n");
    mmgr_line_put(platform_line_out(),
                  "  real thing does not, which is a fourth reason the width sweep compares different\n");
    mmgr_line_put(platform_line_out(), "  constructions instead of one at several sizes.\n");

    if (disagreements == 0u)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  Every row agrees, so the deficit is the gcd and not a coincidence of these\n");
        mmgr_line_put(platform_line_out(),
                      "  particular amounts. A width sharing a factor with the polynomial loses that\n");
        mmgr_line_put(platform_line_out(),
                      "  much rank and a width coprime to it loses none, which is why the narrowed\n");
        mmgr_line_put(platform_line_out(), "  sweep in bench_narrow is measuring seven different constructions.\n");
    }
    else
    {
        mmgr_line_put(platform_line_out(), "\n  [!] ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(disagreements), 1u);
        mmgr_line_put(platform_line_out(), " rows disagree, so either the law is wrong here or the elimination is,\n");
        mmgr_line_put(platform_line_out(),
                      "  and nothing above that leans on either of them should be believed until it\n");
        mmgr_line_put(platform_line_out(), "  is settled.\n");
    }

    // Rank shows no schedule weakness. The weakness of a linear schedule is sparsity. A difference
    // that stays low-weight for many words is a differential that an attacker can follow. The
    // schedule is linear enough over GF(2) that a one-bit nonce flip need not fan out quickly.
    //
    // The expansion adds, and does not exclusive-or. Thus the difference that a flip produces
    // depends on the header of the flip, through carries. That makes the minimum over headers the honest
    // figure and the mean the typical one, and the two apart is the carry structure.
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  How sparse a nonce difference stays\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Rank found no weakness, so this asks the question a linear schedule is actually\n");
    mmgr_line_put(platform_line_out(),
                  "  weak at: how long a one-bit nonce flip stays low-weight as it expands. A word\n");
    mmgr_line_put(platform_line_out(),
                  "  whose difference is zero is a word the nonce has not reached at all; a word whose\n");
    mmgr_line_put(platform_line_out(), "  difference stays at one or two bits is one an attacker can follow.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Expansion adds instead of exclusive-ors, so the difference depends on the\n");
    mmgr_line_put(platform_line_out(), "  header through carries. The minimum over headers is the honest figure.\n");

    {
        const unsigned HEADERS = 4096u;
        const unsigned NONCE_WORD = 3u;

        unsigned smallest[64];
        double running[64];
        unsigned never[64];
        for (unsigned at = 0u; at < 64u; at += 1u)
        {
            smallest[at] = 33u;
            running[at] = 0.0;
            never[at] = 0u;
        }
        double counted = 0.0;

        embed_u64 generator = 20260909ULL;
        for (unsigned header = 0u; header < HEADERS; header += 1u)
        {
            embed_u32 base[64];
            for (unsigned at = 0u; at < 16u; at += 1u)
            {
                generator += 0x9e3779b97f4a7c15ULL;
                embed_u64 mixed = generator;
                mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
                mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
                base[at] = (embed_u32)(mixed ^ (mixed >> 31));
            }

            for (unsigned bit = 0u; bit < WORD_BITS; bit += 1u)
            {
                embed_u32 left[64];
                embed_u32 right[64];
                for (unsigned at = 0u; at < 16u; at += 1u)
                {
                    left[at] = base[at];
                    right[at] = base[at];
                }
                right[NONCE_WORD] ^= ((embed_u32)1u << bit);

                for (unsigned at = 16u; at < 64u; at += 1u)
                {
                    for (unsigned side = 0u; side < 2u; side += 1u)
                    {
                        embed_u32 *const walk = (side == 0u) ? left : right;
                        const embed_u32 low = turn_right(walk[at - 15u], 7u, WORD_BITS) ^
                                              turn_right(walk[at - 15u], 18u, WORD_BITS) ^
                                              shift_right(walk[at - 15u], 3u, WORD_BITS);
                        const embed_u32 high = turn_right(walk[at - 2u], 17u, WORD_BITS) ^
                                               turn_right(walk[at - 2u], 19u, WORD_BITS) ^
                                               shift_right(walk[at - 2u], 10u, WORD_BITS);
                        walk[at] = walk[at - 16u] + low + walk[at - 7u] + high;
                    }
                }

                for (unsigned at = 0u; at < 64u; at += 1u)
                {
                    const unsigned weight = (unsigned)__builtin_popcount(left[at] ^ right[at]);
                    smallest[at] = (weight < smallest[at]) ? weight : smallest[at];
                    running[at] += (double)weight;
                    never[at] += (weight == 0u) ? 1u : 0u;
                }
            }
            counted += (double)WORD_BITS;
        }

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "word", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "min bits", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "mean bits", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "never reached", 14u);
        mmgr_line_put(platform_line_out(), "   ");
        mmgr_line_put_right(platform_line_out(), "word", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "min bits", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "mean bits", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "never reached", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "------", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "   ");
        mmgr_line_put_right(platform_line_out(), "------", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        for (unsigned at = 0u; at < 32u; at += 1u)
        {
            const unsigned other = at + 32u;
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(at), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(smallest[at]), 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(running[at] / counted), 2u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)((100.0 * (double)never[at]) / counted), 1u, 13u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%   ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(other), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(smallest[other]), 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(running[other] / counted), 2u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)((100.0 * (double)never[other]) / counted), 1u, 13u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%\n");
        }

        // Where the difference is first guaranteed nonzero, and where it first saturates. Sixteen
        // is half of thirty-two: the average for an unrelated pair of words.
        unsigned first_forced = 64u;
        unsigned first_full = 64u;
        for (unsigned at = 0u; at < 64u; at += 1u)
        {
            if ((first_forced == 64u) && (never[at] == 0u) && (smallest[at] > 0u))
            {
                first_forced = at;
            }
            if ((first_full == 64u) && ((running[at] / counted) > 15.0))
            {
                first_full = at;
            }
        }
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "first word the nonce always reaches", 52u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_forced), 8u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "first word averaging over 15 bits of difference", 52u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_full), 8u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "rounds between those two", 52u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_full - first_forced), 8u);
        mmgr_line_put(platform_line_out(), "\n");

        mmgr_line_put(platform_line_out(),
                      "\n  A min column holding at one for several words is a one-bit difference the\n");
        mmgr_line_put(platform_line_out(),
                      "  schedule carries without fanning out, which is the shape a differential\n");
        mmgr_line_put(platform_line_out(),
                      "  attack follows. A mean near sixteen is a word behaving like an unrelated\n");
        mmgr_line_put(platform_line_out(), "  word, since half of thirty-two is what two unrelated words differ by.\n");
    }
    return 0;
}
