// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_renyi.cpp
 * @brief The Renyi order as an axis, swept over the whole nonce domain, enumerated in full.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A collision counter measures collision entropy, Renyi order two. That is one point of a
 *       continuous family. A grade on that point alone never looks at the family.
 * @note The family is the axis. Renyi order alpha runs from zero to infinity and each end of it
 *       answers a different question about the same distribution:
 *
 *         Order 0:    the size of the support, which counts the values that never occur.
 *         Order 1/2:  the cost of a guess, by Arikan's bound E[G] <= (2^H_{1/2} + 1) / 2.
 *         Order 1:    Shannon entropy.
 *         Order 2:    collision probability, of which Bellare-Kohno balance is a rescale.
 *         Order inf:  the single most over-represented value.
 *
 *       Holes sit at one end of that axis, and bumps at the other.
 * @note Arikan's bound makes order one half necessary. H_{1/2} governs search cost. It weights many
 *       small probabilities, and not a few large ones. Thus the tail sets the cost of a guess, and
 *       order two is blind to exactly that. A study of the cost to find a nonce must read order one
 *       half.
 * @note The bench enumerates the domain, and does not sample it. It hashes every one of the 2^32
 *       nonces of one real header, with whole SHA256d over all eighty bytes. It reads the whole
 *       256-bit digest. A window is a readout of that digest, and never a truncation of the
 *       computation.
 * @note For a random function, the deficit has a closed-form prediction. Write the bin counts as
 *       c_i = m(1 + e_i), with m = d/r the exact mean. The deficit at order alpha is then
 *
 *         w - H_alpha = alpha * variance(e) / (2 ln 2)     for m much greater than one
 *
 *       Thus the deficit profile of a random function is a straight line through the origin in
 *       alpha. Its slope is variance(e)/(2 ln 2), with variance(e) = (r-1)/d exactly. That predicts
 *       a ratio between orders with no free parameter at all: the order two deficit is four times
 *       the order one half deficit. Curvature in that line is structure.
 * @note Where m falls to one, the linearization stops, and the counts go Poisson. Their moments
 *       about the mean are the Bell numbers. Both regimes appear here. The 32-bit windows over a
 *       2^32 domain are exactly the Poisson case, and the holes are there.
 * @note Two controls run the identical pipeline. A digest built as the nonce repeated eight times
 *       makes every aligned window perfectly balanced. Thus every deficit that it reports must be
 *       zero, and any other answer is an estimator defect. A splitmix64 chain is a good pseudorandom
 *       function, and must reproduce the predictions, and not zero. One control fails toward flat,
 *       and the other toward random. Between them, an estimator cannot be quietly wrong.
 * @warning The arithmetic here aims at numerical stability, and not at an obvious form. The
 *          quantity of interest is a deficit of order 1e-5 bits under a value of order 16. Each
 *          deficit accumulates through log1p and expm1 on the deviation, and not by a subtraction of
 *          two large logarithms. The build tells the compiler not to contract multiplies and adds
 *          into fused operations. Thus the arithmetic that runs is the arithmetic written.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_load_limit.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

// Defined by the build that compiles the device arm alongside this one. Without it the file builds
// and runs exactly as before, host only, which keeps a machine without a device able to reproduce
// every number here.
#if BENCH_RENYI_HAS_CUDA
#include "bench_renyi_cuda.h"
#endif

#include "embed_types.h"

#include "bench_job_ring.h"

namespace
{

/** @brief Aligned byte windows over the 256-bit digest. */
const unsigned BYTE_WINDOWS = 32u;

/** @brief Aligned sixteen-bit windows over the 256-bit digest. */
const unsigned WORD_WINDOWS = 16u;

/** @brief Bins in a byte window. */
const unsigned BYTE_BINS = 256u;

/** @brief Bins in a sixteen-bit window. */
const unsigned WORD_BINS = 65536u;

/** @brief Digest bytes, which is also the number of byte windows. */
const unsigned DIGEST_BYTES = 32u;

/** @brief The padding word the standard appends after the message. */
const embed_u32 PADDING_LEAD_WORD = 0x80000000u;

/** @brief Length of a block header in bits, as the final schedule word carries it. */
const embed_u32 HEADER_LENGTH_BITS = 0x00000280u;

/** @brief Length of a digest in bits, as the second hash's final schedule word carries it. */
const embed_u32 DIGEST_LENGTH_BITS = 0x00000100u;

/** @brief Which function fills the digest. Thus known answers can grade the estimator. */
enum Source
{
    SOURCE_SHA256D,  /**< The real thing: whole SHA256d over the whole header. */
    SOURCE_CONSTANT, /**< A fixed digest. One occupied bin per window at any domain size. */
    SOURCE_BALANCED, /**< The nonce repeated eight times. Every aligned window exactly balanced. */
    SOURCE_SPLITMIX  /**< A splitmix64 chain. A good pseudorandom function. */
};

/**
 * @brief Reverses the byte order of a word.
 *
 * @param[in] value Word to reverse.
 * @return          The reversed word.
 */
embed_u32 reverse_word_bytes(embed_u32 value)
{
    return ((value & 0x000000ffu) << 24) | ((value & 0x0000ff00u) << 8) | ((value & 0x00ff0000u) >> 8) |
           ((value & 0xff000000u) >> 24);
}

/**
 * @brief Advances a splitmix64 state and returns its output.
 *
 * @param[in,out] state Generator state [BORROWS].
 * @return              Sixty-four output bits.
 */
embed_u64 splitmix64(embed_u64 *state)
{
    *state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}

/** @brief The header tail and midstate for the hash of a nonce. */
struct Job
{
    Sha256State midstate;       /**< Chaining value after header bytes 0 through 63. */
    embed_u32 merkle_root_tail; /**< Header bytes 64 through 67, big-endian. */
    embed_u32 ntime;            /**< Header bytes 68 through 71, big-endian. */
    embed_u32 nbits;            /**< Header bytes 72 through 75, big-endian. */
};

/**
 * @brief Fills the thirty-two digest bytes for one nonce, in the output order of the standard.
 *
 * @param[in]  job    Midstate and header tail [BORROWS].
 * @param[in]  source Which function to evaluate.
 * @param[in]  nonce  The nonce to evaluate.
 * @param[out] digest Thirty-two bytes [BORROWS].
 * @note The nonce sits in the header little-endian, and SHA-256 reads its message big-endian. That
 *       is the reversal on the schedule word below. It is the easiest step to get wrong.
 */
void fill_digest(const Job &job, Source source, embed_u32 nonce, embed_u8 *digest)
{
    if (source == SOURCE_CONSTANT)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = digest, .bytes = DIGEST_BYTES, .val = 0);
        return;
    }

    if (source == SOURCE_BALANCED)
    {
        for (unsigned copy = 0u; copy < 8u; copy += 1u)
        {
            digest[(copy * 4u) + 0u] = (embed_u8)(nonce >> 24);
            digest[(copy * 4u) + 1u] = (embed_u8)(nonce >> 16);
            digest[(copy * 4u) + 2u] = (embed_u8)(nonce >> 8);
            digest[(copy * 4u) + 3u] = (embed_u8)nonce;
        }
        return;
    }

    if (source == SOURCE_SPLITMIX)
    {
        embed_u64 state = (embed_u64)nonce;
        for (unsigned half = 0u; half < 4u; half += 1u)
        {
            const embed_u64 drawn = splitmix64(&state);
            for (unsigned byte = 0u; byte < 8u; byte += 1u)
            {
                digest[(half * 8u) + byte] = (embed_u8)(drawn >> (56u - (byte * 8u)));
            }
        }
        return;
    }

    embed_u32 message_block[SHA256_BLOCK_WORDS];
    Sha256State first_pass = job.midstate;

    message_block[0] = job.merkle_root_tail;
    message_block[1] = job.ntime;
    message_block[2] = job.nbits;
    message_block[3] = reverse_word_bytes(nonce);
    message_block[4] = PADDING_LEAD_WORD;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        message_block[slot] = 0u;
    }
    message_block[15] = HEADER_LENGTH_BITS;
    sha256_block_compress(&first_pass, message_block);

    Sha256State second_pass;
    sha256_state_init(&second_pass);
    for (unsigned slot = 0u; slot < SHA256_STATE_WORDS; slot += 1u)
    {
        message_block[slot] = first_pass.word[slot];
    }
    message_block[8] = PADDING_LEAD_WORD;
    for (unsigned slot = 9u; slot < 15u; slot += 1u)
    {
        message_block[slot] = 0u;
    }
    message_block[15] = DIGEST_LENGTH_BITS;
    sha256_block_compress(&second_pass, message_block);

    for (unsigned word = 0u; word < SHA256_STATE_WORDS; word += 1u)
    {
        digest[(word * 4u) + 0u] = (embed_u8)(second_pass.word[word] >> 24);
        digest[(word * 4u) + 1u] = (embed_u8)(second_pass.word[word] >> 16);
        digest[(word * 4u) + 2u] = (embed_u8)(second_pass.word[word] >> 8);
        digest[(word * 4u) + 3u] = (embed_u8)second_pass.word[word];
    }
}

/** @brief Everything one worker counts, merged into one set at the end. */
struct Counts
{
    embed_u64 byte_window[(embed_word)BYTE_WINDOWS * BYTE_BINS]; /**< [window][value], 32 by 256. */
    embed_u64 word_window[(embed_word)WORD_WINDOWS * WORD_BINS]; /**< [window][value], 16 by 65536. */
    embed_u64 leading_zero[257]; /**< How many digests carried exactly k leading zero bits. */
};

/**
 * @brief Returns `count` sets of counts, every count zero, in a cell of the temporary tier.
 *
 * @param[in] count The sets.
 * @return          The cell, or null where the pool cannot meet it [RETURNS OWNERSHIP].
 */
Counts *counts_taken(embed_word count)
{
    return (Counts *)platform_cell_cleared(count, EMBED_SIZEOF(Counts), platform_place_g_program_owner,
                                           PLATFORM_TIER_TEMPORARY);
}

/**
 * @brief Reads a field of bits from the digest, from an arbitrary first bit, with the digest as a ring.
 *
 * @param[in] digest Thirty-two bytes [BORROWS].
 * @param[in] start  First bit, counting from the most significant bit of byte zero.
 * @param[in] width  How many bits, at most 32.
 * @return           The field, most significant bit first.
 * @note From the symbol-width posit of the anchor sift: nothing tells a detector where the units
 *       begin. A slice of the right width at the wrong offset splits every unit across two symbols.
 *       With byte-aligned windows only, structure at an offset of one to seven bits splits at every
 *       width, and stays invisible to all of them.
 * @note The function reads the digest as a ring. Thus every phase reads all 256 bits, and does not
 *       run off the end into a short final window. A short window would make the last window of
 *       each phase incomparable with the others.
 */
embed_u32 extract_bits(const embed_u8 *digest, unsigned start, unsigned width)
{
    embed_u32 value = 0u;
    for (unsigned step = 0u; step < width; step += 1u)
    {
        const unsigned at = (start + step) & 255u;
        value = (value << 1) | (embed_u32)((digest[at >> 3] >> (7u - (at & 7u))) & 1u);
    }
    return value;
}

/**
 * @brief Counts leading zero bits as the protocol reads a digest.
 *
 * @param[in] digest Thirty-two bytes in the output order of the standard [BORROWS].
 * @return           Leading zero bits, up to 256.
 * @note The protocol reads a digest little-endian. Thus the most significant byte is the last one.
 *       This is the only statistic here in protocol order, and not standard order, because it
 *       decides whether a nonce is a share.
 */
unsigned protocol_leading_zeros(const embed_u8 *digest)
{
    unsigned leading = 0u;

    for (unsigned step = 0u; step < DIGEST_BYTES; step += 1u)
    {
        const embed_u8 value = digest[(DIGEST_BYTES - 1u) - step];
        if (value != 0u)
        {
            unsigned bit = 0u;
            while (((value >> (7u - bit)) & 1u) == 0u)
            {
                bit += 1u;
            }
            return leading + bit;
        }
        leading += 8u;
    }
    return 256u;
}

/**
 * @brief Hashes one contiguous nonce range and counts it.
 *
 * @param[in]     job         Midstate and header tail [BORROWS].
 * @param[in]     source      Which function to evaluate.
 * @param[in]     first       First nonce in this worker's range.
 * @param[in]     count       How many nonces, ascending.
 * @param[in,out] counts      Where the private histograms accumulate [BORROWS].
 * @param[in,out] wide_window Shared counter per 32-bit value of digest bytes 0 to 3, four to a word, or null.
 */
void count_range(const Job &job, Source source, embed_u64 first, embed_u64 count, unsigned phase, Counts *counts,
                 embed_atomic_u32 *wide_window)
{
    embed_u8 digest[DIGEST_BYTES];

    for (embed_u64 step = 0u; step < count; step += 1u)
    {
        const embed_u32 nonce = (embed_u32)(first + step);
        fill_digest(job, source, nonce, digest);

        if (phase == 0u)
        {
            // Byte-aligned: a whole-byte read, with no bit walk.
            for (unsigned window = 0u; window < BYTE_WINDOWS; window += 1u)
            {
                counts->byte_window[((embed_word)window * BYTE_BINS) + digest[window]] += 1u;
            }

            for (unsigned window = 0u; window < WORD_WINDOWS; window += 1u)
            {
                const unsigned value = ((unsigned)digest[window * 2u] << 8) | (unsigned)digest[(window * 2u) + 1u];
                counts->word_window[((embed_word)window * WORD_BINS) + value] += 1u;
            }
        }
        else
        {
            for (unsigned window = 0u; window < BYTE_WINDOWS; window += 1u)
            {
                const unsigned value = extract_bits(digest, (window * 8u) + phase, 8u);
                counts->byte_window[((embed_word)window * BYTE_BINS) + value] += 1u;
            }

            for (unsigned window = 0u; window < WORD_WINDOWS; window += 1u)
            {
                const unsigned value = extract_bits(digest, (window * 16u) + phase, 16u);
                counts->word_window[((embed_word)window * WORD_BINS) + value] += 1u;
            }
        }

        counts->leading_zero[protocol_leading_zeros(digest)] += 1u;

        if (wide_window != nullptr)
        {
            const embed_u32 value = ((embed_u32)digest[0] << 24) | ((embed_u32)digest[1] << 16) |
                                    ((embed_u32)digest[2] << 8) | (embed_u32)digest[3];
            // Each word holds four byte counters, the lowest address in the low byte, as the device arm packs them
            (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &wide_window[value >> 2],
                             1u << ((value & 3u) * 8u));
        }
    }
}

/** @brief The shares of the seats of the host count: the job, the domain, a histogram for each seat, the window. */
struct CountShares
{
    const Job *job;               /**< Midstate and header tail [BORROWS]. */
    Source source;                /**< Which function to evaluate. */
    embed_u64 domain;             /**< How many nonces to enumerate, from zero. */
    unsigned phase;               /**< Bit offset every window starts at. */
    unsigned counters;            /**< The seats, which split the domain. */
    Counts *parts;                /**< The private histograms of each seat [BORROWS]. */
    embed_atomic_u32 *wide_words; /**< Shared 32-bit-window counters, four to a word, or null [BORROWS]. */
};

/** @brief The shares of the seats of the flow pass: the window, its blocks, and a joint sum for each direction. */
struct FlowShares
{
    const unsigned char *wide_window; /**< One counter to each 32-bit value [BORROWS]. */
    embed_word block_count;           /**< The blocks of the window. */
    embed_word block_span;            /**< The counters of each block. */
    embed_u64 *joint_by_direction;    /**< The joint sum of each of the 32 directions [BORROWS]. */
    unsigned flow_workers;            /**< The seats, which step the directions. */
};

/** @brief The Renyi orders swept, with infinity carried as its own flag. */
struct Order
{
    double alpha;    /**< The order. */
    const char *tag; /**< How it prints. */
    int is_support;  /**< Nonzero for order zero, which counts occupied bins. */
    int is_peak;     /**< Nonzero for order infinity, which reads the largest bin. */
};

const Order ORDERS[7] = {{0.0, "0", 1, 0}, {0.5, "1/2", 0, 0}, {1.0, "1", 0, 0},  {2.0, "2", 0, 0},
                         {3.0, "3", 0, 0}, {4.0, "4", 0, 0},   {0.0, "inf", 0, 1}};

/**
 * @brief What one bin contributes to the deficit sum at one order.
 *
 * @param[in] order     Which order.
 * @param[in] deviation The relative deviation of the bin from the mean, (count - mean) / mean.
 * @param[in] is_empty  Nonzero where the bin holds nothing.
 * @return              The term of the bin.
 * @note The empty bin is the reason that this is a function, and not two lines written twice. At a
 *       positive order it contributes exactly minus one, because (0)^alpha - 1 is minus one. At
 *       order one it contributes exactly zero. The count in front of the logarithm goes to zero
 *       faster than the logarithm goes to minus infinity. Those two rules are opposite.
 * @note Only this function has both rules. A second copy can get the Shannon case wrong, and
 *       put 0.2965 in a table where 0.8272 belongs.
 */
long double deficit_term(const Order &order, long double deviation, int is_empty)
{
    if (order.alpha == 1.0)
    {
        return (is_empty != 0) ? 0.0L : ((1.0L + deviation) * arith_log1p(deviation));
    }
    return (is_empty != 0) ? -1.0L : arith_expm1((long double)order.alpha * arith_log1p(deviation));
}

/**
 * @brief Computes the entropy deficit of one histogram at one Renyi order.
 *
 * @param[in] counts Bin counts [BORROWS].
 * @param[in] bins   How many bins.
 * @param[in] total  Sum of the counts: the domain size.
 * @param[in] order  Which order to evaluate.
 * @return           log2(bins) minus the Renyi entropy, in bits.
 * @note Written on the deviation, and not on the counts. With c = m(1 + e) and m = total/bins, the
 *       deficit is log2((1/r) sum (1+e)^alpha) / (alpha - 1). Every term forms through log1p and
 *       expm1. Thus a deviation of 1e-5 does not have to survive an addition to one and a
 *       subtraction again. The difference of two logarithms loses the answer.
 */
double deficit_at(const embed_u64 *counts, embed_word bins, embed_u64 total, const Order &order)
{
    const double mean = (double)total / (double)bins;

    if (order.is_support != 0)
    {
        embed_word occupied = 0u;
        for (embed_word bin = 0u; bin < bins; bin += 1u)
        {
            occupied += (counts[bin] != 0u) ? 1u : 0u;
        }
        return -(arith_log((double)occupied / (double)bins) / arith_log(2.0));
    }

    if (order.is_peak != 0)
    {
        embed_u64 largest = 0u;
        for (embed_word bin = 0u; bin < bins; bin += 1u)
        {
            largest = (counts[bin] > largest) ? counts[bin] : largest;
        }
        return (arith_log((double)largest / mean) / arith_log(2.0));
    }

    long double accumulated = 0.0L;
    for (embed_word bin = 0u; bin < bins; bin += 1u)
    {
        const long double deviation = ((long double)counts[bin] - (long double)mean) / (long double)mean;
        accumulated += deficit_term(order, deviation, (counts[bin] == 0u) ? 1 : 0);
    }

    if (order.alpha == 1.0)
    {
        return (double)(accumulated / (long double)bins / arith_log(2.0L));
    }

    const long double mean_power = accumulated / (long double)bins;
    return (double)(arith_log1p(mean_power) / arith_log(2.0L) / (long double)(order.alpha - 1.0));
}

/**
 * @brief The predicted deficit of a random function, in the regime where bins are full.
 *
 * @param[in] bins  How many bins.
 * @param[in] total Domain size.
 * @param[in] alpha Renyi order.
 * @return          Predicted deficit in bits.
 * @note This is the linearization, valid where the mean bin count is far above one. The variance
 *       of the relative deviation is exactly (r-1)/d for a multinomial. Thus the function fits nothing.
 */
double predicted_deficit(embed_word bins, embed_u64 total, const Order &order)
{
    const double variance = ((double)bins - 1.0) / (double)total;

    if (order.is_support != 0)
    {
        // Expected empty bins are r exp(-m), which underflows to nothing once the mean count is
        // large. Left as it computes instead of rounded to zero by hand.
        const double empty = (double)bins * arith_exp(-(double)total / (double)bins);
        const double deficit = -(arith_log(1.0 - (empty / (double)bins)) / arith_log(2.0));
        // Underflow leaves a signed zero, which prints as "-0" and reads as a sign convention
        // that does not exist here.
        return (deficit == 0.0) ? 0.0 : deficit;
    }

    if (order.is_peak != 0)
    {
        // The largest of r deviations, each near normal with this variance. Extreme value. Thus the
        // leading term with its first correction, and not a bare square root.
        const double logs = 2.0 * arith_log((double)bins);
        const double expected_peak =
            arith_root(variance) *
            (arith_root(logs) -
             ((arith_log(arith_log((double)bins)) + arith_log(4.0 * 3.14159265358979)) / (2.0 * arith_root(logs))));
        return (arith_log(1.0 + expected_peak) / arith_log(2.0));
    }

    return order.alpha * variance / (2.0 * arith_log(2.0));
}

/**
 * @brief The predicted deficit of a random function, where the bins are nearly empty.
 *
 * @param[in] bins  How many bins.
 * @param[in] total Domain size.
 * @param[in] order Which order.
 * @return          Predicted deficit in bits.
 * @note Here the counts are Poisson with mean d/r. The deficit comes straight off the moments. The
 *       function sums them, and does not quote them. Thus the printed number is a derivation of
 *       this program. At mean one, the moments are the Bell numbers. That is a useful fact, but the
 *       function does not assume it.
 */
double predicted_deficit_sparse(embed_word bins, embed_u64 total, const Order &order)
{
    const double mean = (double)total / (double)bins;
    // Enough terms that the tail left out is far below the smallest quantity read off this sum.
    const unsigned terms = 256u;

    long double weight = arith_exp(-(long double)mean);
    long double moment = 0.0L;
    long double occupied = 0.0L;
    long double above = 1.0L;
    unsigned peak = 0u;

    for (unsigned count = 0u; count < terms; count += 1u)
    {
        if (count > 0u)
        {
            weight *= (long double)mean / (long double)count;
            occupied += weight;
        }

        // The largest of r Poisson draws is the largest count that the range is big enough to hold.
        // Thus walk the upper tail down, until the expected count of bins that reach it falls below one.
        if (above * (long double)bins >= 1.0L)
        {
            peak = count;
        }
        above -= weight;

        if ((order.is_peak != 0) || (count == 0u))
        {
            continue;
        }
        if (order.alpha == 1.0)
        {
            moment += weight * (long double)count * arith_log((long double)count);
        }
        else
        {
            moment += weight * arith_pow((long double)count, (long double)order.alpha);
        }
    }

    if (order.is_support != 0)
    {
        return (double)(-arith_log(occupied) / arith_log(2.0L));
    }
    if (order.is_peak != 0)
    {
        return (arith_log((double)peak / mean) / arith_log(2.0));
    }
    if (order.alpha == 1.0)
    {
        // E[c log2 c] / mean, less log2 of the mean. The second term is zero exactly when the mean
        // is one: the full-domain case. A version without it agrees at that operating point, and
        // disagrees everywhere else. A defect that hides exactly where the code runs is the worst
        // type.
        return (double)((moment / (long double)mean / arith_log(2.0L)) -
                        (arith_log((long double)mean) / arith_log(2.0)));
    }
    return (double)(arith_log(moment / arith_pow((long double)mean, (long double)order.alpha)) / arith_log(2.0L) /
                    (long double)(order.alpha - 1.0));
}

/**
 * @brief Transforms the hole indicator over every one of the 2^32 masks and reports the largest.
 *
 * @param[in] wide_window Preimage counts for the 32-bit window [BORROWS].
 * @param[in] bins        How many values, which is 2^32.
 * @param[in] hole_total  How many of them the domain does not reach. An exact check on the transform.
 * @param[in] workers     How many threads to use.
 * @note The byte-pair test above covers 393,210 masks: every mask confined to two of the four
 *       bytes. That leaves 4.29 billion masks unexamined, exactly the masks that span three or four
 *       bytes. This examines all of them.
 * @note In thirty-two dimensions, no inside exists to look out from. Every one of the 2^32 values is
 *       a corner of the cube. Thus "check every point from the outside in" and "check every
 *       direction" are the same instruction. The complete set of linear directions is the complete
 *       set of nonzero masks. A Walsh-Hadamard transform computes all of it, in n log n, and not n
 *       squared.
 * @note Signed 32-bit is enough, but only with the right set under the transform. After any stage,
 *       the value at a position is a signed sum over a subset of the indicator. Thus its magnitude is
 *       at most the number of ones in that subset, and therefore at most the total number of ones.
 *       At the full domain, the holes number about 1.58e9, against a type that holds 2.147e9: fine.
 *       At a reduced domain, nearly every value is a hole, and the count runs to 4.2e9: not fine.
 * @note Thus the function transforms the smaller of the two sets. A mark on the reached values, and
 *       not the holes, changes no relevant coefficient. The two indicators differ by the constant
 *       one, and a constant has no Walsh weight anywhere except at mask zero. The smaller side
 *       bounds the total by half the range, and the type covers it.
 * @note The own check of the transform is free. The coefficient at mask zero is the plain sum of the
 *       indicator. Thus it must equal the hole count exactly. A wraparound shows there as a
 *       difference of exactly 2^32, for example -66587004 against 4228380292. A transform that gets
 *       that wrong gets everything wrong. The function checks it, and does not assume it.
 */
/**
 * @brief A 128-bit unsigned accumulator, as two 64-bit halves.
 *
 * @note The Parseval sum is the only quantity here that needs more than 64 bits, for a specific
 *       reason. When the transform is correct, the sum equals the length times the marked count. That
 *       is at most 2^63, and fits. When the transform is wrong, the sum can be far larger, wrap, and
 *       land back inside the range, and look correct. A check that a wrong answer can pass is not a
 *       check. Thus the accumulator is wider than the correct answer needs.
 * @note Written by hand, and not with a compiler extension. Both g++ and cl build this file, and
 *       MSVC has no __int128. With a type on one arm and not the other, the device build would
 *       silently skip the check that the host build relies on.
 */
struct WideSum
{
    embed_u64 high; /**< Bits 64 and above. */
    embed_u64 low;  /**< Bits 0 through 63. */
};

/**
 * @brief Adds a 64-bit value into a 128-bit accumulator.
 *
 * @param[in,out] total Accumulator [BORROWS].
 * @param[in]     value What to add.
 */
void wide_add(WideSum *total, embed_u64 value)
{
    const embed_u64 before = total->low;
    total->low += value;
    // The carry is the purpose of the type. Thus the code tests it, and does not assume it.
    total->high += (total->low < before) ? 1u : 0u;
}

/**
 * @brief Reports whether two 128-bit accumulators hold the same value.
 *
 * @param[in] left  One [BORROWS].
 * @param[in] right The other [BORROWS].
 * @return          Nonzero where they are equal.
 */
int wide_same(const WideSum *left, const WideSum *right)
{
    return ((left->high == right->high) && (left->low == right->low)) ? 1 : 0;
}

/** @brief The shares of the seats of one stage of walsh_transform. */
struct WalshShares
{
    embed_i32 *values;      /**< The values that the stage transforms in place [BORROWS]. */
    embed_word butterflies; /**< The butterflies of the stage. */
    embed_word span;        /**< The distance between the two values of a butterfly. */
    unsigned stage;         /**< The stage, from 0. */
    unsigned movers;        /**< The seats, which split the butterflies. */
};

void walsh_transform(embed_i32 *values, embed_word span_total, unsigned stages, unsigned workers)
{
    const embed_word butterflies = span_total / 2u;
    const unsigned movers = workers;

    for (unsigned stage = 0u; stage < stages; stage += 1u)
    {
        WalshShares shares = {values, butterflies, (embed_word)1u << stage, stage, movers};

        bench_jobs_run(
            [](void *context, unsigned slice) {
                const WalshShares *const walsh = (const WalshShares *)context;
                const embed_word butterflies = walsh->butterflies;
                const embed_word span = walsh->span;
                const unsigned stage = walsh->stage;
                const unsigned workers = walsh->movers;
                embed_i32 *const values = walsh->values;
                const embed_word first = (butterflies / workers) * slice;
                const embed_word last =
                    (slice + 1u == workers) ? butterflies : ((butterflies / workers) * (slice + 1u));

                for (embed_word step = first; step < last; step += 1u)
                {
                    const embed_word low = ((step >> stage) << (stage + 1u)) | (step & (span - 1u));
                    const embed_i32 left = values[low];
                    const embed_i32 right = values[low + span];
                    values[low] = left + right;
                    values[low + span] = left - right;
                }
            },
            &shares, movers, movers);
    }
}

/**
 * @brief Runs the transform on a small known case and reports whether it is trustworthy.
 *
 * @param[in] workers How many threads. Thus the test covers the threaded path.
 * @return            Nonzero where every check passed.
 * @note No direct computation can check the large run, because that is quadratic in four billion.
 *       A small run can have that check. The same code performs both. Thus the small run is the
 *       evidence. Three checks, and the wrong answer fails each:
 *
 *         The coefficient at mask zero is the plain sum of the indicator.
 *         No coefficient exceeds that sum, because the indicator is zero or one.
 *         Parseval: the squares of the coefficients sum to the length times the sum.
 *
 *       Parseval binds. It is an identity over the whole spectrum, and not a bound on one entry. A
 *       transform that is wrong anywhere fails it, and it costs one pass.
 */
int walsh_transform_self_test(unsigned workers, unsigned stages)
{
    const embed_word span_total = (embed_word)1u << stages;

    // the values of the test, in a cell of the temporary tier that the test gives back before it returns
    embed_i32 *const values = (embed_i32 *)platform_cell_cleared(
        span_total, EMBED_SIZEOF(embed_i32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (values == nullptr)
    {
        mmgr_line_put(platform_line_out(), "  [!] self test: the pool cannot meet 2^");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(stages), 1u);
        mmgr_line_put(platform_line_out(), " values\n");
        return 0;
    }
    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    embed_u64 marked = 0u;
    for (embed_word at = 0u; at < span_total; at += 1u)
    {
        values[at] = ((table_draw_next(&generator) & 3u) == 0u) ? 1 : 0;
        marked += (embed_u64)values[at];
    }

    walsh_transform(values, span_total, stages, workers);

    if ((embed_u64)values[0] != marked)
    {
        mmgr_line_put(platform_line_out(), "  [!] self test: mask zero reads ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(values[0]));
        mmgr_line_put(platform_line_out(), " against ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), " marked\n");
        platform_cell_released(values, platform_place_g_program_owner);
        return 0;
    }

    // Parseval, accumulated wide. A coefficient can reach the marked count. Thus its square can reach
    // that squared, and the sum runs over every mask. On the full range, only 128 bits are certain to
    // hold it.
    WideSum energy = {0u, 0u};
    embed_i64 largest = 0;
    for (embed_word mask = 0u; mask < span_total; mask += 1u)
    {
        const embed_i64 here = (embed_i64)values[mask];
        const embed_i64 size = (here < 0) ? -here : here;
        wide_add(&energy, (embed_u64)(size * size));
        largest = (size > largest) ? size : largest;
    }

    WideSum expected = {0u, 0u};
    for (embed_word step = 0u; step < span_total; step += 1u)
    {
        wide_add(&expected, marked);
    }
    platform_cell_released(values, platform_place_g_program_owner);
    if (wide_same(&energy, &expected) == 0)
    {
        mmgr_line_put(platform_line_out(), "  [!] self test: Parseval fails\n");
        return 0;
    }
    if ((embed_u64)largest > marked)
    {
        mmgr_line_put(platform_line_out(), "  [!] self test: a coefficient of ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)((long long)largest));
        mmgr_line_put(platform_line_out(), " exceeds the marked count ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        return 0;
    }
    return 1;
}

void report_full_spectrum(const unsigned char *wide_window, embed_word bins, embed_u64 hole_total, unsigned workers)
{
    const embed_u64 wanted = (embed_u64)bins * EMBED_SIZEOF(embed_i32);
    const embed_u64 budget = bench_memory_budget();

    mmgr_line_put(platform_line_out(), "\n  Every direction, not only the ones inside two bytes\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "the transform needs", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)wanted / (1024.0 * 1024.0 * 1024.0)), 2u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " GB\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "the budget allows", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)budget / (1024.0 * 1024.0 * 1024.0)), 2u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " GB\n");

    if ((budget != 0u) && (wanted > budget))
    {
        mmgr_line_put(platform_line_out(),
                      "\n  [!] over budget, so this pass is skipped instead of paged. The byte-pair\n");
        mmgr_line_put(platform_line_out(), "      figures above stand and cover masks inside any two bytes only.\n");
        return;
    }

    // The same code on a case small enough to check completely, before the code trusts it on a
    // case that is not. A transform that fails here would produce a number that looks like a
    // finding.
    //
    // Several sizes, and not one. A defect can live only at large stage counts. A self test at a
    // single small size would pass, and clear a transform that is wrong at the size of use.
    for (unsigned stages = 12u; stages <= 26u; stages += 2u)
    {
        if (walsh_transform_self_test(workers, stages) == 0)
        {
            mmgr_line_put(platform_line_out(), "\n  [!] the transform failed its self test at ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(stages), 1u);
            mmgr_line_put(platform_line_out(), " stages, so this pass is\n");
            mmgr_line_put(platform_line_out(),
                          "      skipped. It passed at every smaller size, which is why the test\n");
            mmgr_line_put(platform_line_out(), "      sweeps instead of picking one.\n");
            return;
        }
    }
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "self test, 12 through 26 stages", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "passed", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    // the spectrum, in a cell of the temporary tier that the pass gives back before it returns
    embed_i32 *const spectrum = (embed_i32 *)platform_cell_taken(
        (unsigned long long)bins * EMBED_SIZEOF(embed_i32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (spectrum == nullptr)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] the allocation failed, so this pass is skipped.\n");
        return;
    }

    // Whichever side is smaller. The two indicators differ by the constant one, which carries no
    // Walsh weight away from mask zero. Thus every coefficient that this reports is the same either way.
    const int mark_holes = (hole_total <= (embed_u64)(bins / 2u)) ? 1 : 0;
    const embed_u64 marked = (mark_holes != 0) ? hole_total : ((embed_u64)bins - hole_total);

    if (marked >= 2147483647ULL)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] the smaller side still holds ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), " values, which a signed 32-bit sum\n");
        mmgr_line_put(platform_line_out(), "      cannot carry. Skipped instead of wrapped.\n");
        platform_cell_released(spectrum, platform_place_g_program_owner);
        return;
    }

    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "transforming the smaller side", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), (mark_holes != 0) ? "the holes" : "the reached", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    for (embed_word value = 0u; value < bins; value += 1u)
    {
        const int is_hole = (wide_window[value] == 0u) ? 1 : 0;
        spectrum[value] = ((mark_holes != 0) == (is_hole != 0)) ? 1 : 0;
    }

    // Count what the fill actually wrote, before the transform. This separates a bad fill from a bad
    // transform. A wrong answer that is not deterministic is a race or bad memory, and not wrong
    // arithmetic.
    embed_u64 filled = 0u;
    for (embed_word value = 0u; value < bins; value += 1u)
    {
        filled += (embed_u64)spectrum[value];
    }
    if (filled != marked)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] the fill wrote ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)filled), 1u);
        mmgr_line_put(platform_line_out(), " ones where ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), " were expected, so the array was\n");
        mmgr_line_put(platform_line_out(), "      wrong before any transform touched it. Nothing printed.\n");
        platform_cell_released(spectrum, platform_place_g_program_owner);
        return;
    }

    walsh_transform(spectrum, bins, 32u, workers);

    // Parseval over the whole spectrum: the check that binds. An array that is wrong everywhere
    // else can satisfy a bound on one coefficient. It cannot satisfy an identity over the sum.
    //
    // Accumulated in 128 bits. The terms reach the marked count squared, about 2.5e18 at the full
    // domain. Their sum runs to the length times the marked count, about 6.8e18. That fits in 64
    // bits only by a factor of one and a half, and does not fit once the marked count is larger.
    WideSum energy = {0u, 0u};
    embed_i64 largest_seen = 0;
    for (embed_word mask = 0u; mask < bins; mask += 1u)
    {
        const embed_i64 here = (embed_i64)spectrum[mask];
        const embed_i64 size = (here < 0) ? -here : here;
        wide_add(&energy, (embed_u64)(size * size));
        largest_seen = (size > largest_seen) ? size : largest_seen;
    }

    // The length times the marked count, formed by repeated addition into the same wide type. Thus
    // the comparison is between two values built the same way, and neither can wrap past the other.
    WideSum expected_energy = {0u, 0u};
    for (embed_word step = 0u; step < bins; step += 1u)
    {
        wide_add(&expected_energy, marked);
    }

    if ((wide_same(&energy, &expected_energy) == 0) || ((embed_u64)largest_seen > marked))
    {
        mmgr_line_put(platform_line_out(),
                      "\n  [!] the transform does not satisfy Parseval, or a coefficient exceeds the\n");
        mmgr_line_put(platform_line_out(),
                      "      marked count, which is impossible for a zero-one indicator. Largest\n");
        mmgr_line_put(platform_line_out(), "      coefficient ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)((long long)largest_seen));
        mmgr_line_put(platform_line_out(), " against a marked count of ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), ". Nothing printed.\n");
        platform_cell_released(spectrum, platform_place_g_program_owner);
        return;
    }

    if ((embed_u64)spectrum[0] != marked)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] the coefficient at mask zero is ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)((long long)spectrum[0]));
        mmgr_line_put(platform_line_out(), " and the marked count is ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)marked), 1u);
        mmgr_line_put(platform_line_out(), ".\n");
        mmgr_line_put(platform_line_out(),
                      "      Those have to be equal, so the transform is wrong and nothing below\n");
        mmgr_line_put(platform_line_out(), "      it means anything. Not printed.\n");
        platform_cell_released(spectrum, platform_place_g_program_owner);
        return;
    }

    const double subset = (double)hole_total;
    const double population = (double)bins;
    const double deviation = arith_root(subset * (population - subset) / (population - 1.0));

    double worst = 0.0;
    embed_word worst_mask = 0u;
    embed_u64 beyond_five = 0u;
    embed_u64 beyond_six = 0u;

    for (embed_word mask = 1u; mask < bins; mask += 1u)
    {
        const double score = arith_abs((double)spectrum[mask]) / deviation;
        beyond_five += (score > 5.0) ? 1u : 0u;
        beyond_six += (score > 6.0) ? 1u : 0u;
        if (score > worst)
        {
            worst = score;
            worst_mask = mask;
        }
    }

    // The largest of this many standard normals, to first order with its first correction. Not a
    // threshold anybody chose, and the count beside it is what a reader should weigh instead.
    const double logs = 2.0 * arith_log((double)(bins - 1u));
    const double expected_worst =
        arith_root(logs) -
        ((arith_log(arith_log((double)(bins - 1u))) + arith_log(4.0 * 3.14159265358979)) / (2.0 * arith_root(logs)));

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "masks tested, every nonzero one", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)(bins - 1u)), 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "one standard deviation of a coefficient", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(deviation), 1u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "largest coefficient, in deviations", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(worst), 4u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "largest a random arrangement would give", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(expected_worst), 4u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "where the largest sits", 46u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_hex(platform_line_out(), (embed_u64)((unsigned long long)worst_mask), 8u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "coefficients beyond five deviations", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)beyond_five), 14u);
    mmgr_line_put(platform_line_out(), "   expected ");
    mmgr_line_fixed(platform_line_out(), (double)((double)(bins - 1u) * 5.733031e-07), 1u, 10u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "coefficients beyond six deviations", 46u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)beyond_six), 14u);
    mmgr_line_put(platform_line_out(), "   expected ");
    mmgr_line_fixed(platform_line_out(), (double)((double)(bins - 1u) * 1.973175e-09), 4u, 10u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    platform_cell_released(spectrum, platform_place_g_program_owner);
}

/**
 * @brief Prints the deficit profile of one family of windows.
 *
 * @param[in] title   The name of the family.
 * @param[in] counts  All windows laid out end to end [BORROWS].
 * @param[in] windows How many windows.
 * @param[in] bins    Bins per window.
 * @param[in] total   Domain size.
 */
void report_family(const char *title, const embed_u64 *counts, unsigned windows, embed_word bins, embed_u64 total)
{
    const double mean = (double)total / (double)bins;
    // The linearized prediction is an expansion in the relative deviation, which is not small once
    // the mean count approaches one. Below that, the counts are Poisson, and the code sums them so.
    const int sparse = (mean < 8.0) ? 1 : 0;
    // The chi-square statistic behind every deficit has variance twice its degrees of freedom. Thus
    // one window resolves its own deficit to this fraction, and no better.
    const double resolution = arith_root(2.0 / ((double)bins - 1.0));

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put(platform_line_out(), title);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  windows ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(windows), 1u);
    mmgr_line_put(platform_line_out(), ", bins ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)bins), 1u);
    mmgr_line_put(platform_line_out(), ", mean count ");
    mmgr_line_general(platform_line_out(), (double)(mean), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ", one-window resolution ");
    mmgr_line_general(platform_line_out(), (double)(resolution), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " of the deficit\n");
    mmgr_line_put(platform_line_out(), "  prediction: ");
    mmgr_line_put(platform_line_out(), (sparse != 0) ? "Poisson moments, summed here" : "alpha * var(e) / (2 ln 2)");
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "order", 5u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "mean deficit", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "spread", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "-----", 5u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    double average_at[7];

    for (unsigned index = 0u; index < 7u; index += 1u)
    {
        const Order &order = ORDERS[index];
        // the deficit of each window; a family holds at most BYTE_WINDOWS of them
        double per_window[BYTE_WINDOWS] = {0.0};
        double sum = 0.0;

        for (unsigned window = 0u; window < windows; window += 1u)
        {
            per_window[window] = deficit_at(&counts[(embed_word)window * bins], bins, total, order);
            sum += per_window[window];
        }

        const double average = sum / (double)windows;

        // Two passes, about the mean. The one-pass form, mean of squares less square of the mean,
        // subtracts two nearly equal large numbers whenever the windows agree closely. This bench
        // produces exactly that case. The one-pass form lands on either side of zero by instruction
        // choice. One build can print 0, and another can print 8.4e-08 and then a NaN from the
        // square root of a negative, from the same counts. The acceptance test catches that.
        double square_sum = 0.0;
        for (unsigned window = 0u; window < windows; window += 1u)
        {
            const double offset = per_window[window] - average;
            square_sum += offset * offset;
        }
        const double spread = arith_root(square_sum / (double)windows);
        const double predicted =
            (sparse != 0) ? predicted_deficit_sparse(bins, total, order) : predicted_deficit(bins, total, order);
        average_at[index] = average;

        // A prediction that underflows is not a prediction. A division by it would print a ratio
        // that looks like a finding. Say that nothing is there to compare against.
        if (predicted > 1e-300)
        {
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), order.tag, 5u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(average), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(predicted), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(average / predicted), 5u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(spread), 4u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
        else
        {
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), order.tag, 5u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(average), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(predicted), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "--", 12u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(spread), 4u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    // The relation between two orders is the parameter-free part. Every scale factor common to both
    // cancels. Thus a departure from four cannot come from the domain size or the bin count.
    const double at_half = average_at[1];
    const double at_two = average_at[3];

    // A distribution that is exactly flat has no deficit at either order. The ratio of two zeros is
    // not four, and is not a failure to be four. It is nothing, and the code says so.
    if (at_half == 0.0)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  order two over order one half : both deficits are exactly zero, so the\n");
        mmgr_line_put(platform_line_out(), "  ratio is undefined. Exact flatness is the answer, not a ratio.\n");
        return;
    }

    mmgr_line_put(platform_line_out(), "\n  order two over order one half : ");
    mmgr_line_fixed(platform_line_out(), (double)(at_two / at_half), 6u, 0u, EMBED_FALSE);
    if (sparse != 0)
    {
        const double expected =
            predicted_deficit_sparse(bins, total, ORDERS[3]) / predicted_deficit_sparse(bins, total, ORDERS[1]);
        mmgr_line_put(platform_line_out(), "   (Poisson says ");
        mmgr_line_fixed(platform_line_out(), (double)(expected), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), ")\n");
    }
    else
    {
        mmgr_line_put(platform_line_out(), "   (a random function says exactly 4)\n");
    }
}

/**
 * @brief Runs one source over the domain and reports everything read off it.
 *
 * @param[in] name        What to call this source in the output.
 * @param[in] job         Midstate and header tail [BORROWS].
 * @param[in] source      Which function to evaluate.
 * @param[in] domain      How many nonces to enumerate, from zero.
 * @param[in] workers     How many threads.
 * @param[in] phase       Bit offset every window starts at, zero for byte-aligned.
 * @param[in] wide_words  Shared 32-bit-window counters, four to a word, or null to skip that family.
 */
void run_source(const char *name, const Job &job, Source source, embed_u64 domain, unsigned workers, unsigned phase,
                int on_device, embed_atomic_u32 *wide_words)
{
    // The bytes of the words, one counter to a byte, which every read after the count takes
    unsigned char *const wide_window = (unsigned char *)wide_words;
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put(platform_line_out(), name);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    if (wide_window != nullptr)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = (void *)wide_window, .bytes = (embed_word)1u << 32, .val = 0);
    }

    // the counts of every worker merged, in a cell of the temporary tier that the run gives back before it returns
    Counts *const merged_cell = counts_taken(1u);
    if (merged_cell == nullptr)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  [!] the pool cannot meet the counts of this run, so nothing was counted.\n");
        return;
    }
    Counts &merged = *merged_cell;
    bool counted_on_device = false;

#if BENCH_RENYI_HAS_CUDA
    if (on_device != 0)
    {
        RenyiCudaJob device_job;
        for (unsigned word = 0u; word < SHA256_STATE_WORDS; word += 1u)
        {
            device_job.midstate[word] = job.midstate.word[word];
        }
        device_job.merkle_root_tail = job.merkle_root_tail;
        device_job.ntime = job.ntime;
        device_job.nbits = job.nbits;

        // The device fills the same three histograms that the host threads would, and only those.
        // The host code itself reads them for every deficit, prediction and control below.
        if (renyi_cuda_count(&device_job, (int)source, domain, phase, merged.byte_window, merged.word_window,
                             merged.leading_zero, (unsigned char *)wide_window) == 0)
        {
            mmgr_line_put(platform_line_out(), "\n  [!] the device refused this run, so nothing was counted.\n");
            platform_cell_released(merged_cell, platform_place_g_program_owner);
            return;
        }
        counted_on_device = true;
    }
#endif

    if (!counted_on_device)
    {
        const unsigned counters = workers;
        // the counts of each worker, in a cell of the temporary tier that the merge gives back
        Counts *const parts = counts_taken(counters);
        if (parts == nullptr)
        {
            mmgr_line_put(platform_line_out(), "\n  [!] the pool cannot meet the counts of ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(counters), 1u);
            mmgr_line_put(platform_line_out(), " workers, so nothing was counted.\n");
            platform_cell_released(merged_cell, platform_place_g_program_owner);
            return;
        }
        CountShares shares = {&job, source, domain, phase, counters, parts, wide_words};

        bench_jobs_run(
            [](void *context, unsigned worker) {
                const CountShares *const count_shares = (const CountShares *)context;
                const embed_u64 share = count_shares->domain / count_shares->counters;
                const embed_u64 first = (embed_u64)worker * share;
                const embed_u64 count =
                    (worker + 1u == count_shares->counters) ? (count_shares->domain - first) : share;
                count_range(*count_shares->job, count_shares->source, first, count, count_shares->phase,
                            &count_shares->parts[worker], count_shares->wide_words);
            },
            &shares, counters, counters);

        for (unsigned worker = 0u; worker < counters; worker += 1u)
        {
            for (embed_word slot = 0u; slot < (embed_word)BYTE_WINDOWS * BYTE_BINS; slot += 1u)
            {
                merged.byte_window[slot] += parts[worker].byte_window[slot];
            }
            for (embed_word slot = 0u; slot < (embed_word)WORD_WINDOWS * WORD_BINS; slot += 1u)
            {
                merged.word_window[slot] += parts[worker].word_window[slot];
            }
            for (unsigned bit = 0u; bit <= 256u; bit += 1u)
            {
                merged.leading_zero[bit] += parts[worker].leading_zero[bit];
            }
        }
        platform_cell_released(parts, platform_place_g_program_owner);
    }

    // From here down there is one reporting path, whichever arm did the counting. A device that
    // also computed its own deficits would be failure mode fifteen by construction.
    report_family("byte windows, all 32 positions", merged.byte_window, BYTE_WINDOWS, BYTE_BINS, domain);
    report_family("sixteen-bit windows, all 16 positions", merged.word_window, WORD_WINDOWS, WORD_BINS, domain);

    if (wide_window != nullptr)
    {
        // The 32-bit window over a 2^32 domain is the only place where a bin can be empty. For that
        // reason alone, it is worth the four gigabytes that it costs.
        const embed_word bins = (embed_word)1u << 32;
        // One pass over four gigabytes reduces the whole window to how many bins carry each count.
        // Counts here are Poisson about a mean of one. Thus only about a dozen distinct values ever
        // occur, and every statistic below is a sum over those, and not over the bins. A scan of
        // the bins once per order costs seven passes of transcendentals over 2^32. It takes hours
        // to produce the same numbers.
        const unsigned spectrum_span = 256u;
        embed_u64 spectrum[256] = {0u};
        for (embed_word bin = 0u; bin < bins; bin += 1u)
        {
            const unsigned count = wide_window[bin];
            spectrum[(count < (spectrum_span - 1u)) ? count : (spectrum_span - 1u)] += 1u;
        }
        if (spectrum[spectrum_span - 1u] != 0u)
        {
            // The last bucket is a catch-all, and its members lose their counts. Thus every statistic
            // below would be wrong by an unknown amount. Say so, and do not print them.
            mmgr_line_put(platform_line_out(), "\n  [!] ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)spectrum[spectrum_span - 1u]), 1u);
            mmgr_line_put(platform_line_out(), " bins carry ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(spectrum_span - 1u), 1u);
            mmgr_line_put(platform_line_out(), " or more preimages, which the spectrum cannot\n");
            mmgr_line_put(platform_line_out(),
                          "      represent. The figures below would be wrong and are not printed.\n");
            platform_cell_released(merged_cell, platform_place_g_program_owner);
            return;
        }

        mmgr_line_put(platform_line_out(), "\n  32-bit window at digest bytes 0 to 3, preimage counts\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "count", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "bins observed", 20u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "Poisson predicts", 20u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "ratio", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "------", 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), "\n");

        const double mean = (double)domain / (double)bins;
        long double weight = arith_exp(-(long double)mean);
        for (unsigned count = 0u; count < 8u; count += 1u)
        {
            if (count > 0u)
            {
                weight *= (long double)mean / (long double)count;
            }
            const double predicted = (double)weight * (double)bins;
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(count), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)spectrum[count]), 20u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(predicted), 6u, 20u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)((double)spectrum[count] / predicted), 6u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        mmgr_line_put(platform_line_out(), "\n  values never reached : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)spectrum[0]), 1u);
        mmgr_line_put(platform_line_out(), " of ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)bins), 1u);
        mmgr_line_put(platform_line_out(), ", a fraction of ");
        mmgr_line_fixed(platform_line_out(), (double)((double)spectrum[0] / (double)bins), 9u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  a random function is unreachable on 1/e = ");
        mmgr_line_fixed(platform_line_out(), (double)(arith_exp(-1.0)), 9u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " of its range\n");

        mmgr_line_put(platform_line_out(), "\n  Renyi profile of that window\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "order", 5u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "deficit", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "Poisson", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "ratio", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "-----", 5u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        embed_word occupied = 0u;
        embed_u64 largest = 0u;
        for (unsigned count = 1u; count < spectrum_span; count += 1u)
        {
            occupied += (embed_word)spectrum[count];
            largest = (spectrum[count] != 0u) ? (embed_u64)count : largest;
        }

        for (unsigned index = 0u; index < 7u; index += 1u)
        {
            const Order &order = ORDERS[index];
            long double accumulated = 0.0L;

            for (unsigned count = 0u; count < spectrum_span; count += 1u)
            {
                if ((spectrum[count] == 0u) || (order.is_support != 0) || (order.is_peak != 0))
                {
                    continue;
                }
                const long double deviation = ((long double)count - (long double)mean) / (long double)mean;
                accumulated += (long double)spectrum[count] * deficit_term(order, deviation, (count == 0u) ? 1 : 0);
            }

            double measured;
            if (order.is_support != 0)
            {
                measured = -(arith_log((double)occupied / (double)bins) / arith_log(2.0));
            }
            else if (order.is_peak != 0)
            {
                measured = (arith_log((double)largest / mean) / arith_log(2.0));
            }
            else if (order.alpha == 1.0)
            {
                measured = (double)(accumulated / (long double)bins / arith_log(2.0L));
            }
            else
            {
                measured = (double)(arith_log1p(accumulated / (long double)bins) / arith_log(2.0L) /
                                    (long double)(order.alpha - 1.0));
            }

            const double predicted = predicted_deficit_sparse(bins, domain, order);
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), order.tag, 5u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(measured), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_general(platform_line_out(), (double)(predicted), 9u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(measured / predicted), 6u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        // -------------------------------------------------------------------------------------
        // The arrangement, to which every number above is blind by construction.
        //
        // From the ledger of the anchor sift: histogram quantities are permutation invariant. Thus
        // they describe the maximum entropy case, and are free. Every figure printed above is a
        // function of the count multiset alone: all seven Renyi orders, the balance, the count of
        // holes. A shuffle of which value carries which count leaves every one exactly unchanged.
        //
        // That is not a weakness of the estimator. It is the nature of those quantities. They
        // cannot see where the holes sit.
        //
        // The arrangement remains. The permutation null deletes exactly it, and keeps exactly the
        // histogram. Thus it is the right null: the data with one property removed, and not a model
        // that could be false.
        //
        // The statistic is the Walsh spectrum of the hole indicator. A hole set with no linear
        // structure has every non-trivial Walsh coefficient at zero within sample noise. The pass
        // accumulates byte-pair histograms, then transforms them. That tests every mask that fits in
        // any two bytes, 393,210 of them, in full, and not by sample.
        // -------------------------------------------------------------------------------------
        {
            const unsigned PAIR_COUNT = 6u;
            const unsigned PAIR_BINS = 65536u;
            const unsigned PAIR_LEFT[6] = {0u, 0u, 0u, 1u, 1u, 2u};
            const unsigned PAIR_RIGHT[6] = {1u, 2u, 3u, 2u, 3u, 3u};

            // the counts of each pair of bytes, static for their size; one run reads them at a time
            static embed_i64 pair_counts[(embed_word)6u * 65536u];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = pair_counts, .bytes = EMBED_SIZEOF(pair_counts), .val = 0);
            embed_u64 hole_total = 0u;

            for (embed_word bin = 0u; bin < bins; bin += 1u)
            {
                if (wide_window[bin] != 0u)
                {
                    continue;
                }
                hole_total += 1u;
                const unsigned byte[4] = {(unsigned)((bin >> 24) & 0xffu), (unsigned)((bin >> 16) & 0xffu),
                                          (unsigned)((bin >> 8) & 0xffu), (unsigned)(bin & 0xffu)};
                for (unsigned pair = 0u; pair < PAIR_COUNT; pair += 1u)
                {
                    const unsigned key = (byte[PAIR_LEFT[pair]] << 8) | byte[PAIR_RIGHT[pair]];
                    pair_counts[((embed_word)pair * PAIR_BINS) + key] += 1;
                }
            }

            // A random subset of size H drawn from N values, read against a balanced sign
            // pattern, gives a coefficient of mean zero and this variance. The code fits nothing.
            const double subset = (double)hole_total;
            const double population = (double)bins;
            const double deviation = arith_root(subset * (population - subset) / (population - 1.0));

            double worst = 0.0;
            unsigned worst_pair = 0u;
            unsigned worst_mask = 0u;
            unsigned beyond_five = 0u;
            unsigned tested = 0u;

            for (unsigned pair = 0u; pair < PAIR_COUNT; pair += 1u)
            {
                embed_i64 *const row = &pair_counts[(embed_word)pair * PAIR_BINS];
                // Fast Walsh-Hadamard in place. Afterwards row[m] is the sum over values of the
                // hole indicator times minus one to the parity of value and m.
                for (unsigned span = 1u; span < PAIR_BINS; span <<= 1)
                {
                    for (unsigned start = 0u; start < PAIR_BINS; start += (span << 1))
                    {
                        for (unsigned step = start; step < (start + span); step += 1u)
                        {
                            const embed_i64 low = row[step];
                            const embed_i64 high = row[step + span];
                            row[step] = low + high;
                            row[step + span] = low - high;
                        }
                    }
                }

                for (unsigned mask = 1u; mask < PAIR_BINS; mask += 1u)
                {
                    const double score = arith_abs((double)row[mask]) / deviation;
                    tested += 1u;
                    beyond_five += (score > 5.0) ? 1u : 0u;
                    if (score > worst)
                    {
                        worst = score;
                        worst_pair = pair;
                        worst_mask = mask;
                    }
                }
            }

            mmgr_line_put(platform_line_out(), "\n  The arrangement of the holes, which nothing above can see\n");
            mmgr_line_put(platform_line_out(), "\n  Every figure above is a function of the count multiset alone, a\n");
            mmgr_line_put(platform_line_out(),
                          "  permutation of which value carries which count leaves all of them exactly\n");
            mmgr_line_put(platform_line_out(),
                          "  unchanged. Where the holes sit is a separate question and this is it.\n");
            mmgr_line_put(platform_line_out(), "\n  ");
            mmgr_line_put_columns(platform_line_out(), "holes in the arrangement", 46u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)hole_total), 14u);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "one standard deviation of a coefficient", 46u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(deviation), 1u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "masks tested, every one in any two bytes", 46u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(tested), 14u);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "largest coefficient, in deviations", 46u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(worst), 4u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "coefficients beyond five deviations", 46u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(beyond_five), 14u);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "where the largest sits", 46u);
            mmgr_line_put(platform_line_out(), "   bytes ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(PAIR_LEFT[worst_pair]), 1u);
            mmgr_line_put(platform_line_out(), ",");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(PAIR_RIGHT[worst_pair]), 1u);
            mmgr_line_put(platform_line_out(), " mask ");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(worst_mask), 4u);
            mmgr_line_put(platform_line_out(), "\n");
            // -------------------------------------------------------------------------------
            // A look at the holes, and not only a test of them.
            //
            // A billion and a half is a set small enough to walk. The Walsh test above asks one
            // question of it, and only about masks confined to two bytes: 393,210 of the 4.29
            // billion masks. These questions need no mask at all: how far apart consecutive holes
            // sit, and how long the runs get. Both have exact predictions, and neither is a linear
            // statistic. A structure invisible to a Walsh coefficient can still show here.
            //
            // From the corpus audit posit: a read of the output finds problems, and a statistic
            // that leaves its range does not.
            // -------------------------------------------------------------------------------
            {
                const double rate = (double)hole_total / (double)bins;
                embed_u64 gap_histogram[24];
                EMBED_CALL(memor.set, MemoriaCfg, .dst = gap_histogram, .bytes = EMBED_SIZEOF(gap_histogram), .val = 0);

                embed_u64 previous = 0u;
                int seen_one = 0;
                embed_u64 longest_hole_run = 0u;
                embed_u64 longest_gap_run = 0u;
                embed_u64 current_hole_run = 0u;
                embed_u64 current_gap_run = 0u;
                embed_u32 first_holes[8];
                unsigned first_seen = 0u;

                for (embed_word bin = 0u; bin < bins; bin += 1u)
                {
                    const int is_hole = (wide_window[bin] == 0u) ? 1 : 0;

                    if (is_hole != 0)
                    {
                        current_hole_run += 1u;
                        current_gap_run = 0u;
                        longest_hole_run = (current_hole_run > longest_hole_run) ? current_hole_run : longest_hole_run;
                        if (first_seen < 8u)
                        {
                            first_holes[first_seen] = (embed_u32)bin;
                            first_seen += 1u;
                        }
                        if (seen_one != 0)
                        {
                            const embed_u64 gap = (embed_u64)bin - previous;
                            unsigned slot = 0u;
                            while (((gap >> slot) > 1u) && (slot < 23u))
                            {
                                slot += 1u;
                            }
                            gap_histogram[slot] += 1u;
                        }
                        previous = (embed_u64)bin;
                        seen_one = 1;
                    }
                    else
                    {
                        current_gap_run += 1u;
                        current_hole_run = 0u;
                        longest_gap_run = (current_gap_run > longest_gap_run) ? current_gap_run : longest_gap_run;
                    }
                }

                mmgr_line_put(platform_line_out(),
                              "\n  Walking the holes in value order, which needs no mask at all\n");
                mmgr_line_put(platform_line_out(), "\n  Gaps between consecutive holes. A hole rate of ");
                mmgr_line_fixed(platform_line_out(), (double)(rate), 6u, 0u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " scattered at\n");
                mmgr_line_put(platform_line_out(),
                              "  random gives geometric gaps, so each bucket has an exact expectation.\n");
                mmgr_line_put(platform_line_out(), "\n  ");
                mmgr_line_put_right(platform_line_out(), "gap", 10u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "observed", 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "expected", 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "ratio", 12u);
                mmgr_line_put(platform_line_out(), "\n");
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_right(platform_line_out(), "----------", 10u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "------------", 12u);
                mmgr_line_put(platform_line_out(), "\n");

                for (unsigned slot = 0u; slot < 12u; slot += 1u)
                {
                    // A gap lands in bucket `slot` when it is at least 2^`slot` and below 2^(`slot`+1).
                    const double low = arith_pow(2.0, (double)slot);
                    const double high = arith_pow(2.0, (double)slot + 1.0);
                    const double expected =
                        (double)hole_total * (arith_pow(1.0 - rate, low - 1.0) - arith_pow(1.0 - rate, high - 1.0));
                    mmgr_line_put(platform_line_out(), "  ");
                    mmgr_line_fixed(platform_line_out(), (double)(low), 0u, 10u, EMBED_FALSE);
                    mmgr_line_put(platform_line_out(), " ");
                    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)gap_histogram[slot]),
                                              20u);
                    mmgr_line_put(platform_line_out(), " ");
                    mmgr_line_general(platform_line_out(), (double)(expected), 6u, 20u, EMBED_FALSE);
                    mmgr_line_put(platform_line_out(), " ");
                    mmgr_line_fixed(platform_line_out(),
                                    (double)((expected > 0.0) ? ((double)gap_histogram[slot] / expected) : 0.0), 6u,
                                    12u, EMBED_FALSE);
                    mmgr_line_put(platform_line_out(), "\n");
                }

                // Runs are the other non-linear reading, and the prediction is exact. The longest
                // run of k independent events of probability p over n trials sits near
                // log(n(1-p)) / log(1/p).
                const double hole_run_expected = arith_log((double)bins * (1.0 - rate)) / arith_log(1.0 / rate);
                const double gap_run_expected = arith_log((double)bins * rate) / arith_log(1.0 / (1.0 - rate));

                mmgr_line_put(platform_line_out(), "\n  ");
                mmgr_line_put_columns(platform_line_out(), "longest run of holes", 40u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)longest_hole_run), 12u);
                mmgr_line_put(platform_line_out(), "   expected ");
                mmgr_line_fixed(platform_line_out(), (double)(hole_run_expected), 2u, 8u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), "\n");
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_columns(platform_line_out(), "longest run of reached values", 40u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)longest_gap_run), 12u);
                mmgr_line_put(platform_line_out(), "   expected ");
                mmgr_line_fixed(platform_line_out(), (double)(gap_run_expected), 2u, 8u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), "\n");

                mmgr_line_put(platform_line_out(), "\n  the first eight holes, printed instead of summarised :");
                for (unsigned at = 0u; at < first_seen; at += 1u)
                {
                    mmgr_line_put(platform_line_out(), " ");
                    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(first_holes[at]), 8u);
                }
                mmgr_line_put(platform_line_out(), "\n");
            }

            // -------------------------------------------------------------------------------
            // How the counts flow around a hole.
            //
            // A hole has no preimages. Thus nothing flows into it, by definition. Its neighbors do,
            // and the question is whether they know about it. Take the count field c(v) on the
            // 32-bit cube. Ask, for every single-bit direction, whether c(v) tells you anything
            // about c(v xor d). Under a random function, it tells you nothing, and the correlation
            // is zero in all thirty-two directions.
            //
            // This uses the whole count, and not the hole indicator. Thus it sees a value with six
            // preimages beside one with none, which the indicator flattens away. It is also not a
            // linear statistic of the indicator. Thus it is not the Walsh test under another name.
            //
            // The pass works in blocks. Thus both members of every pair are resident. A read of the
            // array as 2^16 blocks of 2^16 bytes puts a direction below 2^16 inside one block. It
            // puts a direction at or above 2^16 between block b and block b xor (d >> 16), at the
            // same offset. Either way, two 64 KB blocks are in cache, and no access is a random
            // access to four gigabytes.
            // -------------------------------------------------------------------------------
            {
                const unsigned BLOCK_BITS = 16u;
                const embed_word block_span = (embed_word)1u << BLOCK_BITS;
                const embed_word block_count = bins >> BLOCK_BITS;

                double mean_count = 0.0;
                double mean_square = 0.0;
                for (unsigned count = 0u; count < spectrum_span; count += 1u)
                {
                    const double share = (double)spectrum[count] / (double)bins;
                    mean_count += share * (double)count;
                    mean_square += share * (double)count * (double)count;
                }
                const double variance = mean_square - (mean_count * mean_count);

                mmgr_line_put(platform_line_out(),
                              "\n  How the counts flow around a hole, in every single-bit direction\n");
                mmgr_line_put(platform_line_out(), "\n  c(v) against c(v xor d) over all ");
                mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)bins), 1u);
                mmgr_line_put(platform_line_out(), " values, using the whole count\n");
                mmgr_line_put(platform_line_out(),
                              "  instead of the hole indicator. A random function correlates at zero\n");
                mmgr_line_put(platform_line_out(), "  in every direction. Mean count ");
                mmgr_line_fixed(platform_line_out(), (double)(mean_count), 6u, 0u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), ", variance ");
                mmgr_line_fixed(platform_line_out(), (double)(variance), 6u, 0u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), ".\n");
                mmgr_line_put(platform_line_out(), "\n  ");
                mmgr_line_put_right(platform_line_out(), "direction", 10u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "correlation", 18u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "in sigma", 14u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "verdict", 14u);
                mmgr_line_put(platform_line_out(), "\n");
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_right(platform_line_out(), "----------", 10u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "------------------", 18u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "--------------", 14u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "--------------", 14u);
                mmgr_line_put(platform_line_out(), "\n");

                // The pass counts each pair once from each end. Thus the estimator sees 2^32 pairs,
                // and its standard error is one over the square root of that.
                const double error = 1.0 / arith_root((double)bins);
                double worst_flow = 0.0;
                unsigned worst_direction = 0u;

                // Accumulated in integers. A count is under 256, and a product is under 65536. 2^32
                // of them cannot exceed 2^48. Thus a uint64 holds the sum exactly, and this
                // statistic has no rounding anywhere. Floating point here would be both slower and
                // less exact.
                embed_u64 joint_by_direction[32] = {0u};
                {
                    const unsigned flow_workers = (workers < 32u) ? workers : 32u;
                    FlowShares shares = {wide_window, block_count, block_span, joint_by_direction, flow_workers};
                    bench_jobs_run(
                        [](void *context, unsigned slice) {
                            const FlowShares *const flow = (const FlowShares *)context;
                            const unsigned char *const wide_window = flow->wide_window;
                            const embed_word block_count = flow->block_count;
                            const embed_word block_span = flow->block_span;
                            for (unsigned bit = slice; bit < 32u; bit += flow->flow_workers)
                            {
                                const embed_u64 direction = (embed_u64)1u << bit;
                                embed_u64 joint = 0u;

                                for (embed_word block = 0u; block < block_count; block += 1u)
                                {
                                    const embed_word partner =
                                        (bit < BLOCK_BITS) ? block : (block ^ (direction >> BLOCK_BITS));
                                    const embed_word left_base = block << BLOCK_BITS;
                                    const embed_word right_base = partner << BLOCK_BITS;

                                    for (embed_word offset = 0u; offset < block_span; offset += 1u)
                                    {
                                        const embed_word mate =
                                            (bit < BLOCK_BITS) ? (offset ^ (embed_word)direction) : offset;
                                        joint += (embed_u64)wide_window[left_base + offset] *
                                                 (embed_u64)wide_window[right_base + mate];
                                    }
                                }
                                flow->joint_by_direction[bit] = joint;
                            }
                        },
                        &shares, flow_workers, flow_workers);
                }

                for (unsigned bit = 0u; bit < 32u; bit += 1u)
                {
                    const embed_u64 direction = (embed_u64)1u << bit;
                    const double correlation =
                        (variance > 0.0)
                            ? (((double)joint_by_direction[bit] / (double)bins) - (mean_count * mean_count)) / variance
                            : 0.0;
                    const double sigma = correlation / error;
                    if (arith_abs(sigma) > arith_abs(worst_flow))
                    {
                        worst_flow = sigma;
                        worst_direction = bit;
                    }

                    if ((bit < 4u) || (arith_abs(sigma) > 4.0))
                    {
                        mmgr_line_put(platform_line_out(), "  ");
                        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)direction), 10u);
                        mmgr_line_put(platform_line_out(), " ");
                        mmgr_line_fixed(platform_line_out(), (double)(correlation), 9u, 18u, EMBED_FALSE);
                        mmgr_line_put(platform_line_out(), " ");
                        mmgr_line_fixed(platform_line_out(), (double)(sigma), 3u, 14u, EMBED_FALSE);
                        mmgr_line_put(platform_line_out(), " ");
                        mmgr_line_put_right(platform_line_out(), (arith_abs(sigma) > 4.0) ? "LOOK" : "flat", 14u);
                        mmgr_line_put(platform_line_out(), "\n");
                    }
                }

                mmgr_line_put(platform_line_out(), "\n  ");
                mmgr_line_put_columns(platform_line_out(), "strongest of the 32 directions", 44u);
                mmgr_line_put(platform_line_out(), " bit ");
                mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_direction), 1u);
                mmgr_line_put(platform_line_out(), " at ");
                mmgr_line_fixed(platform_line_out(), (double)(worst_flow), 3u, 0u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " sigma\n");
                mmgr_line_put(platform_line_out(), "  The largest of 32 standard normals sits near 2.2, a reading\n");
                mmgr_line_put(platform_line_out(),
                              "  under about 3 is the absence of flow instead of a failure to look.\n");
                mmgr_line_put(platform_line_out(),
                              "  Directions are printed only where they are the first four or where\n");
                mmgr_line_put(platform_line_out(),
                              "  they exceed four sigma, an empty middle means every one was flat.\n");
            }

            mmgr_line_put(platform_line_out(), "\n  The largest of ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(tested), 1u);
            mmgr_line_put(platform_line_out(), " independent standard normals sits near 4.6, a\n");
            mmgr_line_put(platform_line_out(),
                          "  reading below about 5 is the absence of linear structure and not a\n");
            mmgr_line_put(platform_line_out(),
                          "  failure to look. This runs on the control as well, and the control is\n");
            mmgr_line_put(platform_line_out(), "  what says which of those two it is.\n");

            report_full_spectrum(wide_window, bins, hole_total, workers);
        }

        mmgr_line_put(platform_line_out(), "\n  Arikan: expected guesses at most (2^H_{1/2} + 1)/2, so the measured\n");
        mmgr_line_put(platform_line_out(), "  order one half deficit is worth a factor of ");
        mmgr_line_fixed(platform_line_out(),
                        (double)(arith_pow(2.0,
                                           [&]() {
                                               // ORDERS[1] is order one half. The code goes through deficit_term, and
                                               // does not write the sum again. A second copy of the same arithmetic can
                                               // put a wrong Shannon figure in the table above.
                                               long double accumulated = 0.0L;
                                               for (unsigned count = 0u; count < spectrum_span; count += 1u)
                                               {
                                                   if (spectrum[count] == 0u)
                                                   {
                                                       continue;
                                                   }
                                                   const long double deviation =
                                                       ((long double)count - (long double)mean) / (long double)mean;
                                                   accumulated +=
                                                       (long double)spectrum[count] *
                                                       deficit_term(ORDERS[1], deviation, (count == 0u) ? 1 : 0);
                                               }
                                               return (double)(arith_log1p(accumulated / (long double)bins) /
                                                               arith_log(2.0L) / -0.5L);
                                           }())),
                        6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " off a blind search of\n");
        mmgr_line_put(platform_line_out(),
                      "  this window's output. That is the whole of what the non-uniformity buys,\n");
        mmgr_line_put(platform_line_out(),
                      "  and it buys it against guessing the output, which is not what mining does.\n");
    }

    // The statistic that the pool actually reads. Over a whole nonce range, this is complete. Thus
    // the comparison is against the exact binomial mean, and not against a sample of it.
    mmgr_line_put(platform_line_out(), "\n  leading zero bits, protocol order, over the whole enumerated domain\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "bits", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "nonces at least", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "expected", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    embed_u64 at_least = 0u;
    for (unsigned bits = 68u; bits >= 20u; bits -= 4u)
    {
        at_least = 0u;
        for (unsigned found = bits; found <= 256u; found += 1u)
        {
            at_least += merged.leading_zero[found];
        }
        const double expected = (double)domain * arith_pow(2.0, -(double)bits);
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(bits), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)at_least), 20u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_general(platform_line_out(), (double)(expected), 6u, 20u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_general(platform_line_out(), (double)((double)at_least / expected), 6u, 12u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    if (source == SOURCE_SHA256D)
    {
        unsigned deepest = 0u;
        for (unsigned found = 0u; found <= 256u; found += 1u)
        {
            if (merged.leading_zero[found] != 0u)
            {
                deepest = found;
            }
        }
        mmgr_line_put(platform_line_out(), "\n  deepest nonce in the whole domain : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(deepest), 1u);
        mmgr_line_put(platform_line_out(), " leading zero bits\n");
        mmgr_line_put(platform_line_out(),
                      "\n  That is not a fluctuation and the ratio column above should not be read\n");
        mmgr_line_put(platform_line_out(),
                      "  as one. This is block 125552's own header, so its own solved nonce is in\n");
        mmgr_line_put(platform_line_out(),
                      "  the domain being enumerated, and a run over every nonce is guaranteed to\n");
        mmgr_line_put(platform_line_out(), "  find it. The block's published hash carries 64 leading zero bits, a\n");
        mmgr_line_put(platform_line_out(), "  deepest of ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(deepest), 1u);
        mmgr_line_put(platform_line_out(), " is the pipeline rediscovering a known 2011 answer from the\n");
        mmgr_line_put(platform_line_out(),
                      "  header alone. It is the strongest external check available here, and it\n");
        mmgr_line_put(platform_line_out(), "  is worth more than the rows below it, which are ordinary statistics.\n");
    }
    platform_cell_released(merged_cell, platform_place_g_program_owner);
}

} // namespace

/**
 * @brief The pool of the program. It holds the 32-bit window of four gigabytes and the full spectrum of sixteen. The
 *        counts of the workers and the room of the self test go beside them.
 */
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 35u;
}

int program_main(int argc, char **argv)
{
    const unsigned domain_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 32u;
    const int with_holes = (argc > 2) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[2]) : 1;
    const int with_controls = (argc > 3) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[3]) : 7;
    // The bit where every window starts. Nothing tells a detector where the units begin. A slice of
    // the right width at the wrong offset splits every unit across two symbols. Thus eight phases
    // are eight different symbol choices on the same digest.
    const unsigned phase =
        (argc > 4) ? ((unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[4]) & 7u) : 0u;
    const embed_u64 domain = (embed_u64)1u << domain_bits;
    // This machine runs a desktop while a bench runs on it. Thus the bench takes the remainder, and
    // not everything but one core. bench_load_limit.h says why one spare core is not enough.
    bench_lower_priority();
    const unsigned workers =
        bench_worker_count((argc > 5) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[5]) : 0u);
    int on_device = (argc > 6) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[6]) : 0;

#if BENCH_RENYI_HAS_CUDA
    char device_text[256];
    if ((on_device != 0) && (renyi_cuda_available(device_text, EMBED_SIZEOF(device_text)) == 0))
    {
        mmgr_line_put(platform_line_out(), "\n  [!] no usable device, falling back to the host.\n");
        on_device = 0;
    }
#else
    if (on_device != 0)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] this binary was built without the device arm, using the host.\n");
        on_device = 0;
    }
#endif

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The Renyi order axis, over the whole nonce domain\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Every entropy in this workbook so far has been order two, because a collision\n");
    mmgr_line_put(platform_line_out(),
                  "  counter is what was to hand. Order is an axis and it has never been swept.\n");
    mmgr_line_put(platform_line_out(), "\n  order 0    counts values that never occur          the holes\n");
    mmgr_line_put(platform_line_out(), "  order 1/2  governs guessing, by Arikan's bound      the cost of search\n");
    mmgr_line_put(platform_line_out(), "  order 1    Shannon\n");
    mmgr_line_put(platform_line_out(),
                  "  order 2    collision probability                    everything measured so far\n");
    mmgr_line_put(platform_line_out(), "  order inf  the single most over-represented value   the largest bump\n");
    mmgr_line_put(platform_line_out(), "\n  Domain: 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(domain_bits), 1u);
    mmgr_line_put(platform_line_out(), " nonces of one real header, enumerated instead of sampled.\n");
    mmgr_line_put(platform_line_out(),
                  "  Function: whole SHA256d over all eighty bytes. A window is a readout of the\n");
    mmgr_line_put(platform_line_out(), "  whole 256-bit digest, never a truncation of the computation.\n");
    mmgr_line_put(platform_line_out(), "  Threads: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(workers), 1u);
    mmgr_line_put(platform_line_out(), ".\n");
#if BENCH_RENYI_HAS_CUDA
    if (on_device != 0)
    {
        mmgr_line_put(platform_line_out(), "  Counting on the device: ");
        mmgr_line_put(platform_line_out(), device_text);
        mmgr_line_put(platform_line_out(), ". Every statistic below is still the host's own\n");
        mmgr_line_put(platform_line_out(), "  code reading the same three histograms, computed once.\n");
    }
#endif
    mmgr_line_put(platform_line_out(), "  Window phase: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(phase), 1u);
    mmgr_line_put(platform_line_out(), ". Every window starts ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(phase), 1u);
    mmgr_line_put(platform_line_out(), " bits into the digest, which is a\n");
    mmgr_line_put(platform_line_out(),
                  "  different symbolisation of the same 256 bits instead of a different read of\n");
    mmgr_line_put(platform_line_out(),
                  "  the same one. Eight phases exist and only phase zero has ever been looked at.\n");

    // Block 125552 by default: the header that this tree validates against. Real, and a known
    // answer. The caller can supply a different one as 160 hex characters. The conservation check
    // needs that. One header is one corpus. A quantity that does not conserve across headers is a
    // fact about that header.
    embed_u8 header[BITCOIN_HEADER_BYTES] = {
        0x01, 0x00, 0x00, 0x00, 0x81, 0xcd, 0x02, 0xab, 0x7e, 0x56, 0x9e, 0x8b, 0xcd, 0x93, 0x17, 0xe2,
        0xfe, 0x99, 0xf2, 0xde, 0x44, 0xd4, 0x9a, 0xb2, 0xb8, 0x85, 0x1b, 0xa4, 0xa3, 0x08, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xe3, 0x20, 0xb6, 0xc2, 0xff, 0xfc, 0x8d, 0x75, 0x04, 0x23, 0xdb, 0x8b,
        0x1e, 0xb9, 0x42, 0xae, 0x71, 0x0e, 0x95, 0x1e, 0xd7, 0x97, 0xf7, 0xaf, 0xfc, 0x88, 0x92, 0xb0,
        0xf1, 0xfc, 0x12, 0x2b, 0xc7, 0xf5, 0xd7, 0x4d, 0xf2, 0xb9, 0x44, 0x1a, 0x42, 0xa1, 0x46, 0x95};

    if (argc > 7)
    {
        const char *const supplied = argv[7];
        // the length of the supplied header, with no bound but its terminator
        const embed_word given = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = supplied, .cap = ~(embed_word)0);
        if (given != ((embed_word)BITCOIN_HEADER_BYTES * 2u))
        {
            mmgr_line_put(platform_line_out(), "\n  [!] a supplied header must be exactly ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(BITCOIN_HEADER_BYTES * 2u), 1u);
            mmgr_line_put(platform_line_out(), " hex characters, not ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(given), 1u);
            mmgr_line_put(platform_line_out(), ".\n");
            return 1;
        }
        for (unsigned at = 0u; at < BITCOIN_HEADER_BYTES; at += 1u)
        {
            unsigned value = 0u;
            for (unsigned half = 0u; half < 2u; half += 1u)
            {
                const char digit = supplied[(at * 2u) + half];
                const unsigned nibble =
                    (digit >= '0' && digit <= '9')
                        ? (unsigned)(digit - '0')
                        : ((digit >= 'a' && digit <= 'f')
                               ? (unsigned)(digit - 'a' + 10)
                               : ((digit >= 'A' && digit <= 'F') ? (unsigned)(digit - 'A' + 10) : 16u));
                if (nibble > 15u)
                {
                    mmgr_line_put(platform_line_out(), "\n  [!] '");
                    mmgr_line_ch(platform_line_out(), (char)(digit));
                    mmgr_line_put(platform_line_out(), "' is not a hex digit.\n");
                    return 1;
                }
                value = (value << 4) | nibble;
            }
            header[at] = (embed_u8)value;
        }
        mmgr_line_put(platform_line_out(), "  Header: supplied, ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(BITCOIN_HEADER_BYTES), 1u);
        mmgr_line_put(platform_line_out(), " bytes read from the command line.\n");
    }
    else
    {
        mmgr_line_put(platform_line_out(), "  Header: block 125552, the tree's own known answer.\n");
    }

    Job job;
    sha256_header_midstate(&job.midstate, header);
    job.merkle_root_tail = ((embed_u32)header[64] << 24) | ((embed_u32)header[65] << 16) |
                           ((embed_u32)header[66] << 8) | (embed_u32)header[67];
    job.ntime = ((embed_u32)header[68] << 24) | ((embed_u32)header[69] << 16) | ((embed_u32)header[70] << 8) |
                (embed_u32)header[71];
    job.nbits = ((embed_u32)header[72] << 24) | ((embed_u32)header[73] << 16) | ((embed_u32)header[74] << 8) |
                (embed_u32)header[75];

    embed_atomic_u32 *wide_window = nullptr;
    if ((with_holes != 0) && (domain_bits >= 24u))
    {
        // 2^30 words, four byte counters to each word, one counter to each 32-bit value
        wide_window = (embed_atomic_u32 *)platform_cell_taken((unsigned long long)EMBED_SIZEOF(embed_atomic_u32) << 30u,
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (wide_window == nullptr)
        {
            mmgr_line_put(platform_line_out(), "\n  [!] four gigabytes unavailable, the 32-bit window is skipped\n");
        }
    }

    // A bitmask instead of a flag, a long run need not repeat a control already recorded at
    // this domain. One is the fixed digest, two the balanced one, four the pseudorandom one.
    if ((with_controls & 1) != 0)
    {
        run_source("Control one: a fixed digest, one occupied bin per window at any domain size", job, SOURCE_CONSTANT,
                   domain, workers, phase, on_device, nullptr);
    }
    if ((with_controls & 2) != 0)
    {
        run_source("Control two: the nonce repeated eight times, balanced only at the full domain", job,
                   SOURCE_BALANCED, domain, workers, phase, on_device, nullptr);
    }
    if ((with_controls & 4) != 0)
    {
        // The splitmix control gets the wide window too. Without it, the arrangement figure has no
        // null, and the number would be uninterpretable on its own. A sigma count needs its null.
        run_source("Control three: a splitmix64 chain, a good pseudorandom function", job, SOURCE_SPLITMIX, domain,
                   workers, phase, on_device, wide_window);
    }
    if (with_controls != 7)
    {
        mmgr_line_put(platform_line_out(), "\n  [!] controls ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(with_controls));
        mmgr_line_put(platform_line_out(), " of 7 were run. A control skipped here has to have been\n");
        mmgr_line_put(platform_line_out(),
                      "      run at this same domain in another pass, or the figures below grade\n");
        mmgr_line_put(platform_line_out(), "      against nothing. Skipping all of them grades nothing at all.\n");
    }
    run_source("SHA256d over the whole header, the whole nonce domain enumerated", job, SOURCE_SHA256D, domain, workers,
               phase, on_device, wide_window);

    platform_cell_released(wide_window, platform_place_g_program_owner);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Reading it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Control one must report exactly log2(bins) at every order, which is 8 for the\n");
    mmgr_line_put(platform_line_out(),
                  "  byte windows and 16 for the sixteen-bit windows. It was handed a distribution\n");
    mmgr_line_put(platform_line_out(),
                  "  on one point, and that answer does not depend on the domain size, so it grades\n");
    mmgr_line_put(platform_line_out(), "  the estimator at any run length including a short one.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Control two must report zero at every order, but only where the domain fills\n");
    mmgr_line_put(platform_line_out(),
                  "  the windows. At 2^32 it does. Below that a function of k bits cannot fill a\n");
    mmgr_line_put(platform_line_out(), "  wider window and the control correctly reports the shortfall instead.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Control three must report the prediction, not zero. An estimator that reports\n");
    mmgr_line_put(platform_line_out(),
                  "  flatness for a pseudorandom function is broken in the opposite direction, and\n");
    mmgr_line_put(platform_line_out(), "  one control alone cannot tell the two failures apart.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Then SHA256d. The ratio column is the map. A flat plane reads 1.000 at every\n");
    mmgr_line_put(platform_line_out(),
                  "  order and every window; a bump reads high at one position and a hole reads at\n");
    mmgr_line_put(platform_line_out(),
                  "  order zero. The order two over order one half figure is the parameter-free\n");
    mmgr_line_put(platform_line_out(), "  test, because every common scale cancels out of a ratio between orders.\n");
    return 0;
}
