// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto_device.cu: the lift, the lower and the two seals of arto on the device. arto is one program with one source and
// one crystal. It is no job of tessera, and this file uses no part of tessera. The device arto links this file in place
// of the engine's jobs (build_arto_device.sh).
//
// Each call takes its cells of the pool of the device, as reversi_record.h does. The copy engines carry the bytes in
// and out, as rank_sift.cu carries them. Each step of the tower is a launch of its own on the stream of the launches,
// in the order of tower_host_lift and tower_host_lower (tower_host.c). The host waits only for the bytes that it carries
// out at the end of the call
#include "../../includes/platform/platform_device.h"
#include "../../src/cu/engine/analysis/tower/tower_lifting.h"
#include "../../src/cu/engine/engine_crystal.h"
#include "../../src/cu/engine/runtime/obsignatio/obsignatio_internal.h"
#include "memoria_operor/memoria_operor.h"

// The stack of each device thread of arto. The system keeps it for every thread that the part holds at once. The widest
// frame that arto links is that of arto_bits_kernel, under 2 KiB on sm_86. The take of the platform, through
// cellul.find, takes 1344 bytes. Thus 2 KiB keeps the stack near 140 MiB on sm_86. A launch of a wider frame raises
// the stack for that launch alone
extern "C" const unsigned long long g_device_stack_bytes = 2048ULL;

// the threads of a block, and the blocks of a launch at max. Each kernel walks its indexes in strides of its grid
#define ARTO_THREADS 256u
#define ARTO_BLOCKS_MOST 4096u

// a request that the lift or the lower refuses
#define ARTO_TOWER_CHECK(condition_, evacaddr_, error_, type_)                                                         \
    engine_error_check((condition_), (type_), ENGINE_MODULE_TOWER, (unsigned int)__LINE__, (const void *)(evacaddr_),  \
                       (error_))

// a cell, a carry or a launch of a seal that the device refuses, a resource that the device lacks
#define ARTO_SEAL_RESOURCE(condition_, evacaddr_, error_)                                                              \
    engine_error_check((condition_), ENGINE_ERROR_RESOURCE, ENGINE_MODULE_OBSIGNATIO, (unsigned int)__LINE__,          \
                       (const void *)(evacaddr_), (error_))

// What the lower answers: the count of the samples that differ from the lanes, and a flag of 1 where a rebuilt value is
// outside 16 bits
struct ArtoLowerAnswer
{
    unsigned long long mismatches;
    unsigned int outside;
};

#if defined(__CUDACC__)
// The lane where the line of `index` starts, and the place along the step's axis in `*along`, as tower_line gives
// them. An axis of one value takes no division. An index and an extent that fit 32 bits divide in 32 bits
static __device__ inline unsigned long long arto_line(const TowerStep &step, unsigned long long index,
                                                      unsigned long long *along)
{
    unsigned long long offset = 0ULL;
    unsigned long long rest = index;
    *along = 0ULL;
    for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
    {
        const unsigned long long extent = step.extent[axis - 1u];
        if (extent < 2ULL)
        {
            continue;
        }
        unsigned long long digit = 0ULL;
        if ((rest <= 0xFFFFFFFFULL) && (extent <= 0xFFFFFFFFULL))
        {
            // Explicit casts take the index and the extent as 32-bit words, which hold them both
            const unsigned int narrow_rest = (unsigned int)rest;
            const unsigned int narrow_extent = (unsigned int)extent;
            digit = (unsigned long long)(narrow_rest % narrow_extent);
            rest = (unsigned long long)(narrow_rest / narrow_extent);
        }
        else
        {
            digit = rest % extent;
            rest /= extent;
        }
        offset += digit * step.stride[axis - 1u];
        if ((axis - 1u) == step.axis)
        {
            *along = digit;
        }
    }
    return offset - (*along * step.stride[step.axis]);
}

// the first index of the thread in its grid, and the stride of the grid
static __device__ inline unsigned long long arto_first(void)
{
    return ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
}

static __device__ inline unsigned long long arto_jump(void)
{
    return (unsigned long long)gridDim.x * blockDim.x;
}
#endif

// the lanes of a lattice widened to the coefficients. A 16-bit lane widens to int exactly
PLATFORM_DEVICE_KERNEL(arto_widen_kernel, const unsigned short *lanes, unsigned long long count, int *to)
#if defined(__CUDACC__)
{
    for (unsigned long long index = arto_first(); index < count; index += arto_jump())
    {
        to[index] = (int)lanes[index];
    }
}
#endif

// each value of a lattice checked against ENGINE_COEFFICIENT_LIMIT in place, as tower_take_span checks it
PLATFORM_DEVICE_KERNEL(arto_limit_kernel, const int *values, unsigned long long count, unsigned int *overflow)
#if defined(__CUDACC__)
{
    unsigned int wide = 0u;
    for (unsigned long long index = arto_first(); index < count; index += arto_jump())
    {
        const int value = values[index];
        wide |= ((value >= ENGINE_COEFFICIENT_LIMIT) || (value <= -ENGINE_COEFFICIENT_LIMIT)) ? 1u : 0u;
    }
    if (wide != 0u)
    {
        atomicOr(overflow, 1u);
    }
}
#endif

// The forward step of the tower from `from` into `to` over the step's region, as tower_forward_span steps it. A value
// past ENGINE_COEFFICIENT_LIMIT sets `*overflow`
PLATFORM_DEVICE_KERNEL(arto_forward_kernel, const int *from, int *to, TowerStep step, unsigned int *overflow)
#if defined(__CUDACC__)
{
    const unsigned long long stride = step.stride[step.axis];
    const unsigned long long length = step.extent[step.axis];
    unsigned int wide = 0u;
    for (unsigned long long index = arto_first(); index < step.count; index += arto_jump())
    {
        unsigned long long along = 0ULL;
        const unsigned long long line = arto_line(step, index, &along);
        const long long value = tower_forward_at(from, line, stride, length, along);
        wide |= ((value >= ENGINE_COEFFICIENT_LIMIT) || (value <= -ENGINE_COEFFICIENT_LIMIT)) ? 1u : 0u;
        to[line + (along * stride)] = (int)value;
    }
    if (wide != 0u)
    {
        atomicOr(overflow, 1u);
    }
}
#endif

// the inverse step of the tower from `from` into `to` over the step's region, as tower_inverse_span steps it
PLATFORM_DEVICE_KERNEL(arto_inverse_kernel, const int *from, int *to, TowerStep step)
#if defined(__CUDACC__)
{
    const unsigned long long stride = step.stride[step.axis];
    const unsigned long long length = step.extent[step.axis];
    for (unsigned long long index = arto_first(); index < step.count; index += arto_jump())
    {
        unsigned long long along = 0ULL;
        const unsigned long long line = arto_line(step, index, &along);
        to[line + (along * stride)] = (int)tower_inverse_at(from, line, stride, length, along);
    }
}
#endif

// the step's region copied from `from` into `to`, as tower_copy_span copies it
PLATFORM_DEVICE_KERNEL(arto_region_kernel, const int *from, int *to, TowerStep step)
#if defined(__CUDACC__)
{
    const unsigned long long stride = step.stride[step.axis];
    for (unsigned long long index = arto_first(); index < step.count; index += arto_jump())
    {
        unsigned long long along = 0ULL;
        const unsigned long long lane = arto_line(step, index, &along) + (along * stride);
        to[lane] = from[lane];
    }
}
#endif

// the count of the rebuilt samples that differ from the lanes, added into `*mismatches`
PLATFORM_DEVICE_KERNEL(arto_differ_kernel, const int *rebuilt, const unsigned short *lanes, unsigned long long count,
                       unsigned long long *mismatches)
#if defined(__CUDACC__)
{
    unsigned long long differ = 0ULL;
    for (unsigned long long index = arto_first(); index < count; index += arto_jump())
    {
        differ += (rebuilt[index] != (int)lanes[index]) ? 1ULL : 0ULL;
    }
    if (differ != 0ULL)
    {
        atomicAdd(mismatches, differ);
    }
}
#endif

// The rebuilt values narrowed to 16-bit samples. A value outside 16 bits sets `*outside`
PLATFORM_DEVICE_KERNEL(arto_narrow_kernel, const int *rebuilt, unsigned long long count, unsigned short *to,
                       unsigned int *outside)
#if defined(__CUDACC__)
{
    unsigned int wide = 0u;
    for (unsigned long long index = arto_first(); index < count; index += arto_jump())
    {
        const int value = rebuilt[index];
        wide |= ((value & ~0xFFFF) != 0) ? 1u : 0u;
        // The mask keeps the low 16 bits of the value, which an unsigned short represents exactly
        to[index] = (unsigned short)((unsigned int)value & 0xFFFFu);
    }
    if (wide != 0u)
    {
        atomicOr(outside, 1u);
    }
}
#endif

// the chunks of each message of a seal's level, as obsignatio_chunk_span seals them
PLATFORM_DEVICE_KERNEL(arto_seal_chunk_kernel, const unsigned char *bytes, unsigned long long messages,
                       unsigned long long length, unsigned long long chunks, ObsignatioKey key, unsigned int mode,
                       unsigned int *chaining, unsigned char *signa)
#if defined(__CUDACC__)
{
    obsignatio_chunk_span(bytes, messages, length, length, chunks, key, mode, chaining, signa, arto_first(),
                          arto_jump());
}
#endif

// one pass of a seal's level: the chaining words of each message halved, as obsignatio_level_span halves them
PLATFORM_DEVICE_KERNEL(arto_seal_level_kernel, const unsigned int *from, unsigned long long messages,
                       unsigned long long width, ObsignatioKey key, unsigned int mode, unsigned int *to,
                       unsigned char *signa)
#if defined(__CUDACC__)
{
    obsignatio_level_span(from, messages, width, key, mode, to, signa, arto_first(), arto_jump());
}
#endif

// each offset of a stream of bits checked against its message and the stream. A broken offset sets `*broken`
PLATFORM_DEVICE_KERNEL(arto_bits_check_kernel, const unsigned long long *offsets, unsigned long long messages,
                       unsigned long long bits, unsigned int *broken)
#if defined(__CUDACC__)
{
    obsignatio_bits_check_span(offsets, messages, bits, broken, arto_first(), arto_jump());
}
#endif

// Each message of a stream of bits sealed. The launch after the check reads its flag, and a broken offset seals none
PLATFORM_DEVICE_KERNEL(arto_bits_kernel, const unsigned int *limbs, const unsigned long long *offsets,
                       unsigned long long messages, unsigned long long bits, ObsignatioKey key, unsigned int mode,
                       unsigned char *signa, const unsigned int *broken)
#if defined(__CUDACC__)
{
    if (*broken != 0u)
    {
        return;
    }
    obsignatio_bits_span(limbs, offsets, messages, bits, key, mode, signa, arto_first(), arto_jump());
}
#endif

// the blocks of a launch over `count` indexes, at least 1 and at max ARTO_BLOCKS_MOST
static unsigned int arto_blocks(unsigned long long count)
{
    const unsigned long long wanted = (count + (ARTO_THREADS - 1u)) / ARTO_THREADS;
    // Explicit cast takes a count of blocks at max ARTO_BLOCKS_MOST, which an unsigned int holds
    return (wanted == 0ULL) ? 1u : (unsigned int)((wanted < ARTO_BLOCKS_MOST) ? wanted : ARTO_BLOCKS_MOST);
}

// An empty temporary cell of `bytes` in the pool of the device, every byte 0. 1, or 0 where the pool refuses it
static int arto_taken(unsigned long long bytes, void **cell)
{
    return platform_device_room_taken(bytes, platform_place_g_program_owner, 1, cell);
}

// the cell given back to the pool of the device. A cell that the call did not take is NULL, and goes nowhere
static void arto_given(void *cell)
{
    platform_device_given(cell, platform_place_g_program_owner);
}

// `count` bytes of the host carried into the cell by the copy engines. Each launch after the call waits for them.
// 1, or 0 where the driver refuses
static int arto_carried_in(void *cell, const void *bytes, unsigned long long count)
{
    if (count == 0ULL)
    {
        return 1;
    }
    PlatformDeviceMark done;
    const int ok = platform_device_mark_begun(&done) && platform_device_carried_into(cell, bytes, count, NULL, &done) &&
                   platform_device_mark_ordered(&done);
    platform_device_mark_ended(&done);
    return ok;
}

// `count` bytes of the cell carried out into the host by the copy engines, after each launch before the call. The
// host waits for them. 1, or 0 where the driver refuses
static int arto_carried_out(void *bytes, const void *cell, unsigned long long count)
{
    if (count == 0ULL)
    {
        return 1;
    }
    PlatformDeviceMark after;
    PlatformDeviceMark done;
    const int after_begun = platform_device_mark_begun(&after);
    const int done_begun = platform_device_mark_begun(&done);
    const int ok = after_begun && done_begun && platform_device_marked(&after) &&
                   platform_device_carried_out(bytes, cell, count, &after, &done) && platform_device_mark_waited(&done);
    platform_device_mark_ended(&done);
    platform_device_mark_ended(&after);
    return ok;
}

// the lanes of an extent of four axes
static unsigned long long arto_lanes(const unsigned long long extent[4])
{
    return extent[0] * extent[1] * extent[2] * extent[3];
}

extern "C" long tower_lift_job(const TowerLiftJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return TOWER_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long count = arto_lanes(request->extent);
    // arto's crystal holds no edge, and the device of arto lifts none
    if (!ARTO_TOWER_CHECK(((request->lanes != NULL) || (request->values != NULL)) && (request->coefficients != NULL) &&
                              (request->floors != NULL) && (request->edge_count == 0u) && (count != 0ULL),
                          request, error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    TowerFloors plan;
    tower_floors(request->extent, &plan);
    const unsigned long long coefficient_bytes = count * sizeof(int);
    void *lanes = NULL;
    void *coefficients = NULL;
    void *scratch = NULL;
    void *flag = NULL;
    int ok = arto_taken(coefficient_bytes, &coefficients) && arto_taken(coefficient_bytes, &scratch) &&
             arto_taken(sizeof(unsigned int), &flag);
    // Explicit casts read the cells as the coefficients, their scratch and the flag of a value past the limit
    int *const values = (int *)coefficients;
    int *const room = (int *)scratch;
    unsigned int *const overflow = (unsigned int *)flag;
    // the values cross into the coefficients, which the limit then reads in place. The lanes cross in as 16 bits, and
    // widen on the device
    if (request->values != NULL)
    {
        ok = ok && arto_carried_in(values, request->values, coefficient_bytes) &&
             PLATFORM_DEVICE_LAUNCH(arto_limit_kernel, arto_blocks(count), ARTO_THREADS, 0u, (const int *)values, count,
                                    overflow);
    }
    else
    {
        ok = ok && arto_taken(count * sizeof(unsigned short), &lanes) &&
             arto_carried_in(lanes, request->lanes, count * sizeof(unsigned short)) &&
             PLATFORM_DEVICE_LAUNCH(arto_widen_kernel, arto_blocks(count), ARTO_THREADS, 0u,
                                    (const unsigned short *)lanes, count, values);
    }
    // each level along each axis, as tower_host_lift_by lifts them: the step into the scratch, then its region back
    for (unsigned int level = 0u; (ok != 0) && (level < plan.count); level += 1u)
    {
        for (unsigned int axis = 0u; (ok != 0) && (axis < 4u); axis += 1u)
        {
            TowerStep step = plan.step[level];
            if (step.extent[axis] < 2ULL)
            {
                continue;
            }
            step.axis = axis;
            ok = PLATFORM_DEVICE_LAUNCH(arto_forward_kernel, arto_blocks(step.count), ARTO_THREADS, 0u,
                                        (const int *)values, room, step, overflow) &&
                 PLATFORM_DEVICE_LAUNCH(arto_region_kernel, arto_blocks(step.count), ARTO_THREADS, 0u,
                                        (const int *)room, values, step);
        }
    }
    unsigned int answer = 1u;
    ok = ARTO_TOWER_CHECK((ok != 0) && arto_carried_out(&answer, flag, sizeof(answer)), request, error,
                          ENGINE_ERROR_RESOURCE) &&
         ARTO_TOWER_CHECK(answer == 0u, request, error, ENGINE_ERROR_REQUEST) &&
         ARTO_TOWER_CHECK(arto_carried_out(request->coefficients, values, coefficient_bytes), request, error,
                          ENGINE_ERROR_RESOURCE);
    arto_given(lanes);
    arto_given(flag);
    arto_given(scratch);
    arto_given(coefficients);
    if (ok != 0)
    {
        *request->floors = plan.count;
    }
    return (ok != 0) ? 0L : TOWER_ERROR;
}

extern "C" long tower_lower_job(const TowerLowerJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return TOWER_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long count = arto_lanes(request->extent);
    if (!ARTO_TOWER_CHECK((request->coefficients != NULL) && (request->rebuilt != NULL) &&
                              (request->edge_count == 0u) && (count != 0ULL),
                          request, error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    TowerFloors plan;
    tower_floors(request->extent, &plan);
    const unsigned long long coefficient_bytes = count * sizeof(int);
    const unsigned long long sample_bytes = count * sizeof(unsigned short);
    void *coefficients = NULL;
    void *scratch = NULL;
    void *lanes = NULL;
    void *rebuilt = NULL;
    void *answer_cell = NULL;
    int ok = arto_taken(coefficient_bytes, &coefficients) && arto_taken(coefficient_bytes, &scratch) &&
             ((request->lanes == NULL) || arto_taken(sample_bytes, &lanes)) && arto_taken(sample_bytes, &rebuilt) &&
             arto_taken(sizeof(ArtoLowerAnswer), &answer_cell);
    // Explicit casts read the cells as the crystal, its scratch, the lanes, the rebuilt samples and the answer
    int *const values = (int *)coefficients;
    int *const room = (int *)scratch;
    ArtoLowerAnswer *const answer_device = (ArtoLowerAnswer *)answer_cell;
    ok = ok && arto_carried_in(values, request->coefficients, coefficient_bytes) &&
         ((request->lanes == NULL) || arto_carried_in(lanes, request->lanes, sample_bytes));
    // each level along each axis in reverse, as tower_host_lower_by lowers them
    for (unsigned int level = plan.count; (ok != 0) && (level > 0u); level -= 1u)
    {
        for (unsigned int axis = 4u; (ok != 0) && (axis > 0u); axis -= 1u)
        {
            TowerStep step = plan.step[level - 1u];
            if (step.extent[axis - 1u] < 2ULL)
            {
                continue;
            }
            step.axis = axis - 1u;
            ok = PLATFORM_DEVICE_LAUNCH(arto_inverse_kernel, arto_blocks(step.count), ARTO_THREADS, 0u,
                                        (const int *)values, room, step) &&
                 PLATFORM_DEVICE_LAUNCH(arto_region_kernel, arto_blocks(step.count), ARTO_THREADS, 0u,
                                        (const int *)room, values, step);
        }
    }
    ok = ok && ((request->lanes == NULL) ||
                PLATFORM_DEVICE_LAUNCH(arto_differ_kernel, arto_blocks(count), ARTO_THREADS, 0u, (const int *)values,
                                       (const unsigned short *)lanes, count, &answer_device->mismatches));
    ok = ok && PLATFORM_DEVICE_LAUNCH(arto_narrow_kernel, arto_blocks(count), ARTO_THREADS, 0u, (const int *)values,
                                      count, (unsigned short *)rebuilt, &answer_device->outside);
    ArtoLowerAnswer answer = {0ULL, 1u};
    ok = ARTO_TOWER_CHECK((ok != 0) && arto_carried_out(&answer, answer_device, sizeof(answer)), request, error,
                          ENGINE_ERROR_RESOURCE) &&
         ARTO_TOWER_CHECK(answer.outside == 0u, request, error, ENGINE_ERROR_LOGIC) &&
         ARTO_TOWER_CHECK(arto_carried_out(request->rebuilt, rebuilt, sample_bytes), request, error,
                          ENGINE_ERROR_RESOURCE);
    arto_given(answer_cell);
    arto_given(rebuilt);
    arto_given(lanes);
    arto_given(scratch);
    arto_given(coefficients);
    if ((ok != 0) && (request->mismatches != NULL))
    {
        *request->mismatches = answer.mismatches;
    }
    return (ok != 0) ? 0L : TOWER_ERROR;
}

// One level of the lanes' seal, as obsignatio_many seals it. First the chunks of each message seal. Then the chaining
// words halve to the root of each message. `wide` and `narrow` hold the chaining words where a message has more than
// one chunk. 1, or 0 where a launch errors
static int arto_seal_level(const unsigned char *bytes, unsigned long long messages, unsigned long long length,
                           ObsignatioKey key, unsigned int *wide, unsigned int *narrow, unsigned char *signa)
{
    const unsigned long long chunks =
        (length == 0ULL) ? 1ULL : ((length + OBSIGNATIO_CHUNK_BYTES - 1ULL) >> OBSIGNATIO_CHUNK_SHIFT);
    unsigned int *from = (chunks > 1ULL) ? wide : NULL;
    unsigned int *to = (chunks > 1ULL) ? narrow : NULL;
    int ok = PLATFORM_DEVICE_LAUNCH(arto_seal_chunk_kernel, arto_blocks(messages * chunks), ARTO_THREADS, 0u, bytes,
                                    messages, length, chunks, key, (unsigned int)OBSIGNATIO_MODE_KEYED, from, signa);
    for (unsigned long long width = chunks; (ok != 0) && (width > 1ULL); width = (width + 1ULL) / 2ULL)
    {
        ok = PLATFORM_DEVICE_LAUNCH(arto_seal_level_kernel, arto_blocks(messages * ((width + 1ULL) / 2ULL)),
                                    ARTO_THREADS, 0u, (const unsigned int *)from, messages, width, key,
                                    (unsigned int)OBSIGNATIO_MODE_KEYED, to, signa);
        unsigned int *const swapped = from;
        from = to;
        to = swapped;
    }
    return ok;
}

extern "C" long obsignatio_lanes_job(const ObsignatioLanesJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long nodes = obsignatio_host_lanes_nodes(request->extent);
    if (OBSIGNATIO_CHECK((request->lanes != NULL) && (request->nodes != NULL) && (nodes != 0ULL), request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    const ObsignatioLevel levels[OBSIGNATIO_EXTENT_AXES] = {OBSIGNATIO_LEVEL_ROW, OBSIGNATIO_LEVEL_PLANE,
                                                            OBSIGNATIO_LEVEL_VOLUME, OBSIGNATIO_LEVEL_LANES};
    unsigned char keys[OBSIGNATIO_EXTENT_AXES][OBSIGNATIO_KEY_BYTES];
    for (unsigned int level = 0u; level < OBSIGNATIO_EXTENT_AXES; level += 1u)
    {
        if (obsignatio_host_key(levels[level], keys[level], error) != 0L)
        {
            return OBSIGNATIO_ERROR;
        }
    }
    const unsigned long long *const extent = request->extent;
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    // the messages and the length of each message of each level: the rows, the planes, the volumes and the lanes
    const unsigned long long messages[OBSIGNATIO_EXTENT_AXES] = {rows, planes, volumes, 1ULL};
    const unsigned long long lengths[OBSIGNATIO_EXTENT_AXES] = {
        extent[3] * sizeof(unsigned short), extent[2] * OBSIGNATIO_SIGNUM_BYTES, extent[1] * OBSIGNATIO_SIGNUM_BYTES,
        volumes * OBSIGNATIO_SIGNUM_BYTES};
    // the chaining words of the widest level, the one cell that every level uses in turn
    unsigned long long wide_words = 0ULL;
    unsigned long long narrow_words = 0ULL;
    for (unsigned int level = 0u; level < OBSIGNATIO_EXTENT_AXES; level += 1u)
    {
        const unsigned long long chunks = (lengths[level] + OBSIGNATIO_CHUNK_BYTES - 1ULL) >> OBSIGNATIO_CHUNK_SHIFT;
        if (chunks > 1ULL)
        {
            const unsigned long long wide = messages[level] * chunks * OBSIGNATIO_CHAINING_WORDS;
            const unsigned long long narrow = messages[level] * ((chunks + 1ULL) / 2ULL) * OBSIGNATIO_CHAINING_WORDS;
            wide_words = (wide > wide_words) ? wide : wide_words;
            narrow_words = (narrow > narrow_words) ? narrow : narrow_words;
        }
    }
    const unsigned long long lane_bytes = rows * lengths[0];
    void *lanes = NULL;
    void *node_cell = NULL;
    void *wide_cell = NULL;
    void *narrow_cell = NULL;
    // the device is little-endian. The bytes of the lanes are their little-endian u16 form
    int ok = arto_taken(lane_bytes, &lanes) && arto_taken(nodes * OBSIGNATIO_SIGNUM_BYTES, &node_cell) &&
             ((wide_words == 0ULL) || arto_taken(wide_words * sizeof(unsigned int), &wide_cell)) &&
             ((narrow_words == 0ULL) || arto_taken(narrow_words * sizeof(unsigned int), &narrow_cell)) &&
             arto_carried_in(lanes, request->lanes, lane_bytes);
    // Explicit casts read the cells as the nodes of each level and the chaining words
    unsigned char *const row_nodes = (unsigned char *)node_cell;
    unsigned char *const level_nodes[OBSIGNATIO_EXTENT_AXES] = {
        row_nodes, &row_nodes[rows * OBSIGNATIO_SIGNUM_BYTES], &row_nodes[(rows + planes) * OBSIGNATIO_SIGNUM_BYTES],
        &row_nodes[(rows + planes + volumes) * OBSIGNATIO_SIGNUM_BYTES]};
    const unsigned char *const level_bytes[OBSIGNATIO_EXTENT_AXES] = {(const unsigned char *)lanes, level_nodes[0],
                                                                      level_nodes[1], level_nodes[2]};
    for (unsigned int level = 0u; (ok != 0) && (level < OBSIGNATIO_EXTENT_AXES); level += 1u)
    {
        ok = arto_seal_level(level_bytes[level], messages[level], lengths[level], obsignatio_key_load(keys[level]),
                             (unsigned int *)wide_cell, (unsigned int *)narrow_cell, level_nodes[level]);
    }
    ok = ARTO_SEAL_RESOURCE((ok != 0) && arto_carried_out(request->nodes, row_nodes, nodes * OBSIGNATIO_SIGNUM_BYTES),
                            request, error);
    arto_given(narrow_cell);
    arto_given(wide_cell);
    arto_given(node_cell);
    arto_given(lanes);
    return (ok != 0) ? 0L : OBSIGNATIO_ERROR;
}

extern "C" long obsignatio_bits_job(const ObsignatioBitsJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(((request->messages == 0ULL) || ((request->offsets != NULL) && (request->signa != NULL) &&
                                                          ((request->limbs != NULL) || (request->bits == 0ULL)))) &&
                             obsignatio_mode_valid(request->mode, request->key),
                         request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    if (request->messages == 0ULL)
    {
        return 0L;
    }
    const ObsignatioKey key = obsignatio_key_load(request->key);
    const unsigned long long limbs = (request->bits + 31ULL) / 32ULL;
    const unsigned long long messages = request->messages;
    void *stream = NULL;
    void *offsets = NULL;
    void *signa = NULL;
    void *broken_cell = NULL;
    // the stream holds a word past its bits, which a read of the digest at its end reaches. The take leaves it 0
    int ok = arto_taken((limbs + 1ULL) * sizeof(unsigned int), &stream) &&
             arto_taken(messages * sizeof(unsigned long long), &offsets) &&
             arto_taken(messages * OBSIGNATIO_SIGNUM_BYTES, &signa) && arto_taken(sizeof(unsigned int), &broken_cell) &&
             arto_carried_in(stream, request->limbs, limbs * sizeof(unsigned int)) &&
             arto_carried_in(offsets, request->offsets, messages * sizeof(unsigned long long));
    // Explicit casts read the cells as the stream, the offsets, the signa and the flag of a broken offset
    const unsigned long long *const offset_words = (const unsigned long long *)offsets;
    unsigned int *const broken_device = (unsigned int *)broken_cell;
    ok = ok &&
         PLATFORM_DEVICE_LAUNCH(arto_bits_check_kernel, arto_blocks(messages), ARTO_THREADS, 0u, offset_words,
                                messages, request->bits, broken_device) &&
         PLATFORM_DEVICE_LAUNCH(arto_bits_kernel, arto_blocks(messages), ARTO_THREADS, 0u,
                                (const unsigned int *)stream, offset_words, messages, request->bits, key,
                                request->mode, (unsigned char *)signa, (const unsigned int *)broken_device);
    unsigned int broken = 1u;
    ok = ARTO_SEAL_RESOURCE((ok != 0) && arto_carried_out(&broken, broken_device, sizeof(broken)), request, error) &&
         OBSIGNATIO_CHECK(broken == 0u, request->offsets, error) &&
         ARTO_SEAL_RESOURCE(arto_carried_out(request->signa, signa, messages * OBSIGNATIO_SIGNUM_BYTES), request,
                            error);
    arto_given(broken_cell);
    arto_given(signa);
    arto_given(offsets);
    arto_given(stream);
    return (ok != 0) ? 0L : OBSIGNATIO_ERROR;
}
