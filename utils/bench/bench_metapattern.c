// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_metapattern.c
 * @brief Do winners relate ACROSS headers? The meta level.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * docs-check: quoting
 * @note Douglas: "It should be using Grover and shot to find metapatterns to give the
 *       shortest lock spin."
 * docs-check: end quoting
 *
 * Three questions, and only the third is open.
 *
 *   H27               Perturb ONE nonce whose digest carries k zeros. Do the zeros survive?
 *                     No. The sensitivity would catch 1.3x at five sigma.
 *
 *   bench_difference  Do winners WITHIN one header stand in any relation to each other?
 *                     No. Worst bit 1.62 sigma over 523776 pairs, popcount on the null to four
 *                     decimals.
 *
 *   HERE              Does the winner for one header predict anything about the winner for
 *                     ANOTHER? That is the meta level: a pattern across problems, and not inside
 *                     one. It would let a spin start somewhere better than zero.
 *
 * THE BENCH DRAWS THE EMBED_NULL FROM THE PROCESS ITSELF. If each header is an independent memoryless
 * search, the first nonce to reach k leading zeros is geometric with mean 2^k. Thus:
 *
 *   - The mean first-winner is 2^k.
 *   - Its low bits are uniform. The residue of a geometric variable mod a power of two is flat.
 *   - No header bit correlates with any bit of its own winner.
 *
 * The third decides it. A metapattern is exactly a header bit that tells you something about where
 * its winner sits. The bench reports every correlation in sigma, against the sample actually taken.
 *
 * AND TWO WALLS, BECAUSE ONE READING ON ITS OWN IS NOT A MEASUREMENT.
 *
 * The search reports the WORST of many pairs. The worst of many draws is large, even when nothing
 * is there. An assumed floor "near 3 sigma" is a number that nobody measured. Thus the bench DRAWS
 * the floor. It runs the same search over the same numbers with the pairs of header and winner
 * destroyed. What that search reports is the floor.
 *
 * The other wall is the positive control. A search that cannot find a metapattern returns a null on
 * everything. Thus the bench plants one of known size, and the search must find it. It must land on
 * the planted pair, and not merely move a number. The control runs as a ladder from two sigma up.
 * Thus the output is the sensitivity that this bench HAS, and not the one that it claims.
 */
#include "../../includes/base/error_frame/error_note.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../includes/platform/platform.h"
#include "sha256_core.h"

/** @brief Leading zero bits a first-winner must reach. Small, a header costs about 2^16 hashes. */
#define WANTED_ZEROS 16u

/** @brief How many distinct headers to search. Each contributes one first-winner. */
#define WANTED_HEADERS 1024u

/**
 * @brief How many bits of the winner the bench reads.
 *
 * @note Sixteen. The first-winner is geometric with mean `2^WANTED_ZEROS`. Bits above that mostly
 *       state how far the search ran, and not where the winner sits. `bench_difference` draws the
 *       same boundary, for the same reason: a read past it measures the sample.
 */
#define WINNER_BITS 16u

/** @brief The pair that the positive control plants on. Any pair does; nothing depends on it. */
#define PLANTED_HEADER_BIT 11u
#define PLANTED_WINNER_BIT 5u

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
 * @brief Every header bit against every winner bit. Returns the worst agreement found.
 *
 * @param[in]  seed         One tag per header [BORROWS].
 * @param[in]  winner       The first nonce that wins for each [BORROWS].
 * @param[in]  sample_count How many.
 * @param[out] worst_header Which header bit carried the worst departure [BORROWS].
 * @param[out] worst_winner Which winner bit it paired with [BORROWS].
 * @return                  That departure, in sigma.
 *
 * @note A function, and thus the drawn null and the planted control run THE SAME SEARCH as the
 *       measurement. A control examined by a second copy of the code says nothing about the copy
 *       that read the real data.
 */
static double metapattern_examine(const embed_u32 *const seed, const embed_u32 *const winner,
                                  const embed_u32 sample_count, embed_u32 *const worst_header,
                                  embed_u32 *const worst_winner)
{
    // sqrt(sample_count)/2 by Newton. Thus the spread comes from the sample alone.
    double root = (double)sample_count;
    for (embed_u32 step = 0u; step < 64u; ++step)
    {
        root = 0.5 * (root + ((double)sample_count / root));
    }
    const double sigma = root / 2.0;
    const double expected = (double)sample_count / 2.0;

    double worst = 0.0;
    *worst_header = 0u;
    *worst_winner = 0u;

    for (embed_u32 header_bit = 0u; header_bit < 32u; ++header_bit)
    {
        for (embed_u32 winner_bit = 0u; winner_bit < WINNER_BITS; ++winner_bit)
        {
            embed_u32 agree = 0u;
            for (embed_u32 at = 0u; at < sample_count; ++at)
            {
                const embed_u32 left = (seed[at] >> header_bit) & 1u;
                const embed_u32 right = (winner[at] >> winner_bit) & 1u;
                agree += (left == right) ? 1u : 0u;
            }
            const double off = ((double)agree - expected) / sigma;
            const double magnitude = (off < 0.0) ? -off : off;
            if (magnitude > worst)
            {
                worst = magnitude;
                *worst_header = header_bit;
                *worst_winner = winner_bit;
            }
        }
    }
    return worst;
}

/**
 * @brief Break the pairs of header and winner. Keep both sequences exactly as measured.
 *
 * @param[in]  winner       The winners as measured [BORROWS].
 * @param[out] shuffled     The same winners, against other headers [BORROWS].
 * @param[in]  sample_count How many.
 *
 * @note DRAW THE EMBED_NULL, DO NOT DERIVE IT. The search reports the worst of `32 * WINNER_BITS` pairs.
 *       The worst of that many draws sits well above the spread of one draw. An assumed floor "near
 *       3 sigma" is a number that nobody measured. Thus destroy the pairs, and run the same search
 *       again. What it reports then IS the floor, on this very sample, with every marginal unchanged.
 *
 * @note A rotation by half the count is a permutation for any count. Thus no sample keeps its own
 *       winner, and the shuffle uses none twice.
 */
static void metapattern_shuffle(const embed_u32 *const winner, embed_u32 *const shuffled, const embed_u32 sample_count)
{
    for (embed_u32 at = 0u; at < sample_count; ++at)
    {
        shuffled[at] = winner[(at + (sample_count / 2u)) % sample_count];
    }
}

/**
 * @brief Plant a metapattern of a stated size: one winner bit made to agree with one header bit.
 *
 * @param[in]     seed       The header tags [BORROWS].
 * @param[in,out] winner     The winners, with one bit overwritten [BORROWS].
 * @param[in]     sample_count How many.
 * @param[in]     want_sigma   How large the planted agreement should be, in sigma.
 *
 * @note THE CALLER STATES THE SIZE IN SIGMA, AND THE FUNCTION CONVERTS IT HERE. Thus it does not
 *       depend on the sample size. An agreement fraction `share` sits
 *       `(share - 1/2) * sample_count / (sqrt(sample_count)/2)` sigma from the null. Thus
 *       `share = 1/2 + want_sigma / (2 * sqrt(sample_count))`.
 *
 * @note A mix of the index decides which samples carry the agreement. That mix is NOT the mix that
 *       the tags use. Thus the plant lands on the pair that it names. It does not quietly correlate
 *       the winner bit with some other header bit, where the search would recover it in the wrong
 *       place.
 */
static void metapattern_plant(const embed_u32 *const seed, embed_u32 *const winner, const embed_u32 sample_count,
                              const double want_sigma)
{
    double root = (double)sample_count;
    for (embed_u32 step = 0u; step < 64u; ++step)
    {
        root = 0.5 * (root + ((double)sample_count / root));
    }
    const double share = 0.5 + (want_sigma / (2.0 * root));
    const embed_u32 threshold = (embed_u32)(share * 1000.0);

    for (embed_u32 at = 0u; at < sample_count; ++at)
    {
        const embed_u32 mixed = ((at + 1u) * 2246822519u) >> 11;
        const embed_u32 agreeing = ((mixed % 1000u) < threshold) ? 1u : 0u;
        const embed_u32 want = ((seed[at] >> PLANTED_HEADER_BIT) & 1u) ^ (agreeing ^ 1u);
        winner[at] = (winner[at] & ~(1u << PLANTED_WINNER_BIT)) | (want << PLANTED_WINNER_BIT);
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    embed_u32 *const winner = (embed_u32 *)platform_cell_taken(EMBED_SIZEOF(embed_u32) * WANTED_HEADERS,
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const seed = (embed_u32 *)platform_cell_taken(EMBED_SIZEOF(embed_u32) * WANTED_HEADERS,
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((winner == EMBED_NULL) || (seed == EMBED_NULL))
    {
        platform_cell_released(winner, platform_place_g_program_owner);
        platform_cell_released(seed, platform_place_g_program_owner);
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
        mmgr_line_put(output_line, "\n  METAPATTERNS ACROSS HEADERS. Does one search predict another?\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_u64 total_spin = 0u;
    embed_u32 sample_count = 0u;

    for (embed_u32 which = 0u; which < WANTED_HEADERS; ++which)
    {
        /* Each header differs in four bytes. Those four bytes are the `seed` that this test asks
         * about. If a metapattern exists, something in the header predicts something in its
         * winner. */
        embed_u8 header[80];
        for (embed_u32 at = 0u; at < 80u; ++at)
        {
            header[at] = (embed_u8)((at * 37u) + 11u);
        }
        const embed_u32 tag = (which * 2654435761u);
        header[0] = (embed_u8)(tag & 0xFFu);
        header[1] = (embed_u8)((tag >> 8) & 0xFFu);
        header[2] = (embed_u8)((tag >> 16) & 0xFFu);
        header[3] = (embed_u8)((tag >> 24) & 0xFFu);

        for (embed_u64 nonce = 0u; nonce <= 0xFFFFFFFFULL; ++nonce)
        {
            header[76] = (embed_u8)(nonce & 0xFFu);
            header[77] = (embed_u8)((nonce >> 8) & 0xFFu);
            header[78] = (embed_u8)((nonce >> 16) & 0xFFu);
            header[79] = (embed_u8)((nonce >> 24) & 0xFFu);

            embed_u8 digest[32];
            sha256_double_hash(header, 80u, digest);

            if (leading_zeros(digest) >= WANTED_ZEROS)
            {
                winner[sample_count] = (embed_u32)nonce;
                seed[sample_count] = tag;
                total_spin += (nonce + 1u);
                ++sample_count;
                break;
            }
        }
    }

    // THE MEAN SPIN, GRADED LIKE EVERYTHING ELSE. The header of the file claims three nulls, and
    // this is one of them. Thus it gets a sigma, and not two bare numbers for the reader to compare.
    // The first-winner is geometric with success `2^-k`. Its mean is `2^k`, and its standard
    // deviation is about `2^k`. Thus the spread on the MEAN of `sample_count` of them is
    // `2^k/sqrt(sample_count)`.
    {
        double spin_root = (double)sample_count;
        for (embed_u32 step = 0u; step < 64u; ++step)
        {
            spin_root = 0.5 * (spin_root + ((double)sample_count / spin_root));
        }
        const double null_spin = (double)(1u << WANTED_ZEROS);
        const double seen_spin = (double)total_spin / (double)sample_count;
        const double spin_sigma = null_spin / spin_root;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal(output_line, sample_count, 1u);
            mmgr_line_put(output_line, " headers searched, mean spin to first winner ");
            mmgr_line_fixed(output_line, (double)(seen_spin), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", the null is ");
            mmgr_line_fixed(output_line, (double)(null_spin), 1u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  that is ");
            mmgr_line_fixed(output_line, (double)((seen_spin - null_spin) / spin_sigma), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " sigma, against a spread of ");
            mmgr_line_fixed(output_line, (double)(spin_sigma), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " on the mean\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    if (sample_count < 2u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  too few to compare. Nothing is claimed.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(winner, platform_place_g_program_owner);
        platform_cell_released(seed, platform_place_g_program_owner);
        return 0;
    }

    embed_u32 *const scratch = (embed_u32 *)platform_cell_taken(
        EMBED_SIZEOF(embed_u32) * sample_count, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (scratch == EMBED_NULL)
    {
        platform_cell_released(winner, platform_place_g_program_owner);
        platform_cell_released(seed, platform_place_g_program_owner);
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "no room for the control");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, 32u * WINNER_BITS, 1u);
        mmgr_line_put(output_line, " header-bit against winner-bit pairings, ");
        mmgr_line_decimal(output_line, sample_count, 1u);
        mmgr_line_put(output_line, " samples each.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_u32 at_header = 0u;
    embed_u32 at_winner = 0u;

    // THE METAPATTERN TEST. For each header bit and each winner bit, how often do they agree?
    // Independence says half. Anything else is a header bit that knows where its winner is.
    const double measured = metapattern_examine(seed, winner, sample_count, &at_header, &at_winner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "MEASURED", 30u);
        mmgr_line_put(output_line, " worst ");
        mmgr_line_fixed(output_line, (double)(measured), 2u, 5u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma   header bit ");
        mmgr_line_decimal_columns(output_line, at_header, 2u);
        mmgr_line_put(output_line, " / winner bit ");
        mmgr_line_decimal_columns(output_line, at_winner, 2u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // The floor, drawn, and not asserted: the same search over the same numbers, with the pairs
    // destroyed. Its result is the result of this search when nothing is there.
    metapattern_shuffle(winner, scratch, sample_count);
    const double floor_sigma = metapattern_examine(seed, scratch, sample_count, &at_header, &at_winner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "DRAWN NULL, pairing broken", 30u);
        mmgr_line_put(output_line, " worst ");
        mmgr_line_fixed(output_line, (double)(floor_sigma), 2u, 5u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma   header bit ");
        mmgr_line_decimal_columns(output_line, at_header, 2u);
        mmgr_line_put(output_line, " / winner bit ");
        mmgr_line_decimal_columns(output_line, at_winner, 2u);
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // THE POSITIVE CONTROL, AS A LADDER. Thus the bench states its sensitivity, and does not claim
    // one. A rung counts as recovered only if the search lands on the planted pair AND clears the
    // drawn floor. A number that moves is not the same as the right finding.
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  PLANTED LADDER, on header bit ");
        mmgr_line_decimal(output_line, PLANTED_HEADER_BIT, 1u);
        mmgr_line_put(output_line, " against winner bit ");
        mmgr_line_decimal(output_line, PLANTED_WINNER_BIT, 1u);
        mmgr_line_put(output_line, ".\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    double sensitivity = 0.0;
    for (embed_u32 rung = 2u; rung <= 7u; ++rung)
    {
        (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scratch, .src = winner,
                         .bytes = EMBED_SIZEOF(embed_u32) * sample_count);
        metapattern_plant(seed, scratch, sample_count, (double)rung);

        const double got = metapattern_examine(seed, scratch, sample_count, &at_header, &at_winner);
        const int recovered =
            ((at_header == PLANTED_HEADER_BIT) && (at_winner == PLANTED_WINNER_BIT) && (got > floor_sigma)) ? 1 : 0;
        if (recovered && (sensitivity == 0.0))
        {
            sensitivity = (double)rung;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    planted ");
            mmgr_line_decimal(output_line, rung, 1u);
            mmgr_line_put(output_line, " sigma  ->  worst ");
            mmgr_line_fixed(output_line, (double)(got), 2u, 5u, EMBED_FALSE);
            mmgr_line_put(output_line, " at header ");
            mmgr_line_decimal_columns(output_line, at_header, 2u);
            mmgr_line_put(output_line, " / winner ");
            mmgr_line_decimal_columns(output_line, at_winner, 2u);
            mmgr_line_put(output_line, "   ");
            mmgr_line_put(output_line, recovered ? "RECOVERED" : "lost in the floor");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put(output_line, "--------------------------------------------------------");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (sensitivity == 0.0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  REFUSED. The search did not recover a metapattern it was handed, at any");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  size up to seven sigma. It cannot see one, so it has never been able to,");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  and the measured reading above is not evidence of anything.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(winner, platform_place_g_program_owner);
        platform_cell_released(seed, platform_place_g_program_owner);
        platform_cell_released(scratch, platform_place_g_program_owner);
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  SENSITIVITY: a planted metapattern is recovered from ");
        mmgr_line_fixed(output_line, (double)(sensitivity), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma up, against a");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  drawn floor of ");
        mmgr_line_fixed(output_line, (double)(floor_sigma), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " sigma over ");
        mmgr_line_decimal(output_line, 32u * WINNER_BITS, 1u);
        mmgr_line_put(output_line, " pairings. MEASURED sits at ");
        mmgr_line_fixed(output_line, (double)(measured), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ".\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (measured > floor_sigma)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  The measured reading is ABOVE the floor the null itself produces.");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  Something is there and it is worth asking what.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  The measured reading is at or below the floor the null itself produces,");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  so no header bit knows anything about where its winner sits, and the spin");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cannot be started anywhere better than zero.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    platform_cell_released(winner, platform_place_g_program_owner);
    platform_cell_released(seed, platform_place_g_program_owner);
    platform_cell_released(scratch, platform_place_g_program_owner);
    return 0;
}
