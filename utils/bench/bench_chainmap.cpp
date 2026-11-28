// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_chainmap.cpp
 * @brief The chain as an iterated map. Long-range structure across blocks, and not inside one header.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A measurement inside the nonce space of a single header misses the chain. The chain is a
 *       different object. The hash of block N is literally a field of the header of block N+1. Thus
 *       the sequence of block hashes is an iterated map h(n+1) = F(h(n), rest(n)). Iterated maps
 *       have orbits, recurrences and periods. This bench looks for them.
 * @note One structural fact is certain before any measurement. State it first, because it changes
 *       what "uniform" means. A block hash is not a uniform 256-bit value. The target conditions it.
 *       Thus roughly the top 76 bits are zero by force, and only the rest is free. A test that
 *       ignores that will find structure across most of the digest width, all of it from the
 *       condition.
 * @note Thus the tests below run on the free bits only: the part that could carry something.
 *       Four questions. First, do consecutive block hashes correlate? Second, is the excess beyond
 *       the target geometric, as an unstructured source requires?
 * @note Third, do the nonces that solved consecutive blocks correlate? Fourth, does the sequence
 *       carry any period? That is the claim of longer patterns that repeat, stated so that it can
 *       fail.
 */

#include "bench_bound.h"
#include "bench_chain_records.h"
#include "sha256_core.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/**
 * @brief Records one check and prints it.
 *
 * @param[in] name   The name of the check.
 * @param[in] passed Whether the check passed.
 * @param[in] detail The observed result, printed on failure.
 */
void check(const char *name, bool passed, const char *detail = "")
{
    g_checks_run += 1;
    if (passed)
    {
        printf("  [PASS] %s\n", name);
    }
    else
    {
        g_checks_failed += 1;
        printf("  [FAIL] %s\n", name);
        if (detail[0] != '\0')
        {
            printf("         %s\n", detail);
        }
    }
}

/** @brief One block as the corpus records it, oldest first after sorting. */
struct ChainBlock
{
    uint32_t height;
    uint64_t free_bits; /**< The low 64 bits of the hash, which the target does not constrain. */
    unsigned leading;   /**< Leading zero bits of the hash. */
    uint32_t nonce;
    uint32_t timestamp;
    uint32_t version;
    uint32_t nbits;
};

/** @brief The blocks of the chain, oldest first, and their count. */
ChainBlock g_chain[BENCH_CHAIN_BLOCKS_MAX];
size_t g_chain_count = 0u;

/**
 * @brief Returns the order of two blocks by height, lowest first, for memor.sort.
 *
 * @param[in] left  One block [BORROWS].
 * @param[in] right The other block [BORROWS].
 * @return          -1, 0 or 1 as the first height is below, equal to or above the second.
 */
int height_order(const void *left, const void *right)
{
    const uint32_t one = ((const ChainBlock *)left)->height;
    const uint32_t other = ((const ChainBlock *)right)->height;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

/**
 * @brief Reads the corpus and extracts the parts a chain test needs, oldest first.
 *
 * @param[in] path Where the corpus is [BORROWS].
 * @return         True where the file holds at least one block.
 */
bool load_chain(const char *path)
{
    static BenchChainBlock records[BENCH_CHAIN_BLOCKS_MAX];
    static ChainBlock room[BENCH_CHAIN_BLOCKS_MAX];
    const size_t count = bench_chain_read(path, records);
    for (size_t at = 0u; at < count; at += 1u)
    {
        const BenchChainBlock &record = records[at];
        ChainBlock &block = g_chain[at];
        block.height = record.height;
        block.nonce = bench_chain_word(record.header, 76u);
        block.timestamp = bench_chain_word(record.header, 68u);
        block.version = bench_chain_word(record.header, 0u);
        block.nbits = bench_chain_word(record.header, 72u);

        // The explorer prints the hash most significant first, the record's last byte first. Thus the leading zeros
        // count from byte 31 down, a nibble at a time, and the free bits are bytes 7 down to 0.
        unsigned zeros = 0u;
        for (unsigned nibble = 0u; nibble < 64u; nibble += 1u)
        {
            const uint8_t byte = record.id[31u - (nibble / 2u)];
            const unsigned value = ((nibble % 2u) == 0u) ? (unsigned)(byte >> 4u) : (unsigned)(byte & 0x0Fu);
            if (value != 0u)
            {
                break;
            }
            zeros += 1u;
        }
        block.leading = zeros * 4u;
        block.free_bits = 0u;
        for (unsigned byte = 8u; byte > 0u; byte -= 1u)
        {
            block.free_bits = (block.free_bits << 8u) | record.id[byte - 1u];
        }
    }
    g_chain_count = count;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = g_chain, .bytes = sizeof(ChainBlock), .scratch = room,
                     .count = count, .order = height_order);
    return count != 0u;
}

/**
 * @brief Correlation of the free bits between blocks separated by a lag.
 *
 * @param[in] blocks The chain, oldest first [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_chain_autocorrelation(const ChainBlock *blocks, size_t count)
{
    printf("\n================================================================\n");
    printf("  1. Do consecutive block hashes agree beyond chance?\n");
    printf("================================================================\n");
    printf("\n  Bit agreement between the free 64 bits of block n and block n+lag. Under an\n");
    printf("  unstructured chain this is 0.5. Block n's hash is an input field of block n+1,\n");
    printf("  so if that dependence leaves any trace it should show at lag 1 first.\n");

    printf("\n  %8s %16s %12s\n", "lag", "bit agreement", "z");
    printf("  %8s %16s %12s\n", "--------", "----------------", "------------");

    double worst = 0.0;
    unsigned worst_lag = 0u;

    const unsigned listed_lag[] = {1u, 2u, 3u, 5u, 8u, 13u, 21u, 34u, 55u, 89u, 144u, 233u};
    for (unsigned lag : listed_lag)
    {
        if (lag >= count)
        {
            continue;
        }
        uint64_t agreeing = 0u;
        const size_t pairs = count - lag;

        for (size_t at = 0u; at < pairs; at += 1u)
        {
            const uint64_t difference = blocks[at].free_bits ^ blocks[at + lag].free_bits;
            agreeing += (uint64_t)(64 - __builtin_popcountll(difference));
        }

        const double total_bits = (double)pairs * 64.0;
        const double agreement = (double)agreeing / total_bits;
        const double score = (agreement - 0.5) / (0.5 / sqrt(total_bits));

        if (fabs(score) > fabs(worst))
        {
            worst = score;
            worst_lag = lag;
        }
        printf("  %8u %16.8f %+12.2f\n", lag, agreement, score);
    }

    printf("\n  largest departure: lag %u at %+.2f sigma over %u lags tested\n", worst_lag, worst, 12u);
    check("no lag shows agreement beyond chance", fabs(worst) < 4.0);
}

/**
 * @brief The excess beyond the target, which an unstructured source makes geometric.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_excess_zeros(const ChainBlock *blocks, size_t count)
{
    printf("\n================================================================\n");
    printf("  2. Is the excess beyond the target geometric?\n");
    printf("================================================================\n");
    printf("\n  A block only needs to clear the target. How far it overshoots is free, and an\n");
    printf("  unstructured source overshoots geometrically: half the blocks by 0 extra bits,\n");
    printf("  a quarter by 1, an eighth by 2. Any other shape would be a finding.\n");

    // The target is not at a nibble boundary. A nibble model of it produces a spectacular fake
    // finding. nbits 0x1702355e gives a target near 2^177.14. Thus the probability to clear 80
    // leading zero bits is 2^176 / 2^177.14 = 0.454, and not one in sixteen. The nibble model
    // predicts 58.6 blocks where 426 appear: a 7.27x excess that comes entirely from the boundary.
    printf("\n  The target is not at a nibble boundary, so the overshoot is not geometric in\n");
    printf("  nibbles. Each block's own nbits gives its own target, and the probability of\n");
    printf("  clearing k leading zero bits is 2^(256-k) over that target, capped at one.\n");

    unsigned lowest = 256u;
    for (size_t place = 0u; place < count; place += 1u)
    {
        const ChainBlock &block = blocks[place];
        lowest = bench_min(lowest, block.leading);
    }

    printf("\n  %10s %12s %14s %10s\n", "zero bits", "blocks", "predicted", "ratio");
    printf("  %10s %12s %14s %10s\n", "----------", "------------", "--------------", "----------");

    double chi_square = 0.0;
    unsigned cells = 0u;

    for (unsigned bits = lowest; bits <= (lowest + 8u); bits += 4u)
    {
        unsigned measured = 0u;
        double predicted = 0.0;

        for (size_t place = 0u; place < count; place += 1u)
        {
            const ChainBlock &block = blocks[place];
            if (block.leading >= bits)
            {
                measured += 1u;
            }

            // Expand the own target of the block, and read its position as a power of two. Thus the
            // probability accounts for where the threshold actually sits.
            uint32_t target[SHA256_STATE_WORDS];
            sha256_target_from_nbits(target, block.nbits);

            double target_log2 = 0.0;
            for (unsigned rank = 0u; rank < SHA256_STATE_WORDS; rank += 1u)
            {
                if (target[rank] != 0u)
                {
                    const unsigned high = 31u - (unsigned)__builtin_clz(target[rank]);
                    target_log2 = (double)((7u - rank) * 32u + high) +
                                  log2(1.0 + ((double)(target[rank] & ((1u << high) - 1u)) / (double)(1u << high)));
                    break;
                }
            }

            const double clears = pow(2.0, (double)(256u - bits) - target_log2);
            predicted += (clears > 1.0) ? 1.0 : clears;
        }

        if (predicted >= 5.0)
        {
            chi_square += (((double)measured - predicted) * ((double)measured - predicted)) / predicted;
            cells += 1u;
        }
        printf("  %10u %12u %14.1f %10.4f\n", bits, measured, predicted,
               (predicted > 0.0) ? ((double)measured / predicted) : 0.0);
    }

    char detail[96];
    snprintf(detail, sizeof(detail), "chi-square %f on %u cells", chi_square, cells);
    check("the overshoot matches uniform-below-target", (cells == 0u) || (chi_square < (double)cells * 8.0), detail);
}

/**
 * @brief Whether the nonces that solved consecutive blocks carry any relation.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_nonce_sequence(const ChainBlock *blocks, size_t count)
{
    printf("\n================================================================\n");
    printf("  3. Do the nonces that solved consecutive blocks relate?\n");
    printf("================================================================\n");
    printf("\n  These are the answers other people's hardware found, in chain order. If the\n");
    printf("  search space carried a preferred direction, consecutive answers would drift\n");
    printf("  instead of scatter.\n");

    double sum_left = 0.0;
    double sum_right = 0.0;
    double sum_left_squared = 0.0;
    double sum_right_squared = 0.0;
    double sum_product = 0.0;
    const size_t pairs = count - 1u;

    for (size_t at = 0u; at < pairs; at += 1u)
    {
        const double left = (double)blocks[at].nonce / 4294967296.0;
        const double right = (double)blocks[at + 1u].nonce / 4294967296.0;

        sum_left += left;
        sum_right += right;
        sum_left_squared += left * left;
        sum_right_squared += right * right;
        sum_product += left * right;
    }

    const double paired = (double)pairs;
    const double covariance = (sum_product / paired) - ((sum_left / paired) * (sum_right / paired));
    const double spread_left = sqrt((sum_left_squared / paired) - ((sum_left / paired) * (sum_left / paired)));
    const double spread_right = sqrt((sum_right_squared / paired) - ((sum_right / paired) * (sum_right / paired)));
    const double correlation = covariance / (spread_left * spread_right);

    printf("\n  consecutive nonce correlation : %+.6f\n", correlation);
    printf("  in standard errors            : %+.2f over %zu pairs\n", correlation * sqrt(paired), pairs);
    check("consecutive winning nonces are uncorrelated", fabs(correlation * sqrt(paired)) < 4.0);
}

/**
 * @brief The period search: longer patterns, even ones that repeat.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 * @note This is the claim, stated so that it can fail. A pattern that repeats, of any length up to
 *       half the corpus, would show as a peak in the power spectrum of the sequence.
 */
void measure_chain_period(const ChainBlock *blocks, size_t count)
{
    printf("\n================================================================\n");
    printf("  4. Longer patterns, even if repeating\n");
    printf("================================================================\n");
    printf("\n  Power spectrum of the free-bit sequence across %zu blocks. A repeat at any\n", count);
    printf("  period would stand up as a peak. Under no structure the spectrum is flat and\n");
    printf("  the largest peak of N/2 bins lands near 2*ln(N/2) times the mean.\n");

    // Map each block to a centred value so the constant bin does not dominate.
    double series[BENCH_CHAIN_BLOCKS_MAX];
    for (size_t at = 0u; at < count; at += 1u)
    {
        series[at] = ((double)(blocks[at].free_bits >> 32) / 4294967296.0) - 0.5;
    }

    const size_t length = count;
    const size_t bins = length / 2u;
    double total_power = 0.0;
    double peak_power = 0.0;
    size_t peak_bin = 0u;

    for (size_t bin = 1u; bin < bins; bin += 1u)
    {
        double sum_real = 0.0;
        double sum_imaginary = 0.0;
        for (size_t at = 0u; at < length; at += 1u)
        {
            const double angle = -2.0 * 3.14159265358979323846 * (double)bin * (double)at / (double)length;
            sum_real += series[at] * cos(angle);
            sum_imaginary += series[at] * sin(angle);
        }
        const double power = (sum_real * sum_real) + (sum_imaginary * sum_imaginary);
        total_power += power;
        if (power > peak_power)
        {
            peak_power = power;
            peak_bin = bin;
        }
    }

    const double mean_power = total_power / (double)(bins - 1u);
    const double ratio = (mean_power > 0.0) ? (peak_power / mean_power) : 0.0;
    const double expected_peak = 2.0 * log((double)bins);

    printf("\n  strongest bin       : %zu, which is a period of %.1f blocks\n", peak_bin,
           (peak_bin > 0u) ? ((double)length / (double)peak_bin) : 0.0);
    printf("  its power over mean : %.3f\n", ratio);
    printf("  expected largest    : %.3f under no structure\n", expected_peak);
    char detail[96];
    snprintf(detail, sizeof(detail), "peak/mean %f against expected %f", ratio, expected_peak);
    check("no period stands above what chance produces over this many bins", ratio < (expected_peak * 1.5), detail);
}

} // namespace

int main(int argument_count, char **arguments)
{
    const char *const path = (argument_count > 1) ? arguments[1] : "utils/maint/chain/blocks.bin";

    printf("================================================================\n");
    printf("  The chain as an iterated map\n");
    printf("================================================================\n");

    if (!load_chain(path))
    {
        printf("\nCould not read %s. Run utils/maint/chain/fetch_blocks.py first.\n", path);
        return 1;
    }
    printf("\n  %zu blocks, heights %u to %u\n", g_chain_count, g_chain[0].height, g_chain[g_chain_count - 1u].height);
    printf("\n  Stated before any measurement: a block hash is not a uniform 256-bit value.\n");
    printf("  It is conditioned on clearing the target, so its top bits are forced to zero\n");
    printf("  and only the remainder is free. Every test below uses the free bits, because a\n");
    printf("  test on the whole hash would find enormous structure that is entirely the\n");
    printf("  conditioning and nothing to do with the chain.\n");

    measure_chain_autocorrelation(g_chain, g_chain_count);
    measure_excess_zeros(g_chain, g_chain_count);
    measure_nonce_sequence(g_chain, g_chain_count);
    measure_chain_period(g_chain, g_chain_count);

    printf("\n================================================================\n");
    printf("  %d checks run, %d failed\n", g_checks_run, g_checks_failed);
    printf("================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
