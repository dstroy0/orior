// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_keyhole.cpp
 * @brief Salt the nonce, and sift the whole digest for keyholes, at a sample size with no floor.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The premise of this file: the digest field carries no background noise, because
 *       H(digest | input) is exactly zero. SHA-256 is deterministic. Thus nothing here is a noisy
 *       measurement of a random process. Every bound below is a sample limit, and no floor sits
 *       beneath it. More samples tighten it without end. For that reason, this runs on the device,
 *       and not the processor.
 * @note A detection floor such as 4.9e-4 is not a property of the domain. It is a property of where
 *       the measurement stops.
 * @note A keyhole is an output bit position whose difference, under a fixed input salt, is not a
 *       fair coin. If the construction gives anything away, it gives it away here.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_hex.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cuda_miner.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/** @brief Block 125552. Thus anyone can reproduce the header under test. */
const char *const HEADER_HEX =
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

/** @brief The worst departure found across a set of counters, in standard errors. */
struct WorstBit
{
    unsigned position;
    double bias;
    double score;
};

/**
 * @brief Finds the counter furthest from half the sample size.
 *
 * @param[in] counts  256 counters [BORROWS].
 * @param[in] samples How many samples each counter saw.
 * @return            Where and how far.
 */
WorstBit worst_departure(const unsigned long long *counts, double samples)
{
    // Under a fair coin the count of ones has standard error sqrt(N)/2.
    const double standard_error = arith_root(samples) / 2.0;
    WorstBit worst = {0u, 0.0, 0.0};

    for (unsigned position = 0u; position < 256u; position += 1u)
    {
        const double deviation = (double)counts[position] - (samples / 2.0);
        const double score = (standard_error > 0.0) ? (deviation / standard_error) : 0.0;

        if (arith_abs(score) > arith_abs(worst.score))
        {
            worst.position = position;
            worst.score = score;
            worst.bias = deviation / samples;
        }
    }
    return worst;
}

} // namespace

int program_main(int argument_count, char **arguments)
{
    // Default to 2^32, the whole nonce space for one header. Override for a quicker pass.
    unsigned long long wanted = 4294967296ULL;
    if (argument_count > 1)
    {
        wanted = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[1], .base = 10u);
    }

    char device_text[256];
    const int multiprocessors = cuda_miner_device_report(device_text, EMBED_SIZEOF(device_text));

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Keyhole scan\n");
    mmgr_line_put(platform_line_out(), "  device: ");
    mmgr_line_put(platform_line_out(), device_text);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    if (multiprocessors == 0)
    {
        mmgr_line_put(platform_line_out(), "\nNo CUDA device.\n");
        return 1;
    }

    const BenchHexBytes header = bench_hex_bytes(HEADER_HEX);
    CudaScanParameters parameters;
    Sha256State midstate;

    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parameters, .bytes = EMBED_SIZEOF(parameters), .val = 0);
    sha256_header_midstate(&midstate, header.at);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parameters.midstate, .src = midstate.word,
               .bytes = EMBED_SIZEOF(parameters.midstate));
    parameters.merkle_root_tail = schedule_word_from_header(header.at + 64u);
    parameters.ntime = schedule_word_from_header(header.at + 68u);
    parameters.nbits = schedule_word_from_header(header.at + 72u);
    parameters.anchor_is_sound = 0u;

    CudaMinerContext *const context = cuda_miner_create(16u);
    if (context == nullptr)
    {
        mmgr_line_put(platform_line_out(), "\nCould not allocate device buffers.\n");
        return 1;
    }

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Deep survey. Is any digest bit not a fair coin?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  target sample: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(wanted), 1u);
    mmgr_line_put(platform_line_out(), " digests\n");

    CudaSurvey survey;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &survey, .bytes = EMBED_SIZEOF(survey), .val = 0);

    const embed_u32 chunk = 1u << 28;
    auto started = embed_clock_ns();
    unsigned long long done = 0u;

    while (done < wanted)
    {
        const unsigned long long remaining = wanted - done;
        const embed_u32 take = (remaining < (unsigned long long)chunk) ? (embed_u32)remaining : chunk;

        if (cuda_miner_survey(context, &parameters, (embed_u32)done, take, &survey) == 0)
        {
            mmgr_line_put(platform_line_out(), "  survey launch failed\n");
            cuda_miner_destroy(context);
            return 1;
        }
        done += take;
        mmgr_line_put(platform_line_out(), "\r  ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(done), 1u);
        mmgr_line_put(platform_line_out(), " of ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(wanted), 1u);
        mmgr_line_put(platform_line_out(), " ...");
        platform_line_flushed();
    }
    auto finished = embed_clock_ns();
    const double survey_seconds = ((double)(finished - started) / 1.0e9);

    const double samples = (double)survey.nonces_evaluated;
    const WorstBit worst = worst_departure(survey.bit_one_count, samples);

    mmgr_line_put(platform_line_out(), "\r  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)survey.nonces_evaluated), 1u);
    mmgr_line_put(platform_line_out(), " digests in ");
    mmgr_line_fixed(platform_line_out(), (double)(survey_seconds), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s (");
    mmgr_line_fixed(platform_line_out(), (double)((survey_seconds > 0.0) ? (samples / survey_seconds / 1.0e9) : 0.0),
                    2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " GH/s)          \n");
    mmgr_line_put(platform_line_out(), "\n  worst bit position   : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst.position), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  its bias             : ");
    mmgr_line_exponent(platform_line_out(), (double)(worst.bias), 3u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  in standard errors   : ");
    mmgr_line_fixed(platform_line_out(), (double)(worst.score), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  expected worst of 256: about 3.0\n");
    mmgr_line_put(platform_line_out(), "  detection floor now  : ");
    mmgr_line_exponent(platform_line_out(), (double)(4.0 / (2.0 * arith_root(samples))), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " at four sigma\n");
    mmgr_line_put(platform_line_out(), "\n  verdict: ");
    mmgr_line_put(platform_line_out(), (arith_abs(worst.score) < 5.0) ? "no digest bit departs from a fair coin"
                                                                      : "A BIT DEPARTS. Investigate this position.");
    mmgr_line_put(platform_line_out(), "\n");

    // The leading-zero counts are the anchor rate, and they price the filter directly.
    mmgr_line_put(platform_line_out(), "\n  Anchor survivors against the section 2.5 prediction:\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "k bits", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "measured", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    const unsigned listed_width[] = {8u, 16u, 24u, 32u};
    for (unsigned width : listed_width)
    {
        const double predicted = samples / arith_pow(2.0, (double)width);
        const double measured = (double)survey.leading_zero_count[width];
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted), 1u, 18u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(measured), 0u, 18u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((predicted > 0.0) ? (measured / predicted) : 0.0), 5u, 10u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Keyhole scan. Salt the nonce, watch every output bit.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  For each salt, the difference at each of 256 output bits should be a fair\n");
    mmgr_line_put(platform_line_out(), "  coin. A keyhole is a position where it is not.\n");

    // A flagged row gets a new test here, and not a report. Pass a salt and a sample size to run
    // that one salt deep. A real bias grows as the square root of the sample, and an artifact of
    // multiple comparisons regresses. No noise floor stops this convergence.
    if (argument_count > 3)
    {
        const embed_u32 confirm_salt =
            (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[2], .base = 16u);
        const unsigned long long confirm_total =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[3], .base = 10u);

        mmgr_line_put(platform_line_out(), "\n================================================================\n");
        mmgr_line_put(platform_line_out(), "  Confirmation run: salt 0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(confirm_salt), 8u);
        mmgr_line_put(platform_line_out(), " over ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(confirm_total), 1u);
        mmgr_line_put(platform_line_out(), " pairs\n");
        mmgr_line_put(platform_line_out(), "================================================================\n");

        unsigned long long counts[256] = {0u};
        unsigned long long seen = 0u;

        while (seen < confirm_total)
        {
            const unsigned long long remaining = confirm_total - seen;
            const embed_u32 take = (remaining < (unsigned long long)chunk) ? (embed_u32)remaining : chunk;

            if (cuda_miner_keyhole(context, &parameters, (embed_u32)seen, take, confirm_salt, counts) == 0)
            {
                mmgr_line_put(platform_line_out(), "  launch failed\n");
                cuda_miner_destroy(context);
                return 1;
            }
            seen += take;
            mmgr_line_put(platform_line_out(), "\r  ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(seen), 1u);
            mmgr_line_put(platform_line_out(), " of ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(confirm_total), 1u);
            mmgr_line_put(platform_line_out(), " ...");
            platform_line_flushed();
        }

        const WorstBit confirmed = worst_departure(counts, (double)seen);
        mmgr_line_put(platform_line_out(), "\r  ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(seen), 1u);
        mmgr_line_put(platform_line_out(), " pairs                              \n");
        mmgr_line_put(platform_line_out(), "\n  worst bit position : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(confirmed.position), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  its bias           : ");
        mmgr_line_exponent(platform_line_out(), (double)(confirmed.bias), 4u, 0u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  in standard errors : ");
        mmgr_line_fixed(platform_line_out(), (double)(confirmed.score), 2u, 0u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  four sigma here is : ");
        mmgr_line_exponent(platform_line_out(), (double)(4.0 / (2.0 * arith_root((double)seen))), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");

        mmgr_line_put(platform_line_out(),
                      "\n  A bias that was real at the smaller sample grows as sqrt(N): the sigma\n");
        mmgr_line_put(platform_line_out(), "  should rise by the square root of the sample ratio. One that was an\n");
        mmgr_line_put(platform_line_out(), "  artifact of testing 3840 positions at once falls back toward zero.\n");

        cuda_miner_destroy(context);
        return 0;
    }

    const embed_u32 keyhole_sample = 1u << 26;

    /** @brief A salt to try, and why it is worth a try. */
    struct Salt
    {
        embed_u32 value;
        const char *reason;
    };

    // The salts are not arbitrary. Most come from the structure of the algorithm itself. A topology
    // hole, if one exists, should sit where the construction repeats itself. The single-bit and
    // random salts are the controls for the structured ones.
    const Salt salts[] = {
        {0x00000001u, "single bit, lowest"},
        {0x80000000u, "single bit, highest"},
        {0xA5A5A5A5u, "alternating, no relation to the algorithm"},
        {(1u << 2) | (1u << 13) | (1u << 22), "Sigma0 rotation set 2,13,22"},
        {(1u << 6) | (1u << 11) | (1u << 25), "Sigma1 rotation set 6,11,25"},
        {(1u << 7) | (1u << 18) | (1u << 3), "sigma0 set 7,18 and shift 3"},
        {(1u << 17) | (1u << 19) | (1u << 10), "sigma1 set 17,19 and shift 10"},
        {(1u << 2) ^ (1u << 13), "difference of two Sigma0 rotations"},
        {(1u << 6) ^ (1u << 25), "difference of two Sigma1 rotations"},
        {0x428a2f98u, "round constant K[0]"},
        {0x6a09e667u, "initial value word 0"},
        {0x9e3779b9u, "golden ratio, a constant the algorithm never uses"},
        {0x11111111u, "period 4 across the word"},
        {0x0000FFFFu, "half the word"},
        {0xFFFFFFFFu, "every bit"},
    };

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "salt", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "worst bit", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bias", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sigma", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "verdict", 9u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "why this salt");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_columns(platform_line_out(), "---------", 9u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "-------------");
    mmgr_line_put(platform_line_out(), "\n");

    double overall_worst = 0.0;
    embed_u32 overall_salt = 0u;

    for (const Salt &entry : salts)
    {
        const embed_u32 salt = entry.value;
        unsigned long long difference_counts[256] = {0u};

        if (cuda_miner_keyhole(context, &parameters, 0u, keyhole_sample, salt, difference_counts) == 0)
        {
            mmgr_line_put(platform_line_out(), "  keyhole launch failed for salt ");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(salt), 8u);
            mmgr_line_put(platform_line_out(), "\n");
            continue;
        }

        const WorstBit found = worst_departure(difference_counts, (double)keyhole_sample);
        if (arith_abs(found.score) > arith_abs(overall_worst))
        {
            overall_worst = found.score;
            overall_salt = salt;
        }
        mmgr_line_put(platform_line_out(), "    0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(salt), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.position), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_exponent(platform_line_out(), (double)(found.bias), 3u, 14u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.score), 2u, 10u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_columns(platform_line_out(), (arith_abs(found.score) < 5.0) ? "closed" : "KEYHOLE", 9u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put(platform_line_out(), entry.reason);
        mmgr_line_put(platform_line_out(), "\n");
    }

    const unsigned salt_count = (unsigned)(EMBED_SIZEOF(salts) / EMBED_SIZEOF(salts[0]));
    const unsigned tests = salt_count * 256u;
    mmgr_line_put(platform_line_out(), "\n  Each row is ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(keyhole_sample), 1u);
    mmgr_line_put(platform_line_out(), " pairs, a four sigma bias is ");
    mmgr_line_exponent(platform_line_out(), (double)(4.0 / (2.0 * arith_root((double)keyhole_sample))), 3u, 0u,
                       EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");
    mmgr_line_put(platform_line_out(), "  Largest departure anywhere: salt 0x");
    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(overall_salt), 8u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(overall_worst), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), " sigma.\n");
    mmgr_line_put(platform_line_out(), "\n  That is ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(salt_count), 1u);
    mmgr_line_put(platform_line_out(), " salts times 256 positions, ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(tests), 1u);
    mmgr_line_put(platform_line_out(), " tests. The expected worst by chance\n");
    mmgr_line_put(platform_line_out(), "  alone over that many is near ");
    mmgr_line_fixed(platform_line_out(), (double)(arith_root(2.0 * arith_log((double)tests))), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " sigma, so the table is read against that\n");
    mmgr_line_put(platform_line_out(), "  and not against zero. Calling a 3 sigma result a keyhole here would be\n");
    mmgr_line_put(platform_line_out(), "  finding structure in the multiple comparisons instead of in the function.\n");

    cuda_miner_destroy(context);

    finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  There is no noise floor under any of these numbers. They are\n");
    mmgr_line_put(platform_line_out(), "  sampling limits, and they move with more samples.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
