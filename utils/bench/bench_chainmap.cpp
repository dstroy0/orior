// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_bound.h"
#include "bench_chain_records.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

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
        mmgr_line_put(platform_line_out(), "  [PASS] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
    }
    else
    {
        g_checks_failed += 1;
        mmgr_line_put(platform_line_out(), "  [FAIL] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
        if (detail[0] != '\0')
        {
            mmgr_line_put(platform_line_out(), "         ");
            mmgr_line_put(platform_line_out(), detail);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }
}

/** @brief One block as the corpus records it, oldest first after sorting. */
struct ChainBlock
{
    embed_u32 height;
    embed_u64 free_bits; /**< The low 64 bits of the hash, which the target does not constrain. */
    unsigned leading;    /**< Leading zero bits of the hash. */
    embed_u32 nonce;
    embed_u32 timestamp;
    embed_u32 version;
    embed_u32 nbits;
};

/** @brief The blocks of the chain, oldest first, and their count. */
ChainBlock g_chain[BENCH_CHAIN_BLOCKS_MAX];
embed_word g_chain_count = 0u;

/**
 * @brief Returns the order of two blocks by height, lowest first, for memor.sort.
 *
 * @param[in] left  One block [BORROWS].
 * @param[in] right The other block [BORROWS].
 * @return          -1, 0 or 1 as the first height is below, equal to or above the second.
 */
int height_order(const void *left, const void *right)
{
    const embed_u32 one = ((const ChainBlock *)left)->height;
    const embed_u32 other = ((const ChainBlock *)right)->height;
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
    const embed_word count = bench_chain_read(path, records);
    for (embed_word at = 0u; at < count; at += 1u)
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
            const embed_u8 byte = record.id[31u - (nibble / 2u)];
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
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = g_chain, .bytes = EMBED_SIZEOF(ChainBlock), .scratch = room,
                     .count = count, .order = height_order);
    return count != 0u;
}

/**
 * @brief Correlation of the free bits between blocks separated by a lag.
 *
 * @param[in] blocks The chain, oldest first [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_chain_autocorrelation(const ChainBlock *blocks, embed_word count)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Do consecutive block hashes agree beyond chance?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Bit agreement between the free 64 bits of block n and block n+lag. Under an\n");
    mmgr_line_put(platform_line_out(),
                  "  unstructured chain this is 0.5. Block n's hash is an input field of block n+1,\n");
    mmgr_line_put(platform_line_out(), "  so if that dependence leaves any trace it should show at lag 1 first.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bit agreement", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "z", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    double worst = 0.0;
    unsigned worst_lag = 0u;

    const unsigned listed_lag[] = {1u, 2u, 3u, 5u, 8u, 13u, 21u, 34u, 55u, 89u, 144u, 233u};
    for (unsigned lag : listed_lag)
    {
        if (lag >= count)
        {
            continue;
        }
        embed_u64 agreeing = 0u;
        const embed_word pairs = count - lag;

        for (embed_word at = 0u; at < pairs; at += 1u)
        {
            const embed_u64 difference = blocks[at].free_bits ^ blocks[at + lag].free_bits;
            agreeing += (embed_u64)(64 - __builtin_popcountll(difference));
        }

        const double total_bits = (double)pairs * 64.0;
        const double agreement = (double)agreeing / total_bits;
        const double score = (agreement - 0.5) / (0.5 / arith_root(total_bits));

        if (arith_abs(score) > arith_abs(worst))
        {
            worst = score;
            worst_lag = lag;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(agreement), 8u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(score), 2u, 12u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  largest departure: lag ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_lag), 1u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(worst), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), " sigma over ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(12u), 1u);
    mmgr_line_put(platform_line_out(), " lags tested\n");
    check("no lag shows agreement beyond chance", arith_abs(worst) < 4.0);
}

/**
 * @brief The excess beyond the target, which an unstructured source makes geometric.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_excess_zeros(const ChainBlock *blocks, embed_word count)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Is the excess beyond the target geometric?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A block only needs to clear the target. How far it overshoots is free, and an\n");
    mmgr_line_put(platform_line_out(),
                  "  unstructured source overshoots geometrically: half the blocks by 0 extra bits,\n");
    mmgr_line_put(platform_line_out(), "  a quarter by 1, an eighth by 2. Any other shape would be a finding.\n");

    // The target is not at a nibble boundary. A nibble model of it produces a spectacular fake
    // finding. nbits 0x1702355e gives a target near 2^177.14. Thus the probability to clear 80
    // leading zero bits is 2^176 / 2^177.14 = 0.454, and not one in sixteen. The nibble model
    // predicts 58.6 blocks where 426 appear: a 7.27x excess that comes entirely from the boundary.
    mmgr_line_put(platform_line_out(),
                  "\n  The target is not at a nibble boundary, so the overshoot is not geometric in\n");
    mmgr_line_put(platform_line_out(),
                  "  nibbles. Each block's own nbits gives its own target, and the probability of\n");
    mmgr_line_put(platform_line_out(),
                  "  clearing k leading zero bits is 2^(256-k) over that target, capped at one.\n");

    unsigned lowest = 256u;
    for (embed_word place = 0u; place < count; place += 1u)
    {
        const ChainBlock &block = blocks[place];
        lowest = bench_min(lowest, block.leading);
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "zero bits", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "blocks", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    double chi_square = 0.0;
    unsigned cells = 0u;

    for (unsigned bits = lowest; bits <= (lowest + 8u); bits += 4u)
    {
        unsigned measured = 0u;
        double predicted = 0.0;

        for (embed_word place = 0u; place < count; place += 1u)
        {
            const ChainBlock &block = blocks[place];
            if (block.leading >= bits)
            {
                measured += 1u;
            }

            // Expand the own target of the block, and read its position as a power of two. Thus the
            // probability accounts for where the threshold actually sits.
            embed_u32 target[SHA256_STATE_WORDS];
            sha256_target_from_nbits(target, block.nbits);

            double target_log2 = 0.0;
            for (unsigned rank = 0u; rank < SHA256_STATE_WORDS; rank += 1u)
            {
                if (target[rank] != 0u)
                {
                    const unsigned high = 31u - (unsigned)__builtin_clz(target[rank]);
                    target_log2 =
                        (double)((7u - rank) * 32u + high) +
                        (arith_log(1.0 + ((double)(target[rank] & ((1u << high) - 1u)) / (double)(1u << high))) /
                         arith_log(2.0));
                    break;
                }
            }

            const double clears = arith_pow(2.0, (double)(256u - bits) - target_log2);
            predicted += (clears > 1.0) ? 1.0 : clears;
        }

        if (predicted >= 5.0)
        {
            chi_square += (((double)measured - predicted) * ((double)measured - predicted)) / predicted;
            cells += 1u;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(bits), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(measured), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted), 1u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((predicted > 0.0) ? ((double)measured / predicted) : 0.0), 4u,
                        10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    char detail[96];
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_put(&text_line, "chi-square ");
        mmgr_line_fixed(&text_line, (double)(chi_square), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(&text_line, " on ");
        mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(cells), 1u);
        mmgr_line_put(&text_line, " cells");
        (void)mmgr_line_finish(&text_line);
    }
    check("the overshoot matches uniform-below-target", (cells == 0u) || (chi_square < (double)cells * 8.0), detail);
}

/**
 * @brief Whether the nonces that solved consecutive blocks carry any relation.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 */
void measure_nonce_sequence(const ChainBlock *blocks, embed_word count)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Do the nonces that solved consecutive blocks relate?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  These are the answers other people's hardware found, in chain order. If the\n");
    mmgr_line_put(platform_line_out(),
                  "  search space carried a preferred direction, consecutive answers would drift\n");
    mmgr_line_put(platform_line_out(), "  instead of scatter.\n");

    double sum_left = 0.0;
    double sum_right = 0.0;
    double sum_left_squared = 0.0;
    double sum_right_squared = 0.0;
    double sum_product = 0.0;
    const embed_word pairs = count - 1u;

    for (embed_word at = 0u; at < pairs; at += 1u)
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
    const double spread_left = arith_root((sum_left_squared / paired) - ((sum_left / paired) * (sum_left / paired)));
    const double spread_right =
        arith_root((sum_right_squared / paired) - ((sum_right / paired) * (sum_right / paired)));
    const double correlation = covariance / (spread_left * spread_right);

    mmgr_line_put(platform_line_out(), "\n  consecutive nonce correlation : ");
    mmgr_line_fixed(platform_line_out(), (double)(correlation), 6u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  in standard errors            : ");
    mmgr_line_fixed(platform_line_out(), (double)(correlation * arith_root(paired)), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), " over ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(pairs), 1u);
    mmgr_line_put(platform_line_out(), " pairs\n");
    check("consecutive winning nonces are uncorrelated", arith_abs(correlation * arith_root(paired)) < 4.0);
}

/**
 * @brief The period search: longer patterns, even ones that repeat.
 *
 * @param[in] blocks The chain [BORROWS].
 * @param[in] count  Its blocks.
 * @note This is the claim, stated so that it can fail. A pattern that repeats, of any length up to
 *       half the corpus, would show as a peak in the power spectrum of the sequence.
 */
void measure_chain_period(const ChainBlock *blocks, embed_word count)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Longer patterns, even if repeating\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Power spectrum of the free-bit sequence across ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(count), 1u);
    mmgr_line_put(platform_line_out(), " blocks. A repeat at any\n");
    mmgr_line_put(platform_line_out(),
                  "  period would stand up as a peak. Under no structure the spectrum is flat and\n");
    mmgr_line_put(platform_line_out(), "  the largest peak of N/2 bins lands near 2*ln(N/2) times the mean.\n");

    // Map each block to a centred value so the constant bin does not dominate.
    double series[BENCH_CHAIN_BLOCKS_MAX];
    for (embed_word at = 0u; at < count; at += 1u)
    {
        series[at] = ((double)(blocks[at].free_bits >> 32) / 4294967296.0) - 0.5;
    }

    const embed_word length = count;
    const embed_word bins = length / 2u;
    double total_power = 0.0;
    double peak_power = 0.0;
    embed_word peak_bin = 0u;

    for (embed_word bin = 1u; bin < bins; bin += 1u)
    {
        double sum_real = 0.0;
        double sum_imaginary = 0.0;
        for (embed_word at = 0u; at < length; at += 1u)
        {
            const double angle = -2.0 * 3.14159265358979323846 * (double)bin * (double)at / (double)length;
            sum_real += series[at] * arith_cos(angle);
            sum_imaginary += series[at] * arith_sin(angle);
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
    const double expected_peak = 2.0 * arith_log((double)bins);

    mmgr_line_put(platform_line_out(), "\n  strongest bin       : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(peak_bin), 1u);
    mmgr_line_put(platform_line_out(), ", which is a period of ");
    mmgr_line_fixed(platform_line_out(), (double)((peak_bin > 0u) ? ((double)length / (double)peak_bin) : 0.0), 1u, 0u,
                    EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " blocks\n");
    mmgr_line_put(platform_line_out(), "  its power over mean : ");
    mmgr_line_fixed(platform_line_out(), (double)(ratio), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  expected largest    : ");
    mmgr_line_fixed(platform_line_out(), (double)(expected_peak), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " under no structure\n");
    char detail[96];
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_put(&text_line, "peak/mean ");
        mmgr_line_fixed(&text_line, (double)(ratio), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(&text_line, " against expected ");
        mmgr_line_fixed(&text_line, (double)(expected_peak), 6u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&text_line);
    }
    check("no period stands above what chance produces over this many bins", ratio < (expected_peak * 1.5), detail);
}

} // namespace

int program_main(int argument_count, char **arguments)
{
    const char *const path = (argument_count > 1) ? arguments[1] : "utils/maint/chain/blocks.bin";

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The chain as an iterated map\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    if (!load_chain(path))
    {
        mmgr_line_put(platform_line_out(), "\nCould not read ");
        mmgr_line_put(platform_line_out(), path);
        mmgr_line_put(platform_line_out(), ". Run utils/maint/chain/fetch_blocks.py first.\n");
        return 1;
    }
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_chain_count), 1u);
    mmgr_line_put(platform_line_out(), " blocks, heights ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(g_chain[0].height), 1u);
    mmgr_line_put(platform_line_out(), " to ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(g_chain[g_chain_count - 1u].height), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Stated before any measurement: a block hash is not a uniform 256-bit value.\n");
    mmgr_line_put(platform_line_out(),
                  "  It is conditioned on clearing the target, so its top bits are forced to zero\n");
    mmgr_line_put(platform_line_out(),
                  "  and only the remainder is free. Every test below uses the free bits, because a\n");
    mmgr_line_put(platform_line_out(), "  test on the whole hash would find enormous structure that is entirely the\n");
    mmgr_line_put(platform_line_out(), "  conditioning and nothing to do with the chain.\n");

    measure_chain_autocorrelation(g_chain, g_chain_count);
    measure_excess_zeros(g_chain, g_chain_count);
    measure_nonce_sequence(g_chain, g_chain_count);
    measure_chain_period(g_chain, g_chain_count);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
