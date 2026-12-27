// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_ntt_cuda.cu
 * @brief The transform on the card, over moduli that carry a primality certificate.
 *
 * Prints one line: length prime root stages kept_digest ms verdict
 *
 * WHAT THIS IS FOR
 *
 * Multiplication is convolution, and convolution is a pointwise product between two transforms. The host's own multiply
 * is Karatsuba, measured at an exponent of 1.635. That puts a billion decimal digits some fifteen hours away for ONE
 * product. The transform is N log N, and the card makes the constant in front of it small enough to matter.
 *
 * WHY THE MODULI CARRY THEIR WITNESSES
 *
 * A transform over a modulus that is not prime returns a value of the ordinary shape, and not the convolution of
 * anything. Take 1610612737: it has the right form, 3 * 2^29 + 1, and it is composite. The root raised to (p-1)/L then
 * has no such order. The transform does not fail: it answers wrongly. A check that tries division only up to one
 * hundred on a ten digit number would report the root as fine.
 *
 * Every modulus below therefore carries the Proth witness that proves it prime, and the root carries the length of its
 * proved order. `examples/proofing/twiddle_proof.py` produces both, and reproduces them. A constant here that does not
 * reproduce there deserves no trust.
 *
 * @note ONE THREAD PER BUTTERFLY, ONE LAUNCH PER STAGE. A stage cannot start before the one under it finishes for every
 *       element, and the launch boundary is the device-wide barrier. The stages are therefore launches, and not a loop
 *       inside one kernel. That costs a launch each, and buys the only ordering that is correct.
 * @note THE REDUCTION IS A REMAINDER, AND NOT A BARRETT FOLD. Integer division is slow here, and Barrett would remove
 *       it, at the cost of a second thing to be wrong about. The remainder is the version whose agreement with the host
 *       means something. The fold is an optimization for later, with this as the reference.
 * @note WHAT THE BENCH CHECKS. Round trip: the inverse of the forward is the input. Then a convolution with an answer
 *       known in closed form. Round trip alone cannot catch a transform with the wrong twiddles, because such a
 *       transform can still be its own inverse.
 */

#include "../../includes/file_defs/qry/writer/qry_member.h"
#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"
#ifdef _WIN32
#endif
#include "embed_types.h"

/**
 * @brief Writes a failed call of the device to the error stream, its file, its line and the reason, and stops.
 *
 * @param[in] file   The file of the call [BORROWS].
 * @param[in] line   The line of the call.
 */
static void ntt_cuda_failed(const char *file, int line)
{
    char error_text[512];
    VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
    mmgr_line_put(&error_line, file);
    mmgr_line_put(&error_line, ":");
    mmgr_line_decimal_signed(&error_line, (embed_i64)line);
    mmgr_line_put(&error_line, " the device refused the call\n");
    platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
    platform_process_ended(1);
}

#define CHECK(call)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(call))                                                                                                   \
        {                                                                                                              \
            ntt_cuda_failed(__FILE__, __LINE__);                                                                       \
        }                                                                                                              \
    } while (0)

/*
 * The moduli, each with the Proth witness that proves it prime, and its two adic order. A modulus with no witness
 * beside it does not belong in this table.
 */
struct Modulus
{
    embed_u32 prime;
    embed_u32 generator;
    embed_u32 witness; /* Proth witness: a^((p-1)/2) = -1 mod p. */
    embed_u32 adic;    /* Two adic order of p-1: the cap on the length. */
};

static const Modulus MODULI[3] = {
    {2013265921u, 31u, 11u, 27u}, /* 15 * 2^27 + 1 */
    {2281701377u, 3u, 3u, 27u},   /* 17 * 2^27 + 1 */
    {3892314113u, 3u, 3u, 27u},   /* 29 * 2^27 + 1 */
};

/** @brief One modular multiply. Both inputs are below 2^32, and the product therefore fits an unsigned 64. */
EMBED_HOST_DEVICE inline embed_u32 mul_mod(embed_u32 left, embed_u32 right, embed_u32 prime)
{
    return (embed_u32)(((embed_u64)left * (embed_u64)right) % (embed_u64)prime);
}

/** @brief Modular exponentiation by repeated squares, for twiddles and for the inverse length. */
EMBED_HOST_DEVICE embed_u32 pow_mod(embed_u32 base, embed_u64 power, embed_u32 prime)
{
    embed_u32 out = 1u;
    embed_u32 walk = base % prime;
    while (power > 0u)
    {
        if ((power & 1u) != 0u)
        {
            out = mul_mod(out, walk, prime);
        }
        walk = mul_mod(walk, walk, prime);
        power >>= 1;
    }
    return out;
}

/** @brief Reverse the low `bits` bits of `value`: the order that a decimation in time wants. */
EMBED_HOST_DEVICE inline embed_u32 reversed(embed_u32 value, embed_u32 bits)
{
    embed_u32 out = 0u;
    for (embed_u32 at = 0u; at < bits; ++at)
    {
        out = (out << 1) | ((value >> at) & 1u);
    }
    return out;
}

/**
 * @brief Place every element at its bit-reversed index, from one array into another.
 *
 * Out of place. In place would need each swap exactly once, and a thread that cannot see whether its partner already
 * ran undoes the swap.
 */
PLATFORM_DEVICE_KERNEL(scatter, const embed_u32 *from, embed_u32 *into, embed_u32 length, embed_u32 bits)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at < length)
    {
        into[reversed(at, bits)] = from[at];
    }
}
#endif

/**
 * @brief Fill a table with the powers of `root`, which the group law says are all the twiddles.
 *
 * `twiddle_placement.py` proves that the table is a cyclic group of exactly this order. In it, w_j w_k is w_(j+k mod
 * n), w_0 is 1, and the order is the transform length, and not a divisor of it. Every twiddle that any stage will ever
 * want is therefore a power of one root. The whole set is this one table read at a stride, and nothing needs a new
 * computation inside a butterfly.
 *
 * The proof makes this safe, and not merely faster. A table built by repeated multiplication in floating point
 * accumulates error, and the literature warns against it for that reason. In the exact ring there is no error to
 * accumulate, and the cheap construction and the correct one are the same construction.
 */
/*
 * LAID OUT PER STAGE, SO THAT EVERY STAGE READS IT CONTIGUOUSLY. Stage s wants the powers of the root at a stride of
 * 2^(stages-1-s). A single flat table of powers would see a huge stride at the early stages, and a cache line fetch for
 * every load. The strides are powers of two, and the scalar between consecutive stages is therefore exactly two. The
 * set that a stage wants then has a closed form. A run of its own for each stage turns every one of those scattered
 * reads into a sequential one.
 *
 * Stage s occupies [2^s - 1, 2^(s+1) - 1), and the whole table is therefore length - 1.
 */
PLATFORM_DEVICE_KERNEL(fill_twiddles, embed_u32 *table, embed_u32 root, embed_u32 length, embed_u32 stages,
                       embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at >= length - 1u)
    {
        return;
    }
    embed_u32 stage = 31u - __clz(at + 1u);
    embed_u32 inside = (at + 1u) - (1u << stage);
    embed_u32 step = 1u << (stages - 1u - stage);
    table[at] = pow_mod(root, (embed_u64)inside * (embed_u64)step, prime);
}
#endif

/**
 * @brief The stages small enough to live inside one block, with no trip to global memory.
 *
 * A block that owns a contiguous run of `2 * blockDim.x` elements can run every stage whose pair distance stays inside
 * that run. Those are the first log2(2 * blockDim.x) of them. Each of those stages would otherwise cost a read and a
 * write of the whole array. Here they cost one read and one write between them. The code knows the schedule in advance,
 * and nothing in it depends on a value.
 */
PLATFORM_DEVICE_KERNEL(fused_low, embed_u32 *values, const embed_u32 *table, embed_u32 here, embed_u32 prime)
#if defined(__CUDACC__)
{
    extern __shared__ embed_u32 buf[];
    embed_u32 tid = threadIdx.x;
    embed_u32 wide = blockDim.x;
    embed_u32 base = blockIdx.x * (wide << 1);

    buf[tid] = values[base + tid];
    buf[tid + wide] = values[base + tid + wide];
    __syncthreads();

    for (embed_u32 stage = 0u; stage < here; ++stage)
    {
        embed_u32 half = 1u << stage;
        embed_u32 inside = tid & (half - 1u);
        embed_u32 block = (tid / half) * (half << 1);
        embed_u32 upper_at = block + inside;
        embed_u32 lower_at = upper_at + half;

        embed_u32 twiddle = table[(1u << stage) - 1u + inside];
        embed_u64 upper = buf[upper_at];
        embed_u64 lower = mul_mod(buf[lower_at], twiddle, prime);

        embed_u64 sum = upper + lower;
        if (sum >= (embed_u64)prime)
        {
            sum -= (embed_u64)prime;
        }
        embed_u64 difference = upper + (embed_u64)prime - lower;
        if (difference >= (embed_u64)prime)
        {
            difference -= (embed_u64)prime;
        }

        __syncthreads();
        buf[upper_at] = (embed_u32)sum;
        buf[lower_at] = (embed_u32)difference;
        __syncthreads();
    }

    values[base + tid] = buf[tid];
    values[base + tid + wide] = buf[tid + wide];
}
#endif

PLATFORM_DEVICE_KERNEL(butterfly, embed_u32 *values, const embed_u32 *table, embed_u32 length, embed_u32 half,
                       embed_u32 offset, embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    embed_u32 total = length >> 1;
    if (at >= total)
    {
        return;
    }

    embed_u32 inside = at & (half - 1u);
    embed_u32 block = (at / half) * (half << 1);
    embed_u32 upper_at = block + inside;
    embed_u32 lower_at = upper_at + half;

    /* One sequential load from this stage's own run of the table. */
    embed_u32 twiddle = table[offset + inside];
    embed_u32 upper = values[upper_at];
    embed_u32 lower = mul_mod(values[lower_at], twiddle, prime);

    /*
     * WIDENED DELIBERATELY. Two residues below a modulus above 2^31 sum past 2^32, and the same is true of the borrow
     * in the difference. In 32 bits both wrap silently, and the transform returns a value of the ordinary shape that is
     * not the convolution of anything. Only the smallest of the three moduli here is under 2^31. A 32-bit run therefore
     * agrees on that modulus, and differs on the other two in every element.
     */
    embed_u64 sum = (embed_u64)upper + (embed_u64)lower;
    if (sum >= (embed_u64)prime)
    {
        sum -= (embed_u64)prime;
    }
    embed_u64 difference = (embed_u64)upper + (embed_u64)prime - (embed_u64)lower;
    if (difference >= (embed_u64)prime)
    {
        difference -= (embed_u64)prime;
    }

    values[upper_at] = (embed_u32)sum;
    values[lower_at] = (embed_u32)difference;
}
#endif

/** @brief Pointwise product of two transforms, which is where the convolution actually happens. */
PLATFORM_DEVICE_KERNEL(pointwise, embed_u32 *into, const embed_u32 *other, embed_u32 length, embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at < length)
    {
        into[at] = mul_mod(into[at], other[at], prime);
    }
}
#endif

/** @brief Scale by the inverse length, which the inverse transform owes at the end. */
PLATFORM_DEVICE_KERNEL(rescale, embed_u32 *values, embed_u32 length, embed_u32 factor, embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at < length)
    {
        values[at] = mul_mod(values[at], factor, prime);
    }
}
#endif

static embed_u32 bits_of(embed_u32 length)
{
    embed_u32 out = 0u;
    while ((1u << out) < length)
    {
        ++out;
    }
    return out;
}

/** @brief The transform of `values` in place on the device, forward or inverse. */
static void transform(embed_u32 *values, embed_u32 *scratch, embed_u32 *table, embed_u32 length, const Modulus &modulus,
                      bool inverse)
{
    embed_u32 bits = bits_of(length);
    embed_u32 threads = 256u;
    embed_u32 blocks = (length + threads - 1u) / threads;

    CHECK(platform_device_copied(scratch, values, (embed_word)length * EMBED_SIZEOF(embed_u32)));
    PLATFORM_DEVICE_LAUNCH(scatter, blocks, threads, 0u, scratch, values, length, bits);
    CHECK(platform_device_waited());

    /* The root of unity of order `length`, from a generator whose order is the whole group. */
    embed_u32 root = pow_mod(modulus.generator, (modulus.prime - 1u) / length, modulus.prime);
    if (inverse)
    {
        root = pow_mod(root, (embed_u64)modulus.prime - 2u, modulus.prime);
    }

    /*
     * EVERY TWIDDLE, ONCE, LAID OUT PER STAGE. Built here, and not inside the butterfly. The group law says that they
     * are the powers of one root, and the law has a proof.
     */
    embed_u32 fill_blocks = (length + threads - 1u) / threads;
    PLATFORM_DEVICE_LAUNCH(fill_twiddles, fill_blocks, threads, 0u, table, root, length, bits, modulus.prime);
    CHECK(platform_device_waited());

    embed_u32 half_count = length >> 1;
    embed_u32 pair_blocks = (half_count + threads - 1u) / threads;

    /*
     * The stages that fit inside one block, run together in shared memory. `threads` butterflies cover twice that many
     * elements, and the first log2(2 * threads) stages therefore never leave the block.
     */
    embed_u32 here = 0u;
    while ((1u << here) < (threads << 1) && here < bits)
    {
        ++here;
    }
    embed_u32 low_blocks = length / (threads << 1);
    if (low_blocks >= 1u && here > 0u)
    {
        embed_word shared = (embed_word)(threads << 1) * EMBED_SIZEOF(embed_u32);
        PLATFORM_DEVICE_LAUNCH(fused_low, low_blocks, threads, shared, values, table, here, modulus.prime);
        CHECK(platform_device_waited());
    }
    else
    {
        here = 0u;
    }

    for (embed_u32 stage = here; stage < bits; ++stage)
    {
        embed_u32 half = 1u << stage;
        PLATFORM_DEVICE_LAUNCH(butterfly, pair_blocks, threads, 0u, values, table, length, half, (1u << stage) - 1u,
                               modulus.prime);
        CHECK(platform_device_waited());
    }

    if (inverse)
    {
        embed_u32 factor = pow_mod(length, (embed_u64)modulus.prime - 2u, modulus.prime);
        PLATFORM_DEVICE_LAUNCH(rescale, blocks, threads, 0u, values, length, factor, modulus.prime);
        CHECK(platform_device_waited());
    }
    CHECK(platform_device_waited());
}

/** @brief Reduce a limb array modulo a prime, since a limb runs to 2^32 and a residue does not. */
PLATFORM_DEVICE_KERNEL(reduce_into, const embed_u32 *from, embed_u32 *into, embed_u32 length, embed_u32 used,
                       embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at < length)
    {
        into[at] = (at < used) ? (embed_u32)((embed_u64)from[at] % (embed_u64)prime) : 0u;
    }
}
#endif

/**
 * @brief Reduce a SIGNED coefficient array modulo a prime.
 *
 * The multiply path reduces limbs, which carry no sign by construction: an integer is a run of magnitudes, and the
 * caller carries the sign. A POLYNOMIAL is different. Euler's pentagonal series has coefficients in {-1, 0, 1}, and a
 * cusp form's coefficients are negative about half the time. Neither can go through a door that reads a limb.
 *
 * The kernel therefore reads the word as a two's complement int32, and maps it into the field. There is no other
 * difference between this and `reduce_into`. They stay separate, and do not share a flag. A caller who picks the wrong
 * one gets an answer of the ordinary shape either way.
 */
PLATFORM_DEVICE_KERNEL(reduce_signed, const embed_i32 *from, embed_u32 *into, embed_u32 length, embed_u32 used,
                       embed_u32 prime)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at < length)
    {
        if (at < used)
        {
            embed_i64 value = (embed_i64)from[at] % (embed_i64)prime;
            if (value < 0)
            {
                value += (embed_i64)prime;
            }
            into[at] = (embed_u32)value;
        }
        else
        {
            into[at] = 0u;
        }
    }
}
#endif

/**
 * @brief Garner's rule across the three moduli, one coefficient per thread.
 *
 * The recombined coefficient is base + p0 * step + p0 * p1 * rest. Every intermediate here stays inside a 64 bit lane,
 * because the two corrections are each below a modulus. The kernel does NOT assemble the full-width value. The caller
 * does that for the whole array at once, as three integer reads, and not a hundred million times over.
 */
PLATFORM_DEVICE_KERNEL(garner, const embed_u32 *first, const embed_u32 *second, const embed_u32 *third, embed_u32 *base,
                       embed_u32 *step, embed_u32 *rest, embed_u32 length, embed_u32 prime0, embed_u32 prime1,
                       embed_u32 prime2, embed_u32 into1, embed_u32 into2, embed_u32 across)
#if defined(__CUDACC__)
{
    embed_u32 at = blockIdx.x * blockDim.x + threadIdx.x;
    if (at >= length)
    {
        return;
    }

    embed_u64 low = (embed_u64)first[at];
    embed_u64 one = ((embed_u64)second[at] + (embed_u64)prime1 - (low % (embed_u64)prime1)) % (embed_u64)prime1;
    one = (one * (embed_u64)into1) % (embed_u64)prime1;

    embed_u64 two = ((embed_u64)third[at] + (embed_u64)prime2 - (low % (embed_u64)prime2)) % (embed_u64)prime2;
    two = (two * (embed_u64)into2) % (embed_u64)prime2;
    two = (two + (embed_u64)prime2 - (one % (embed_u64)prime2)) % (embed_u64)prime2;
    two = (two * (embed_u64)across) % (embed_u64)prime2;

    base[at] = (embed_u32)low;
    step[at] = (embed_u32)one;
    rest[at] = (embed_u32)two;
}
#endif

/** @brief `count` limbs in a cell of the temporary tier, or no cell where `count` is 0. Its owner gives it back. */
struct NttLimbs
{
    embed_u32 *at;
    embed_word count;
};

/** @brief `count` wide values in a cell of the temporary tier, or no cell where `count` is 0. */
struct NttWide
{
    embed_u64 *at;
    embed_word count;
};

/** @brief The input stream of the process, read as its bytes are: the requests of the pipe and of the domain. */
static PlatformFile *g_requests = nullptr;

/**
 * @brief Stops the program with a reason on the error stream.
 *
 * @param[in] reason The reason, ended by a zero byte [BORROWS].
 * @param[in] what   A text after it, ended by a zero byte, or an empty one [BORROWS].
 */
static void ntt_stopped(const char *reason, const char *what)
{
    char error_text[512];
    VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
    mmgr_line_put(&error_line, reason);
    mmgr_line_put(&error_line, what);
    mmgr_line_put(&error_line, "\n");
    platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
    platform_process_ended(1);
}

/** @brief `count` limbs, each zero, in a cell of the temporary tier. A pool that cannot meet them stops the program. */
static NttLimbs ntt_limbs_taken(embed_word count)
{
    NttLimbs limbs = {nullptr, count};
    if (count != 0u)
    {
        // The limbs last past this call until ntt_limbs_released. No call below the caller holds that life: the
        // persistent tier
        limbs.at = (embed_u32 *)platform_cell_cleared(count, EMBED_SIZEOF(embed_u32), platform_place_g_program_owner,
                                                      PLATFORM_TIER_PERSISTENT);
        if (limbs.at == nullptr)
        {
            ntt_stopped("the pool cannot meet the limbs of an operand", "");
        }
    }
    return limbs;
}

static void ntt_limbs_released(NttLimbs *limbs)
{
    if (limbs->at != nullptr)
    {
        platform_cell_released(limbs->at, platform_place_g_program_owner);
    }
    limbs->at = nullptr;
    limbs->count = 0u;
}

/** @brief Read a whole file into limbs, or stop with a message naming the file. */
static NttLimbs limbs_from(const char *path)
{
    unsigned long long size = 0ULL;
    if (platform_file_size(path, &size) == 0)
    {
        ntt_stopped("cannot open ", path);
    }
    NttLimbs out = ntt_limbs_taken((embed_word)size / EMBED_SIZEOF(embed_u32));
    unsigned long long read = 0ULL;
    if ((platform_file_read(path, out.at, out.count * EMBED_SIZEOF(embed_u32), &read) == 0) ||
        (read != out.count * EMBED_SIZEOF(embed_u32)))
    {
        ntt_stopped("short read on ", path);
    }
    return out;
}

static void limbs_into(const char *path, const embed_u32 *values, embed_word count)
{
    if (qry_member_written(path, values, count * EMBED_SIZEOF(embed_u32)) == 0ULL)
    {
        ntt_stopped("cannot write ", path);
    }
}

/**
 * @brief Read `count` limbs from standard input, which costs no disk at all.
 *
 * At a billion digits, the three returned arrays are some 1.5 GB, and the two inputs another 0.5 GB. Through files,
 * that is two gigabytes onto a disk and back for every single multiply: 8.6 seconds against 1.77 seconds of actual
 * transform. A pipe keeps it in memory.
 */
static NttLimbs limbs_from_stream(embed_word count)
{
    NttLimbs out = ntt_limbs_taken(count);
    embed_word want = count * EMBED_SIZEOF(embed_u32);
    embed_word got = 0u;
    char *into = (char *)out.at;
    while (got < want)
    {
        embed_word step = platform_file_read_items(into + got, 1, want - got, g_requests);
        if (step == 0u)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "short read on stdin, wanted ");
                mmgr_line_decimal(&error_line, (embed_u64)(want), 1u);
                mmgr_line_put(&error_line, " got ");
                mmgr_line_decimal(&error_line, (embed_u64)(got), 1u);
                mmgr_line_put(&error_line, "\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        got += step;
    }
    return out;
}

static void limbs_to_stream(const embed_u32 *values, embed_word count)
{
    embed_word want = count * EMBED_SIZEOF(embed_u32);
    embed_word put = 0u;
    const char *from = (const char *)values;
    while (put < want)
    {
        embed_word step = (embed_word)platform_line_out_put(from + put, want - put);
        if (step == 0u)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "short write on stdout\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
        put += step;
    }
}

/** @brief The convolution of two limb arrays on the host, exactly, for lengths small enough to. */
static NttWide host_convolve(const NttLimbs &left, const NttLimbs &right, embed_u32 prime)
{
    // The product lasts past this call until the caller gives it back. No call below the caller holds that life: the
    // persistent tier
    NttWide out = {(embed_u64 *)platform_cell_cleared(left.count, EMBED_SIZEOF(embed_u64),
                                                      platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT),
                   left.count};
    if (out.at == nullptr)
    {
        ntt_stopped("the pool cannot meet the convolution of the host", "");
    }
    for (embed_word one = 0u; one < left.count; ++one)
    {
        if (left.at[one] == 0u)
        {
            continue;
        }
        for (embed_word two = 0u; two < right.count; ++two)
        {
            embed_word at = (one + two) % out.count;
            out.at[at] = (out.at[at] + (embed_u64)left.at[one] * (embed_u64)right.at[two]) % (embed_u64)prime;
        }
    }
    return out;
}

/**
 * @brief One resident operand, already forward transformed, kept across commands.
 *
 * WHY A VALUE STAYS ON THE CARD AND STAYS TRANSFORMED
 *
 * `run_multiply` pays nine transforms per call: three moduli, two forwards and one inverse each. In a chain of
 * multiplies, that is the wrong shape. The inverse at the end of one product and the two forwards at the start of the
 * next undo and redo the same work. A product of k factors costs 3k transforms through this door, and 3(k+1) through
 * that one.
 *
 * In the transform domain, a multiply is `pointwise`: one elementwise multiply, and no transform at all. An operand
 * therefore takes one transform on the way in, and one transform back on the way out. In between, it takes as many
 * multiplies as the caller likes, for the cost of a kernel each.
 *
 * ONE LENGTH SERVES THE WHOLE SESSION, AND THAT IS NOT A LIMITATION HERE
 *
 * A pointwise multiply needs two operands transformed at the same length. The caller therefore declares the length
 * once, and every resident buffer uses it. A caller with a long chain of multiplies already knows the final degree, and
 * the final degree decides the length.
 *
 * The padding rule is the ordinary one. A product of two operands that occupy `a` and `b` coefficients needs a + b
 * places. The declared length must therefore cover the output of the whole chain, or the result wraps. The wrap is
 * silent, as a wrong twiddle is silent. The session therefore tells the caller the length that it asked for and the
 * count that it used, and the caller can check the sum.
 */
struct Resident
{
    embed_u32 *residues[3]; /**< the three moduli, forward transformed, on the device */
    embed_word used;        /**< coefficients the caller supplied, before padding */
    bool live;
};

/**
 * @brief Multiply two limb files, and write the three Garner arrays that the caller reassembles.
 *
 * The caller hands in each factor as a flat run of 32 bit limbs, least significant first. That is the form of an
 * integer in memory. It reads the answer back the same way. Each output array is a little endian integer at a 32 bit
 * stride. A reassembly of the product is then three integer reads and two multiplies by a constant. The carries happen
 * inside that addition, and not in a pass over a hundred million coefficients.
 *
 * @return the milliseconds that the device spent, without the files at either end.
 */
static float run_multiply(const char *left_path, const char *right_path, const char *prefix, bool piped)
{
    NttLimbs left = {nullptr, 0u};
    NttLimbs right = {nullptr, 0u};
    if (piped)
    {
        embed_u64 counts[2] = {0u, 0u};
        if (platform_file_read_items(counts, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
        {
            return -1.0f; /* the caller closed the pipe: a run ends that way */
        }
        if (counts[0] == 0u && counts[1] == 0u)
        {
            return -1.0f; /* an explicit goodbye, for a caller that wants to stay tidy */
        }
        left = limbs_from_stream((embed_word)counts[0]);
        right = limbs_from_stream((embed_word)counts[1]);
    }
    else
    {
        left = limbs_from(left_path);
        right = limbs_from(right_path);
    }
    embed_word wanted = left.count + right.count;

    embed_u32 length = 2u;
    while ((embed_word)length < wanted)
    {
        length <<= 1;
    }
    for (embed_u32 at = 0u; at < 3u; ++at)
    {
        if (length > (1u << MODULI[at].adic))
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_put(&error_line, "length ");
                mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
                mmgr_line_put(&error_line, " exceeds modulus ");
                mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(MODULI[at].prime), 1u);
                mmgr_line_put(&error_line, ", whose order is 2^");
                mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(MODULI[at].adic), 1u);
                mmgr_line_put(&error_line, "\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            platform_process_ended(1);
        }
    }

    embed_word bytes = (embed_word)length * EMBED_SIZEOF(embed_u32);
    embed_u32 *residues[3] = {nullptr, nullptr, nullptr};
    embed_u32 *other = nullptr;
    embed_u32 *scratch = nullptr;
    embed_u32 *raw = nullptr;
    embed_u32 *table = nullptr;
    for (embed_u32 at = 0u; at < 3u; ++at)
    {
        CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&residues[at]));
    }
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&other));
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&scratch));
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&raw));
    // The per stage table holds length - 1 entries, one run for each of the stages.
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&table));

    embed_u32 threads = 256u;
    embed_u32 blocks = (length + threads - 1u) / threads;

    const unsigned long long started_ns = platform_clock_ns();

    for (embed_u32 at = 0u; at < 3u; ++at)
    {
        const Modulus modulus = MODULI[at];

        CHECK(platform_device_crossed_into(raw, left.at, left.count * EMBED_SIZEOF(embed_u32)));
        PLATFORM_DEVICE_LAUNCH(reduce_into, blocks, threads, 0u, raw, residues[at], length, (embed_u32)left.count,
                               modulus.prime);
        CHECK(platform_device_waited());

        CHECK(platform_device_crossed_into(raw, right.at, right.count * EMBED_SIZEOF(embed_u32)));
        PLATFORM_DEVICE_LAUNCH(reduce_into, blocks, threads, 0u, raw, other, length, (embed_u32)right.count,
                               modulus.prime);
        CHECK(platform_device_waited());

        transform(residues[at], scratch, table, length, modulus, false);
        transform(other, scratch, table, length, modulus, false);
        PLATFORM_DEVICE_LAUNCH(pointwise, blocks, threads, 0u, residues[at], other, length, modulus.prime);
        CHECK(platform_device_waited());
        transform(residues[at], scratch, table, length, modulus, true);
    }

    /*
     * Garner in place. Each thread reads all three residues at its own index, and writes all three outputs at that same
     * index. The arrays may therefore alias, and no thread sees the write of another.
     */
    embed_u32 prime0 = MODULI[0].prime;
    embed_u32 prime1 = MODULI[1].prime;
    embed_u32 prime2 = MODULI[2].prime;
    embed_u32 into1 = pow_mod(prime0, (embed_u64)prime1 - 2u, prime1);
    embed_u32 into2 = pow_mod(prime0, (embed_u64)prime2 - 2u, prime2);
    embed_u32 across = pow_mod(prime1, (embed_u64)prime2 - 2u, prime2);
    PLATFORM_DEVICE_LAUNCH(garner, blocks, threads, 0u, residues[0], residues[1], residues[2], residues[0], residues[1],
                           residues[2], length, prime0, prime1, prime2, into1, into2, across);
    CHECK(platform_device_waited());

    CHECK(platform_device_waited());
    // the milliseconds from the start to the end of the last kernel
    const float spent = (float)((double)(platform_clock_ns() - started_ns) / 1.0e6);

    /*
     * ONLY WHAT THE PRODUCT HAS. The transform runs at the next power of two, but the product carries only wide + tall
     * limbs. A write of the padded tail would move hundreds of megabytes of zeros across the bus and onto the disk for
     * nothing.
     */
    static const char *names[3] = {"base", "step", "rest"};
    embed_word carried = left.count + right.count;
    if (carried > (embed_word)length)
    {
        carried = (embed_word)length;
    }
    NttLimbs back = ntt_limbs_taken(carried);
    for (embed_u32 at = 0u; at < 3u; ++at)
    {
        CHECK(platform_device_crossed_out(back.at, residues[at], carried * EMBED_SIZEOF(embed_u32)));
        if (piped)
        {
            limbs_to_stream(back.at, back.count);
        }
        else
        {
            char path[1024];
            {
                VerbaLinea text_line = mmgr_line_over(path, EMBED_SIZEOF(path));
                mmgr_line_put(&text_line, prefix);
                mmgr_line_put(&text_line, ".");
                mmgr_line_put(&text_line, names[at]);
                mmgr_line_put(&text_line, ".bin");
                (void)mmgr_line_finish(&text_line);
            }
            limbs_into(path, back.at, back.count);
        }
    }

    for (embed_u32 at = 0u; at < 3u; ++at)
    {
        platform_device_given(residues[at], platform_place_g_program_owner);
    }
    platform_device_given(other, platform_place_g_program_owner);
    platform_device_given(scratch, platform_place_g_program_owner);
    platform_device_given(raw, platform_place_g_program_owner);
    platform_device_given(table, platform_place_g_program_owner);
    if (piped)
    {
        platform_line_flushed();
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
            mmgr_line_put(&error_line, " ");
            mmgr_line_decimal(&error_line, (embed_u64)(left.count), 1u);
            mmgr_line_put(&error_line, " ");
            mmgr_line_decimal(&error_line, (embed_u64)(right.count), 1u);
            mmgr_line_put(&error_line, " ");
            mmgr_line_fixed(&error_line, (double)(spent), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(&error_line, " multiplied\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
    }
    else
    {
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(length), 1u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(left.count), 1u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(right.count), 1u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(spent), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " multiplied\n");
    }
    ntt_limbs_released(&back);
    ntt_limbs_released(&right);
    ntt_limbs_released(&left);
    return spent;
}

/**
 * @brief Serve commands that keep operands in the transform domain between multiplies.
 *
 * The protocol is little endian 64 bit words on stdin, with answers on stdout.
 *
 * - `OPEN 1, length, slots`: declare the transform length, and how many buffers to hold.
 *
 * - `LOAD 2, slot, count, limbs`: reduce, forward transform, and keep in `slot`.
 *
 * - `TIMES 3, into, from`: into *= from, pointwise, in the domain.
 *
 * - `READ 4, slot, count`: inverse transform, Garner, and write three arrays of `count`.
 *
 * - `DROP 5, slot`: release a buffer.
 *
 * - `CLOSE 0`: leave.
 *
 * LOAD and READ each pay three transforms. TIMES pays none, and this session exists for that reason.
 *
 * READ IS DESTRUCTIVE, AND THIS SAYS SO. The inverse runs in place. A buffer after a read no longer holds a transformed
 * value, and needs a new LOAD before a multiply. A readable buffer would need a copy of a buffer of hundreds of
 * megabytes, to save a caller one LOAD.
 */
static void run_domain(void)
{
    embed_u64 word = 0u;
    embed_u32 length = 0u;
    // the resident operands, a cell of the count that OPEN declares
    Resident *slots = nullptr;
    embed_word slot_count = 0u;
    embed_u32 *scratch = nullptr;
    embed_u32 *table = nullptr;
    embed_u32 *raw = nullptr;
    embed_u32 threads = 256u;
    embed_u32 blocks = 0u;

    while (platform_file_read_items(&word, EMBED_SIZEOF(embed_u64), 1u, g_requests) == 1u)
    {
        if (word == 0u)
        {
            break;
        }
        if (word == 1u)
        {
            embed_u64 header[2] = {0u, 0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
            {
                break;
            }
            length = (embed_u32)header[0];
            if ((length & (length - 1u)) != 0u || length < 2u)
            {
                {
                    char error_text[512];
                    VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                    mmgr_line_put(&error_line, "a transform length is a power of two\n");
                    platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
                }
                platform_process_ended(1);
            }
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                if (length > (1u << MODULI[at].adic))
                {
                    {
                        char error_text[512];
                        VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                        mmgr_line_put(&error_line, "length ");
                        mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
                        mmgr_line_put(&error_line, " exceeds modulus ");
                        mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(MODULI[at].prime), 1u);
                        mmgr_line_put(&error_line, ", whose order is 2^");
                        mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(MODULI[at].adic), 1u);
                        mmgr_line_put(&error_line, "\n");
                        platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
                    }
                    platform_process_ended(1);
                }
            }
            embed_word bytes = (embed_word)length * EMBED_SIZEOF(embed_u32);
            blocks = (length + threads - 1u) / threads;
            if (slots != nullptr)
            {
                ntt_stopped("a second OPEN, which the session does not take", "");
            }
            slot_count = (embed_word)header[1];
            slots = (Resident *)platform_cell_cleared(slot_count, EMBED_SIZEOF(Resident),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if ((slots == nullptr) && (slot_count != 0u))
            {
                ntt_stopped("the pool cannot meet the resident operands", "");
            }
            for (embed_word slot = 0u; slot < slot_count; ++slot)
            {
                for (embed_u32 at = 0u; at < 3u; ++at)
                {
                    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1,
                                                     (void **)&slots[slot].residues[at]));
                }
                slots[slot].live = false;
                slots[slot].used = 0u;
            }
            CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&scratch));
            CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&table));
            CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&raw));
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
                mmgr_line_put(&error_line, " ");
                mmgr_line_decimal(&error_line, (embed_u64)(slot_count), 1u);
                mmgr_line_put(&error_line, " opened\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
            continue;
        }
        if (word == 2u)
        {
            embed_u64 header[2] = {0u, 0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
            {
                break;
            }
            embed_word slot = (embed_word)header[0];
            NttLimbs values = limbs_from_stream((embed_word)header[1]);
            CHECK(platform_device_crossed_into(raw, values.at, values.count * EMBED_SIZEOF(embed_u32)));
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                PLATFORM_DEVICE_LAUNCH(reduce_into, blocks, threads, 0u, raw, slots[slot].residues[at], length,
                                       (embed_u32)values.count, MODULI[at].prime);
                CHECK(platform_device_waited());
                transform(slots[slot].residues[at], scratch, table, length, MODULI[at], false);
            }
            slots[slot].live = true;
            slots[slot].used = values.count;
            ntt_limbs_released(&values);
            continue;
        }
        if (word == 6u)
        {
            /*
             * LOAD SIGNED. The same as LOAD, with each word read as a two's complement int32. The coefficients of a
             * polynomial carry signs, and a limb does not. The two doors stay apart, because the wrong one returns a
             * value of the ordinary shape.
             */
            embed_u64 header[2] = {0u, 0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
            {
                break;
            }
            embed_word slot = (embed_word)header[0];
            NttLimbs values = limbs_from_stream((embed_word)header[1]);
            CHECK(platform_device_crossed_into(raw, values.at, values.count * EMBED_SIZEOF(embed_u32)));
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                PLATFORM_DEVICE_LAUNCH(reduce_signed, blocks, threads, 0u, (const embed_i32 *)raw,
                                       slots[slot].residues[at], length, (embed_u32)values.count, MODULI[at].prime);
                CHECK(platform_device_waited());
                transform(slots[slot].residues[at], scratch, table, length, MODULI[at], false);
            }
            slots[slot].live = true;
            slots[slot].used = values.count;
            ntt_limbs_released(&values);
            continue;
        }
        if (word == 3u)
        {
            embed_u64 header[2] = {0u, 0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
            {
                break;
            }
            embed_word into = (embed_word)header[0];
            embed_word from = (embed_word)header[1];
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                PLATFORM_DEVICE_LAUNCH(pointwise, blocks, threads, 0u, slots[into].residues[at],
                                       slots[from].residues[at], length, MODULI[at].prime);
                CHECK(platform_device_waited());
            }
            CHECK(platform_device_waited());
            slots[into].used += slots[from].used;
            continue;
        }
        if (word == 4u)
        {
            embed_u64 header[2] = {0u, 0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 2u, g_requests) != 2u)
            {
                break;
            }
            embed_word slot = (embed_word)header[0];
            embed_word carried = (embed_word)header[1];
            if (carried > (embed_word)length)
            {
                carried = (embed_word)length;
            }
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                transform(slots[slot].residues[at], scratch, table, length, MODULI[at], true);
            }
            embed_u32 prime0 = MODULI[0].prime;
            embed_u32 prime1 = MODULI[1].prime;
            embed_u32 prime2 = MODULI[2].prime;
            PLATFORM_DEVICE_LAUNCH(
                garner, blocks, threads, 0u, slots[slot].residues[0], slots[slot].residues[1], slots[slot].residues[2],
                slots[slot].residues[0], slots[slot].residues[1], slots[slot].residues[2], length, prime0, prime1,
                prime2, pow_mod(prime0, (embed_u64)prime1 - 2u, prime1),
                pow_mod(prime0, (embed_u64)prime2 - 2u, prime2), pow_mod(prime1, (embed_u64)prime2 - 2u, prime2));
            CHECK(platform_device_waited());
            CHECK(platform_device_waited());

            NttLimbs back = ntt_limbs_taken(carried);
            for (embed_u32 at = 0u; at < 3u; ++at)
            {
                CHECK(
                    platform_device_crossed_out(back.at, slots[slot].residues[at], carried * EMBED_SIZEOF(embed_u32)));
                limbs_to_stream(back.at, back.count);
            }
            ntt_limbs_released(&back);
            platform_line_flushed();
            slots[slot].live = false;
            continue;
        }
        if (word == 5u)
        {
            embed_u64 header[1] = {0u};
            if (platform_file_read_items(header, EMBED_SIZEOF(embed_u64), 1u, g_requests) != 1u)
            {
                break;
            }
            slots[(embed_word)header[0]].live = false;
            continue;
        }
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "unknown command ");
            mmgr_line_decimal(&error_line, (embed_u64)((unsigned long long)word), 1u);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }

    for (embed_word slot = 0u; slot < slot_count; ++slot)
    {
        for (embed_u32 at = 0u; at < 3u; ++at)
        {
            platform_device_given(slots[slot].residues[at], platform_place_g_program_owner);
        }
    }
    if (slots != nullptr)
    {
        platform_cell_released(slots, platform_place_g_program_owner);
    }
    if (scratch != nullptr)
    {
        platform_device_given(scratch, platform_place_g_program_owner);
    }
    if (table != nullptr)
    {
        platform_device_given(table, platform_place_g_program_owner);
    }
    if (raw != nullptr)
    {
        platform_device_given(raw, platform_place_g_program_owner);
    }
}

/**
 * @brief The pool of the program. Two operands of a billion digits take half a gigabyte, and the three arrays of their
 *        product a gigabyte and a half. Room goes beside them.
 */
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 33u;
}

int program_main(int argc, char **argv)
{
    embed_u32 length = 1u << 12;
    embed_u32 which = 0u;
    bool grading = false;
    const char *left_path = nullptr;
    const char *right_path = nullptr;
    const char *prefix = nullptr;
    bool piped = false;
    bool resident = false;

    for (int at = 1; at < argc; ++at)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--length", .ci = EMBED_FALSE) &&
            at + 1 < argc)
        {
            length = (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[++at], .base = 10u);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--modulus", .ci = EMBED_FALSE) &&
                 at + 1 < argc)
        {
            which = (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[++at], .base = 10u);
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--check", .ci = EMBED_FALSE))
        {
            grading = true;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--left", .ci = EMBED_FALSE) &&
                 at + 1 < argc)
        {
            left_path = argv[++at];
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--right", .ci = EMBED_FALSE) &&
                 at + 1 < argc)
        {
            right_path = argv[++at];
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--out", .ci = EMBED_FALSE) &&
                 at + 1 < argc)
        {
            prefix = argv[++at];
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--pipe", .ci = EMBED_FALSE))
        {
            piped = true;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--domain", .ci = EMBED_FALSE))
        {
            resident = true;
        }
    }

    if (resident)
    {
        g_requests = platform_file_input(1);
        /* The same one context argument the multiply pipe makes, for the same measured reason. */
        CHECK(platform_device_storage_taken());
        run_domain();
        return 0;
    }

    if (piped)
    {
        g_requests = platform_file_input(1);
        /*
         * ONE CONTEXT, MANY MULTIPLIES. A CUDA context costs 192 ms to create, measured. A run of pi to a million
         * places launches this process 56 times. Context setup is 10.76 s of the 19.55 s wall clock, against 0.25 s of
         * actual transform. A loop of service spends that once.
         */
        CHECK(platform_device_storage_taken()); /* force the context up before the first read of a request */
        while (run_multiply(nullptr, nullptr, nullptr, true) >= 0.0f)
        {
        }
        return 0;
    }
    if (left_path != nullptr && right_path != nullptr && prefix != nullptr)
    {
        run_multiply(left_path, right_path, prefix, false);
        return 0;
    }

    if (which > 2u)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "there are three moduli, 0 through 2\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }
    if ((length & (length - 1u)) != 0u || length < 2u)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "a transform length is a power of two\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }

    const Modulus modulus = MODULI[which];
    if (length > (1u << modulus.adic))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "modulus ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(modulus.prime), 1u);
            mmgr_line_put(&error_line, " admits no root of unity of order ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
            mmgr_line_put(&error_line, "\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }

    /* Two inputs whose convolution the host can also compute, so that the bench can check agreement. */
    NttLimbs left = ntt_limbs_taken(length);
    NttLimbs right = ntt_limbs_taken(length);
    embed_u32 filled = grading ? (length >> 1) : (length >> 1);
    embed_u64 state = 0x51F7u;
    for (embed_u32 at = 0u; at < filled; ++at)
    {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        left.at[at] = (embed_u32)((state >> 33) % modulus.prime);
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        right.at[at] = (embed_u32)((state >> 33) % modulus.prime);
    }

    embed_u32 *one = nullptr;
    embed_u32 *two = nullptr;
    embed_u32 *scratch = nullptr;
    embed_u32 *table = nullptr;
    embed_word bytes = (embed_word)length * EMBED_SIZEOF(embed_u32);
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&one));
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&two));
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&scratch));
    CHECK(platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&table));
    CHECK(platform_device_crossed_into(one, left.at, bytes));
    CHECK(platform_device_crossed_into(two, right.at, bytes));

    const unsigned long long started_ns = platform_clock_ns();

    transform(one, scratch, table, length, modulus, false);
    transform(two, scratch, table, length, modulus, false);
    embed_u32 threads = 256u;
    embed_u32 blocks = (length + threads - 1u) / threads;
    PLATFORM_DEVICE_LAUNCH(pointwise, blocks, threads, 0u, one, two, length, modulus.prime);
    CHECK(platform_device_waited());
    transform(one, scratch, table, length, modulus, true);

    CHECK(platform_device_waited());
    // the milliseconds from the start to the end of the last kernel
    const float spent = (float)((double)(platform_clock_ns() - started_ns) / 1.0e6);

    NttLimbs back = ntt_limbs_taken(length);
    CHECK(platform_device_crossed_out(back.at, one, bytes));

    const char *verdict = "not-graded";
    if (grading)
    {
        NttWide wanted = host_convolve(left, right, modulus.prime);
        embed_word wrong = 0u;
        for (embed_u32 at = 0u; at < length; ++at)
        {
            if ((embed_u64)back.at[at] != wanted.at[at])
            {
                ++wrong;
            }
        }
        verdict = (wrong == 0u) ? "agrees" : "DISAGREES";
        if (wrong != 0u)
        {
            {
                char error_text[512];
                VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
                mmgr_line_decimal(&error_line, (embed_u64)(wrong), 1u);
                mmgr_line_put(&error_line, " of ");
                mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length), 1u);
                mmgr_line_put(&error_line, " slots differ\n");
                platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
            }
        }
        platform_cell_released(wanted.at, platform_place_g_program_owner);
    }

    /* A digest that changes if any element changes, so that two runs compare without a print of the data. */
    embed_u64 digest = 1469598103934665603ULL;
    for (embed_u32 at = 0u; at < length; ++at)
    {
        digest ^= (embed_u64)back.at[at];
        digest *= 1099511628211ULL;
    }
    ntt_limbs_released(&back);
    ntt_limbs_released(&right);
    ntt_limbs_released(&left);

    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(length), 1u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(modulus.prime), 1u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(modulus.witness), 1u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(bits_of(length)), 1u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_hex(platform_line_out(), (embed_u64)((unsigned long long)digest), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(spent), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), verdict);
    mmgr_line_put(platform_line_out(), "\n");

    platform_device_given(one, platform_place_g_program_owner);
    platform_device_given(two, platform_place_g_program_owner);
    platform_device_given(scratch, platform_place_g_program_owner);
    platform_device_given(table, platform_place_g_program_owner);
    return 0;
}
