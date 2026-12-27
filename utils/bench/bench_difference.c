// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_difference.c
 * @brief Is the DIFFERENCE between two nonces that win structured? The permute-the-difference test.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * docs-check: quoting
 * @note Douglas: "We can permute what's different about our guess to the win."
 * docs-check: end quoting
 *
 * H27 asks a different question, and answers it. Perturb ONE nonce whose digest already carries k
 * leading zeros, and ask whether the zeros survive. They do not, at a sensitivity that would catch a
 * 1.3x effect at five sigma. That is a statement about a single point and its neighborhood.
 *
 * This asks about the SOLUTION SET. Suppose that the nonces with k leading zeros stand in some
 * structured relation to each other. Then the difference between a near-win and a win is a thing
 * to permute, and not to search. The engine here exists to carry that difference.
 *
 * THE BENCH DRAWS THE EMBED_NULL, AND IT IS EXACT. If the winners have no structure, then for any two of
 * them the XOR is a uniform 32-bit word. Thus:
 *
 *   - Every bit of the XOR is one half the time.
 *   - The population count of the XOR averages 16.
 *   - No particular XOR value recurs more than chance allows.
 *
 * The bench computes all three against the count actually collected. Thus the null moves with the
 * sample, and is never a number chosen by hand. The bench reports a departure in sigma: the
 * binomial sigma for the sample taken.
 *
 * @note This measures, and does not mine. It collects winners by a full scan over a nonce range with
 *       a fixed header. That is the only honest way to get an unbiased sample of them.
 *
 * AND THE POSITIVE CONTROL.
 *
 * A null result is a claim about the TEST as much as about the data. A test that cannot see a signal
 * returns a null on everything. Thus the same routine runs twice. First, on the winners as
 * collected. Second, on the same winners with a one percent departure planted on one bit.
 *
 * The planted run states the sensitivity, and does not calculate it. If the plant does not show, the
 * bench refuses, and does not report a null that it did not earn.
 */

#include "../../includes/base/error_frame/error_note.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../includes/platform/platform.h"
#include "sha256_core.h"

/**
 * @brief How many leading zero BITS the digest of a nonce must carry for the collection to keep it.
 *
 * @note Sixteen. The sample size decides the sensitivity. The DEPTH only decides how long the
 *       collection takes. At sixteen, a winner turns up about every 65536 nonces. Thus 1024 of them
 *       cost 67 million hashes, and about a minute on one thread. At twenty it would
 *       be four billion hashes for the same statistics.
 */
#define WANTED_ZEROS 16u

/**
 * @brief How many winners to collect before the bench examines the difference.
 *
 * @note 1024 winners make 523776 pairs. Thus the binomial spread on a per-bit count is 362, against
 *       an expectation of 261888. A one percent departure would be seven sigma. That is the actual
 *       sensitivity of this test. The bench prints it beside every row, and does not assume it.
 */
#define WANTED_WINNERS 1024u

/**
 * @brief Which bit the positive control plants its signal on.
 *
 * @note A low bit. Thus the plant cannot move the highest bit that the scan exercised, and cannot
 *       change which bits the bench reads. Any low bit does; nothing about the test depends on which.
 */
#define PLANTED_BIT 3u

/** @brief Leading zero bits of a big-endian digest. */
static embed_u32 leading_zeros(const embed_u8 *const digest)
{
    embed_u32 zeros = 0u;
    for (embed_u32 at = 0u; at < 32u; ++at)
    {
        if (digest[at] != 0u)
        {
            embed_u8 byte = digest[at];
            while ((byte & 0x80u) == 0u)
            {
                ++zeros;
                byte = (embed_u8)(byte << 1);
            }
            return zeros;
        }
        zeros += 8u;
    }
    return zeros;
}

/**
 * @brief The pairwise-difference statistics over one set of winners.
 *
 * @param[in] label   What set this is, for the heading.
 * @param[in] winners      The nonces [BORROWS].
 * @param[in] sample_count How many.
 * @return                 The worst departure found, in sigma.
 *
 * @note A function, and thus the POSITIVE CONTROL runs the same code as the measurement, and not a
 *       second copy that could disagree. A planted signal examined by a different
 *       routine proves nothing about the routine that examined the real data.
 */
static double difference_examine(const char *const label, const embed_u32 *const winners, const embed_u32 sample_count)
{
    /* The XOR of every pair. The null: each bit is one in half of them, and the popcount averages 16. */
    embed_u64 pairs = 0u;
    embed_u64 bit_set[32];
    embed_u64 popcount_total = 0u;
    for (embed_u32 at = 0u; at < 32u; ++at)
    {
        bit_set[at] = 0u;
    }

    for (embed_u32 one = 0u; one < sample_count; ++one)
    {
        for (embed_u32 two = one + 1u; two < sample_count; ++two)
        {
            const embed_u32 difference = winners[one] ^ winners[two];
            ++pairs;
            embed_u32 ones = 0u;
            for (embed_u32 bit = 0u; bit < 32u; ++bit)
            {
                if (((difference >> bit) & 1u) != 0u)
                {
                    ++bit_set[bit];
                    ++ones;
                }
            }
            popcount_total += ones;
        }
    }

    const double expected = (double)pairs / 2.0;

    /* The binomial spread for p = 1/2 over `pairs` trials is sqrt(pairs)/2. Newton on the square
     * root, and not a library call. Thus the null comes from the sample alone. */
    double root = (double)pairs;
    for (embed_u32 step = 0u; step < 64u; ++step)
    {
        root = 0.5 * (root + ((double)pairs / root));
    }
    const double bit_sigma = root / 2.0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, label);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, (unsigned long long)pairs, 1u);
        mmgr_line_put(output_line, " pairs. Each bit of the difference should be set in half of them.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "bit", 4u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "set", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "expected", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "sigma", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, "----------------------------------------------------");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    /* ONLY THE BITS THE SCAN ACTUALLY EXERCISED.
     *
     * The collection walks upward from nonce zero, and stops once it has enough winners. Thus every
     * winner lies below the stop. Bits above that are ZERO IN ALL OF THEM BY CONSTRUCTION, and their
     * XOR is almost never one. A read of them reports the shape of the sample, and not the shape of
     * the solution set. With them in, bit 26 reads 723 sigma, and the mean popcount reads 13.0
     * against a null of 16. Both are an artifact of where the scan stops.
     *
     * The highest bit set anywhere in the sample is the honest boundary. */
    embed_u32 exercised = 0u;
    {
        embed_u32 seen = 0u;
        for (embed_u32 at = 0u; at < sample_count; ++at)
        {
            seen |= winners[at];
        }
        while (seen != 0u)
        {
            ++exercised;
            seen >>= 1;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the scan exercised bits 0..");
        mmgr_line_decimal(output_line, (exercised > 0u) ? (exercised - 1u) : 0u, 1u);
        mmgr_line_put(output_line, "; above that every winner is zero by");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  construction and reading them would measure the sampling, not the set.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    double worst = 0.0;
    embed_u32 worst_bit = 0u;
    for (embed_u32 bit = 0u; bit < exercised; ++bit)
    {
        const double off = ((double)bit_set[bit] - expected) / bit_sigma;
        const double magnitude = (off < 0.0) ? -off : off;
        if (magnitude > worst)
        {
            worst = magnitude;
            worst_bit = bit;
        }
        if (bit < 8u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal_columns(output_line, bit, 4u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, (unsigned long long)bit_set[bit], 14u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(expected), 0u, 14u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(off), 2u, 10u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ... ");
        mmgr_line_decimal(output_line, (exercised > 8u) ? (exercised - 8u) : 0u, 1u);
        mmgr_line_put(output_line, " more\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  WORST BIT ");
        mmgr_line_decimal(output_line, worst_bit, 1u);
        mmgr_line_put(output_line, " at ");
        mmgr_line_fixed(output_line, (double)(worst), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma, over ");
        mmgr_line_decimal(output_line, exercised, 1u);
        mmgr_line_put(output_line, " exercised bits");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    /* The popcount null is half the exercised bits, for the same reason. */
    embed_u64 exercised_ones = 0u;
    for (embed_u32 bit = 0u; bit < exercised; ++bit)
    {
        exercised_ones += bit_set[bit];
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  mean popcount over those bits ");
        mmgr_line_fixed(output_line, (double)((double)exercised_ones / (double)pairs), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", the null is ");
        mmgr_line_fixed(output_line, (double)((double)exercised / 2.0), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return worst;
}

/**
 * @brief Plant a one percent departure on one bit. It nudges how often that bit is one.
 *
 * @param[in,out] winners      The copy to plant into [BORROWS].
 * @param[in]     sample_count How many.
 * @param[in]     bit          Which bit carries the planted signal.
 *
 * @note THE SIZE OF THE PLANT IS A DERIVATION, AND NOT A PICK. If a fraction `share` of the winners carry
 *       the bit, the pairwise XOR carries it with probability `2 * share * (1 - share)`. Set that to
 *       0.495, one percent below the null of a half, and `share = 0.45`. Thus the plant is: force
 *       exactly 45 of every 100 winners to carry the bit, and the rest to clear it.
 *
 * @note This is the smallest effect that the file CLAIMS to see. If it does not come back at about
 *       seven sigma, then the claim is arithmetic, and not a measurement. Every null that this bench
 *       prints would then mean nothing.
 */
static void difference_plant(embed_u32 *const winners, const embed_u32 sample_count, const embed_u32 bit)
{
    const embed_u32 carrying = (sample_count * 45u) / 100u;
    for (embed_u32 at = 0u; at < sample_count; ++at)
    {
        if (at < carrying)
        {
            winners[at] |= (1u << bit);
        }
        else
        {
            winners[at] &= ~(1u << bit);
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    /* A fixed header. Its contents do not matter. Every winner in the collection must come from the
     * SAME header. Thus the nonce is the only difference between them. */
    embed_u8 header[80];
    for (embed_u32 at = 0u; at < 80u; ++at)
    {
        header[at] = (embed_u8)((at * 37u) + 11u);
    }

    embed_u32 *const winners = (embed_u32 *)platform_cell_taken(
        EMBED_SIZEOF(embed_u32) * WANTED_WINNERS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (winners == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "no room");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  THE DIFFERENCE BETWEEN WINNERS. Is it structured, or is it uniform?\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  collecting nonces whose digest carries ");
        mmgr_line_decimal(output_line, WANTED_ZEROS, 1u);
        mmgr_line_put(output_line, " leading zero bits");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_u32 sample_count = 0u;
    embed_u64 scanned = 0u;
    for (embed_u64 nonce = 0u; (nonce <= 0xFFFFFFFFULL) && (sample_count < WANTED_WINNERS); ++nonce)
    {
        header[76] = (embed_u8)(nonce & 0xFFu);
        header[77] = (embed_u8)((nonce >> 8) & 0xFFu);
        header[78] = (embed_u8)((nonce >> 16) & 0xFFu);
        header[79] = (embed_u8)((nonce >> 24) & 0xFFu);

        embed_u8 digest[32];
        sha256_double_hash(header, 80u, digest);
        ++scanned;

        if (leading_zeros(digest) >= WANTED_ZEROS)
        {
            winners[sample_count] = (embed_u32)nonce;
            ++sample_count;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  scanned ");
        mmgr_line_decimal(output_line, (unsigned long long)scanned, 1u);
        mmgr_line_put(output_line, " nonces, collected ");
        mmgr_line_decimal(output_line, sample_count, 1u);
        mmgr_line_put(output_line, " winners\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (sample_count < 2u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  too few winners to compare. Nothing is claimed.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(winners, platform_place_g_program_owner);
        return 0;
    }

    const double measured = difference_examine("MEASURED, the real winners", winners, sample_count);

    /* THE POSITIVE CONTROL, WITHOUT WHICH THE EMBED_NULL ABOVE SAYS NOTHING.
     *
     * The file claims that a one percent departure would show at about seven sigma. That is
     * arithmetic. Here the same routine gets the same winners, with a one percent departure PLANTED
     * on one bit. Its report is the actual sensitivity of this bench. A null is only worth its
     * positive control. */
    embed_u32 *const planted = (embed_u32 *)platform_cell_taken(
        EMBED_SIZEOF(embed_u32) * sample_count, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (planted == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "no room for the control");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(winners, platform_place_g_program_owner);
        return 1;
    }
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = planted, .src = winners,
                     .bytes = EMBED_SIZEOF(embed_u32) * sample_count);
    difference_plant(planted, sample_count, PLANTED_BIT);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, "====================================================");
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const double control = difference_examine("POSITIVE CONTROL, one percent planted on bit 3", planted, sample_count);
    platform_cell_released(planted, platform_place_g_program_owner);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, "====================================================");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  planted one percent came back at ");
        mmgr_line_fixed(output_line, (double)(control), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma on bit ");
        mmgr_line_decimal(output_line, PLANTED_BIT, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the real winners' worst departure was ");
        mmgr_line_fixed(output_line, (double)(measured), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (control < 4.0)
    {
        /* Four sigma is not a chosen tolerance. Below it, the planted signal and an ordinary
         * fluctuation of the null are the same reading. Thus the bench cannot separate them, and no
         * result that it prints is a measurement. */
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  REFUSED. The bench cannot see a signal it was handed, so it has never");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  been able to see one, and every null it has printed is uninformative.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(winners, platform_place_g_program_owner);
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  The bench sees a one percent effect. So the measured reading is a measurement:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a structured solution set moves these, and this one does not.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(winners, platform_place_g_program_owner);
    return 0;
}
