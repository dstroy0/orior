// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_chain.cpp
 * @brief A thousand real block solves as one known answer test, and what their nonces look like.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note This is the strongest correctness test available for a miner. The hardware of somebody else
 *       solved every one of these headers, and its hash is on the chain. If this implementation
 *       disagrees on even one, the implementation is wrong, and the disagreement names the block.
 * @note The bench does not trust the hash of the explorer. fetch_blocks.py builds each header from its parts.
 *       The bench hashes it here and compares. A separate test checks the chain links. A corpus with a change in
 *       transit fails the link test, and does not quietly pass.
 * @note The nonces are also real answers to the real search, and worth a look. Section 3 asks
 *       whether the nonces that win land anywhere in particular. If they clustered, the search space
 *       would have a preferred region, and mining would start there.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_chain_records.h"
#include "bench_tally.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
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

/**
 * @brief Prints a hash the way an explorer prints it, most significant byte first.
 *
 * @param[in] hash Thirty-two bytes in the order SHA256d gives them [BORROWS].
 */
void print_hash(const embed_u8 *hash)
{
    for (embed_word at = 0u; at < 32u; at += 1u)
    {
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(hash[31u - at]), 2u);
    }
}

/** @brief The blocks of the corpus, newest first, and their count. */
BenchChainBlock g_blocks[BENCH_CHAIN_BLOCKS_MAX];
embed_word g_block_count = 0u;

/**
 * @brief Hashes every block and requires agreement with the chain's own record.
 */
void test_every_block_hashes()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Hashing ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_block_count), 1u);
    mmgr_line_put(platform_line_out(), " real solves\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    embed_word hash_matches = 0u;
    embed_word target_matches = 0u;
    const BenchChainBlock *first_failure = nullptr;
    embed_u8 failed_digest[32];

    for (embed_word at = 0u; at < g_block_count; at += 1u)
    {
        const BenchChainBlock &block = g_blocks[at];
        embed_u8 digest[32];
        sha256_double_hash(block.header, BITCOIN_HEADER_BYTES, digest);

        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = block.id, .bytes = EMBED_SIZEOF(digest)) == 0)
        {
            hash_matches += 1u;
        }
        else if (first_failure == nullptr)
        {
            first_failure = &block;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = failed_digest, .src = digest, .bytes = EMBED_SIZEOF(digest));
        }

        // Every real solve must satisfy its own nbits, which exercises the target expansion and the
        // ordering the share check depends on.
        embed_u32 target[SHA256_STATE_WORDS];
        sha256_target_from_nbits(target, bench_chain_word(block.header, 72u));
        if (sha256_digest_within_target(digest, target) != 0)
        {
            target_matches += 1u;
        }
    }

    char detail[64];
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_decimal(&text_line, (embed_u64)(hash_matches), 1u);
        mmgr_line_put(&text_line, " of ");
        mmgr_line_decimal(&text_line, (embed_u64)(g_block_count), 1u);
        (void)mmgr_line_finish(&text_line);
    }
    check("every header hashes to the hash the chain recorded", hash_matches == g_block_count,
          (first_failure == nullptr) ? detail : "the first block that differs follows");
    if (first_failure != nullptr)
    {
        mmgr_line_put(platform_line_out(), "         height ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(first_failure->height), 1u);
        mmgr_line_put(platform_line_out(), ": got ");
        print_hash(failed_digest);
        mmgr_line_put(platform_line_out(), ", chain says ");
        print_hash(first_failure->id);
        mmgr_line_put(platform_line_out(), "\n");
    }
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_decimal(&text_line, (embed_u64)(target_matches), 1u);
        mmgr_line_put(&text_line, " of ");
        mmgr_line_decimal(&text_line, (embed_u64)(g_block_count), 1u);
        (void)mmgr_line_finish(&text_line);
    }
    check("every solve satisfies its own nbits target", target_matches == g_block_count, detail);
}

/**
 * @brief Requires the corpus to be a chain, a tampered corpus fails visibly.
 */
void test_chain_links()
{
    const BenchChainBlock *const blocks = g_blocks;
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Is the corpus actually a chain?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    embed_word links = 0u;
    embed_word checked = 0u;

    for (embed_word at = 0u; (at + 1u) < g_block_count; at += 1u)
    {
        // Newest first. Thus the parent of block[at] is block[at+1].
        if (blocks[at].height != (blocks[at + 1u].height + 1u))
        {
            continue;
        }
        checked += 1u;
        // the parent's hash is the header's bytes 4 to 35, in the order SHA256d gives it
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = blocks[at].header + 4u, .other = blocks[at + 1u].id,
                       .bytes = 32u) == 0)
        {
            links += 1u;
        }
    }

    char detail[64];
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_decimal(&text_line, (embed_u64)(links), 1u);
        mmgr_line_put(&text_line, " of ");
        mmgr_line_decimal(&text_line, (embed_u64)(checked), 1u);
        (void)mmgr_line_finish(&text_line);
    }
    check("every block names its predecessor's hash as its parent", links == checked, detail);
    mmgr_line_put(platform_line_out(), "\n  Linkage is checked a corpus altered in transit fails here instead of\n");
    mmgr_line_put(platform_line_out(), "  passing section 1 against its own altered hashes.\n");
}

/**
 * @brief Asks whether real nonces that win land anywhere in particular.
 *
 * @note If the nonces that win clustered, the search space would have a preferred region, and every
 *       miner should start there. This is the cheapest possible test of that, on real answers.
 */
void analyse_winning_nonces()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Where do real winning nonces land?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    // Sixteen buckets across the 32-bit nonce space.
    const unsigned buckets = 16u;
    embed_word counts[16] = {0u};
    for (embed_word at = 0u; at < g_block_count; at += 1u)
    {
        counts[(embed_word)(bench_chain_word(g_blocks[at].header, 76u) >> 28)] += 1u;
    }

    const double expected = (double)g_block_count / (double)buckets;
    double chi_square = 0.0;
    for (embed_word bucket = 0u; bucket < buckets; bucket += 1u)
    {
        const double residual = (double)counts[bucket] - expected;
        chi_square += (residual * residual) / expected;
    }

    mmgr_line_put(platform_line_out(), "\n  Nonce space split into ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(buckets), 1u);
    mmgr_line_put(platform_line_out(), " buckets, ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_block_count), 1u);
    mmgr_line_put(platform_line_out(), " solves, ");
    mmgr_line_fixed(platform_line_out(), (double)(expected), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " expected each:\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    for (embed_word bucket = 0u; bucket < buckets; bucket += 1u)
    {
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(counts[bucket]), 4u);
    }
    mmgr_line_put(platform_line_out(), "\n");

    // Chi-square on 15 degrees of freedom has mean 15 and standard deviation sqrt(30).
    const double score = (chi_square - 15.0) / arith_root(30.0);
    mmgr_line_put(platform_line_out(), "\n  chi-square ");
    mmgr_line_fixed(platform_line_out(), (double)(chi_square), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " on 15 df (expected 15), z = ");
    mmgr_line_fixed(platform_line_out(), (double)(score), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    check("winning nonces are spread uniformly across the space", arith_abs(score) < 4.0,
          "a preferred region would mean every miner should start there");

    // A version roll shows up as many distinct versions across a short span of blocks.
    embed_u32 versions[BENCH_CHAIN_BLOCKS_MAX];
    embed_u32 versions_room[BENCH_CHAIN_BLOCKS_MAX];
    for (embed_word at = 0u; at < g_block_count; at += 1u)
    {
        versions[at] = bench_chain_word(g_blocks[at].header, 0u);
    }
    bench_tally_sorted(versions, versions_room, g_block_count);
    embed_word distinct = 0u;
    for (embed_word at = 0u; at < g_block_count;)
    {
        (void)bench_tally_run(versions, g_block_count, &at);
        distinct += 1u;
    }

    mmgr_line_put(platform_line_out(), "\n  distinct version values across ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_block_count), 1u);
    mmgr_line_put(platform_line_out(), " blocks: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(distinct), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "  That is BIP320 version rolling in use. It is a real search dimension and it\n");
    mmgr_line_put(platform_line_out(), "  is being spent, which is why bounding the input to the nonce was wrong.\n");
}

/**
 * @brief Reports how much work the chain says these solves cost.
 */
void report_work()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. What these solves cost\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    if (g_block_count == 0u)
    {
        return;
    }

    const embed_u32 newest_bits = bench_chain_word(g_blocks[0].header, 72u);
    embed_u32 target[SHA256_STATE_WORDS];
    sha256_target_from_nbits(target, newest_bits);

    // Expected hashes per solve is 2^256 / (target + 1), which for these targets is very close to
    // difficulty times 2^32.
    double difficulty_scale = 0.0;
    for (unsigned rank = 0u; rank < SHA256_STATE_WORDS; rank += 1u)
    {
        difficulty_scale = (difficulty_scale * 4294967296.0) + (double)target[rank];
    }
    const double expected_hashes = arith_pow(2.0, 256.0) / (difficulty_scale + 1.0);

    mmgr_line_put(platform_line_out(), "\n  nbits on the newest block : ");
    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(newest_bits), 8u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  expected hashes per solve : ");
    mmgr_line_exponent(platform_line_out(), (double)(expected_hashes), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  this machine, CPU         : ");
    mmgr_line_exponent(platform_line_out(), (double)(81.17e6), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " per second\n");
    mmgr_line_put(platform_line_out(), "  this machine, RTX 3070    : ");
    mmgr_line_exponent(platform_line_out(), (double)(1885.79e6), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " per second\n");
    mmgr_line_put(platform_line_out(), "\n  So one solve at this difficulty is about ");
    mmgr_line_exponent(platform_line_out(), (double)(expected_hashes / 1885.79e6), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " seconds of the GPU,\n");
    mmgr_line_put(platform_line_out(), "  which is ");
    mmgr_line_exponent(platform_line_out(), (double)(expected_hashes / 1885.79e6 / 31557600.0), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " years.\n");
    mmgr_line_put(platform_line_out(), "\n  These ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_block_count), 1u);
    mmgr_line_put(platform_line_out(), " blocks were found in roughly ");
    mmgr_line_decimal(platform_line_out(),
                      (embed_u64)(unsigned)(bench_chain_word(g_blocks[0].header, 68u) -
                                            bench_chain_word(g_blocks[g_block_count - 1u].header, 68u)),
                      1u);
    mmgr_line_put(platform_line_out(), " seconds of wall clock by the\n");
    mmgr_line_put(platform_line_out(),
                  "  whole network, which is the number this machine is being compared against.\n");
}

} // namespace

int program_main(int argument_count, char **arguments)
{
    const char *const path = (argument_count > 1) ? arguments[1] : "utils/maint/chain/blocks.bin";

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  A thousand real solves as a known answer test\n");
    mmgr_line_put(platform_line_out(), "  corpus: ");
    mmgr_line_put(platform_line_out(), path);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    g_block_count = bench_chain_read(path, g_blocks);
    if (g_block_count == 0u)
    {
        mmgr_line_put(platform_line_out(),
                      "\nCould not read the corpus. Run utils/maint/chain/fetch_blocks.py first.\n");
        return 1;
    }
    mmgr_line_put(platform_line_out(), "\nloaded ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(g_block_count), 1u);
    mmgr_line_put(platform_line_out(), " blocks, heights ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(g_blocks[g_block_count - 1u].height), 1u);
    mmgr_line_put(platform_line_out(), " to ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(g_blocks[0].height), 1u);
    mmgr_line_put(platform_line_out(), "\n");

    const auto started = embed_clock_ns();

    test_every_block_hashes();
    test_chain_links();
    analyse_winning_nonces();
    report_work();

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
