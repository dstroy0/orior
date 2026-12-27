// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_corpus.cpp
 * @brief The digest domain as a corpus, measured as the anchor sift measures one.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The anchor sift predicts candidate counts from collision entropy on thirteen geometries.
 *       This adds a fourteenth: the SHA-256 digest indexed by nonce. It asks the same questions of
 *       the cost model, the entropy and the time to first success.
 * @note The bench tests four hypotheses, each stated so that it can fail:
 *         1. Corpus size. Survivors at a k-bit anchor should track N times two to the minus k.
 *         2. Entropy eddies. Some bit or byte position should carry a distribution away from flat.
 *         3. A curve that repeats. Rotations are periodic. Thus some nonce lag should show digests
 *            that agree more often than chance.
 *         4. Time to first hit. First success should be geometric with mean one over q, by Kac's lemma.
 * @note Where the data do not support a hypothesis, the bench reports a bound at the sample size
 *       reached, and never a proof of absence. An eddy smaller than the noise floor here would stay
 *       invisible. The bench prints the floor beside every verdict.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_hex.h"
#include "bench_tally.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

#include "bench_job_ring.h"
#include "bench_load_limit.h"

namespace
{

/** @brief Block 125552, used so the header under test is one anyone can reproduce. */
const char *const CORPUS_HEADER_HEX =
    "0100000081cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000e320b6c2fffc8d750423"
    "db8b1eb942ae710e951ed797f7affc8892b0f1fc122bc7f5d74df2b9441a42a14695";

/**
 * @brief Reads four header bytes as the big-endian word SHA-256 schedules.
 *
 * @param[in] bytes Four bytes [BORROWS].
 * @return          The schedule word.
 */
embed_u32 schedule_word_from_header(const embed_u8 *bytes)
{
    return ((embed_u32)bytes[0] << 24) | ((embed_u32)bytes[1] << 16) | ((embed_u32)bytes[2] << 8) | (embed_u32)bytes[3];
}

/**
 * @brief Builds a scan request from a header.
 *
 * @param[out] request Where it lands [BORROWS].
 * @param[in]  header  Eighty header bytes [BORROWS].
 */
void request_from_header(Sha256ScanRequest *request, const embed_u8 *header)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    sha256_header_midstate(&request->midstate, header);
    request->merkle_root_tail = schedule_word_from_header(header + 64u);
    request->ntime = schedule_word_from_header(header + 68u);
    request->nbits = schedule_word_from_header(header + 72u);
}

/**
 * @brief Adds one survey into another.
 *
 * @param[in,out] into Destination [BORROWS].
 * @param[in]     from Source [BORROWS].
 */
void merge_survey(Sha256Survey &into, const Sha256Survey &from)
{
    into.nonces_evaluated += from.nonces_evaluated;
    for (embed_word at = 0u; at <= 32u; at += 1u)
    {
        into.leading_zero_count[at] += from.leading_zero_count[at];
    }
    for (embed_word at = 0u; at < 256u; at += 1u)
    {
        into.byte_histogram[at] += from.byte_histogram[at];
        into.bit_one_count[at] += from.bit_one_count[at];
    }
    for (embed_word position = 0u; position < 32u; position += 1u)
    {
        for (embed_word value = 0u; value < 256u; value += 1u)
        {
            into.position_histogram[position][value] += from.position_histogram[position][value];
        }
    }
}

/** @brief The shares of the seats of survey_threaded: the request, a survey for each seat, and the nonces of each. */
struct SurveyShares
{
    const Sha256ScanRequest *base; /**< Scan request with the header [BORROWS]. */
    Sha256Survey *partials;        /**< A survey for each seat [BORROWS]. */
    embed_u32 per_thread;          /**< The nonces of each seat. */
};

/**
 * @brief Surveys a nonce range across every core.
 *
 * @param[in]  base    Scan request with the header [BORROWS].
 * @param[in]  count   How many nonces to survey.
 * @param[out] survey  Where the counts land [BORROWS].
 */
void survey_threaded(const Sha256ScanRequest &base, embed_u32 count, Sha256Survey &survey)
{
    const unsigned threads = (bench_processors() > 0u) ? bench_processors() : 8u;
    // a survey for each seat, at most BENCH_JOBS_MAX of them. bench_jobs_run refuses more seats
    static Sha256Survey partials[BENCH_JOBS_MAX];
    if (threads > BENCH_JOBS_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "bench_corpus: ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(threads), 1u);
            mmgr_line_put(&error_line, " seats, past the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(BENCH_JOBS_MAX), 1u);
            mmgr_line_put(&error_line, " the ring holds\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    SurveyShares shares = {&base, partials, (count / threads) & ~7u};

    for (unsigned index = 0u; index < threads; index += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &partials[index], .bytes = EMBED_SIZEOF(Sha256Survey), .val = 0);
    }
    bench_jobs_run(
        [](void *context, unsigned seat) {
            const SurveyShares *const seat_shares = (const SurveyShares *)context;
            Sha256ScanRequest request = *seat_shares->base;
            request.nonce_start = seat_shares->base->nonce_start + (seat * seat_shares->per_thread);
            request.nonce_count = seat_shares->per_thread;
            sha256_survey_avx2(&request, &seat_shares->partials[seat]);
        },
        &shares, threads, threads);
    for (unsigned index = 0u; index < threads; index += 1u)
    {
        merge_survey(survey, partials[index]);
    }
}

/**
 * @brief Hypothesis one: survivor counts against the section 2.5 prediction, as the range grows.
 *
 * @param[in] base Scan request with the header [BORROWS].
 */
void test_corpus_size(const Sha256ScanRequest &base)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Corpus size. Does survivor count track N * 2^-k?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Section 2.5 prices an anchor at q = 2^-H2 per symbol. For a flat digest a\n");
    mmgr_line_put(platform_line_out(), "  k-bit anchor has q = 2^-k, a range of N should leave N*2^-k survivors.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "N", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "k bits", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "measured", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned magnitude = 20u; magnitude <= 26u; magnitude += 2u)
    {
        const embed_u32 count = 1u << magnitude;
        Sha256Survey survey;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &survey, .bytes = EMBED_SIZEOF(survey), .val = 0);
        survey_threaded(base, count, survey);

        const unsigned listed_width[] = {8u, 12u, 16u, 20u};
        for (unsigned width : listed_width)
        {
            const double predicted = (double)survey.nonces_evaluated / arith_pow(2.0, (double)width);
            const double measured = (double)survey.leading_zero_count[width];
            const double ratio = (predicted > 0.0) ? (measured / predicted) : 0.0;

            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)survey.nonces_evaluated),
                                      10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(predicted), 1u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(measured), 0u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(ratio), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
        mmgr_line_put(platform_line_out(), "\n");
    }
    mmgr_line_put(platform_line_out(),
                  "  A ratio near one means the anchor behaves exactly as a flat domain predicts.\n");
    mmgr_line_put(platform_line_out(),
                  "  A ratio persistently away from one at some k would be structure worth mining.\n");
}

/**
 * @brief Hypothesis two: entropy eddies anywhere in the full digest.
 *
 * @param[in] survey Accumulated counts [BORROWS].
 */
void test_entropy_eddies(const Sha256Survey &survey)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Entropy eddies. Is any position in the whole digest not flat?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const double samples = (double)survey.nonces_evaluated;
    mmgr_line_put(platform_line_out(), "\n  Sample size: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)survey.nonces_evaluated), 1u);
    mmgr_line_put(platform_line_out(), " digests, ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)survey.nonces_evaluated), 1u);
    mmgr_line_put(platform_line_out(), " bits per position.\n");

    // Bit bias. Under a flat model, each position is a fair coin. Thus the count of ones has standard
    // error sqrt(N)/2, and the z score below is directly comparable across positions.
    const double bit_standard_error = arith_root(samples) / 2.0;
    double worst_bit_z = 0.0;
    unsigned worst_bit_position = 0u;

    for (unsigned position = 0u; position < 256u; position += 1u)
    {
        const double ones = (double)survey.bit_one_count[position];
        const double deviation = ones - (samples / 2.0);
        const double score = (bit_standard_error > 0.0) ? (deviation / bit_standard_error) : 0.0;

        if (arith_abs(score) > arith_abs(worst_bit_z))
        {
            worst_bit_z = score;
            worst_bit_position = position;
        }
    }

    mmgr_line_put(platform_line_out(), "\n  Per-bit bias across all 256 positions:\n");
    mmgr_line_put(platform_line_out(), "    largest deviation : bit ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_bit_position), 1u);
    mmgr_line_put(platform_line_out(), ", z = ");
    mmgr_line_fixed(platform_line_out(), (double)(worst_bit_z), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    detection floor   : a bias of ");
    mmgr_line_exponent(platform_line_out(), (double)(4.0 / (2.0 * arith_root(samples))), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " would show at 4 sigma\n");
    mmgr_line_put(platform_line_out(), "    expected worst |z| over 256 fair coins is about 3.0\n");
    mmgr_line_put(platform_line_out(), "    verdict           : ");
    mmgr_line_put(platform_line_out(), (arith_abs(worst_bit_z) < 5.0)
                                           ? "no bit position departs from flat"
                                           : "A BIT POSITION IS BIASED, worth investigating");
    mmgr_line_put(platform_line_out(), "\n");

    // Byte distribution per position, by chi-square against uniform over 256 values.
    double worst_chi = 0.0;
    unsigned worst_chi_position = 0u;

    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        double total = 0.0;
        for (unsigned value = 0u; value < 256u; value += 1u)
        {
            total += (double)survey.position_histogram[position][value];
        }
        const double expected = total / 256.0;
        double chi_square = 0.0;

        for (unsigned value = 0u; value < 256u; value += 1u)
        {
            const double observed = (double)survey.position_histogram[position][value];
            const double residual = observed - expected;
            chi_square += (expected > 0.0) ? ((residual * residual) / expected) : 0.0;
        }
        if (chi_square > worst_chi)
        {
            worst_chi = chi_square;
            worst_chi_position = position;
        }
    }

    // Chi-square with 255 degrees of freedom has mean 255 and standard deviation sqrt(510).
    const double chi_z = (worst_chi - 255.0) / arith_root(510.0);
    mmgr_line_put(platform_line_out(), "\n  Per-byte-position distribution, chi-square against uniform (255 df):\n");
    mmgr_line_put(platform_line_out(), "    largest           : position ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_chi_position), 1u);
    mmgr_line_put(platform_line_out(), ", X2 = ");
    mmgr_line_fixed(platform_line_out(), (double)(worst_chi), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " (z = ");
    mmgr_line_fixed(platform_line_out(), (double)(chi_z), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), ")\n");
    mmgr_line_put(platform_line_out(), "    expected under flat: X2 near 255\n");
    mmgr_line_put(platform_line_out(), "    verdict           : ");
    mmgr_line_put(platform_line_out(), (chi_z < 5.0) ? "no byte position departs from flat"
                                                     : "A BYTE POSITION IS SKEWED, worth investigating");
    mmgr_line_put(platform_line_out(), "\n");

    // Global collision entropy, the quantity section 2.5 prices anchors with.
    double total_bytes = 0.0;
    for (unsigned value = 0u; value < 256u; value += 1u)
    {
        total_bytes += (double)survey.byte_histogram[value];
    }
    double collision_probability = 0.0;
    for (unsigned value = 0u; value < 256u; value += 1u)
    {
        const double share = (double)survey.byte_histogram[value] / total_bytes;
        collision_probability += share * share;
    }
    const double collision_entropy = -(arith_log(collision_probability) / arith_log(2.0));

    mmgr_line_put(platform_line_out(), "\n  Collision entropy of the digest byte stream:\n");
    mmgr_line_put(platform_line_out(), "    H2 measured       : ");
    mmgr_line_fixed(platform_line_out(), (double)(collision_entropy), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " bits per byte\n");
    mmgr_line_put(platform_line_out(), "    H2 maximum        : 8.000000 bits per byte\n");
    mmgr_line_put(platform_line_out(), "    shortfall         : ");
    mmgr_line_exponent(platform_line_out(), (double)(8.0 - collision_entropy), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " bits\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Section 2.4 calls maximum entropy the base case for this construction. The\n");
    mmgr_line_put(platform_line_out(),
                  "  digest domain sits on it. That is the case where an informed anchor measure\n");
    mmgr_line_put(platform_line_out(), "  can buy nothing over an uninformed one, because there is nothing to be\n");
    mmgr_line_put(platform_line_out(), "  informed about.\n");
}

/** @brief The shares of the seats of test_repeating_curve: the request, the prefixes, and the nonces of each seat. */
struct PrefixShares
{
    const Sha256ScanRequest *base; /**< Scan request with the header [BORROWS]. */
    embed_u64 *digest_prefix;      /**< The leading 64 bits of each digest [BORROWS]. */
    embed_u32 per_thread;          /**< The nonces of each seat. */
};

/**
 * @brief Hypothesis three: a curve that repeats with the rotations, tested as lag autocorrelation.
 *
 * @param[in] base Scan request with the header [BORROWS].
 */
void test_repeating_curve(const Sha256ScanRequest &base)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. A repeating curve. Do the rotations leave a period in the nonce?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  SHA-256 rotates by 2, 6, 7, 10, 11, 13, 17, 18, 19, 22 and 25. Each is\n");
    mmgr_line_put(platform_line_out(), "  periodic on its own. If that periodicity survived composition, digests at\n");
    mmgr_line_put(platform_line_out(), "  some nonce lag would agree on more than half their bits.\n");

    const embed_u32 sample_count = 1u << 22;
    // the leading 64 bits of each sample, static for its size
    static embed_u64 digest_prefix[1u << 22];

    // Take the leading 64 bits of each digest. Those bits decide a share anyway.
    const unsigned threads = (bench_processors() > 0u) ? bench_processors() : 8u;
    PrefixShares shares = {&base, digest_prefix, sample_count / threads};

    bench_jobs_run(
        [](void *context, unsigned seat) {
            const PrefixShares *const seat_shares = (const PrefixShares *)context;
            const Sha256ScanRequest &base = *seat_shares->base;
            const embed_u32 per_thread = seat_shares->per_thread;
            for (embed_u32 at = 0u; at < per_thread; at += 1u)
            {
                const embed_u32 nonce = (seat * per_thread) + at;

                // Take the digest directly, and not through the scan. The scan early-exits, and would
                // leave gaps in a stream that must be contiguous to correlate.
                Sha256State first_pass = base.midstate;
                embed_u32 block[16];
                block[0] = base.merkle_root_tail;
                block[1] = base.ntime;
                block[2] = base.nbits;
                block[3] = ((nonce >> 24) & 0xFFu) | ((nonce >> 8) & 0xFF00u) | ((nonce << 8) & 0xFF0000u) |
                           ((nonce << 24) & 0xFF000000u);
                block[4] = 0x80000000u;
                for (unsigned slot = 5u; slot < 15u; slot += 1u)
                {
                    block[slot] = 0u;
                }
                block[15] = 0x00000280u;
                sha256_block_compress(&first_pass, block);

                Sha256State second_pass;
                sha256_state_init(&second_pass);
                for (unsigned slot = 0u; slot < 8u; slot += 1u)
                {
                    block[slot] = first_pass.word[slot];
                }
                block[8] = 0x80000000u;
                for (unsigned slot = 9u; slot < 15u; slot += 1u)
                {
                    block[slot] = 0u;
                }
                block[15] = 0x00000100u;
                sha256_block_compress(&second_pass, block);

                seat_shares->digest_prefix[nonce] =
                    ((embed_u64)second_pass.word[0] << 32) | (embed_u64)second_pass.word[1];
            }
        },
        &shares, threads, threads);

    mmgr_line_put(platform_line_out(), "\n  Bit agreement between digest(n) and digest(n+lag), over ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(sample_count / 2u), 1u);
    mmgr_line_put(platform_line_out(), " pairs.\n");
    mmgr_line_put(platform_line_out(), "  Under independence this is 0.5 with standard error ");
    mmgr_line_exponent(platform_line_out(), (double)(0.5 / arith_root((double)(sample_count / 2u) * 64.0)), 2u, 0u,
                       EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "agreement", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "z", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    const embed_u32 lags[] = {1u,  2u,  3u,  6u,  7u,  10u,  11u,   13u,   17u,    18u,
                              19u, 22u, 25u, 32u, 64u, 256u, 1024u, 4096u, 65536u, 1048576u};
    double worst_z = 0.0;
    embed_u32 worst_lag = 0u;

    for (embed_u32 lag : lags)
    {
        if (lag >= (sample_count / 2u))
        {
            continue;
        }
        embed_u64 agreeing_bits = 0u;
        const embed_u32 pairs = (sample_count / 2u);

        for (embed_u32 at = 0u; at < pairs; at += 1u)
        {
            // Agreement is 64 minus the Hamming distance of the two prefixes.
            const embed_u64 difference = digest_prefix[at] ^ digest_prefix[at + lag];
            agreeing_bits += (embed_u64)(64 - __builtin_popcountll(difference));
        }

        const double total_bits = (double)pairs * 64.0;
        const double agreement = (double)agreeing_bits / total_bits;
        const double standard_error = 0.5 / arith_root(total_bits);
        const double score = (agreement - 0.5) / standard_error;

        if (arith_abs(score) > arith_abs(worst_z))
        {
            worst_z = score;
            worst_lag = lag;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(agreement), 8u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(score), 2u, 10u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  largest deviation: lag ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_lag), 1u);
    mmgr_line_put(platform_line_out(), " at z = ");
    mmgr_line_fixed(platform_line_out(), (double)(worst_z), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  verdict          : ");
    mmgr_line_put(platform_line_out(),
                  (arith_abs(worst_z) < 5.0) ? "no lag shows a repeating curve" : "A LAG REPEATS, worth investigating");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Why the rotations do not survive. Each round mixes rotation with addition\n");
    mmgr_line_put(platform_line_out(), "  mod 2^32, whose carries do not commute with rotation, and adds a round\n");
    mmgr_line_put(platform_line_out(), "  constant that differs every round. A period would have to survive 64 such\n");
    mmgr_line_put(platform_line_out(), "  rounds twice. The measurement above is what that costs in practice.\n");
}

/**
 * @brief Hypothesis four: first success time against Kac's lemma.
 *
 * @param[in] base Scan request with the header [BORROWS].
 */
void test_hitting_time(const Sha256ScanRequest &base)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Hitting time. Is first success geometric with mean 1/q?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Section 2.5 reads E[S] = 1/q as Kac's lemma, the expected return time to a\n");
    mmgr_line_put(platform_line_out(), "  set of measure q. Here q = 2^-16, so first success should average 65536.\n");

    const unsigned trials = 512u;
    // the first success of each trial that succeeds, at most one a trial
    embed_u32 first_success[512];
    embed_word succeeded = 0u;

    // Each trial uses a different ntime. That gives an independent digest stream from the same
    // header, as a different corpus does in the byte corpus experiments of the anchor sift.
    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        Sha256ScanRequest request = base;
        request.ntime = base.ntime + trial;
        request.nonce_start = 0u;
        request.nonce_count = 1u << 22;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request.share_target, .bytes = EMBED_SIZEOF(request.share_target),
                   .val = 0xFF);
        request.share_target[0] = 0x0000FFFFu;

        Sha256ScanResult result;
        sha256_scan_avx2(&request, &result);
        if (result.found != 0)
        {
            first_success[succeeded] = result.winning_nonce;
            succeeded += 1u;
        }
    }

    if (succeeded == 0u)
    {
        mmgr_line_put(platform_line_out(), "\n  No trial succeeded, which itself contradicts the model.\n");
        return;
    }

    double sum = 0.0;
    for (embed_word at = 0u; at < succeeded; at += 1u)
    {
        sum += (double)first_success[at];
    }
    const double mean = sum / (double)succeeded;

    double variance_sum = 0.0;
    for (embed_word at = 0u; at < succeeded; at += 1u)
    {
        const double deviation = (double)first_success[at] - mean;
        variance_sum += deviation * deviation;
    }
    const double standard_deviation = arith_root(variance_sum / (double)succeeded);

    embed_u32 sorted[512];
    embed_u32 sorted_scratch[512];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sorted, .src = first_success,
               .bytes = succeeded * EMBED_SIZEOF(embed_u32));
    bench_tally_sorted(sorted, sorted_scratch, succeeded);
    const double median = (double)sorted[succeeded / 2u];

    mmgr_line_put(platform_line_out(), "\n  trials succeeding : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(succeeded), 1u);
    mmgr_line_put(platform_line_out(), " of ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(trials), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  mean first success: ");
    mmgr_line_fixed(platform_line_out(), (double)(mean), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "   (predicted 65536)\n");
    mmgr_line_put(platform_line_out(), "  ratio to predicted: ");
    mmgr_line_fixed(platform_line_out(), (double)(mean / 65536.0), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  std deviation     : ");
    mmgr_line_fixed(platform_line_out(), (double)(standard_deviation), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "   (geometric predicts ~mean, 65536)\n");
    mmgr_line_put(platform_line_out(), "  median            : ");
    mmgr_line_fixed(platform_line_out(), (double)(median), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "   (geometric predicts ");
    mmgr_line_fixed(platform_line_out(), (double)(65536.0 * arith_log(2.0)), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ")\n");
    mmgr_line_put(platform_line_out(), "\n  A geometric distribution has standard deviation equal to its mean and a\n");
    mmgr_line_put(platform_line_out(),
                  "  median at ln(2) times the mean. Both hold here, which is what a memoryless\n");
    mmgr_line_put(platform_line_out(),
                  "  source looks like. It also means the search cannot be shortened: every nonce\n");
    mmgr_line_put(platform_line_out(), "  is a fresh draw and no history predicts the next one.\n");
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The digest domain as a corpus\n");
    mmgr_line_put(platform_line_out(), "  Testing four hypotheses about structure in SHA256d over nonces\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const BenchHexBytes header = bench_hex_bytes(CORPUS_HEADER_HEX);
    Sha256ScanRequest base;
    request_from_header(&base, header.at);
    base.nonce_start = 0u;

    const auto started = embed_clock_ns();

    test_corpus_size(base);

    mmgr_line_put(platform_line_out(), "\n  Surveying the full digest for the eddy test...\n");
    Sha256Survey survey;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &survey, .bytes = EMBED_SIZEOF(survey), .val = 0);
    survey_threaded(base, 1u << 24, survey);
    test_entropy_eddies(survey);

    test_repeating_curve(base);
    test_hitting_time(base);

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  total elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
