// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/compute/tessera/tessera_job.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "unit_sweep.h"

#include "../../../../../includes/platform/platform_device.h"
#define UNIT_SWEEP_THREADS 256u

#define UNIT_SWEEP_SHARED_BYTES_MAX 49152u

#define UNIT_SWEEP_INPUT_BITS 16u

static_assert((EMBED_SIZEOF(unsigned short) * 8u) == UNIT_SWEEP_INPUT_BITS,
              "unit_sweep: UNIT_SWEEP_INPUT_BITS must equal the bits of an unsigned short input voxel");

static_assert(0 == 0, "the engine reads a CUDA status of 0 as success");

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define UNIT_SWEEP_STATUS_CHECK(call_, evacaddr_, error_)                                                              \
    engine_status_check((int)(call_), ENGINE_MODULE_UNIT_SWEEP, (unsigned int)__LINE__, (const void *)(evacaddr_),     \
                        (error_))

#define UNIT_SWEEP_CHECK(condition_, evacaddr_, error_, type_)                                                         \
    engine_error_check((condition_), (type_), ENGINE_MODULE_UNIT_SWEEP, (unsigned int)__LINE__,                        \
                       (const void *)(evacaddr_), (error_))

struct UnitSweepExtent
{
    unsigned int extent[ENGINE_AXES];
    unsigned long long voxels;
};

PLATFORM_DEVICE_KERNEL(unit_sweep_load_kernel, const unsigned short *volume, unsigned long long voxels,
                       unsigned int limbs, unsigned int *planes)
#if defined(__CUDACC__)
{
    const unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    planes[voxel] = (unsigned int)volume[voxel];
    for (unsigned int limb = 1u; limb < limbs; limb += 1u)
    {
        planes[((unsigned long long)limb * voxels) + voxel] = 0u;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(unit_sweep_planes_load_kernel, const unsigned int *input, unsigned int input_limbs,
                       unsigned int top_mask, unsigned long long voxels, unsigned int limbs, unsigned int *planes,
                       unsigned int *over_width)
#if defined(__CUDACC__)
{
    const unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        planes[((unsigned long long)limb * voxels) + voxel] =
            (limb < input_limbs) ? input[((unsigned long long)limb * voxels) + voxel] : 0u;
    }
    if ((input[((unsigned long long)(input_limbs - 1u) * voxels) + voxel] & top_mask) != 0u)
    {
        atomicOr(over_width, 1u);
    }
}
#endif

PLATFORM_DEVICE_KERNEL(unit_sweep_widen_kernel, const unsigned int *narrow_planes, unsigned int narrow_limbs,
                       unsigned long long voxels, unsigned int wide_limbs, unsigned int *wide_planes)
#if defined(__CUDACC__)
{
    const unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    for (unsigned int limb = 0u; limb < wide_limbs; limb += 1u)
    {
        wide_planes[((unsigned long long)limb * voxels) + voxel] =
            (limb < narrow_limbs) ? narrow_planes[((unsigned long long)limb * voxels) + voxel] : 0u;
    }
}
#endif

// `steps` unit pairs [1, 2, 1] along the axis. Each reads the neighbors of the voxel, with the edge voxel in place past
// either end. Then, with `half` set, the one unit step [1, 1] that an odd order leaves. It reads the voxel and the one
// before it, with the first voxel in place before the start.
//
// That is the window of the key reflected at the edges. A pair keeps the reflection of the line about the half voxel
// before its start. The step after all pairs starts where the window of the key of the whole order starts,
// floor((order + 1) / 2) before the voxel.
PLATFORM_DEVICE_KERNEL(unit_sweep_axis_kernel, unsigned int *planes, UnitSweepExtent extent, unsigned int axis,
                       unsigned int limbs, unsigned int steps, unsigned int half, unsigned int bits)
#if defined(__CUDACC__)
{
    extern __shared__ unsigned int shared_line[];
    const unsigned int length = extent.extent[axis];
    const unsigned long long line = blockIdx.x;
    const unsigned long long plane = (unsigned long long)extent.extent[1] * extent.extent[2];
    const unsigned long long stride =
        (axis == 0u) ? plane : ((axis == 1u) ? (unsigned long long)extent.extent[2] : 1ULL);
    const unsigned long long base =
        (axis == 0u) ? line
                     : ((axis == 1u) ? (((line / extent.extent[2]) * plane) + (line % extent.extent[2]))
                                     : (line * extent.extent[2]));
    unsigned int *front = shared_line;
    unsigned int *back = &shared_line[(embed_word)length * limbs];
    const unsigned int input_limbs = (bits + 31u) / 32u;
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            front[(limb * length) + place] =
                (limb < input_limbs) ? planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)]
                                     : 0u;
            back[(limb * length) + place] = 0u;
        }
    }
    __syncthreads();
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        const unsigned int grown_limbs = (bits + (2u * (step + 1u)) + 31u) / 32u;
        const unsigned int live_limbs = (grown_limbs < limbs) ? grown_limbs : limbs;
        for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
        {
            const unsigned int left = (place == 0u) ? place : (place - 1u);
            const unsigned int right = ((place + 1u) == length) ? place : (place + 1u);
            unsigned long long carry = 0ULL;
            for (unsigned int limb = 0u; limb < live_limbs; limb += 1u)
            {
                const unsigned int *const row = &front[limb * length];
                const unsigned long long total = (unsigned long long)row[left] +
                                                 (2ULL * (unsigned long long)row[place]) +
                                                 (unsigned long long)row[right] + carry;
                back[(limb * length) + place] = (unsigned int)(total & 0xFFFFFFFFULL);
                carry = total >> 32u;
            }
        }
        __syncthreads();
        unsigned int *const former_front = front;
        front = back;
        back = former_front;
    }
    if (half != 0u)
    {
        const unsigned int grown_limbs = (bits + (2u * steps) + 1u + 31u) / 32u;
        const unsigned int live_limbs = (grown_limbs < limbs) ? grown_limbs : limbs;
        for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
        {
            const unsigned int before = (place == 0u) ? place : (place - 1u);
            unsigned long long carry = 0ULL;
            for (unsigned int limb = 0u; limb < live_limbs; limb += 1u)
            {
                const unsigned int *const row = &front[limb * length];
                const unsigned long long total =
                    (unsigned long long)row[before] + (unsigned long long)row[place] + carry;
                back[(limb * length) + place] = (unsigned int)(total & 0xFFFFFFFFULL);
                carry = total >> 32u;
            }
        }
        __syncthreads();
        unsigned int *const former_front = front;
        front = back;
        back = former_front;
    }
    const unsigned int final_limbs = (bits + (2u * steps) + half + 31u) / 32u;
    const unsigned int stored_limbs = (final_limbs < limbs) ? final_limbs : limbs;
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < stored_limbs; limb += 1u)
        {
            planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)] =
                front[(limb * length) + place];
        }
    }
}
#endif

// a position along a line of `length`, reflected at its edges about the half voxel past each end, as the key's fold
// table reflects it
#if defined(__CUDACC__)
__device__ static unsigned int unit_sweep_reflect(long long position, long long length)
{
    const long long period = 2LL * length;
    long long folded = position % period;
    folded += (folded < 0LL) ? period : 0LL;
    folded = (folded >= length) ? (period - 1LL - folded) : folded;
    // folded lies in [0, length), and length is an extent of 32 bits
    return (unsigned int)folded;
}
#endif

// the comb's centered part along the axis: `taps` ones, `spacing` voxels apart, centered on the voxel, each reading the
// line reflected at its edges. An odd comb of n is n ones a voxel apart. An even comb of n is n / 2 ones two voxels
// apart, and the one unit step [1, 1] it leaves runs with the halves. `growth` is the bits the sum adds.
PLATFORM_DEVICE_KERNEL(unit_sweep_comb_kernel, unsigned int *planes, UnitSweepExtent extent, unsigned int axis,
                       unsigned int limbs, unsigned int taps, unsigned int spacing, unsigned int bits,
                       unsigned int growth)
#if defined(__CUDACC__)
{
    extern __shared__ unsigned int shared_line[];
    const unsigned int length = extent.extent[axis];
    const unsigned long long line = blockIdx.x;
    const unsigned long long plane = (unsigned long long)extent.extent[1] * extent.extent[2];
    const unsigned long long stride =
        (axis == 0u) ? plane : ((axis == 1u) ? (unsigned long long)extent.extent[2] : 1ULL);
    const unsigned long long base =
        (axis == 0u) ? line
                     : ((axis == 1u) ? (((line / extent.extent[2]) * plane) + (line % extent.extent[2]))
                                     : (line * extent.extent[2]));
    unsigned int *const front = shared_line;
    unsigned int *const back = &shared_line[(embed_word)length * limbs];
    const unsigned int input_limbs = (bits + 31u) / 32u;
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            front[(limb * length) + place] =
                (limb < input_limbs) ? planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)]
                                     : 0u;
        }
    }
    __syncthreads();
    const unsigned int grown_limbs = (bits + growth + 31u) / 32u;
    const unsigned int live_limbs = (grown_limbs < limbs) ? grown_limbs : limbs;
    // the first tap sits (taps - 1) * spacing / 2 before the voxel, which is whole: the taps of an even comb lie 2
    // apart
    const long long first = -(long long)(((taps - 1u) * spacing) / 2u);
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        unsigned long long carry = 0ULL;
        for (unsigned int limb = 0u; limb < live_limbs; limb += 1u)
        {
            const unsigned int *const row = &front[limb * length];
            unsigned long long total = carry;
            for (unsigned int tap = 0u; tap < taps; tap += 1u)
            {
                const long long position = (long long)place + first + ((long long)tap * (long long)spacing);
                total += (unsigned long long)row[unit_sweep_reflect(position, (long long)length)];
            }
            back[(limb * length) + place] = (unsigned int)(total & 0xFFFFFFFFULL);
            carry = total >> 32u;
        }
        for (unsigned int limb = live_limbs; limb < limbs; limb += 1u)
        {
            back[(limb * length) + place] = 0u;
        }
    }
    __syncthreads();
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < live_limbs; limb += 1u)
        {
            planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)] =
                back[(limb * length) + place];
        }
    }
}
#endif

// `pairs` pairs [1, 2, 1] along the axis whose taps are `spacing` voxels apart. Each reads the line reflected at its
// edges. A pair is symmetric about the voxel, and keeps the reflection of the line about the half voxel past each end.
// The pairs, the unit pairs and the centered part of the comb thus run in any order and still give the window of the
// key.
PLATFORM_DEVICE_KERNEL(unit_sweep_spaced_kernel, unsigned int *planes, UnitSweepExtent extent, unsigned int axis,
                       unsigned int limbs, unsigned int pairs, unsigned int spacing, unsigned int bits)
#if defined(__CUDACC__)
{
    extern __shared__ unsigned int shared_line[];
    const unsigned int length = extent.extent[axis];
    const unsigned long long line = blockIdx.x;
    const unsigned long long plane = (unsigned long long)extent.extent[1] * extent.extent[2];
    const unsigned long long stride =
        (axis == 0u) ? plane : ((axis == 1u) ? (unsigned long long)extent.extent[2] : 1ULL);
    const unsigned long long base =
        (axis == 0u) ? line
                     : ((axis == 1u) ? (((line / extent.extent[2]) * plane) + (line % extent.extent[2]))
                                     : (line * extent.extent[2]));
    unsigned int *front = shared_line;
    unsigned int *back = &shared_line[(embed_word)length * limbs];
    const unsigned int input_limbs = (bits + 31u) / 32u;
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            front[(limb * length) + place] =
                (limb < input_limbs) ? planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)]
                                     : 0u;
            back[(limb * length) + place] = 0u;
        }
    }
    __syncthreads();
    for (unsigned int pair = 0u; pair < pairs; pair += 1u)
    {
        const unsigned int grown_limbs = (bits + (2u * (pair + 1u)) + 31u) / 32u;
        const unsigned int live_limbs = (grown_limbs < limbs) ? grown_limbs : limbs;
        for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
        {
            const unsigned int left = unit_sweep_reflect((long long)place - (long long)spacing, (long long)length);
            const unsigned int right = unit_sweep_reflect((long long)place + (long long)spacing, (long long)length);
            unsigned long long carry = 0ULL;
            for (unsigned int limb = 0u; limb < live_limbs; limb += 1u)
            {
                const unsigned int *const row = &front[limb * length];
                const unsigned long long total = (unsigned long long)row[left] +
                                                 (2ULL * (unsigned long long)row[place]) +
                                                 (unsigned long long)row[right] + carry;
                back[(limb * length) + place] = (unsigned int)(total & 0xFFFFFFFFULL);
                carry = total >> 32u;
            }
        }
        __syncthreads();
        unsigned int *const former_front = front;
        front = back;
        back = former_front;
    }
    const unsigned int final_limbs = (bits + (2u * pairs) + 31u) / 32u;
    const unsigned int stored_limbs = (final_limbs < limbs) ? final_limbs : limbs;
    for (unsigned int place = threadIdx.x; place < length; place += blockDim.x)
    {
        for (unsigned int limb = 0u; limb < stored_limbs; limb += 1u)
        {
            planes[((unsigned long long)limb * extent.voxels) + base + (place * stride)] =
                front[(limb * length) + place];
        }
    }
}
#endif

PLATFORM_DEVICE_KERNEL(unit_sweep_residual_kernel, const unsigned int *narrow_planes, unsigned int narrow_limbs,
                       const unsigned int *wide_planes, unsigned int wide_limbs, unsigned long long voxels,
                       unsigned int gain, unsigned int limbs, unsigned int *residual_lanes)
#if defined(__CUDACC__)
{
    const unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    const unsigned int gain_limbs = gain / 32u;
    const unsigned int gain_bits = gain % 32u;
    unsigned long long borrow = 0ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        unsigned int shifted_limb = 0u;
        if (limb >= gain_limbs)
        {
            const unsigned int source_limb = limb - gain_limbs;
            shifted_limb = (source_limb < narrow_limbs)
                               ? (narrow_planes[((unsigned long long)source_limb * voxels) + voxel] << gain_bits)
                               : 0u;
            if ((gain_bits != 0u) && (source_limb > 0u) && ((source_limb - 1u) < narrow_limbs))
            {
                shifted_limb |=
                    narrow_planes[((unsigned long long)(source_limb - 1u) * voxels) + voxel] >> (32u - gain_bits);
            }
        }
        const unsigned int wide_limb =
            (limb < wide_limbs) ? wide_planes[((unsigned long long)limb * voxels) + voxel] : 0u;
        const unsigned long long difference =
            (1ULL << 32u) + (unsigned long long)shifted_limb - (unsigned long long)wide_limb - borrow;
        residual_lanes[(voxel * limbs) + limb] = (unsigned int)(difference & 0xFFFFFFFFULL);
        borrow = (difference < (1ULL << 32u)) ? 1ULL : 0ULL;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(unit_sweep_compare_kernel, const unsigned int *left, const unsigned int *right,
                       unsigned long long lanes, unsigned int limbs, unsigned long long *disagreements)
#if defined(__CUDACC__)
{
    const unsigned long long lane = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (lane >= lanes)
    {
        return;
    }
    unsigned int difference_bits = 0u;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        difference_bits |= left[(lane * limbs) + limb] ^ right[(lane * limbs) + limb];
    }
    if (difference_bits != 0u)
    {
        atomicAdd(disagreements, 1ULL);
    }
}
#endif

// A temporary cell of `words` words of the pool of the device, every word 0, kept in `cells` for its give back at the
// end of the call. 1, or 0 with the error set where the pool cannot meet it
static int unit_sweep_room(TesseraJobCells *cells, unsigned long long words, unsigned int **room, EngineError *error)
{
    void *cell = EMBED_NULL;
    const int ok = UNIT_SWEEP_CHECK(tessera_job_cells_room(cells, words * EMBED_SIZEOF(unsigned int), &cell), room,
                                    error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the words that it holds
    *room = (unsigned int *)cell;
    return ok;
}

// a bit length: the bits that represent `value`
static unsigned int unit_sweep_bit_length(unsigned int value)
{
    unsigned int bits = 0u;
    while (value != 0u)
    {
        bits += 1u;
        value >>= 1u;
    }
    return bits;
}

// the bits a comb of `length` adds along its axis: the sum of n ones is n times the widest value, bit_length(n - 1)
// bits wider. 0 and 1 add none.
static unsigned int unit_sweep_comb_growth(unsigned int length)
{
    return (length < 2u) ? 0u : unit_sweep_bit_length(length - 1u);
}

// The comb of each axis, its centered part. That is n ones a voxel apart for an odd n. For an even n, it is n / 2 ones
// two voxels apart, and its one unit step [1, 1] runs with the halves. `bits` bounds the width of the planes that come
// in.
static int unit_sweep_combs(unsigned int *planes, const UnitSweepExtent *extent, unsigned int limbs,
                            const unsigned int comb[ENGINE_AXES], unsigned int bits, EngineError *error)
{
    int ok = 1;
    for (unsigned int axis = 0u; (ok != 0) && (axis < ENGINE_AXES); axis += 1u)
    {
        const unsigned int length = comb[axis];
        const unsigned int odd = length & 1u;
        const unsigned int taps = (length < 2u) ? 1u : ((odd != 0u) ? length : (length / 2u));
        const unsigned int spacing = (odd != 0u) ? 1u : 2u;
        const unsigned int growth = unit_sweep_bit_length(taps - 1u);
        const unsigned int input_bits = bits;
        bits += growth;
        if (taps < 2u)
        {
            continue;
        }
        const unsigned long long lines = extent->voxels / extent->extent[axis];
        const embed_word shared_bytes = 2u * (embed_word)extent->extent[axis] * limbs * EMBED_SIZEOF(unsigned int);
        ok = UNIT_SWEEP_CHECK(lines <= 0x7FFFFFFFULL, &extent->extent[axis], error, ENGINE_ERROR_REQUEST) &&
             UNIT_SWEEP_CHECK(shared_bytes <= UNIT_SWEEP_SHARED_BYTES_MAX, &extent->extent[axis], error,
                              ENGINE_ERROR_REQUEST);
        if (ok != 0)
        {
            // The check above holds lines at or below 2^31 - 1. It narrows to the unsigned int grid size exactly
            PLATFORM_DEVICE_LAUNCH(unit_sweep_comb_kernel, (unsigned int)lines, UNIT_SWEEP_THREADS, shared_bytes,
                                   planes, *extent, axis, limbs, taps, spacing, input_bits, growth);
            ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), planes, error);
        }
    }
    return ok;
}

// The unit pairs [1, 2, 1] of each axis, steps[axis] of them. Or, with `halves` set, only the one unit step [1, 1]
// where halves[axis] is 1. That step runs after every pair that either term takes. The pairs thus see the reflection
// of the line. `bits` bounds the width of the planes that come in. The limbs that a step reads and writes follow from
// it, and a bound above the width only carries limbs of zeros.
static int unit_sweep_axes(unsigned int *planes, const UnitSweepExtent *extent, unsigned int limbs,
                           const unsigned int pairs[ENGINE_AXES], unsigned int bits, int halves, EngineError *error)
{
    int ok = 1;
    for (unsigned int axis = 0u; (ok != 0) && (axis < ENGINE_AXES); axis += 1u)
    {
        const unsigned int steps = (halves != 0) ? 0u : pairs[axis];
        const unsigned int half = (halves != 0) ? pairs[axis] : 0u;
        const unsigned int input_bits = bits;
        bits += (2u * steps) + half;
        if ((steps == 0u) && (half == 0u))
        {
            continue;
        }
        const unsigned long long lines = extent->voxels / extent->extent[axis];
        const embed_word shared_bytes = 2u * (embed_word)extent->extent[axis] * limbs * EMBED_SIZEOF(unsigned int);
        ok = UNIT_SWEEP_CHECK(lines <= 0x7FFFFFFFULL, &extent->extent[axis], error, ENGINE_ERROR_REQUEST) &&
             UNIT_SWEEP_CHECK(shared_bytes <= UNIT_SWEEP_SHARED_BYTES_MAX, &extent->extent[axis], error,
                              ENGINE_ERROR_REQUEST);
        if (ok != 0)
        {
            // The check above holds lines at or below 2^31 - 1. It narrows to the unsigned int grid size exactly
            PLATFORM_DEVICE_LAUNCH(unit_sweep_axis_kernel, (unsigned int)lines, UNIT_SWEEP_THREADS, shared_bytes,
                                   planes, *extent, axis, limbs, steps, half, input_bits);
            ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), planes, error);
        }
    }
    return ok;
}

// The spaced pairs of each axis, spaced[axis][j] of them with taps 2^j apart, the spacings in ascending order. `bits`
// bounds the width of the planes that come in.
static int unit_sweep_spaced(unsigned int *planes, const UnitSweepExtent *extent, unsigned int limbs,
                             const unsigned int spaced[ENGINE_AXES][ENGINE_SPACINGS], unsigned int bits,
                             EngineError *error)
{
    int ok = 1;
    for (unsigned int axis = 0u; (ok != 0) && (axis < ENGINE_AXES); axis += 1u)
    {
        for (unsigned int spacing = 0u; (ok != 0) && (spacing < ENGINE_SPACINGS); spacing += 1u)
        {
            const unsigned int pairs = spaced[axis][spacing];
            const unsigned int input_bits = bits;
            bits += 2u * pairs;
            if (pairs == 0u)
            {
                continue;
            }
            const unsigned long long lines = extent->voxels / extent->extent[axis];
            const embed_word shared_bytes = 2u * (embed_word)extent->extent[axis] * limbs * EMBED_SIZEOF(unsigned int);
            ok = UNIT_SWEEP_CHECK(lines <= 0x7FFFFFFFULL, &extent->extent[axis], error, ENGINE_ERROR_REQUEST) &&
                 UNIT_SWEEP_CHECK(shared_bytes <= UNIT_SWEEP_SHARED_BYTES_MAX, &extent->extent[axis], error,
                                  ENGINE_ERROR_REQUEST);
            if (ok != 0)
            {
                // The check above holds lines at or below 2^31 - 1. It narrows to the unsigned int grid size exactly
                PLATFORM_DEVICE_LAUNCH(unit_sweep_spaced_kernel, (unsigned int)lines, UNIT_SWEEP_THREADS, shared_bytes,
                                       planes, *extent, axis, limbs, pairs, 1u << spacing, input_bits);
                ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), planes, error);
            }
        }
    }
    return ok;
}

static int unit_sweep_planes_load(const UnitSweepRequest *request, const UnitSweepExtent *extent,
                                  unsigned int narrow_limbs, unsigned int blocks, unsigned int *narrow_planes,
                                  TesseraJobCells *cells, EngineError *error)
{
    const unsigned int input_limbs = (request->input_bits + 31u) / 32u;
    const unsigned int top_bits = request->input_bits % 32u;
    const unsigned int top_mask = (top_bits == 0u) ? 0u : ~((1u << top_bits) - 1u);
    unsigned int over_width = 0u;
    unsigned int *device_over_width = EMBED_NULL;
    int ok = unit_sweep_room(cells, 1ULL, &device_over_width, error);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(unit_sweep_planes_load_kernel, blocks, UNIT_SWEEP_THREADS, 0u, request->device_planes,
                               input_limbs, top_mask, extent->voxels, narrow_limbs, narrow_planes, device_over_width);
        ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), narrow_planes, error);
    }
    ok = ok && UNIT_SWEEP_CHECK(tessera_job_crossed_out(&over_width, device_over_width, EMBED_SIZEOF(unsigned int)),
                                device_over_width, error, ENGINE_ERROR_RESOURCE);
    return ok && UNIT_SWEEP_CHECK(over_width == 0u, &request->input_bits, error, ENGINE_ERROR_REQUEST);
}

extern "C" unsigned long long unit_sweep_bits(const UnitSweepRequest *request)
{
    unsigned long long bits =
        ((request->device_planes != EMBED_NULL) ? request->input_bits : UNIT_SWEEP_INPUT_BITS) + 1ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        bits += (unsigned long long)request->smooth_orders[axis] + request->background_orders[axis] +
                unit_sweep_comb_growth(request->comb[axis]);
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            bits += 2ULL * ((unsigned long long)request->smooth_spaced[axis][spacing] +
                            request->background_spaced[axis][spacing]);
        }
    }
    return bits;
}

extern "C" unsigned long long unit_sweep_bytes(const UnitSweepRequest *request)
{
    const unsigned long long voxels = (unsigned long long)request->depth * request->height * request->width;
    unsigned long long narrow_bits =
        (request->device_planes != EMBED_NULL) ? request->input_bits : UNIT_SWEEP_INPUT_BITS;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        narrow_bits += (unsigned long long)request->smooth_orders[axis] + unit_sweep_comb_growth(request->comb[axis]);
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            narrow_bits += 2ULL * request->smooth_spaced[axis][spacing];
        }
    }
    const unsigned long long wide_bits = unit_sweep_bits(request) - 1ULL;
    const unsigned long long narrow = voxels * ((narrow_bits + 31ULL) / 32ULL) * EMBED_SIZEOF(unsigned int);
    const unsigned long long wide = voxels * ((wide_bits + 31ULL) / 32ULL) * EMBED_SIZEOF(unsigned int);
    // the two planes, each a cell of the device pool. Where the request gives planes, also the word of
    // unit_sweep_planes_load that counts the readings past the width
    const unsigned long long over_width =
        (request->device_planes != EMBED_NULL) ? platform_cell_bytes(EMBED_SIZEOF(unsigned int)) : 0ULL;
    return platform_cell_bytes(narrow) + platform_cell_bytes(wide) + over_width;
}

extern "C" long unit_sweep_residual(const UnitSweepRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return UNIT_SWEEP_ERROR;
    }
    EngineError *const error = request->error;
    const int planes_given = (request->device_planes != EMBED_NULL) ? 1 : 0;
    const int valid = UNIT_SWEEP_CHECK(((request->device_volume != EMBED_NULL) != (planes_given != 0)) &&
                                           (request->device_out != EMBED_NULL),
                                       request, error, ENGINE_ERROR_REQUEST) &&
                      UNIT_SWEEP_CHECK((planes_given == 0) || ((request->input_bits != 0u) &&
                                                               (request->input_bits < (32u * request->limbs))),
                                       &request->input_bits, error, ENGINE_ERROR_REQUEST) &&
                      UNIT_SWEEP_CHECK((request->depth != 0u) && (request->height != 0u) && (request->width != 0u),
                                       &request->depth, error, ENGINE_ERROR_REQUEST);
    if (valid == 0)
    {
        return UNIT_SWEEP_ERROR;
    }
    const unsigned int input_bits = (planes_given != 0) ? request->input_bits : UNIT_SWEEP_INPUT_BITS;
    // the spaced pairs' bits, 2 a pair: both terms take the smooth's, and the background's term its own as well
    unsigned long long smooth_spaced_bits = 0ULL;
    unsigned long long background_spaced_bits = 0ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            smooth_spaced_bits += 2ULL * request->smooth_spaced[axis][spacing];
            background_spaced_bits += 2ULL * request->background_spaced[axis][spacing];
        }
    }
    if (!UNIT_SWEEP_CHECK((smooth_spaced_bits + background_spaced_bits) <= (32ULL * request->limbs),
                          request->smooth_spaced, error, ENGINE_ERROR_REQUEST))
    {
        return UNIT_SWEEP_ERROR;
    }
    // The check above holds both at or below the bits of 32 limbs. They narrow to unsigned int exactly
    unsigned int narrow_bits = input_bits + (unsigned int)smooth_spaced_bits;
    unsigned int gain = (unsigned int)background_spaced_bits;
    // The pairs of the narrow term are those of the smooth order. An odd smooth order and an even comb each leave a
    // unit step [1, 1], and those two steps together are one more pair [1, 2, 1]. Then come the pairs of the
    // background. Last comes one unit step where the smooth order and the n - 1 of the comb sum to an odd number
    unsigned int narrow_pairs[ENGINE_AXES];
    unsigned int background_pairs[ENGINE_AXES];
    unsigned int halves[ENGINE_AXES];
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        // an odd background order would subtract the terms half a voxel apart; an odd smooth order moves both alike
        if (!UNIT_SWEEP_CHECK((request->background_orders[axis] % 2u) == 0u, &request->background_orders[axis], error,
                              ENGINE_ERROR_REQUEST))
        {
            return UNIT_SWEEP_ERROR;
        }
        const unsigned int smooth_half = request->smooth_orders[axis] % 2u;
        const unsigned int comb_half = ((request->comb[axis] >= 2u) && ((request->comb[axis] % 2u) == 0u)) ? 1u : 0u;
        narrow_pairs[axis] = (request->smooth_orders[axis] / 2u) + (smooth_half & comb_half);
        background_pairs[axis] = request->background_orders[axis] / 2u;
        halves[axis] = smooth_half ^ comb_half;
        narrow_bits += request->smooth_orders[axis] + unit_sweep_comb_growth(request->comb[axis]);
        gain += request->background_orders[axis];
    }
    const unsigned int narrow_limbs = (narrow_bits + 31u) / 32u;
    const unsigned int wide_limbs = (narrow_bits + gain + 31u) / 32u;
    if (!UNIT_SWEEP_CHECK((narrow_bits + gain + 1u) <= (32u * request->limbs), &request->limbs, error,
                          ENGINE_ERROR_REQUEST))
    {
        return UNIT_SWEEP_ERROR;
    }
    const UnitSweepExtent extent = {{request->depth, request->height, request->width},
                                    (unsigned long long)request->depth * request->height * request->width};
    // the caller bounds the voxel count below 2^32: the block count fits unsigned int
    const unsigned int blocks = (unsigned int)((extent.voxels + UNIT_SWEEP_THREADS - 1u) / UNIT_SWEEP_THREADS);
    // The two planes are temporary cells of the pool of the device. The call gives them back
    // last first before it returns, through kernels on the stream after the sweep
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, platform_place_g_engine_owner);
    unsigned int *narrow_planes = EMBED_NULL;
    unsigned int *wide_planes = EMBED_NULL;
    int ok = unit_sweep_room(&cells, extent.voxels * narrow_limbs, &narrow_planes, error) &&
             unit_sweep_room(&cells, extent.voxels * wide_limbs, &wide_planes, error);
    if ((ok != 0) && (planes_given == 0))
    {
        PLATFORM_DEVICE_LAUNCH(unit_sweep_load_kernel, blocks, UNIT_SWEEP_THREADS, 0u, request->device_volume,
                               extent.voxels, narrow_limbs, narrow_planes);
        ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), narrow_planes, error);
    }
    ok = ok && ((planes_given == 0) ||
                unit_sweep_planes_load(request, &extent, narrow_limbs, blocks, narrow_planes, &cells, error));
    ok = ok && unit_sweep_axes(narrow_planes, &extent, narrow_limbs, narrow_pairs, input_bits, 0, error);
    unsigned int paired_bits = input_bits;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        paired_bits += 2u * narrow_pairs[axis];
    }
    ok = ok && unit_sweep_spaced(narrow_planes, &extent, narrow_limbs, request->smooth_spaced, paired_bits, error);
    // The check above holds the spaced bits of the smooth at or below the bits of 32 limbs. They narrow to unsigned int
    paired_bits += (unsigned int)smooth_spaced_bits;
    ok = ok && unit_sweep_combs(narrow_planes, &extent, narrow_limbs, request->comb, paired_bits, error);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(unit_sweep_widen_kernel, blocks, UNIT_SWEEP_THREADS, 0u, narrow_planes, narrow_limbs,
                               extent.voxels, wide_limbs, wide_planes);
        ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), wide_planes, error);
    }
    ok = ok && unit_sweep_axes(wide_planes, &extent, wide_limbs, background_pairs, narrow_bits, 0, error);
    unsigned int background_paired_bits = narrow_bits;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        background_paired_bits += 2u * background_pairs[axis];
    }
    ok = ok &&
         unit_sweep_spaced(wide_planes, &extent, wide_limbs, request->background_spaced, background_paired_bits, error);
    // the odd unit steps last, on both terms alike, after every pair and comb
    ok = ok && unit_sweep_axes(narrow_planes, &extent, narrow_limbs, halves, narrow_bits, 1, error) &&
         unit_sweep_axes(wide_planes, &extent, wide_limbs, halves, narrow_bits + gain, 1, error);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(unit_sweep_residual_kernel, blocks, UNIT_SWEEP_THREADS, 0u, narrow_planes, narrow_limbs,
                               wide_planes, wide_limbs, extent.voxels, gain, request->limbs, request->device_out);
        ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), request->device_out, error);
    }
    tessera_job_cells_given(&cells);
    return (ok != 0) ? 0L : UNIT_SWEEP_ERROR;
}

extern "C" long unit_sweep_lanes_compare(const UnitSweepComparison *comparison)
{
    if ((comparison == EMBED_NULL) || (comparison->error == EMBED_NULL))
    {
        return UNIT_SWEEP_ERROR;
    }
    EngineError *const error = comparison->error;
    if (!UNIT_SWEEP_CHECK((comparison->device_left != EMBED_NULL) && (comparison->device_right != EMBED_NULL) &&
                              (comparison->disagreements != EMBED_NULL),
                          comparison, error, ENGINE_ERROR_REQUEST))
    {
        return UNIT_SWEEP_ERROR;
    }
    // the count of the lanes that differ, a temporary cell of the pool of the device, every byte 0 at the take
    void *cell = EMBED_NULL;
    int ok =
        UNIT_SWEEP_CHECK(tessera_job_cell_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_engine_owner, &cell),
                         comparison, error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the count that it holds
    unsigned long long *const device_disagreements = (unsigned long long *)cell;
    if ((ok != 0) && (comparison->lanes != 0ULL))
    {
        // the lanes are voxels, bounded below 2^32 by the caller: the block count fits unsigned int
        PLATFORM_DEVICE_LAUNCH(unit_sweep_compare_kernel,
                               (unsigned int)((comparison->lanes + UNIT_SWEEP_THREADS - 1u) / UNIT_SWEEP_THREADS),
                               UNIT_SWEEP_THREADS, 0u, comparison->device_left, comparison->device_right,
                               comparison->lanes, comparison->limbs, device_disagreements);
        ok = UNIT_SWEEP_STATUS_CHECK(!platform_device_waited(), device_disagreements, error);
    }
    ok = ok && UNIT_SWEEP_CHECK(tessera_job_crossed_out(comparison->disagreements, device_disagreements,
                                                        EMBED_SIZEOF(unsigned long long)),
                                comparison->disagreements, error, ENGINE_ERROR_RESOURCE);
    tessera_job_given(cell, platform_place_g_engine_owner);
    return (ok != 0) ? 0L : UNIT_SWEEP_ERROR;
}

// The sweep takes its planes and its counts on the device as temporary cells for each call, and gives them back before
// it returns. The sweep keeps nothing between calls, and the release has nothing to give back
extern "C" void unit_sweep_release(void)
{
}
