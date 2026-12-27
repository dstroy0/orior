// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file test_arm_agreement.c
 * @brief Grades every arm against the naive one at the lengths that bound the input, and at none.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 * @date 2026-09-16
 *
 * @note The kernel's own contract is that every arm is sound. No arm can lose a true occurrence
 *       and every arm must return what the naive one returns. This driver poses that question at the
 *       lengths nobody searches with: none, one, and two. A needle of one byte puts all four anchors
 *       on the same offset, and a needle of no bytes has no offset to put them on at all.
 *
 * @note It links the kernel instead of restating it. A grader containing its own copy of the function
 *       it grades continues passing forever after somebody repairs the original, the one way a
 *       test can be worse than no test.
 *
 * @warning This is a negative control and it is expected to FAIL before the repair it accompanies.
 *          On a kernel where choose_offsets clamps a zero length needle to needle_len - 1u, that
 *          expression wraps to MMGR_WORD_MAX on embed_word and the arms read far outside both pointers. The
 *          run may crash and not print a row, and a crash here is the finding.
 */

#include "../../../../../../includes/compute/instrument/orior/orior.h"
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"

/* Long enough that an anchor spread is meaningful and short enough to stay a unit test. */
#define AGREEMENT_CORPUS_BYTES 4096u

/* Where the needle is lifted from. Every needle tested occurs at least once. */
#define AGREEMENT_NEEDLE_AT 1000u

/* The lengths under test. Zero and one are the bounds this driver exists for. The rest are ordinary
 * lengths present, a failure at a bound is distinguishable from an arm that is simply broken. */
static const embed_word AGREEMENT_LENGTHS[] = {0u, 1u, 2u, 3u, 4u, 16u, 64u};

static unsigned failures = 0u;

/**
 * @brief Fills a corpus with a small repeating alphabet, deterministically.
 *
 * @param[out] corpus     Bytes to fill [BORROWS].
 * @param[in]  corpus_len How many.
 * @note A small alphabet makes anchor agreement common. The arms actually reach their verify
 *       step instead of refuting on the first probe everywhere.
 */
static void fill_corpus(embed_u8 *corpus, embed_word corpus_len)
{
    embed_u64 state = 0x9E3779B97F4A7C15uLL;

    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        // Five symbols. A four anchor cascade survives often enough to be worth verifying.
        corpus[at] = (embed_u8)('a' + (state % 5u));
    }
}

/**
 * @brief Reports one graded comparison and counts it where it disagrees.
 *
 * @param[in] what     What was compared.
 * @param[in] measured What the arm returned.
 * @param[in] expected What the naive arm returned.
 */
static void grade(const char *what, embed_word measured, embed_word expected)
{
    const int agrees = (measured == expected);

    if (!agrees)
    {
        failures += 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, what, 34u);
        mmgr_line_put(output_line, " measured ");
        {
            char linea_piece[24u];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            mmgr_line_decimal(&linea_piece_line, (embed_u64)(measured), 1u);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(output_line, linea_piece, 12u);
        }
        mmgr_line_put(output_line, " expected ");
        {
            char linea_piece[24u];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            mmgr_line_decimal(&linea_piece_line, (embed_u64)(expected), 1u);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(output_line, linea_piece, 12u);
        }
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, agrees ? "OK" : "DISAGREES");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    embed_u8 *const corpus = (embed_u8 *)platform_cell_taken(AGREEMENT_CORPUS_BYTES, platform_place_g_program_owner,
                                                             PLATFORM_TIER_TEMPORARY);

    if (corpus == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  no corpus could be allocated. Nothing was graded.");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    fill_corpus(corpus, AGREEMENT_CORPUS_BYTES);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "Every arm against the naive one. A disagreement is a defect, whatever it measures.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word which = 0u; which < (EMBED_SIZEOF(AGREEMENT_LENGTHS) / EMBED_SIZEOF(AGREEMENT_LENGTHS[0]));
         which += 1u)
    {
        const embed_word needle_len = AGREEMENT_LENGTHS[which];
        const embed_u8 *const needle = corpus + AGREEMENT_NEEDLE_AT;
        const embed_word expected = orior_naive(corpus, AGREEMENT_CORPUS_BYTES, needle, needle_len);
        char label[64];

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "needle_len ");
            mmgr_line_decimal(output_line, needle_len, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }

        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "orior_inorder");
            (void)mmgr_line_finish(&buffer_line);
        }
        grade(label, orior_inorder(corpus, AGREEMENT_CORPUS_BYTES, needle, needle_len), expected);

        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "orior_free");
            (void)mmgr_line_finish(&buffer_line);
        }
        grade(label, orior_free(corpus, AGREEMENT_CORPUS_BYTES, needle, needle_len), expected);

        // A plan carrying no period and the corpus's own census. The dispatcher has a real
        // decision to make instead of being steered by a degenerate one. The rule reads the census's
        // integer counts, and the engine stores no floating point value anywhere.
        OriorFieldCensus census;
        orior_field_census(corpus, AGREEMENT_CORPUS_BYTES, &census);
        const OriorPlan plan = {.census = &census, .period = 0u};

        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "orior_run");
            (void)mmgr_line_finish(&buffer_line);
        }
        grade(label, orior_run(&plan, corpus, AGREEMENT_CORPUS_BYTES, needle, needle_len), expected);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\nA null plan, which the header states no precondition against.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    grade("orior_choose is naive", (embed_word)(orior_choose(EMBED_NULL) == orior_naive), 1u);
    grade("orior_anchors_for", orior_anchors_for(EMBED_NULL), (embed_word)ORIOR_ANCHORS);

    {
        const embed_u8 *const needle = corpus + AGREEMENT_NEEDLE_AT;
        const embed_word expected = orior_naive(corpus, AGREEMENT_CORPUS_BYTES, needle, 16u);

        grade("orior_run on a null plan", orior_run(EMBED_NULL, corpus, AGREEMENT_CORPUS_BYTES, needle, 16u), expected);
    }

    platform_cell_released(corpus, platform_place_g_program_owner);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal(output_line, failures, 1u);
        mmgr_line_put(output_line, " disagreement(s)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failures == 0u) ? 0 : 1;
}
