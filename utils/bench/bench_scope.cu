// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_scope.cu
 * @brief The digest stream on a spectrum analyzer, and folded on itself, full band, on the device.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note bench_sound looks at the nonce axis with a hand-written radix-two transform over 2^20 to
 *       2^26 samples, and six envelope scales picked by hand. It cannot find a period longer than its
 *       window. This asks the same question as a lab asks it: sweep the whole band, and do not pick
 *       points in it.
 * @note One transform gives both instruments. For that reason, they belong in one file. The power
 *       spectrum is the analyzer. Its inverse transform is the autocorrelation: the signal folded on
 *       itself at every offset at once, the Wiener-Khinchin pair. A direct fold would be quadratic
 *       in the length. Through the transform, it is another n log n.
 * @note Band. At 2^26 samples, the analyzer covers every period from two samples to 67 million. A
 *       sample rate of 1 MHz then puts the band at 0.015 Hz to 500 kHz in one sweep. The rate is a
 *       label, and not a property: the stream has no native one. The measurement is about the
 *       periods.
 * @note Three streams, and two of them are controls that must fail in opposite directions. A
 *       splitmix64 chain must come out flat. A spectrum analyzer that finds a line in a pseudorandom
 *       sequence is broken. A comb with a period written into it must show that line at that period,
 *       and nowhere else. Without the second, a flat reading on SHA256d says nothing at all.
 * @note The device does the transform and the reduction. The host does the reading. A device that
 *       also decided what counts as a peak would be failure mode fifteen: a statistic implemented
 *       twice.
 */

#include "../../includes/platform/platform_device.h"

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "verba_scribo/verba_linea.h"

namespace
{

/** @brief The standard's round constants. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_round_constant[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
#endif

/** @brief The standard's initial chaining value. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_initial_state[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                             0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
#endif

/** @brief Which stream to build. */
enum Stream
{
    STREAM_SHA,      /**< SHA256d over the header, indexed by nonce. */
    STREAM_SPLITMIX, /**< A pseudorandom chain, which must come out flat. */
    STREAM_COMB      /**< A planted period, which must come out as a line. */
};

/** @brief The period written into the comb control, in samples.
 *
 * @note Defined for the device as well as the host. A host-only constant read from a kernel does
 *       not link. A control whose period the kernel cannot see would plant no signal at all. The
 *       analyzer would then read flat on every row, and look as though it works.
 */
#define COMB_PERIOD 4241.0

#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 turn_right(embed_u32 value, embed_u32 distance)
{
    return __funnelshift_r(value, value, distance);
}

__device__ __forceinline__ embed_u32 spread_low(embed_u32 value)
{
    return turn_right(value, 7u) ^ turn_right(value, 18u) ^ (value >> 3u);
}

__device__ __forceinline__ embed_u32 spread_high(embed_u32 value)
{
    return turn_right(value, 17u) ^ turn_right(value, 19u) ^ (value >> 10u);
}
#endif

/** @brief Compresses one block, with an optional early stop. */
#if defined(__CUDACC__)
__device__ __forceinline__ void compress_block(embed_u32 *state, embed_u32 *schedule, unsigned rounds)
{
    EMBED_UNROLL(48)
    for (int slot = 16; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 working[8];
    EMBED_UNROLL(8)
    for (int slot = 0; slot < 8; slot += 1)
    {
        working[slot] = state[slot];
    }

    for (unsigned round = 0u; round < rounds; round += 1u)
    {
        const embed_u32 mix_high =
            turn_right(working[4], 6u) ^ turn_right(working[4], 11u) ^ turn_right(working[4], 25u);
        const embed_u32 choose = working[6] ^ (working[4] & (working[5] ^ working[6]));
        const embed_u32 carry_one = working[7] + mix_high + choose + d_round_constant[round] + schedule[round];
        const embed_u32 mix_low =
            turn_right(working[0], 2u) ^ turn_right(working[0], 13u) ^ turn_right(working[0], 22u);
        const embed_u32 majority = (working[0] & working[1]) | (working[2] & (working[0] ^ working[1]));

        working[7] = working[6];
        working[6] = working[5];
        working[5] = working[4];
        working[4] = working[3] + carry_one;
        working[3] = working[2];
        working[2] = working[1];
        working[1] = working[0];
        working[0] = carry_one + mix_low + majority;
    }

    EMBED_UNROLL(8)
    for (int slot = 0; slot < 8; slot += 1)
    {
        state[slot] += working[slot];
    }
}

__device__ __forceinline__ embed_u64 splitmix64(embed_u64 &state)
{
    state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}
#endif

/**
 * @brief Fills the real input of the transform, one sample per nonce, already centered.
 *
 * @param[out] samples  Where the stream lands [BORROWS].
 * @param[in]  length   How many nonces.
 * @param[in]  which    Which stream to build.
 * @param[in]  rounds   Rounds of the first compression, 64 for the whole doubled hash.
 * @param[in]  word     Which state word to read a byte from.
 * @param[in]  midstate Chaining value after the first header block [BORROWS].
 * @param[in]  tail     Header words 64 through 75 [BORROWS].
 * @note Centered here, and not on the host. Thus bin zero of the transform carries no weight, and
 *       cannot look like a line at DC. A spectrum analyzer that reads its own mean as a signal makes
 *       the oldest mistake of the instrument.
 */
PLATFORM_DEVICE_KERNEL(fill_stream, float *samples, embed_word length, int which, unsigned rounds, unsigned word,
                       const embed_u32 *midstate, const embed_u32 *tail)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word nonce = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; nonce < length; nonce += stride)
    {
        unsigned char value = 0u;

        if (which == STREAM_SPLITMIX)
        {
            embed_u64 state = (embed_u64)nonce;
            value = (unsigned char)splitmix64(state);
        }
        else if (which == STREAM_COMB)
        {
            embed_u64 state = (embed_u64)nonce;
            const int noise = (int)(splitmix64(state) & 0xffu);
            const double wave = 6.0 * sin(2.0 * 3.14159265358979 * (double)nonce / COMB_PERIOD);
            int mixed = noise + (int)wave;
            mixed = (mixed < 0) ? 0 : ((mixed > 255) ? 255 : mixed);
            value = (unsigned char)mixed;
        }
        else
        {
            embed_u32 schedule[64];
            embed_u32 state[8];
            EMBED_UNROLL(8)
            for (int slot = 0; slot < 8; slot += 1)
            {
                state[slot] = midstate[slot];
            }
            schedule[0] = tail[0];
            schedule[1] = tail[1];
            schedule[2] = tail[2];
            schedule[3] = __byte_perm((embed_u32)nonce, 0u, 0x0123u);
            schedule[4] = 0x80000000u;
            EMBED_UNROLL(10)
            for (int slot = 5; slot < 15; slot += 1)
            {
                schedule[slot] = 0u;
            }
            schedule[15] = 0x00000280u;

            if (rounds >= 64u)
            {
                compress_block(state, schedule, 64u);
                EMBED_UNROLL(8)
                for (int slot = 0; slot < 8; slot += 1)
                {
                    schedule[slot] = state[slot];
                    state[slot] = d_initial_state[slot];
                }
                schedule[8] = 0x80000000u;
                EMBED_UNROLL(6)
                for (int slot = 9; slot < 15; slot += 1)
                {
                    schedule[slot] = 0u;
                }
                schedule[15] = 0x00000100u;
                compress_block(state, schedule, 64u);
            }
            else
            {
                compress_block(state, schedule, rounds);
            }
            value = (unsigned char)state[word & 7u];
        }

        samples[nonce] = (float)((double)value - 127.5);
    }
}
#endif

/** @brief One complex value of the spectrum: its real part and its imaginary part. */
struct ScopeComplex
{
    float x;
    float y;
};

/**
 * @brief The real samples written into the spectrum in the order of their reversed index, each with no imaginary part.
 *        This is the first step of the radix-2 transform, and the butterflies then run in place.
 *
 * @param[in]  samples  The centered stream [BORROWS].
 * @param[out] spectrum The spectrum of `length` values [BORROWS].
 * @param[in]  length   How many samples, 2^bits.
 * @param[in]  bits     The bits of an index.
 */
PLATFORM_DEVICE_KERNEL(scope_scattered, const float *samples, ScopeComplex *spectrum, embed_word length, unsigned bits)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word at = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; at < length; at += stride)
    {
        const embed_word reversed = (embed_word)(__brevll((unsigned long long)at) >> (64u - bits));
        spectrum[reversed].x = samples[at];
        spectrum[reversed].y = 0.0f;
    }
}
#endif

/**
 * @brief The spectrum put in the order of its reversed index, in place. Each thread swaps one pair, the pair where the
 *        reversed index is the larger.
 *
 * @param[in,out] spectrum The spectrum of `length` values [BORROWS].
 * @param[in]     length   How many values, 2^bits.
 * @param[in]     bits     The bits of an index.
 */
PLATFORM_DEVICE_KERNEL(scope_reversed, ScopeComplex *spectrum, embed_word length, unsigned bits)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word at = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; at < length; at += stride)
    {
        const embed_word reversed = (embed_word)(__brevll((unsigned long long)at) >> (64u - bits));
        if (reversed > at)
        {
            const ScopeComplex retained = spectrum[at];
            spectrum[at] = spectrum[reversed];
            spectrum[reversed] = retained;
        }
    }
}
#endif

/**
 * @brief One stage of the radix-2 butterflies, over pairs `half` apart. The twiddle is exp(sign 2 pi i k / (2 half)),
 *        in double before it rounds to float.
 *
 * @param[in,out] spectrum The spectrum of `length` values [BORROWS].
 * @param[in]     length   How many values.
 * @param[in]     half     The distance of the two values of a pair.
 * @param[in]     sign     -1 for the forward transform, and 1 for the inverse.
 */
PLATFORM_DEVICE_KERNEL(scope_butterflies, ScopeComplex *spectrum, embed_word length, embed_word half, double sign)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word pair = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; pair < (length / 2u); pair += stride)
    {
        const embed_word step = pair % half;
        const embed_word low = ((pair / half) * 2u * half) + step;
        const embed_word high = low + half;
        const double angle = sign * 3.14159265358979323846 * (double)step / (double)half;
        const float turn_x = (float)cos(angle);
        const float turn_y = (float)sin(angle);
        const ScopeComplex upper = spectrum[high];
        const float twisted_x = (turn_x * upper.x) - (turn_y * upper.y);
        const float twisted_y = (turn_x * upper.y) + (turn_y * upper.x);
        const ScopeComplex lower = spectrum[low];
        spectrum[high].x = lower.x - twisted_x;
        spectrum[high].y = lower.y - twisted_y;
        spectrum[low].x = lower.x + twisted_x;
        spectrum[low].y = lower.y + twisted_y;
    }
}
#endif

/**
 * @brief The real part of each value of the spectrum written into the samples, the output of the inverse transform.
 *
 * @param[in]  spectrum The spectrum of `length` values [BORROWS].
 * @param[out] samples  The samples [BORROWS].
 * @param[in]  length   How many values.
 */
PLATFORM_DEVICE_KERNEL(scope_real_parts, const ScopeComplex *spectrum, float *samples, embed_word length)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word at = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; at < length; at += stride)
    {
        samples[at] = spectrum[at].x;
    }
}
#endif

/**
 * @brief The butterflies of a transform of 2^bits values on the spectrum, after its values are in the order of their
 *        reversed index.
 *
 * @param[in,out] spectrum The spectrum [BORROWS].
 * @param[in]     length   How many values, 2^bits.
 * @param[in]     sign     -1 for the forward transform, and 1 for the inverse.
 */
static void scope_transformed(ScopeComplex *spectrum, embed_word length, double sign)
{
    for (embed_word half = 1u; half < length; half *= 2u)
    {
        PLATFORM_DEVICE_LAUNCH(scope_butterflies, 1024, 256, 0u, spectrum, length, half, sign);
    }
}

/** @brief Turns the complex spectrum into power in place, for the inverse that follows. */
PLATFORM_DEVICE_KERNEL(to_power, ScopeComplex *spectrum, embed_word bins)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word bin = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; bin < bins; bin += stride)
    {
        const float real = spectrum[bin].x;
        const float imaginary = spectrum[bin].y;
        spectrum[bin].x = (real * real) + (imaginary * imaginary);
        spectrum[bin].y = 0.0f;
    }
}
#endif

/**
 * @brief Folds the stream at a trial period. It stacks every cycle on top of the others.
 *
 * @param[in]     samples The centered stream [BORROWS].
 * @param[in]     length  How many samples.
 * @param[in]     period  Trial period, in samples.
 * @param[in,out] profile Accumulator of length period, added to [BORROWS].
 * @note This is the amplifier, and not another detector. A transform spreads a spiky periodic signal
 *       across every harmonic, and dilutes it. A fold stacks all of those harmonics back into one
 *       profile. Over the length/period cycles in the stack, anything at the trial period adds
 *       linearly, while everything else adds as a square root. Thus the gain in signal to noise is
 *       the square root of the number of cycles.
 * @note Nothing cancels here. The function sums cycles in phase. A coherent component reinforces,
 *       and an incoherent one averages toward zero, and does not subtract from anything.
 */
PLATFORM_DEVICE_KERNEL(fold_at, const float *samples, embed_word length, unsigned period, double *profile)
#if defined(__CUDACC__)
{
    const embed_word stride = (embed_word)gridDim.x * blockDim.x;
    for (embed_word at = (embed_word)blockIdx.x * blockDim.x + threadIdx.x; at < length; at += stride)
    {
        atomicAdd(&profile[at % period], (double)samples[at]);
    }
}
#endif

/** @brief One peak, as the host reads it. */
struct Peak
{
    double height;
    embed_word at;
};

/** @brief Names a stream. */
const char *stream_name(int which)
{
    return (which == STREAM_SHA) ? "SHA256d" : ((which == STREAM_SPLITMIX) ? "splitmix64 control" : "comb control");
}

} // namespace

/** @brief The pool of the program: the spectrum and the fold of 2^24 samples on the host, with room beside them. */
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

int program_main(int argc, char **argv)
{
    const unsigned length_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 24u;
    const unsigned rounds =
        (argc > 2) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[2]) : 64u;
    const unsigned word = (argc > 3) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[3]) : 7u;
    const embed_word length = (embed_word)1u << length_bits;
    const embed_word bins = (length / 2u) + 1u;
    const double claimed_rate = 1000000.0;

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The digest on a spectrum analyser, and folded on itself\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  One transform gives both instruments. The power spectrum is the analyser;\n");
    mmgr_line_put(platform_line_out(),
                  "  its inverse is the autocorrelation, which is the signal folded on itself at\n");
    mmgr_line_put(platform_line_out(),
                  "  every offset at once. Computing the fold directly would be quadratic in the\n");
    mmgr_line_put(platform_line_out(), "  length; through the transform it is another n log n.\n");
    mmgr_line_put(platform_line_out(), "\n  Samples: 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(length_bits), 1u);
    mmgr_line_put(platform_line_out(), " = ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(length), 1u);
    mmgr_line_put(platform_line_out(), ", one per nonce, on the device.\n");
    mmgr_line_put(platform_line_out(), "  Band: every period from 2 samples to ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(length), 1u);
    mmgr_line_put(platform_line_out(), ". Calling the rate 1 MHz puts that\n");
    mmgr_line_put(platform_line_out(), "  at ");
    mmgr_line_fixed(platform_line_out(), (double)(claimed_rate / (double)length), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " Hz to ");
    mmgr_line_fixed(platform_line_out(), (double)(claimed_rate / 2.0), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " Hz in one sweep, and the rate is a label instead of a\n");
    mmgr_line_put(platform_line_out(), "  property, since the stream has no native one.\n");
    mmgr_line_put(platform_line_out(), "  Rounds: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(rounds), 1u);
    mmgr_line_put(platform_line_out(), ". Word read: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(word), 1u);
    mmgr_line_put(platform_line_out(), ".\n");

    if (!platform_device_storage_taken())
    {
        mmgr_line_put(platform_line_out(), "\n  [!] no device.\n");
        return 1;
    }

    // Block 125552, the header this tree validates against.
    const unsigned char header[80] = {
        0x01, 0x00, 0x00, 0x00, 0x81, 0xcd, 0x02, 0xab, 0x7e, 0x56, 0x9e, 0x8b, 0xcd, 0x93, 0x17, 0xe2,
        0xfe, 0x99, 0xf2, 0xde, 0x44, 0xd4, 0x9a, 0xb2, 0xb8, 0x85, 0x1b, 0xa4, 0xa3, 0x08, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xe3, 0x20, 0xb6, 0xc2, 0xff, 0xfc, 0x8d, 0x75, 0x04, 0x23, 0xdb, 0x8b,
        0x1e, 0xb9, 0x42, 0xae, 0x71, 0x0e, 0x95, 0x1e, 0xd7, 0x97, 0xf7, 0xaf, 0xfc, 0x88, 0x92, 0xb0,
        0xf1, 0xfc, 0x12, 0x2b, 0xc7, 0xf5, 0xd7, 0x4d, 0xf2, 0xb9, 0x44, 0x1a, 0x42, 0xa1, 0x46, 0x95};

    // The midstate, computed on the host with the reference arm of this tree, and not with a second
    // copy of SHA-256 in this file.
    embed_u32 midstate[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                             0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    {
        static const embed_u32 constant[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        embed_u32 schedule[64];
        for (unsigned word_at = 0u; word_at < 16u; word_at += 1u)
        {
            schedule[word_at] = ((embed_u32)header[word_at * 4u] << 24) |
                                ((embed_u32)header[(word_at * 4u) + 1u] << 16) |
                                ((embed_u32)header[(word_at * 4u) + 2u] << 8) | (embed_u32)header[(word_at * 4u) + 3u];
        }
        for (unsigned word_at = 16u; word_at < 64u; word_at += 1u)
        {
            const embed_u32 two = schedule[word_at - 2u];
            const embed_u32 fifteen = schedule[word_at - 15u];
            const embed_u32 high = ((two >> 17) | (two << 15)) ^ ((two >> 19) | (two << 13)) ^ (two >> 10);
            const embed_u32 low =
                ((fifteen >> 7) | (fifteen << 25)) ^ ((fifteen >> 18) | (fifteen << 14)) ^ (fifteen >> 3);
            schedule[word_at] = high + schedule[word_at - 7u] + low + schedule[word_at - 16u];
        }
        embed_u32 working[8];
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            working[slot] = midstate[slot];
        }
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            const embed_u32 high = ((working[4] >> 6) | (working[4] << 26)) ^
                                   ((working[4] >> 11) | (working[4] << 21)) ^ ((working[4] >> 25) | (working[4] << 7));
            const embed_u32 choose = working[6] ^ (working[4] & (working[5] ^ working[6]));
            const embed_u32 carry_one = working[7] + high + choose + constant[round] + schedule[round];
            const embed_u32 low = ((working[0] >> 2) | (working[0] << 30)) ^ ((working[0] >> 13) | (working[0] << 19)) ^
                                  ((working[0] >> 22) | (working[0] << 10));
            const embed_u32 majority = (working[0] & working[1]) | (working[2] & (working[0] ^ working[1]));
            working[7] = working[6];
            working[6] = working[5];
            working[5] = working[4];
            working[4] = working[3] + carry_one;
            working[3] = working[2];
            working[2] = working[1];
            working[1] = working[0];
            working[0] = carry_one + low + majority;
        }
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            midstate[slot] += working[slot];
        }
    }

    embed_u32 tail[3];
    for (unsigned at = 0u; at < 3u; at += 1u)
    {
        const unsigned base = 64u + (at * 4u);
        tail[at] = ((embed_u32)header[base] << 24) | ((embed_u32)header[base + 1u] << 16) |
                   ((embed_u32)header[base + 2u] << 8) | (embed_u32)header[base + 3u];
    }

    embed_u32 *device_midstate = nullptr;
    embed_u32 *device_tail = nullptr;
    (void)platform_device_room_taken(EMBED_SIZEOF(midstate), platform_place_g_program_owner, 1,
                                     (void **)&device_midstate);
    (void)platform_device_room_taken(EMBED_SIZEOF(tail), platform_place_g_program_owner, 1, (void **)&device_tail);
    (void)platform_device_crossed_into(device_midstate, midstate, EMBED_SIZEOF(midstate));
    (void)platform_device_crossed_into(device_tail, tail, EMBED_SIZEOF(tail));

    float *samples = nullptr;
    ScopeComplex *spectrum = nullptr;
    if ((!platform_device_room_taken(length * EMBED_SIZEOF(float), platform_place_g_program_owner, 1,
                                     (void **)&samples)) ||
        (!platform_device_room_taken(length * EMBED_SIZEOF(ScopeComplex), platform_place_g_program_owner, 1,
                                     (void **)&spectrum)))
    {
        mmgr_line_put(platform_line_out(), "\n  [!] device memory refused ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(length), 1u);
        mmgr_line_put(platform_line_out(), " samples.\n");
        return 1;
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "stream", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "top line", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "at period", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "in sigma", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "top fold", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "at lag", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    for (int which = 0; which < 3; which += 1)
    {
        PLATFORM_DEVICE_LAUNCH(fill_stream, 1024, 256, 0u, samples, length, which, rounds, word, device_midstate,
                               device_tail);
        (void)platform_device_waited();

        // the forward transform of the real samples, all `length` values of it. The first `bins` values are those of a
        // transform of a real signal, and the rest mirror them
        PLATFORM_DEVICE_LAUNCH(scope_scattered, 1024, 256, 0u, samples, spectrum, length, length_bits);
        scope_transformed(spectrum, length, -1.0);
        (void)platform_device_waited();

        // the spectrum and then the fold on the host, each in a cell of the temporary tier that the pass gives back
        ScopeComplex *const read_back = (ScopeComplex *)platform_cell_taken(
            bins * EMBED_SIZEOF(ScopeComplex), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        float *const fold = (float *)platform_cell_taken(length * EMBED_SIZEOF(float), platform_place_g_program_owner,
                                                         PLATFORM_TIER_TEMPORARY);
        if ((read_back == nullptr) || (fold == nullptr))
        {
            const char refused[] = "bench_scope: the pool cannot meet the spectrum of the stream\n";
            platform_terminal_write(1, refused, EMBED_SIZEOF(refused) - 1u);
            platform_process_ended(1);
        }
        (void)platform_device_crossed_out(read_back, spectrum, bins * EMBED_SIZEOF(ScopeComplex));

        // Bin zero is the mean, which the center step already removed. The code skips it, and does
        // not trust it. The floor is the mean power of every other bin.
        double total = 0.0;
        for (embed_word bin = 1u; bin < bins; bin += 1u)
        {
            total += ((double)read_back[bin].x * (double)read_back[bin].x) +
                     ((double)read_back[bin].y * (double)read_back[bin].y);
        }
        const double floor_power = total / (double)(bins - 1u);

        Peak line = {0.0, 0u};
        for (embed_word bin = 1u; bin < bins; bin += 1u)
        {
            const double power = (((double)read_back[bin].x * (double)read_back[bin].x) +
                                  ((double)read_back[bin].y * (double)read_back[bin].y)) /
                                 floor_power;
            if (power > line.height)
            {
                line.height = power;
                line.at = bin;
            }
        }

        // The fold. Power in place, inverse transform, and the result is the autocorrelation at
        // every lag at once.
        PLATFORM_DEVICE_LAUNCH(to_power, 1024, 256, 0u, spectrum, length);
        PLATFORM_DEVICE_LAUNCH(scope_reversed, 1024, 256, 0u, spectrum, length, length_bits);
        scope_transformed(spectrum, length, 1.0);
        PLATFORM_DEVICE_LAUNCH(scope_real_parts, 1024, 256, 0u, spectrum, samples, length);
        (void)platform_device_waited();

        (void)platform_device_crossed_out(fold, samples, length * EMBED_SIZEOF(float));

        // Lag zero is the signal against itself, and is always the largest. Thus it is the scale, and
        // not a finding. Everything else reads against it.
        const double at_zero = (double)fold[0];
        Peak folded = {0.0, 0u};
        for (embed_word lag = 1u; lag < (length / 2u); lag += 1u)
        {
            const double here = arith_abs((double)fold[lag] / at_zero);
            if (here > folded.height)
            {
                folded.height = here;
                folded.at = lag;
            }
        }

        platform_cell_released(fold, platform_place_g_program_owner);
        platform_cell_released(read_back, platform_place_g_program_owner);

        // For a flat spectrum, each bin has an exponential distribution about the mean. Thus the
        // largest of n sits near ln(n). That is the reference, derived, and not chosen.
        const double expected = arith_log((double)(bins - 1u));

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), stream_name(which), 22u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(line.height), 1u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((line.at > 0u) ? ((double)length / (double)line.at) : 0.0), 1u,
                        14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(line.height / expected), 2u, 12u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(folded.height), 6u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(folded.at), 12u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // ---------------------------------------------------------------------------------------
    // The fold sweep: the amplifier.
    //
    // Sweep a trial period, stack every cycle in phase, and read how far the folded profile sits
    // from flat. With no periodicity, the profile bins are independent about zero. Thus the sum of
    // their squares, scaled by the cycles in the stack, is a chi-square with period-minus-one
    // degrees of freedom. That has a known mean and spread, with nothing fitted.
    //
    // The sweep is coarse first, and then bisects around its best result. A spiky signal is narrow
    // in period. A trial period off by one sample smears the spike across the profile, and reads
    // as nothing. Coarse-then-fine searches a wide band, and does not pay for every period in it.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The fold sweep: stacking cycles in phase to amplify\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A transform spreads a spiky periodic signal across every harmonic. A fold\n");
    mmgr_line_put(platform_line_out(),
                  "  stacks them back into one profile, so signal adds linearly over the cycles\n");
    mmgr_line_put(platform_line_out(),
                  "  stacked while noise adds as a square root. Nothing cancels: cycles are summed\n");
    mmgr_line_put(platform_line_out(), "  in phase, a coherent component reinforces and an incoherent one averages\n");
    mmgr_line_put(platform_line_out(), "  toward zero instead of subtracting from anything.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "stream", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "best period", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "in sigma", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "cycles stacked", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "gain", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    {
        double *device_profile = nullptr;
        const unsigned longest = 8192u;
        (void)platform_device_room_taken(longest * EMBED_SIZEOF(double), platform_place_g_program_owner, 1,
                                         (void **)&device_profile);

        for (int which = 0; which < 3; which += 1)
        {
            PLATFORM_DEVICE_LAUNCH(fill_stream, 1024, 256, 0u, samples, length, which, rounds, word, device_midstate,
                                   device_tail);
            (void)platform_device_waited();

            double best_score = 0.0;
            unsigned best_period = 0u;

            // Coarse, then fine. The coarse pass steps by sixteen to cover the band cheaply. The fine
            // pass walks every period within sixteen of the best coarse result, because a spike one
            // sample off the true period folds into nothing.
            for (int pass = 0; pass < 2; pass += 1)
            {
                const unsigned from = (pass == 0) ? 32u : ((best_period > 32u) ? (best_period - 32u) : 2u);
                const unsigned to =
                    (pass == 0) ? longest : ((best_period + 32u < longest) ? (best_period + 32u) : longest);
                if ((pass == 1) && (best_period == 0u))
                {
                    break;
                }

                for (unsigned period = from; period < to;)
                {
                    (void)platform_device_filled(device_profile, (unsigned char)(0), period * EMBED_SIZEOF(double));
                    PLATFORM_DEVICE_LAUNCH(fold_at, 512, 256, 0u, samples, length, period, device_profile);
                    (void)platform_device_waited();

                    double profile[8192];
                    (void)platform_device_crossed_out(profile, device_profile, period * EMBED_SIZEOF(double));

                    // Each bin normalized by its own count, and not by the average. The length is
                    // not a multiple of the period. Thus the last cycle is partial, and the first
                    // (length mod period) bins receive one sample more than the rest. A division of
                    // every bin by the same average scales two groups of bins wrongly. That injects
                    // a chi-square that has nothing to do with the signal.
                    //
                    // That defect has a signature. A spurious period lights up for the pseudorandom
                    // control at several lengths, and can beat the planted period of the comb. A
                    // spurious attractor that survives a change of data comes from the instrument,
                    // and not from the data.
                    const double whole = arith_floor((double)length / (double)period);
                    const unsigned longer = (unsigned)((embed_word)length % (embed_word)period);
                    const double spread_one = 255.0 * 255.0 / 12.0;
                    double chi = 0.0;
                    for (unsigned bin = 0u; bin < period; bin += 1u)
                    {
                        const double here = whole + ((bin < longer) ? 1.0 : 0.0);
                        if (here <= 0.0)
                        {
                            continue;
                        }
                        const double mean = profile[bin] / here;
                        chi += (mean * mean) / (spread_one / here);
                    }
                    // Chi-square with period-minus-one degrees of freedom has that mean, and twice it
                    // for variance. Thus this is the count of standard deviations from expectation.
                    const double freedom = (double)period - 1.0;
                    const double score = (chi - freedom) / arith_root(2.0 * freedom);
                    if (score > best_score)
                    {
                        best_score = score;
                        best_period = period;
                    }

                    // Adaptive resolution, and not a fixed step. A fold of a period-P signal at P
                    // plus delta smears it once delta times the cycles exceeds one. Thus the step
                    // must stay under P squared over the length. A fixed step of sixteen satisfies
                    // that at 2^21, and violates it sixteen-fold at 2^24. There, the search never
                    // tests the period of the comb, and the positive control fails. The requirement
                    // tightens as the record grows, the opposite of the intuition that more data
                    // makes a search easier.
                    const double needed = ((double)period * (double)period) / (double)length;
                    unsigned step = (needed >= 2.0) ? (unsigned)needed : 1u;
                    if (pass == 1)
                    {
                        step = 1u;
                    }
                    period += step;
                }
            }

            const double cycles = (best_period > 0u) ? ((double)length / (double)best_period) : 0.0;
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), stream_name(which), 22u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(best_period), 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(best_score), 2u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(cycles), 0u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(arith_root(cycles)), 1u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
        platform_device_given(device_profile, platform_place_g_program_owner);
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The comb row must find its planted period here as well as in the spectrum,\n");
    mmgr_line_put(platform_line_out(),
                  "  and at a larger significance, because that is the whole claim about folding.\n");
    mmgr_line_put(platform_line_out(),
                  "  The gain column is the square root of the cycles stacked, which is what the\n");
    mmgr_line_put(platform_line_out(), "  amplification is worth before any of it is read.\n");

    mmgr_line_put(platform_line_out(), "\n  The comb row must show a line at period ");
    mmgr_line_fixed(platform_line_out(), (double)(COMB_PERIOD), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " and nowhere else. If it does\n");
    mmgr_line_put(platform_line_out(),
                  "  not, this analyser cannot find a period that was deliberately written in and a\n");
    mmgr_line_put(platform_line_out(),
                  "  flat reading on SHA256d means nothing. The splitmix row must come out near the\n");
    mmgr_line_put(platform_line_out(),
                  "  expected column, because an analyser that finds a line in everything is as\n");
    mmgr_line_put(platform_line_out(), "  useless as one that finds none.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The fold column is the autocorrelation at its strongest lag, as a fraction of\n");
    mmgr_line_put(platform_line_out(),
                  "  lag zero. A stream with no repeat at any offset reads near the reciprocal of\n");
    mmgr_line_put(platform_line_out(), "  the square root of the length, which here is ");
    mmgr_line_fixed(platform_line_out(), (double)(1.0 / arith_root((double)length)), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");

    platform_device_given(samples, platform_place_g_program_owner);
    platform_device_given(spectrum, platform_place_g_program_owner);
    platform_device_given(device_midstate, platform_place_g_program_owner);
    platform_device_given(device_tail, platform_place_g_program_owner);
    return 0;
}
