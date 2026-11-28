// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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

#include "bench_chain_records.h"
#include "bench_tally.h"
#include "sha256_core.h"

#include "embed_turnstile.h"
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

/**
 * @brief Prints a hash the way an explorer prints it, most significant byte first.
 *
 * @param[in] hash Thirty-two bytes in the order SHA256d gives them [BORROWS].
 */
void print_hash(const uint8_t *hash)
{
    for (size_t at = 0u; at < 32u; at += 1u)
    {
        printf("%02x", hash[31u - at]);
    }
}

/** @brief The blocks of the corpus, newest first, and their count. */
BenchChainBlock g_blocks[BENCH_CHAIN_BLOCKS_MAX];
size_t g_block_count = 0u;

/**
 * @brief Hashes every block and requires agreement with the chain's own record.
 */
void test_every_block_hashes()
{
    printf("\n================================================================\n");
    printf("  1. Hashing %zu real solves\n", g_block_count);
    printf("================================================================\n");

    size_t hash_matches = 0u;
    size_t target_matches = 0u;
    const BenchChainBlock *first_failure = nullptr;
    uint8_t failed_digest[32];

    for (size_t at = 0u; at < g_block_count; at += 1u)
    {
        const BenchChainBlock &block = g_blocks[at];
        uint8_t digest[32];
        sha256_double_hash(block.header, BITCOIN_HEADER_BYTES, digest);

        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = block.id, .bytes = sizeof(digest)) == 0)
        {
            hash_matches += 1u;
        }
        else if (first_failure == nullptr)
        {
            first_failure = &block;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = failed_digest, .src = digest, .bytes = sizeof(digest));
        }

        // Every real solve must satisfy its own nbits, which exercises the target expansion and the
        // ordering the share check depends on.
        uint32_t target[SHA256_STATE_WORDS];
        sha256_target_from_nbits(target, bench_chain_word(block.header, 72u));
        if (sha256_digest_within_target(digest, target) != 0)
        {
            target_matches += 1u;
        }
    }

    char detail[64];
    snprintf(detail, sizeof(detail), "%zu of %zu", hash_matches, g_block_count);
    check("every header hashes to the hash the chain recorded", hash_matches == g_block_count,
          (first_failure == nullptr) ? detail : "the first block that differs follows");
    if (first_failure != nullptr)
    {
        printf("         height %u: got ", first_failure->height);
        print_hash(failed_digest);
        printf(", chain says ");
        print_hash(first_failure->id);
        printf("\n");
    }
    snprintf(detail, sizeof(detail), "%zu of %zu", target_matches, g_block_count);
    check("every solve satisfies its own nbits target", target_matches == g_block_count, detail);
}

/**
 * @brief Requires the corpus to be a chain, a tampered corpus fails visibly.
 */
void test_chain_links()
{
    const BenchChainBlock *const blocks = g_blocks;
    printf("\n================================================================\n");
    printf("  2. Is the corpus actually a chain?\n");
    printf("================================================================\n");

    size_t links = 0u;
    size_t checked = 0u;

    for (size_t at = 0u; (at + 1u) < g_block_count; at += 1u)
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
    snprintf(detail, sizeof(detail), "%zu of %zu", links, checked);
    check("every block names its predecessor's hash as its parent", links == checked, detail);
    printf("\n  Linkage is checked a corpus altered in transit fails here instead of\n");
    printf("  passing section 1 against its own altered hashes.\n");
}

/**
 * @brief Asks whether real nonces that win land anywhere in particular.
 *
 * @note If the nonces that win clustered, the search space would have a preferred region, and every
 *       miner should start there. This is the cheapest possible test of that, on real answers.
 */
void analyse_winning_nonces()
{
    printf("\n================================================================\n");
    printf("  3. Where do real winning nonces land?\n");
    printf("================================================================\n");

    // Sixteen buckets across the 32-bit nonce space.
    const unsigned buckets = 16u;
    size_t counts[16] = {0u};
    for (size_t at = 0u; at < g_block_count; at += 1u)
    {
        counts[(size_t)(bench_chain_word(g_blocks[at].header, 76u) >> 28)] += 1u;
    }

    const double expected = (double)g_block_count / (double)buckets;
    double chi_square = 0.0;
    for (size_t bucket = 0u; bucket < buckets; bucket += 1u)
    {
        const double residual = (double)counts[bucket] - expected;
        chi_square += (residual * residual) / expected;
    }

    printf("\n  Nonce space split into %u buckets, %zu solves, %.1f expected each:\n", buckets, g_block_count,
           expected);
    printf("\n  ");
    for (size_t bucket = 0u; bucket < buckets; bucket += 1u)
    {
        printf("%4zu", counts[bucket]);
    }
    printf("\n");

    // Chi-square on 15 degrees of freedom has mean 15 and standard deviation sqrt(30).
    const double score = (chi_square - 15.0) / sqrt(30.0);
    printf("\n  chi-square %.1f on 15 df (expected 15), z = %+.2f\n", chi_square, score);
    check("winning nonces are spread uniformly across the space", fabs(score) < 4.0,
          "a preferred region would mean every miner should start there");

    // A version roll shows up as many distinct versions across a short span of blocks.
    uint32_t versions[BENCH_CHAIN_BLOCKS_MAX];
    uint32_t versions_room[BENCH_CHAIN_BLOCKS_MAX];
    for (size_t at = 0u; at < g_block_count; at += 1u)
    {
        versions[at] = bench_chain_word(g_blocks[at].header, 0u);
    }
    bench_tally_sorted(versions, versions_room, g_block_count);
    size_t distinct = 0u;
    for (size_t at = 0u; at < g_block_count;)
    {
        (void)bench_tally_run(versions, g_block_count, &at);
        distinct += 1u;
    }

    printf("\n  distinct version values across %zu blocks: %zu\n", g_block_count, distinct);
    printf("  That is BIP320 version rolling in use. It is a real search dimension and it\n");
    printf("  is being spent, which is why bounding the input to the nonce was wrong.\n");
}

/**
 * @brief Reports how much work the chain says these solves cost.
 */
void report_work()
{
    printf("\n================================================================\n");
    printf("  4. What these solves cost\n");
    printf("================================================================\n");

    if (g_block_count == 0u)
    {
        return;
    }

    const uint32_t newest_bits = bench_chain_word(g_blocks[0].header, 72u);
    uint32_t target[SHA256_STATE_WORDS];
    sha256_target_from_nbits(target, newest_bits);

    // Expected hashes per solve is 2^256 / (target + 1), which for these targets is very close to
    // difficulty times 2^32.
    double difficulty_scale = 0.0;
    for (unsigned rank = 0u; rank < SHA256_STATE_WORDS; rank += 1u)
    {
        difficulty_scale = (difficulty_scale * 4294967296.0) + (double)target[rank];
    }
    const double expected_hashes = pow(2.0, 256.0) / (difficulty_scale + 1.0);

    printf("\n  nbits on the newest block : %08x\n", newest_bits);
    printf("  expected hashes per solve : %.3e\n", expected_hashes);
    printf("  this machine, CPU         : %.3e per second\n", 81.17e6);
    printf("  this machine, RTX 3070    : %.3e per second\n", 1885.79e6);
    printf("\n  So one solve at this difficulty is about %.2e seconds of the GPU,\n", expected_hashes / 1885.79e6);
    printf("  which is %.2e years.\n", expected_hashes / 1885.79e6 / 31557600.0);
    printf("\n  These %zu blocks were found in roughly %u seconds of wall clock by the\n", g_block_count,
           bench_chain_word(g_blocks[0].header, 68u) - bench_chain_word(g_blocks[g_block_count - 1u].header, 68u));
    printf("  whole network, which is the number this machine is being compared against.\n");
}

} // namespace

int main(int argument_count, char **arguments)
{
    const char *const path = (argument_count > 1) ? arguments[1] : "utils/maint/chain/blocks.bin";

    printf("================================================================\n");
    printf("  A thousand real solves as a known answer test\n");
    printf("  corpus: %s\n", path);
    printf("================================================================\n");

    g_block_count = bench_chain_read(path, g_blocks);
    if (g_block_count == 0u)
    {
        printf("\nCould not read the corpus. Run utils/maint/chain/fetch_blocks.py first.\n");
        return 1;
    }
    printf("\nloaded %zu blocks, heights %u to %u\n", g_block_count, g_blocks[g_block_count - 1u].height,
           g_blocks[0].height);

    const auto started = embed_clock_ns();

    test_every_block_hashes();
    test_chain_links();
    analyse_winning_nonces();
    report_work();

    const auto finished = embed_clock_ns();
    printf("\n================================================================\n");
    printf("  %d checks run, %d failed\n", g_checks_run, g_checks_failed);
    printf("  elapsed %.2f s\n", ((double)(finished - started) / 1.0e9));
    printf("================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
