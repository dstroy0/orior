// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_core.h: the decisions of the context coder that the host and the device both compile. A probability, its step,
// the range coder's code of one bit, the squash, and the contexts of one value. The host's C and the device's kernels
// include this one copy. Thus a crystal that the device codes decodes on the host, and the reverse
#ifndef KCR_CORE_H
#define KCR_CORE_H

#include "../../file_defs/kcr/kcr_codec.h"
#include "embed_compiler_directives.h"

#if defined(__CUDACC__)
#define KCR_CORE __host__ __device__ static inline
#else
#define KCR_CORE EMBED_INLINE
#endif

#define KCR_PROB_ONE 65536u
#define KCR_PROB_HALF 32768u
// The clamp keeps both parts of a split nonzero at the smallest range the coder normalizes to
#define KCR_PROB_MIN 32u
#define KCR_PROB_MAX (KCR_PROB_ONE - 32u)
#define KCR_RATE_FAST 4u
#define KCR_RATE_SLOW 7u
#define KCR_TOP (1u << 24)
// past this count both estimates step at their own fixed rates. Thus the count stops there
#define KCR_SEEN_CAP (1u << KCR_RATE_SLOW)

KCR_CORE unsigned int kcr_prob_zero(const KcrProb *prob)
{
    const unsigned int mean = ((unsigned int)prob->fast + (unsigned int)prob->slow) >> 1;
    return (mean < KCR_PROB_MIN) ? KCR_PROB_MIN : ((mean > KCR_PROB_MAX) ? KCR_PROB_MAX : mean);
}

// One step of an estimate toward `target`: by 1/(seen + 2) while that is faster than 2^-rate, then by 2^-rate. The
// division takes exact integers. Thus the decoder steps as the encoder did
KCR_CORE unsigned int kcr_prob_step(unsigned int estimate, unsigned int target, unsigned int seen, unsigned int rate)
{
    // The estimate and the target lie in 0 to 65536. Thus the gap and its quotient fit in an int
    const int gap = (int)target - (int)estimate;
    if ((seen + 2u) < (1u << rate))
    {
        return (unsigned int)((int)estimate + (gap / (int)(seen + 2u)));
    }
    return (unsigned int)((int)estimate + ((gap >= 0) ? (gap >> rate) : -((-gap) >> rate)));
}

// A count at its cap is past both rates. Both estimates then step by their shifts, and the count stays. One test of
// the cap takes that path, where the general path tests the count three times
KCR_CORE void kcr_prob_update(KcrProb *prob, unsigned int coded)
{
    const unsigned int target = (coded == 0u) ? KCR_PROB_ONE : 0u;
    if (prob->seen == KCR_SEEN_CAP)
    {
        const int fast_gap = (int)target - (int)prob->fast;
        const int slow_gap = (int)target - (int)prob->slow;
        prob->fast = (unsigned short)((int)prob->fast + ((fast_gap >= 0) ? (fast_gap >> KCR_RATE_FAST)
                                                                         : -((-fast_gap) >> KCR_RATE_FAST)));
        prob->slow = (unsigned short)((int)prob->slow + ((slow_gap >= 0) ? (slow_gap >> KCR_RATE_SLOW)
                                                                         : -((-slow_gap) >> KCR_RATE_SLOW)));
        return;
    }
    prob->fast = (unsigned short)kcr_prob_step(prob->fast, target, prob->seen, KCR_RATE_FAST);
    prob->slow = (unsigned short)kcr_prob_step(prob->slow, target, prob->seen, KCR_RATE_SLOW);
    prob->seen = (unsigned char)(prob->seen + ((prob->seen < KCR_SEEN_CAP) ? 1u : 0u));
}

KCR_CORE void kcr_range_put(KcrRange *range, unsigned char byte)
{
    if (range->lead != 0)
    {
        range->lead = 0;
        return;
    }
    if (range->at < range->capacity)
    {
        range->bytes[range->at] = byte;
    }
    else if (range->bytes != 0)
    {
        range->overflow = 1;
    }
    range->zeros = (byte == 0u) ? (range->zeros + 1ULL) : 0ULL;
    range->at += 1ULL;
}

KCR_CORE unsigned char kcr_range_take(KcrRange *range)
{
    const unsigned char byte = (range->at < range->capacity) ? range->bytes[range->at] : (unsigned char)0u;
    range->at += 1ULL;
    return byte;
}

// The range at its start in `role` over `capacity` bytes of `bytes`. A decode reads the code's first four bytes
KCR_CORE void kcr_range_opened(KcrRange *range, unsigned int role, unsigned char *bytes, unsigned long long capacity)
{
    range->role = role;
    range->low = 0ULL;
    range->range = 0xFFFFFFFFu;
    range->code = 0u;
    range->cache = 0u;
    range->cache_size = 1ULL;
    range->bytes = bytes;
    range->capacity = capacity;
    range->at = 0ULL;
    range->overflow = 0;
    range->lead = (role == KCR_ROLE_ENCODE) ? 1 : 0;
    range->zeros = 0ULL;
    if (role == KCR_ROLE_DECODE)
    {
        // the code's first byte is the 0 that the stream does not hold
        for (unsigned int count = 0u; count < 4u; count += 1u)
        {
            range->code = (range->code << 8) | kcr_range_take(range);
        }
    }
}

// The carry of the low end reaches bytes that the coder already decided. The cache holds the last byte and the run of
// 0xFF bytes after it, until a carry or its absence settles them
KCR_CORE void kcr_range_shift(KcrRange *range)
{
    if (((unsigned int)range->low < 0xFF000000u) || ((range->low >> 32) != 0ULL))
    {
        unsigned char held = range->cache;
        const unsigned char carry = (unsigned char)(range->low >> 32);
        do
        {
            kcr_range_put(range, (unsigned char)(held + carry));
            held = 0xFFu;
            range->cache_size -= 1ULL;
        } while (range->cache_size != 0ULL);
        range->cache = (unsigned char)((unsigned int)range->low >> 24);
    }
    range->cache_size += 1ULL;
    range->low = (unsigned long long)((unsigned int)range->low << 8);
}

// One binary decision at the chance `zero` of a 0, in 1/65536: encoded from `bit`, or decoded and returned
KCR_CORE unsigned int kcr_code(KcrRange *range, unsigned int zero, unsigned int bit, unsigned int role)
{
    const unsigned int bound = (range->range >> 16) * zero;
    unsigned int coded = bit;
    if (role == KCR_ROLE_ENCODE)
    {
        if (bit == 0u)
        {
            range->range = bound;
        }
        else
        {
            range->low += bound;
            range->range -= bound;
        }
        while (range->range < KCR_TOP)
        {
            range->range <<= 8;
            kcr_range_shift(range);
        }
    }
    else
    {
        if (range->code < bound)
        {
            range->range = bound;
            coded = 0u;
        }
        else
        {
            range->code -= bound;
            range->range -= bound;
            coded = 1u;
        }
        while (range->range < KCR_TOP)
        {
            range->range <<= 8;
            range->code = (range->code << 8) | kcr_range_take(range);
        }
    }
    return coded;
}

// One binary decision by one probability. Both roles adapt it alike. Thus the decoder's model follows the encoder's
KCR_CORE unsigned int kcr_bit(KcrRange *range, KcrProb *prob, unsigned int bit, unsigned int role)
{
    const unsigned int coded = kcr_code(range, kcr_prob_zero(prob), bit, role);
    kcr_prob_update(prob, coded);
    return coded;
}

// A bit at even odds: no model learns a low mantissa bit, which carries the noise's own draw
KCR_CORE unsigned int kcr_bit_even(KcrRange *range, unsigned int bit, unsigned int role)
{
    return kcr_code(range, KCR_PROB_HALF, bit, role);
}

// The encode's end: the value from low up to low + range - 1 with the most low zero bits, and the bytes that hold it.
// The caller then drops the zero bytes at the end, since a decode reads 0 there
KCR_CORE void kcr_range_close(KcrRange *range)
{
    const unsigned long long last = range->low + (unsigned long long)range->range - 1ULL;
    for (unsigned int zeros = 32u; zeros > 0u; zeros -= 1u)
    {
        const unsigned long long mask = (1ULL << zeros) - 1ULL;
        const unsigned long long value = (range->low + mask) & ~mask;
        if (value <= last)
        {
            range->low = value;
            break;
        }
    }
    for (unsigned int count = 0u; count < 5u; count += 1u)
    {
        kcr_range_shift(range);
    }
}

// The logistic squash, 1 / (1 + e^-x), with x in 1/256 and the answer in 1/4096: 33 points 128 apart, read between
// by straight lines. Every step is an integer. Thus encoder and decoder mix alike on any machine. The device reads
// its own copy of the points from its constant memory
#define KCR_SQUASH_POINT_LIST                                                                                          \
    {1,    2,    3,    6,    10,   16,   27,   45,   73,   120,  194,  310,  488,  747,  1101, 1546, 2047,             \
     2549, 2994, 3348, 3607, 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4094}
static const int KCR_SQUASH_POINTS[33] = KCR_SQUASH_POINT_LIST;
#if defined(__CUDACC__)
static __constant__ int KCR_SQUASH_POINTS_DEVICE[33] = KCR_SQUASH_POINT_LIST;
#endif

KCR_CORE int kcr_squash(int x)
{
    if (x > 2047)
    {
        return 4095;
    }
    if (x < -2047)
    {
        return 1;
    }
#if defined(__CUDA_ARCH__)
    const int *const points = KCR_SQUASH_POINTS_DEVICE;
#else
    const int *const points = KCR_SQUASH_POINTS;
#endif
    const int within = x & 127;
    const int at = (x >> 7) + 16;
    return ((points[at] * (128 - within)) + (points[at + 1] * within) + 64) >> 7;
}

// A probability's chance of a 1 in 1/4096, kept off both ends
KCR_CORE int kcr_one_4096(const KcrProb *prob)
{
    const int one = (int)((KCR_PROB_ONE - kcr_prob_zero(prob)) >> 4);
    return (one < 1) ? 1 : ((one > 4095) ? 4095 : one);
}

// A probability's chance of a 1 in 1/4096 from its slow estimate alone, kept off both ends
KCR_CORE int kcr_slow_one_4096(const KcrProb *prob)
{
    const unsigned int slow = prob->slow;
    const unsigned int zero = (slow < KCR_PROB_MIN) ? KCR_PROB_MIN : ((slow > KCR_PROB_MAX) ? KCR_PROB_MAX : slow);
    const int one = (int)((KCR_PROB_ONE - zero) >> 4);
    return (one < 1) ? 1 : ((one > 4095) ? 4095 : one);
}

// a sum in the logistic domain, in 1/256 after the shift, kept inside the squash's span
KCR_CORE int kcr_logit_clamped(long long dot)
{
    const long long scaled = dot >> 16;
    return (scaled > 2047LL) ? 2047 : ((scaled < -2047LL) ? -2047 : (int)scaled);
}

// the chance of a 0, in 1/65536, of a chance of a 1 in 1/4096, kept off both ends
KCR_CORE unsigned int kcr_zero_of(int one)
{
    const unsigned int zero = (unsigned int)(4096 - one) << 4;
    return (zero < KCR_PROB_MIN) ? KCR_PROB_MIN : ((zero > KCR_PROB_MAX) ? KCR_PROB_MAX : zero);
}

KCR_CORE unsigned int kcr_bit_length(unsigned long long value)
{
#if defined(__CUDA_ARCH__)
    return 64u - (unsigned int)__clzll((long long)value);
#else
    unsigned int length = 0u;
    while (value != 0ULL)
    {
        length += 1u;
        value >>= 1;
    }
    return length;
#endif
}

KCR_CORE unsigned long long kcr_magnitude(int value)
{
    return (value >= 0) ? (unsigned long long)value : (unsigned long long)(-(long long)value);
}

// The magnitude sum on a half-octave scale: two buckets an octave. Each context spans a ratio of about 1.4
KCR_CORE unsigned int kcr_bucket(unsigned long long sum)
{
    if (sum == 0ULL)
    {
        return 0u;
    }
    const unsigned int length = kcr_bit_length(sum);
    const unsigned int half = (length >= 2u) ? (unsigned int)((sum >> (length - 2u)) & 1ULL) : 0u;
    const unsigned int bucket = (2u * length) - 1u + half;
    return (bucket < KCR_BUCKETS) ? bucket : (KCR_BUCKETS - 1u);
}

// 0 for zero, 1 for a positive value, 2 for a negative value
KCR_CORE unsigned int kcr_sign_of(int value)
{
    return (value == 0) ? 0u : ((value > 0) ? 1u : 2u);
}

// The bit lengths of two neighbors, each capped, as one context: the exact scale of the nearest two, where the
// bucket sums a wider neighborhood
KCR_CORE unsigned int kcr_lengths_context(int west, int north)
{
    const unsigned int west_length = kcr_bit_length(kcr_magnitude(west));
    const unsigned int north_length = kcr_bit_length(kcr_magnitude(north));
    const unsigned int cap = KCR_LENGTH_CAP - 1u;
    return (((west_length < cap) ? west_length : cap) * KCR_LENGTH_CAP) + ((north_length < cap) ? north_length : cap);
}

// The neighbors of one value that its contexts read, each 0 where the band has none. `parent` is the magnitude of
// the parent on the floor above, and `previous` the magnitude of the value at the same index in the lattice before
typedef struct
{
    int west;
    int west2;
    int north;
    int north_west;
    int north_east;
    int north2;
    int before;
    int parent_ok;
    unsigned long long parent;
    unsigned long long previous;
} KcrNeighbors;

// The contexts of one value from its neighbors. The walk and the strips both read this one rule
KCR_CORE void kcr_contexts_formed(const KcrNeighbors *near, unsigned int class_at, KcrContexts *contexts)
{
    const unsigned long long local = (4ULL * (kcr_magnitude(near->west) + kcr_magnitude(near->north))) +
                                     (2ULL * (kcr_magnitude(near->north_west) + kcr_magnitude(near->north_east)));
    unsigned long long sum = local + kcr_magnitude(near->west2) + kcr_magnitude(near->north2) +
                             (3ULL * kcr_magnitude(near->before)) + (3ULL * near->previous);
    unsigned int parent_length = 0u;
    if (near->parent_ok != 0)
    {
        sum += 2ULL * near->parent;
        parent_length = kcr_bit_length(near->parent);
        parent_length = (parent_length < KCR_PARENT_LENGTHS) ? parent_length : (KCR_PARENT_LENGTHS - 1u);
    }
    contexts->class_at = class_at;
    contexts->bucket = kcr_bucket(sum);
    contexts->second = (3u * kcr_bucket(local)) + kcr_sign_of(near->west);
    contexts->third = kcr_lengths_context(near->west, near->north);
    contexts->sign = (3u * kcr_sign_of(near->west)) + kcr_sign_of(near->north);
    contexts->parent = parent_length;
}

// the index in the lattice of a parent's row on the floor above, the band's parent at (t, z, y) clamped into it
KCR_CORE unsigned long long kcr_parent_row(const unsigned long long stride[4], const KcrBand *band,
                                           unsigned long long t, unsigned long long z, unsigned long long y)
{
    const unsigned long long pt = ((t >> 1) < band->parent_size[0]) ? (t >> 1) : (band->parent_size[0] - 1ULL);
    const unsigned long long pz = ((z >> 1) < band->parent_size[1]) ? (z >> 1) : (band->parent_size[1] - 1ULL);
    const unsigned long long py = ((y >> 1) < band->parent_size[2]) ? (y >> 1) : (band->parent_size[2] - 1ULL);
    return ((band->parent_origin[0] + pt) * stride[0]) + ((band->parent_origin[1] + pz) * stride[1]) +
           ((band->parent_origin[2] + py) * stride[2]) + (band->parent_origin[3] * stride[3]);
}

// the parent's column on the floor above of column x, clamped into it
KCR_CORE unsigned long long kcr_parent_column(const KcrBand *band, unsigned long long x)
{
    return ((x >> 1) < band->parent_size[3]) ? (x >> 1) : (band->parent_size[3] - 1ULL);
}

#endif
