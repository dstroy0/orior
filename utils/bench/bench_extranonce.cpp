// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_extranonce.cpp
 * @brief The extranonce2 dimension, which the workbook lists as a claim without a measurement.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note H13 measures the nonce dimension only. A claim that the extranonce2 dimension "should"
 *       behave the same is not a measurement, as the workbook says. This file measures it.
 * @note The path is longer here, deliberately. The extranonce2 sits inside the coinbase transaction.
 *       A change to it changes the coinbase double hash, then every merkle fold above it, then the
 *       merkle root. The root lands across header bytes 36 to 67, and therefore moves both the
 *       midstate and W[0]. A step in this dimension costs far more than a nonce step, and passes
 *       through strictly more mix.
 * @note The job below is a real mining.notify captured from solo.ckpool.org, kept verbatim. Thus
 *       the coinbase layout and the branch length match what a pool actually sends.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_draw64.h"
#include "bench_hex.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/** @brief A real job captured from solo.ckpool.org, kept exactly as it arrived. */
const char *const JOB_PREVHASH = "93ecd4d9238cf6d3bed217dfbbac02b29d3a25df0001ae4c0000000000000000";
const char *const JOB_COINBASE_HEAD =
    "01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff3703ddbd0e"
    "0004b16da06a04d6b33e010c";
const char *const JOB_COINBASE_TAIL =
    "0a636b706f6f6c1375772f736f6c6f2e636b706f6f6c2e6f72672ffffffffe03b23d751200000000160014311564"
    "348890e005880a9bc834aaa5884f1b5932f96e60000000000016001451ed61d2f6aa260cc72cdf743e4e436a82c0"
    "10270000000000000000266a24aa21a9ede45edd24d65fd099839aa3c5b85f4f918edad43a1d624ab0d63bdcd42b"
    "9b209bdcbd0e00";
const char *const JOB_EXTRANONCE1 = "57fa1271";
const embed_word JOB_EXTRANONCE2_BYTES = 8u;
const char *const JOB_VERSION = "20000000";
const char *const JOB_NBITS = "1702355e";
const char *const JOB_NTIME = "6aa06db1";

/** @brief The twelve merkle branch entries that job carried. */
const char *const JOB_MERKLE_BRANCH[] = {"c65dcc9396aac4afb85768b8664efea0c991eca2f460b23e61957f0529e69380",
                                         "e1eb803a0ae281ae5b99d6e387e360e0988a9e0197fc5fb2831aba85f34ec548",
                                         "4a5ab4fcf2c4ecac0347dc90b3841a56a87b667603d3013934dcec7d46c6fef5",
                                         "f1753595ef4233d4e574b6f9f830632c39b0bdf1c1100055a0c18dabacdf736a",
                                         "7399072c5bb671793fc1486d1821d3bed31cefe788fbc971fa9d050bf7e4dbca",
                                         "9067f4f5f922ffc2c709b9421e6c1a9f7027fad047872e6d371c963697a39680",
                                         "5f0427ca6431e1404daf8cdbb60d73621b3bc02f778e60f7a634cc905513468d",
                                         "91ad93d05608f6a499b89da4cbb49c522871b5abb3b4a54edc8cbb9895230e10",
                                         "ba29b13e83873ca2f401d0734ed47a5cadf069517887150911a80a94f88868c8",
                                         "6f72d0df69848416c0a2b14fd09e478b80559099b756315bcf9ac4df116ca42c",
                                         "1a9d605cf92cca60fedfc342c7548cbd29a36cb831869c5bd7257d3b8d3305f6",
                                         "a989f99005a9d16040d75c1c5faab0c69fd47618f5e7d715213a173b04319a8b"};
const embed_word JOB_BRANCH_COUNT = EMBED_SIZEOF(JOB_MERKLE_BRANCH) / EMBED_SIZEOF(JOB_MERKLE_BRANCH[0]);

embed_u64 g_coinbase_hashes = 0u;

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

BenchHexBytes g_coinbase_head;
BenchHexBytes g_coinbase_tail;
BenchHexBytes g_extranonce1;
BenchHexBytes g_prevhash;
BenchHexBytes g_branch[JOB_BRANCH_COUNT];
embed_u32 g_version = 0u;
embed_u32 g_nbits = 0u;
embed_u32 g_ntime = 0u;

/**
 * @brief Builds the eighty header bytes for one extranonce2 and one nonce.
 *
 * @param[in]  extranonce2 The extranonce2 value, widened to the pool's byte count.
 * @param[in]  nonce       The nonce to place.
 * @param[out] header      Eighty bytes to fill [BORROWS].
 * @note This is the whole path that the workbook lists without a measurement: coinbase, double
 *       hash, twelve merkle folds, then the header. Each call costs 1 + 12 double hashes before any
 *       mining starts. The bench counts them. Thus the cost of a step in this dimension is on the
 *       record.
 */
void build_header(embed_u64 extranonce2, embed_u32 nonce, embed_u8 *header)
{
    // the head, extranonce1, extranonce2 and the tail, one after another
    embed_u8 coinbase[(3u * BENCH_HEX_BYTES_MAX) + JOB_EXTRANONCE2_BYTES];
    embed_word coinbase_bytes = 0u;

    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = coinbase, .src = g_coinbase_head.at, .bytes = g_coinbase_head.count);
    coinbase_bytes += g_coinbase_head.count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = coinbase + coinbase_bytes, .src = g_extranonce1.at,
               .bytes = g_extranonce1.count);
    coinbase_bytes += g_extranonce1.count;
    for (embed_word byte = 0u; byte < JOB_EXTRANONCE2_BYTES; byte += 1u)
    {
        // Big-endian, matching how the client renders its counter into the field.
        const unsigned shift = (unsigned)((JOB_EXTRANONCE2_BYTES - 1u - byte) * 8u);
        coinbase[coinbase_bytes] = (embed_u8)((shift < 64u) ? (extranonce2 >> shift) : 0u);
        coinbase_bytes += 1u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = coinbase + coinbase_bytes, .src = g_coinbase_tail.at,
               .bytes = g_coinbase_tail.count);
    coinbase_bytes += g_coinbase_tail.count;

    embed_u8 merkle_root[32];
    sha256_double_hash(coinbase, coinbase_bytes, merkle_root);
    g_coinbase_hashes += 1u;

    for (embed_word branch = 0u; branch < JOB_BRANCH_COUNT; branch += 1u)
    {
        const BenchHexBytes &entry = g_branch[branch];
        embed_u8 joined[64];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined, .src = merkle_root, .bytes = 32u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + 32u, .src = entry.at, .bytes = 32u);
        sha256_double_hash(joined, EMBED_SIZEOF(joined), merkle_root);
        g_coinbase_hashes += 1u;
    }

    header[0] = (embed_u8)g_version;
    header[1] = (embed_u8)(g_version >> 8);
    header[2] = (embed_u8)(g_version >> 16);
    header[3] = (embed_u8)(g_version >> 24);
    for (embed_word word = 0u; word < 8u; word += 1u)
    {
        for (embed_word byte = 0u; byte < 4u; byte += 1u)
        {
            header[4u + (word * 4u) + byte] = g_prevhash.at[(word * 4u) + (3u - byte)];
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header + 36u, .src = merkle_root, .bytes = 32u);
    header[68] = (embed_u8)g_ntime;
    header[69] = (embed_u8)(g_ntime >> 8);
    header[70] = (embed_u8)(g_ntime >> 16);
    header[71] = (embed_u8)(g_ntime >> 24);
    header[72] = (embed_u8)g_nbits;
    header[73] = (embed_u8)(g_nbits >> 8);
    header[74] = (embed_u8)(g_nbits >> 16);
    header[75] = (embed_u8)(g_nbits >> 24);
    header[76] = (embed_u8)nonce;
    header[77] = (embed_u8)(nonce >> 8);
    header[78] = (embed_u8)(nonce >> 16);
    header[79] = (embed_u8)(nonce >> 24);
}

/**
 * @brief Scores a candidate by leading zero bits of its doubled digest.
 *
 * @param[in] extranonce2 The extranonce2 value.
 * @param[in] nonce       The nonce.
 * @return                Leading zero bits, zero through 256.
 */
unsigned fitness(embed_u64 extranonce2, embed_u32 nonce)
{
    embed_u8 header[BITCOIN_HEADER_BYTES];
    embed_u8 digest[32];

    build_header(extranonce2, nonce, header);
    sha256_double_hash(header, BITCOIN_HEADER_BYTES, digest);

    unsigned leading = 0u;
    for (int byte = 31; byte >= 0; byte -= 1)
    {
        // The protocol reads the digest little-endian. Thus the last byte is the most significant.
        if (digest[byte] != 0u)
        {
            for (int bit = 7; bit >= 0; bit -= 1)
            {
                if (((digest[byte] >> bit) & 1u) != 0u)
                {
                    return leading + (unsigned)(7 - bit);
                }
            }
        }
        leading += 8u;
    }
    return leading;
}

/**
 * @brief Confirms that the extranonce2 path is live, before any conclusion from it.
 */
void check_path_is_live()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  0. Control. Does moving extranonce2 actually move the header?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    embed_u8 header_one[BITCOIN_HEADER_BYTES];
    embed_u8 header_two[BITCOIN_HEADER_BYTES];

    build_header(0u, 0u, header_one);
    build_header(1u, 0u, header_two);

    const bool root_moved =
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header_one + 36u, .other = header_two + 36u, .bytes = 32u) != 0);
    const bool rest_held =
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header_one, .other = header_two, .bytes = 36u) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header_one + 68u, .other = header_two + 68u, .bytes = 12u) == 0);

    check("extranonce2 moves the merkle root", root_moved);
    check("and moves nothing else in the header", rest_held);

    // The midstate covers header bytes 0-63, which include 28 bytes of the merkle root. Thus it
    // must move too. For that reason, this dimension costs more than the nonce.
    Sha256State midstate_one;
    Sha256State midstate_two;
    sha256_header_midstate(&midstate_one, header_one);
    sha256_header_midstate(&midstate_two, header_two);
    check("and therefore moves the midstate",
          EMBED_CALL(memor.cmp, MemoriaCfg, .src = midstate_one.word, .other = midstate_two.word,
                     .bytes = EMBED_SIZEOF(midstate_one.word)) != 0);

    mmgr_line_put(platform_line_out(),
                  "\n  a step in this dimension is real and it is expensive: one coinbase double\n");
    mmgr_line_put(platform_line_out(), "  hash plus ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(JOB_BRANCH_COUNT), 1u);
    mmgr_line_put(platform_line_out(), " merkle folds, then the midstate is invalid and must be rebuilt.\n");
}

/**
 * @brief Measures whether the extranonce2 dimension carries a landscape.
 */
void measure_extranonce_landscape()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Does the extranonce2 dimension have neighbourhoods?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The same test H13 ran on the nonce, run here. Pearson correlation between\n");
    mmgr_line_put(platform_line_out(), "  f(current) and f(neighbor) over 40000 pairs.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "step", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "correlation", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "z", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------------------", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    BenchDraw64 generator;
    bench_draw64_seeded(&generator, 20260908u);
    const unsigned pairs = 40000u;

    for (int mode = 0; mode < 4; mode += 1)
    {
        double sum_here = 0.0;
        double sum_there = 0.0;
        double sum_here_squared = 0.0;
        double sum_there_squared = 0.0;
        double sum_product = 0.0;

        for (unsigned trial = 0u; trial < pairs; trial += 1u)
        {
            const embed_u64 here = bench_draw64_next(&generator);
            embed_u64 there = here;

            if (mode == 0)
            {
                there = here + 1u;
            }
            else if (mode == 1)
            {
                there = here ^ (1ULL << (bench_draw64_next(&generator) % 64u));
            }
            else if (mode == 2)
            {
                there = here ^ 0xFFFFFFFFFFFFFFFFULL;
            }
            else
            {
                there = bench_draw64_next(&generator);
            }

            const double left = (double)fitness(here, 0u);
            const double right = (double)fitness(there, 0u);

            sum_here += left;
            sum_there += right;
            sum_here_squared += left * left;
            sum_there_squared += right * right;
            sum_product += left * right;
        }

        const double count = (double)pairs;
        const double covariance = (sum_product / count) - ((sum_here / count) * (sum_there / count));
        const double spread_here = arith_root((sum_here_squared / count) - ((sum_here / count) * (sum_here / count)));
        const double spread_there =
            arith_root((sum_there_squared / count) - ((sum_there / count) * (sum_there / count)));
        const double correlation = covariance / (spread_here * spread_there);

        const char *name = (mode == 0)   ? "extranonce2 + 1"
                           : (mode == 1) ? "flip one extranonce2 bit"
                           : (mode == 2) ? "complement every bit"
                                         : "unrelated extranonce2 (control)";
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), name, 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(correlation), 6u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(correlation * arith_root(count)), 2u, 12u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A row above the control would be a neighbourhood in a dimension the nonce\n");
    mmgr_line_put(platform_line_out(), "  tests never reached.\n");
}

/**
 * @brief Compares the two dimensions on cost, which decides which one a search should spend on.
 */
void compare_dimension_cost()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. What a step costs in each dimension\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const unsigned samples = 20000u;

    g_coinbase_hashes = 0u;
    auto started = embed_clock_ns();
    for (unsigned trial = 0u; trial < samples; trial += 1u)
    {
        (void)fitness((embed_u64)trial, 0u);
    }
    auto finished = embed_clock_ns();
    const double extranonce_seconds = ((double)(finished - started) / 1.0e9);
    const embed_u64 extranonce_side_hashes = g_coinbase_hashes;

    // The nonce arm must use the path that a miner actually uses: that is the purpose of the
    // comparison. A call to fitness() here would rebuild the coinbase and every merkle fold for a
    // nonce step. No miner does that. It would report the two dimensions as equal in cost.
    embed_u8 header[BITCOIN_HEADER_BYTES];
    build_header(0u, 0u, header);

    Sha256ScanRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    sha256_header_midstate(&request.midstate, header);
    request.merkle_root_tail = ((embed_u32)header[64] << 24) | ((embed_u32)header[65] << 16) |
                               ((embed_u32)header[66] << 8) | (embed_u32)header[67];
    request.ntime = ((embed_u32)header[68] << 24) | ((embed_u32)header[69] << 16) | ((embed_u32)header[70] << 8) |
                    (embed_u32)header[71];
    request.nbits = ((embed_u32)header[72] << 24) | ((embed_u32)header[73] << 16) | ((embed_u32)header[74] << 8) |
                    (embed_u32)header[75];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request.share_target, .bytes = EMBED_SIZEOF(request.share_target),
               .val = 0);

    started = embed_clock_ns();
    request.nonce_start = 0u;
    request.nonce_count = samples;
    Sha256ScanResult scan_result;
    sha256_scan_scalar(&request, &scan_result);
    finished = embed_clock_ns();
    const double nonce_seconds = ((double)(finished - started) / 1.0e9);

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "dimension", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "candidates/s", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------------------------", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "nonce, midstate reused", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((nonce_seconds > 0.0) ? ((double)samples / nonce_seconds) : 0.0), 0u,
                    16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "extranonce2, coinbase and merkle rebuilt", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(),
                    (double)((extranonce_seconds > 0.0) ? ((double)samples / extranonce_seconds) : 0.0), 0u, 16u,
                    EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "\n  extranonce2 costs ");
    mmgr_line_fixed(platform_line_out(), (double)((nonce_seconds > 0.0) ? (extranonce_seconds / nonce_seconds) : 0.0),
                    1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "x a nonce step, and spends ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)(extranonce_side_hashes / samples)), 1u);
    mmgr_line_put(platform_line_out(), " extra double hashes\n");
    mmgr_line_put(platform_line_out(), "  per candidate on the coinbase and merkle path alone.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  So even if this dimension carried a landscape, a search would want to spend\n");
    mmgr_line_put(platform_line_out(), "  its budget on the cheap dimension unless the landscape paid for the cost.\n");
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The extranonce2 dimension\n");
    mmgr_line_put(platform_line_out(), "  Measuring what the workbook had only asserted\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    g_coinbase_head = bench_hex_bytes(JOB_COINBASE_HEAD);
    g_coinbase_tail = bench_hex_bytes(JOB_COINBASE_TAIL);
    g_extranonce1 = bench_hex_bytes(JOB_EXTRANONCE1);
    g_prevhash = bench_hex_bytes(JOB_PREVHASH);
    for (embed_word at = 0u; at < JOB_BRANCH_COUNT; at += 1u)
    {
        g_branch[at] = bench_hex_bytes(JOB_MERKLE_BRANCH[at]);
    }
    g_version = (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = JOB_VERSION, .base = 16u);
    g_nbits = (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = JOB_NBITS, .base = 16u);
    g_ntime = (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = JOB_NTIME, .base = 16u);

    const auto started = embed_clock_ns();

    check_path_is_live();
    measure_extranonce_landscape();
    compare_dimension_cost();

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
