// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_nature.cpp
 * @brief Which of the two linear languages has grip on natural data, over every lag.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note In bench_language, the translation between the two module structures of SHA-256 is one-way.
 *       An integer-linear map leaks about 3.5 bits to the exclusive-or view, because an addition is
 *       an exclusive-or plus a carry. A GF(2)-linear map leaks 0.03 bits back, which is negligible. Thus GF(2)
 *       is strictly the more expressive of the two.
 * @note That raises a claim about intuition, and not about SHA-256. Nature is full of accumulation,
 *       phase and carry, and nearly empty of parity. Thus nature trains an intuition on the weaker
 *       language. That is an analogy. This bench makes it a number, on real corpora:
 *       language, vocalization, images, infrasound, number theory.
 * @note Two rules apply. A null flat over 256 bins is wrong for a corpus that uses ten byte values:
 *       sqrt(2) would read 4.09 bits of grip, and it has none. Lags picked by hand fix a scale, and
 *       the symbol-width posit forbids a fixed scale.
 * @note The null here is exact, and not sampled. A shuffle of a corpus destroys arrangement and
 *       keeps the alphabet. For a shuffled sequence, every lag gives the same distribution: the
 *       difference of two independent draws from the marginal. That convolution has a closed form
 *       from the marginal in 65,536 operations. Thus the baseline carries no sample noise of its
 *       own, and no seed.
 * @note Two built controls, and they must fail in opposite directions. In one sequence, each block
 *       equals the previous block exclusive-ored with a constant. Thus its exclusive-or difference at
 *       the period is exactly that constant, and carries spread its additive difference. The other
 *       adds, and the roles swap.
 * @note The repeating-key file of the corpus is not a GF(2)-only control. A repeated exclusive-or
 *       key puts a period into the data that both languages see. It reads add 1.1585 against xor
 *       0.9213.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_load_limit.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

#include "bench_job_ring.h"

namespace
{

/** @brief Longest lag examined. */
const unsigned LAG_LIMIT = 4096u;

/** @brief Bytes read from each corpus. */
const embed_word SAMPLE_CAP = 2000000u;

/**
 * @brief Collision entropy shortfall of a 256-bin distribution, in bits below flat.
 *
 * @param[in] counts 256 bin counts [BORROWS].
 * @param[in] total  Sum of the counts.
 * @return           Eight minus the collision entropy.
 * @note The unbiased estimator. The naive sum of squared frequencies has an upward bias, and would
 *       report grip that is not there.
 */
double shortfall_of(const embed_u64 *counts, embed_u64 total)
{
    if (total < 2u)
    {
        return 0.0;
    }

    long double collisions = 0.0L;
    for (unsigned bin = 0u; bin < 256u; bin += 1u)
    {
        const long double here = (long double)counts[bin];
        collisions += here * (here - 1.0L);
    }
    const long double possible = (long double)total * ((long double)total - 1.0L);
    if (collisions <= 0.0L)
    {
        return 8.0;
    }
    return 8.0 + (arith_log((double)(collisions / possible)) / arith_log(2.0));
}

/**
 * @brief The shortfall that a shuffle of the same bytes would give, computed exactly.
 *
 * @param[in] marginal How often each byte value occurs [BORROWS].
 * @param[in] total    How many bytes.
 * @param[in] additive Nonzero for the integer difference, zero for exclusive-or.
 * @return             The baseline shortfall.
 * @note For a shuffled sequence, the pair at any lag is two independent draws from the marginal.
 *       Thus the difference distribution is the marginal convolved with itself under that group. That
 *       is exact, identical at every lag, and carries no seed. That is better than one shuffle, which
 *       carries the noise of its draw.
 */
double baseline_of(const embed_u64 *marginal, embed_u64 total, int additive)
{
    // Without replacement, as a shuffle actually draws, and as the live reading does too. Positions
    // i and i+lag are distinct. Thus the pair is two distinct members of the multiset, and never one
    // member counted twice.
    //
    // A draw with replacement, as the product of two marginals, is the same thing only in the
    // limit. The gap between them differs between the two languages. On a sixteen-value alphabet,
    // it reads -0.0030 in the exclusive-or view and +0.0005 in the additive one. That differential
    // of 0.0035 bits leans toward additive: the direction of the conclusion that this baseline
    // supports. Thus remove the known discrepancy, and do not measure around it.
    const double count = (double)total;
    const double pairs = count * (count - 1.0);

    double spread[256];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = spread, .bytes = EMBED_SIZEOF(spread), .val = 0);
    for (unsigned left = 0u; left < 256u; left += 1u)
    {
        const double left_count = (double)marginal[left];
        if (left_count == 0.0)
        {
            continue;
        }
        for (unsigned right = 0u; right < 256u; right += 1u)
        {
            const double right_count = (double)marginal[right] - ((left == right) ? 1.0 : 0.0);
            if (right_count <= 0.0)
            {
                continue;
            }
            const unsigned at = (additive != 0) ? ((left - right) & 0xffu) : (left ^ right);
            spread[at] += (left_count * right_count) / pairs;
        }
    }

    double collisions = 0.0;
    for (unsigned bin = 0u; bin < 256u; bin += 1u)
    {
        collisions += spread[bin] * spread[bin];
    }
    return (collisions > 0.0) ? (8.0 + (arith_log(collisions) / arith_log(2.0))) : 8.0;
}

/** @brief How the code takes the nonce out of the digest byte, or not. */
enum Removal
{
    REMOVAL_NONE,     /**< The digest byte as it comes. */
    REMOVAL_SUBTRACT, /**< The nonce subtracted: the inverse in the integer language. */
    REMOVAL_XOR       /**< The nonce exclusive-ored out: the inverse in GF(2). */
};

/**
 * @brief Builds a byte stream of SHA256d digests indexed by nonce, with or without the nonce.
 *
 * @param[out] out     The stream, room for `length` bytes [BORROWS].
 * @param[in]  length  How many nonces, one byte each.
 * @param[in]  removal How to take the nonce back out.
 * @param[in]  rounds  The rounds of the function.
 * @param[in]  word    The word of the digest that gives the byte.
 * @return             The bytes of the stream, `length`.
 * @note One byte per nonce, and not the whole digest. The output must line up against the input
 *       that produced it. With thirty-two bytes per nonce, the subtraction would have no single
 *       thing to subtract from.
 * @note The subtractive move, applied to the output. A digest is the nonce carried through 128
 *       rounds. Thus to take the nonce back out asks what of it the function did not destroy. If
 *       SHA256d kept any additive relation to its input, the subtracted stream would concentrate
 *       where the raw stream does not. The exclusive-or removal asks the same question in the other
 *       language.
 * @note Both removals are exact inverses of an operation that the function never performed. That is
 *       the purpose, and not an objection. The test asks whether the digest behaves as though it
 *       had, in either language.
 */
embed_word digest_stream(unsigned char *out, embed_word length, Removal removal, unsigned rounds, unsigned word)
{
    const embed_u8 header[BITCOIN_HEADER_BYTES] = {
        0x01, 0x00, 0x00, 0x00, 0x81, 0xcd, 0x02, 0xab, 0x7e, 0x56, 0x9e, 0x8b, 0xcd, 0x93, 0x17, 0xe2,
        0xfe, 0x99, 0xf2, 0xde, 0x44, 0xd4, 0x9a, 0xb2, 0xb8, 0x85, 0x1b, 0xa4, 0xa3, 0x08, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xe3, 0x20, 0xb6, 0xc2, 0xff, 0xfc, 0x8d, 0x75, 0x04, 0x23, 0xdb, 0x8b,
        0x1e, 0xb9, 0x42, 0xae, 0x71, 0x0e, 0x95, 0x1e, 0xd7, 0x97, 0xf7, 0xaf, 0xfc, 0x88, 0x92, 0xb0,
        0xf1, 0xfc, 0x12, 0x2b, 0xc7, 0xf5, 0xd7, 0x4d, 0xf2, 0xb9, 0x44, 0x1a, 0x42, 0xa1, 0x46, 0x95};

    Sha256State midstate;
    sha256_header_midstate(&midstate, header);

    const embed_u32 merkle_tail = ((embed_u32)header[64] << 24) | ((embed_u32)header[65] << 16) |
                                  ((embed_u32)header[66] << 8) | (embed_u32)header[67];
    const embed_u32 ntime = ((embed_u32)header[68] << 24) | ((embed_u32)header[69] << 16) |
                            ((embed_u32)header[70] << 8) | (embed_u32)header[71];
    const embed_u32 nbits = ((embed_u32)header[72] << 24) | ((embed_u32)header[73] << 16) |
                            ((embed_u32)header[74] << 8) | (embed_u32)header[75];

    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = length, .val = 0);
    for (embed_word nonce = 0u; nonce < length; nonce += 1u)
    {
        embed_u32 block[SHA256_BLOCK_WORDS];
        Sha256State first = midstate;

        block[0] = merkle_tail;
        block[1] = ntime;
        block[2] = nbits;
        const embed_u32 value = (embed_u32)nonce;
        block[3] = ((value & 0x000000ffu) << 24) | ((value & 0x0000ff00u) << 8) | ((value & 0x00ff0000u) >> 8) |
                   ((value & 0xff000000u) >> 24);
        block[4] = 0x80000000u;
        for (unsigned slot = 5u; slot < 15u; slot += 1u)
        {
            block[slot] = 0u;
        }
        block[15] = 0x00000280u;

        unsigned char digest_byte = 0u;
        if (rounds >= 64u)
        {
            sha256_block_compress(&first, block);

            Sha256State second;
            sha256_state_init(&second);
            for (unsigned slot = 0u; slot < SHA256_STATE_WORDS; slot += 1u)
            {
                block[slot] = first.word[slot];
            }
            block[8] = 0x80000000u;
            for (unsigned slot = 9u; slot < 15u; slot += 1u)
            {
                block[slot] = 0u;
            }
            block[15] = 0x00000100u;
            sha256_block_compress(&second, block);
            digest_byte = (unsigned char)second.word[7];
        }
        else
        {
            // Unwound. Only the block that the nonce enters runs, and only part of it. Thus the read
            // sees the own propagation of the nonce, and not a second hash on top of it. The second
            // compression would mix again whatever the first left, and hide the target of the search.
            sha256_block_compress_partial(&first, block, rounds);
            digest_byte = (unsigned char)first.word[word & 7u];
        }
        const unsigned char taken = (unsigned char)(nonce & 0xffu);

        if (removal == REMOVAL_SUBTRACT)
        {
            out[nonce] = (unsigned char)(digest_byte - taken);
        }
        else if (removal == REMOVAL_XOR)
        {
            out[nonce] = (unsigned char)(digest_byte ^ taken);
        }
        else
        {
            out[nonce] = digest_byte;
        }
    }
    return length;
}

/** @brief What one corpus reported. */
struct Reading
{
    double best_xor;
    double best_add;
    unsigned xor_lag;
    unsigned add_lag;
};

/** @brief The shares of the seats of sweep: the corpus, the two baselines, the two sweeps, and the seats. */
struct LagShares
{
    const unsigned char *seats; /**< The corpus bytes [BORROWS]. */
    embed_word length;          /**< How many bytes to use. */
    double xor_baseline;        /**< The shortfall of the marginal under xor. */
    double add_baseline;        /**< The shortfall of the marginal under the difference. */
    double *by_xor;             /**< The grip of xor at each lag [BORROWS]. */
    double *by_add;             /**< The grip of the difference at each lag [BORROWS]. */
    unsigned hands;             /**< The seats, which step the lags. */
};

/**
 * @brief Sweeps every lag and returns the best grip each language found.
 *
 * @param[in] seats   The corpus bytes [BORROWS].
 * @param[in] length  How many bytes to use.
 * @param[in] workers How many threads.
 * @return            Best grip and where it sat, per language.
 */
Reading sweep(const unsigned char *seats, embed_word length, unsigned workers)
{
    embed_u64 marginal[256];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = marginal, .bytes = EMBED_SIZEOF(marginal), .val = 0);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        marginal[seats[at]] += 1u;
    }

    const double xor_baseline = baseline_of(marginal, (embed_u64)length, 0);
    const double add_baseline = baseline_of(marginal, (embed_u64)length, 1);

    double by_xor[LAG_LIMIT + 1u] = {0.0};
    double by_add[LAG_LIMIT + 1u] = {0.0};
    const unsigned hands = workers;
    LagShares shares = {seats, length, xor_baseline, add_baseline, by_xor, by_add, hands};

    bench_jobs_run(
        [](void *context, unsigned slice) {
            const LagShares *const lag_shares = (const LagShares *)context;
            const unsigned char *const seats = lag_shares->seats;
            const embed_word length = lag_shares->length;
            for (unsigned lag = 1u + slice; lag <= LAG_LIMIT; lag += lag_shares->hands)
            {
                if ((embed_word)lag >= length)
                {
                    break;
                }
                embed_u64 xor_counts[256];
                embed_u64 add_counts[256];
                EMBED_CALL(memor.set, MemoriaCfg, .dst = xor_counts, .bytes = EMBED_SIZEOF(xor_counts), .val = 0);
                EMBED_CALL(memor.set, MemoriaCfg, .dst = add_counts, .bytes = EMBED_SIZEOF(add_counts), .val = 0);

                const embed_word pairs = length - lag;
                for (embed_word at = 0u; at < pairs; at += 1u)
                {
                    xor_counts[seats[at] ^ seats[at + lag]] += 1u;
                    add_counts[(unsigned char)(seats[at] - seats[at + lag])] += 1u;
                }

                lag_shares->by_xor[lag] = shortfall_of(xor_counts, (embed_u64)pairs) - lag_shares->xor_baseline;
                lag_shares->by_add[lag] = shortfall_of(add_counts, (embed_u64)pairs) - lag_shares->add_baseline;
            }
        },
        &shares, hands, hands);

    Reading out = {0.0, 0.0, 0u, 0u};
    for (unsigned lag = 1u; lag <= LAG_LIMIT; lag += 1u)
    {
        if (by_xor[lag] > out.best_xor)
        {
            out.best_xor = by_xor[lag];
            out.xor_lag = lag;
        }
        if (by_add[lag] > out.best_add)
        {
            out.best_add = by_add[lag];
            out.add_lag = lag;
        }
    }
    return out;
}

/** @brief Builds a sequence one language reads exactly and the other cannot. */
embed_word built_control(unsigned char *out, int additive, embed_word length, unsigned period)
{
    embed_word made = 0u;

    unsigned char block[64];
    embed_u32 state = 20260908u;
    for (unsigned at = 0u; at < period; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        block[at] = (unsigned char)(state >> 16);
    }

    const unsigned char offset = 0x5au;
    while (made < length)
    {
        for (unsigned at = 0u; (at < period) && (made < length); at += 1u)
        {
            out[made] = block[at];
            made += 1u;
        }
        for (unsigned at = 0u; at < period; at += 1u)
        {
            block[at] = (additive != 0) ? (unsigned char)(block[at] + offset) : (unsigned char)(block[at] ^ offset);
        }
    }
    return made;
}

/** @brief The stream under read, and a second one that a shuffle or a copy fills, each SAMPLE_CAP bytes. */
unsigned char g_stream[SAMPLE_CAP];
unsigned char g_mixed[SAMPLE_CAP];

} // namespace

int program_main(int argc, char **argv)
{
    bench_lower_priority();
    const unsigned workers = bench_worker_count(0u);

    mmgr_line_put(platform_line_out(),
                  "================================================================================\n");
    mmgr_line_put(platform_line_out(), "  Which linear language has grip on natural data, over every lag to ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(LAG_LIMIT), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "================================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Grip is bits of structure a language sees at some lag beyond what the alphabet\n");
    mmgr_line_put(platform_line_out(),
                  "  alone accounts for. The baseline is exact: for a shuffle every lag gives the\n");
    mmgr_line_put(platform_line_out(),
                  "  difference of two independent draws from the marginal, which is that marginal\n");
    mmgr_line_put(platform_line_out(), "  convolved with itself and needs no seed and no sampling.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The lag is swept instead of picked. Six hand-chosen lags was the first attempt\n");
    mmgr_line_put(platform_line_out(),
                  "  and fixing a scale is the defect the symbol-width posit exists to prevent.\n");
    mmgr_line_put(platform_line_out(), "\n  Bytes per corpus: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(SAMPLE_CAP), 1u);
    mmgr_line_put(platform_line_out(), ". Threads: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(workers), 1u);
    mmgr_line_put(platform_line_out(), ".\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "corpus", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "xor", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "add", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "xor lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "add lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "which", 8u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------------------", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), "\n");

    // -------------------------------------------------------------------------------------
    // Does the analytic baseline actually equal a shuffle?
    //
    // The baseline below is the difference distribution of two independent draws from the
    // marginal, convolved in closed form. The claim: this is what a shuffle would give, without the
    // seed of a shuffle. That is an argument, and not a check. The two are not identical objects. A
    // shuffle draws a pair without replacement from the exact multiset. The convolution draws with
    // replacement from the marginal.
    //
    // The difference is order one over the length, and ought to vanish at two million bytes. This
    // measures that "ought to". The method here checks a null, and does not reason about it.
    // -------------------------------------------------------------------------------------
    {
        mmgr_line_put(platform_line_out(), "\n  Checking the analytic baseline against an actual shuffle\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "sequence", 28u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "mean diff", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "spread", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "in sigma", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "----------------------------", 28u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");

        for (int which = 0; which < 2; which += 1)
        {
            unsigned char *const body = g_stream;
            const embed_word body_size = built_control(body, which, 400000u, 8u);
            // A corpus-like alphabet as well as the built one. The two differ in the relevant
            // way: sixteen byte values against 256.
            if (which == 1)
            {
                for (embed_word at = 0u; at < body_size; at += 1u)
                {
                    body[at] = (unsigned char)('a' + (body[at] % 26u));
                }
            }

            embed_u64 marginal[256];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = marginal, .bytes = EMBED_SIZEOF(marginal), .val = 0);
            for (embed_word at = 0u; at < body_size; at += 1u)
            {
                marginal[body[at]] += 1u;
            }

            // Several shuffles, and not one. A single shuffle carries its own sample noise. To read
            // one draw as though it were the null treats a sample as a distribution. That error can
            // produce an apparent differential bias of 0.0035 bits.
            const unsigned draws = 8u;
            double differential[8];
            double mean_differential = 0.0;

            for (unsigned draw = 0u; draw < draws; draw += 1u)
            {
                unsigned char *const mixed = g_mixed;
                const embed_word mixed_size = body_size;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = mixed, .src = body, .bytes = body_size);
                embed_u32 state = 20260908u + (draw * 7919u);
                for (embed_word at = mixed_size - 1u; at > 0u; at -= 1u)
                {
                    state = (state * 1103515245u) + 12345u;
                    const embed_word swap = (embed_word)((state >> 8) % (embed_u32)(at + 1u));
                    const unsigned char retain = mixed[at];
                    mixed[at] = mixed[swap];
                    mixed[swap] = retain;
                }

                embed_u64 xor_counts[256];
                embed_u64 add_counts[256];
                EMBED_CALL(memor.set, MemoriaCfg, .dst = xor_counts, .bytes = EMBED_SIZEOF(xor_counts), .val = 0);
                EMBED_CALL(memor.set, MemoriaCfg, .dst = add_counts, .bytes = EMBED_SIZEOF(add_counts), .val = 0);
                const embed_word pairs = mixed_size - 1u;
                for (embed_word at = 0u; at < pairs; at += 1u)
                {
                    xor_counts[mixed[at] ^ mixed[at + 1u]] += 1u;
                    add_counts[(unsigned char)(mixed[at] - mixed[at + 1u])] += 1u;
                }

                const double xor_gap =
                    shortfall_of(xor_counts, (embed_u64)pairs) - baseline_of(marginal, (embed_u64)body_size, 0);
                const double add_gap =
                    shortfall_of(add_counts, (embed_u64)pairs) - baseline_of(marginal, (embed_u64)body_size, 1);
                differential[draw] = add_gap - xor_gap;
                mean_differential += differential[draw];
            }

            mean_differential /= (double)draws;
            double square_sum = 0.0;
            for (unsigned draw = 0u; draw < draws; draw += 1u)
            {
                const double offset = differential[draw] - mean_differential;
                square_sum += offset * offset;
            }
            const double spread = arith_root(square_sum / (double)draws);

            // The conclusion downstream is a comparison between the two languages, a baseline
            // error only bends it where the error differs between them. A shared error cancels out
            // of the difference and is harmless however large it is; a differential one does not.
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), (which == 0) ? "16 byte values" : "26 byte values", 28u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(mean_differential), 6u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(spread), 6u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)((spread > 0.0) ? (mean_differential / spread) : 0.0), 2u, 14u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
        mmgr_line_put(platform_line_out(),
                      "\n  The first two columns are what a shuffled sequence reads against the\n");
        mmgr_line_put(platform_line_out(),
                      "  analytic baseline, per language, and both should be zero because a shuffle\n");
        mmgr_line_put(platform_line_out(),
                      "  has no arrangement. The third is the one that matters: the conclusion is a\n");
        mmgr_line_put(platform_line_out(),
                      "  comparison between the languages, a shared error cancels out of it and\n");
        mmgr_line_put(platform_line_out(), "  only a differential error bends it. Read the third column against the\n");
        mmgr_line_put(platform_line_out(), "  add-minus-xor gaps below, which run from about 0.04 to 0.16 bits.\n");
    }

    // The two built controls first. Every row below them is readable only if they behave.
    //
    // The bench reads them at their design lag, and not at the best lag over the sweep. The reason
    // is a property of the constructions, and not a convenience. A sequence whose exclusive-or
    // difference at lag L is a fixed constant is necessarily periodic with period 2L, because that
    // constant cancels against itself. Every language sees a globally periodic sequence at its
    // period.
    //
    // A read of the maximum picks up that period, and not the designed structure, and both
    // controls come out wrong. The xor-periodic one reads add 6.54 at lag 16: its own repeat, and
    // not its exclusive-or structure.
    //
    // At the design lag, the question is the intended one. The natural rows below still use the
    // maximum over the sweep. For those, the lag is unknown in advance, and a pick would fix the
    // scale.
    for (int additive = 0; additive < 2; additive += 1)
    {
        const unsigned designed = 8u;
        unsigned char *const made = g_stream;
        const embed_word made_size = built_control(made, additive, SAMPLE_CAP, designed);

        embed_u64 marginal[256];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = marginal, .bytes = EMBED_SIZEOF(marginal), .val = 0);
        for (embed_word at = 0u; at < made_size; at += 1u)
        {
            marginal[made[at]] += 1u;
        }

        embed_u64 xor_counts[256];
        embed_u64 add_counts[256];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = xor_counts, .bytes = EMBED_SIZEOF(xor_counts), .val = 0);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = add_counts, .bytes = EMBED_SIZEOF(add_counts), .val = 0);
        const embed_word pairs = made_size - designed;
        for (embed_word at = 0u; at < pairs; at += 1u)
        {
            xor_counts[made[at] ^ made[at + designed]] += 1u;
            add_counts[(unsigned char)(made[at] - made[at + designed])] += 1u;
        }

        const double at_xor =
            shortfall_of(xor_counts, (embed_u64)pairs) - baseline_of(marginal, (embed_u64)made_size, 0);
        const double at_add =
            shortfall_of(add_counts, (embed_u64)pairs) - baseline_of(marginal, (embed_u64)made_size, 1);

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(),
                              (additive != 0) ? "[built] add at its own lag" : "[built] xor at its own lag", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(at_xor), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(at_add), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(designed), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(designed), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(),
                            (at_xor > (at_add + 0.02)) ? "xor" : ((at_add > (at_xor + 0.02)) ? "add" : "level"), 8u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // SHA256d against its own nonce, raw, and with the nonce taken back out in each language. A
    // shuffle of the raw stream sits beside them as the floor. A reading that does not clear a
    // shuffled version of the same bytes is not a reading.
    {
        const Removal removals[3] = {REMOVAL_NONE, REMOVAL_SUBTRACT, REMOVAL_XOR};
        const char *names[3] = {"[sha] digest by nonce", "[sha] nonce subtracted", "[sha] nonce xored out"};

        for (unsigned which = 0u; which < 3u; which += 1u)
        {
            const embed_word stream_size = digest_stream(g_stream, SAMPLE_CAP, removals[which], 64u, 7u);
            const Reading found = sweep(g_stream, stream_size, workers);
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), names[which], 34u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(found.best_xor), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(found.best_add), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.xor_lag), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.add_lag), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(),
                                (found.best_xor > (found.best_add + 0.02))
                                    ? "xor"
                                    : ((found.best_add > (found.best_xor + 0.02)) ? "add" : "level"),
                                8u);
            mmgr_line_put(platform_line_out(), "\n");
        }

        // Unwound, to find the round where the grip disappears. At the full function, everything
        // sits on the floor. Thus the question is not whether structure exists, but where it goes.
        for (unsigned rounds = 4u; rounds <= 24u; rounds += 2u)
        {
            // Every word, and not one. Word seven alone gives 0.0000 at four and six rounds. After r
            // rounds, that position still carries an untouched midstate word. Thus the stream is a
            // constant: absence read as a measurement. bench_depth needs the same fix. Do not pick a
            // coordinate that a scan can cover.
            Reading best = {0.0, 0.0, 0u, 0u};
            unsigned best_word = 0u;
            for (unsigned word = 0u; word < 8u; word += 1u)
            {
                const embed_word stream_size = digest_stream(g_stream, SAMPLE_CAP, REMOVAL_NONE, rounds, word);
                const Reading found = sweep(g_stream, stream_size, workers);
                if ((found.best_xor > best.best_xor) || (found.best_add > best.best_add))
                {
                    if (found.best_xor > best.best_xor)
                    {
                        best.best_xor = found.best_xor;
                        best.xor_lag = found.xor_lag;
                    }
                    if (found.best_add > best.best_add)
                    {
                        best.best_add = found.best_add;
                        best.add_lag = found.add_lag;
                        best_word = word;
                    }
                }
            }
            char label[44];
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&text_line, "[sha] unwound to ");
                mmgr_line_decimal_columns(&text_line, (embed_u64)(unsigned)(rounds), 2u);
                mmgr_line_put(&text_line, " rounds, w");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(best_word), 1u);
                (void)mmgr_line_finish(&text_line);
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), label, 34u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(best.best_xor), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(best.best_add), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(best.xor_lag), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(best.add_lag), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(),
                                (best.best_xor > (best.best_add + 0.02))
                                    ? "xor"
                                    : ((best.best_add > (best.best_xor + 0.02)) ? "add" : "level"),
                                8u);
            mmgr_line_put(platform_line_out(), "\n");
        }

        unsigned char *const mixed = g_mixed;
        const embed_word mixed_size = digest_stream(mixed, SAMPLE_CAP, REMOVAL_NONE, 64u, 7u);
        embed_u32 state = 20260908u;
        for (embed_word at = mixed_size - 1u; at > 0u; at -= 1u)
        {
            state = (state * 1103515245u) + 12345u;
            const embed_word swap = (embed_word)((state >> 8) % (embed_u32)(at + 1u));
            const unsigned char retain = mixed[at];
            mixed[at] = mixed[swap];
            mixed[swap] = retain;
        }
        const Reading shuffled = sweep(mixed, mixed_size, workers);
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "[sha] the same bytes shuffled", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(shuffled.best_xor), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(shuffled.best_add), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(shuffled.xor_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(shuffled.add_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "floor", 8u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    for (int at = 1; at < argc; at += 1)
    {
        PlatformFile *const handle = platform_file_open(argv[at], "rb");
        if (handle == nullptr)
        {
            continue;
        }
        unsigned char *const body = g_stream;
        const embed_word read = platform_file_read_items(body, 1u, SAMPLE_CAP, handle);
        platform_file_close(handle);
        if (read < 100000u)
        {
            continue;
        }

        // the name of the file past its last folder, and before its last dot, 34 characters at most
        const char *label = argv[at];
        const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = label, .cap = ~(embed_word)0);
        const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = named, .byte = '/');
        const char *const backslash =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = named, .byte = '\\');
        const char *const folder =
            ((slash != nullptr) && ((backslash == nullptr) || (slash > backslash))) ? slash : backslash;
        label = (folder != nullptr) ? folder + 1u : label;
        const embed_word rest = named - (embed_word)(label - argv[at]);
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = rest, .byte = '.');
        const embed_word retained = (dot != nullptr) ? (embed_word)(dot - label) : rest;
        const int shown = (int)((retained < 34u) ? retained : 34u);

        const Reading found = sweep(body, read, workers);
        mmgr_line_put(platform_line_out(), "  ");
        {
            char piece_1[64];
            VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
            mmgr_line_put_max(&piece_1_line, label, (embed_word)(shown));
            (void)mmgr_line_finish(&piece_1_line);
            mmgr_line_put_columns(platform_line_out(), piece_1, 34u);
        }
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.best_xor), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.best_add), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.xor_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.add_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(),
                            (found.best_xor > (found.best_add + 0.02))
                                ? "xor"
                                : ((found.best_add > (found.best_xor + 0.02)) ? "add" : "level"),
                            8u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The two built rows must come out lopsided in opposite directions. If they do\n");
    mmgr_line_put(platform_line_out(),
                  "  not, this instrument is measuring neither language and no row below them means\n");
    mmgr_line_put(platform_line_out(),
                  "  anything. That is not a formality: the first version of this test failed on\n");
    mmgr_line_put(platform_line_out(), "  three separate controls and its natural rows looked entirely plausible.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The two are lopsided by different amounts, 2.19 bits against 3.84, and that is\n");
    mmgr_line_put(platform_line_out(),
                  "  not a tilt in the statistic. Each control saturates its own ceiling exactly. A\n");
    mmgr_line_put(platform_line_out(),
                  "  grip cannot exceed eight bits less that corpus's own baseline, and the two\n");
    mmgr_line_put(platform_line_out(),
                  "  controls have different alphabets: the exclusive-or one uses 16 byte values and\n");
    mmgr_line_put(platform_line_out(),
                  "  carries a baseline of 2.4594, so its ceiling is 5.5406 and it reads 5.5406; the\n");
    mmgr_line_put(platform_line_out(),
                  "  additive one walks all 256 values, carries a baseline of zero, so its ceiling is\n");
    mmgr_line_put(platform_line_out(), "  8.0000 and it reads 8.0000.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Expecting two differently built objects to give equal magnitudes was the error,\n");
    mmgr_line_put(platform_line_out(),
                  "  and it was alphabet size read as instrument bias - the same confound this tool\n");
    mmgr_line_put(platform_line_out(), "  had already been corrected for twice. These are entropy differences over\n");
    mmgr_line_put(platform_line_out(),
                  "  distributions with different supports. What is calibrated is each against its\n");
    mmgr_line_put(platform_line_out(),
                  "  own ceiling, and both are exact, so the natural magnitudes below are readable.\n");
    return 0;
}
