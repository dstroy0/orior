// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_floors.cu: the large floors of a plane on the device, as the host codes them in compression_context.c.
// A warp codes each strip, and the blocks of the grid spread the strips over the processors. The host codes the heads
// and carries the model in. The job carries the bytes or the values out. It reaches the device through the platform
// alone, and thus an engine and arto both link it
#include "compression_internal.h"

#include "../../../../../includes/platform/platform_device.h"
#include "../tower/tower_lifting.h"
#include "kcr_strip.h"
#include "memoria_operor/memoria_operor.h"

// An empty temporary cell of `bytes` in the pool of the device, every byte 0. 1, or 0 where the pool refuses it
static int floors_taken(unsigned long long bytes, void **cell)
{
    return platform_device_room_taken(bytes, platform_place_g_program_owner, 1, cell);
}

// the cell given back to the pool of the device. A cell that the call did not take is NULL, and goes nowhere
static void floors_given(void *cell)
{
    platform_device_given(cell, platform_place_g_program_owner);
}

// `count` bytes of the host crossed into the cell through the staging region of the platform (Crossing.Protocol). The
// crossing ends at its done word, before the next launch. 1, or 0 where a wait passes its bound
static int floors_carried_in(void *cell, const void *bytes, unsigned long long count)
{
    return (count == 0ULL) || platform_device_crossed_into(cell, bytes, count);
}

// `count` bytes of the cell crossed out into the host. The done word of the crossing holds its epoch only after each
// launch before the call ended (`crossing_read`). 1, or 0 where a wait passes its bound
static int floors_carried_out(void *bytes, const void *cell, unsigned long long count)
{
    return (count == 0ULL) || platform_device_crossed_out(bytes, cell, count);
}

// the floors of one code at max: every floor of the tower, the root and the head among them
#define COMPRESSION_FLOORS_MAX (TOWER_FLOORS_MAX + 2u)
// The threads of a block of the floors' grid: one warp, which codes the block's strips one at a time. A strip on a
// warp of its own does not wait on the branches of another strip. The blocks spread the strips over the processors
#define COMPRESSION_FLOOR_THREADS 32u

// One plane's large floors on the device, as compression_floor_coded_as codes them on the host. Each pointer is a cell
// of the pool of the device. `level_*` hold the strips of each floor, and the segment lists hold each strip's place in
// `bytes`. `zeros` and `ones` hold each shared cell's counts of a round
struct FloorsJob
{
    unsigned int role;
    unsigned int cut;
    unsigned long long stride[4];
    const KcrBand *bands;
    const KcrStrip *strips;
    unsigned int level_first[COMPRESSION_FLOORS_MAX];
    unsigned int level_count[COMPRESSION_FLOORS_MAX];
    unsigned long long level_steps[COMPRESSION_FLOORS_MAX];
    int *values;
    const int *previous;
    KcrModel *shared;
    const KcrApm *head;
    KcrStripModel *own;
    KcrRange *ranges;
    KcrContexts *contexts;
    unsigned long long *at;
    unsigned char *bytes;
    const unsigned long long *segment_at;
    const unsigned long long *segment_room;
    unsigned long long *segment_length;
    int *segment_overflow;
    unsigned int *zeros;
    unsigned int *ones;
};

#if defined(__CUDACC__)
// `count` items of `from` into `to` by every thread of the grid, each thread a stride of the grid apart
template <typename Item>
static __device__ inline void floors_grid_copied(const PlatformDeviceGrid &grid, Item *to, const Item *from,
                                               unsigned int count)
{
    for (unsigned long long item = grid.thread_rank(); item < count; item += grid.size())
    {
        to[item] = from[item];
    }
}

// A strip's probabilities from the shared model, the cells of its class, by every thread of the grid, as
// kcr_strip_probs_taken takes them on the host
static __device__ inline void floors_strip_probs_taken(const PlatformDeviceGrid &grid, KcrStripModel *own,
                                                     const KcrModel *shared, unsigned int class_at)
{
    floors_grid_copied(grid, &own->token[0][0], &shared->token[class_at][0][0], KCR_BUCKETS * KCR_TOKENS);
    floors_grid_copied(grid, &own->second[0][0], &shared->second[0][0], KCR_SECOND_CONTEXTS * KCR_TOKENS);
    floors_grid_copied(grid, &own->third[0][0], &shared->third[0][0], KCR_THIRD_CONTEXTS * KCR_TOKENS);
    floors_grid_copied(grid, &own->mantissa[0][0], &shared->mantissa[class_at][0][0], KCR_TOKENS * 3u);
    floors_grid_copied(grid, &own->sign[0], &shared->sign[class_at][0], KCR_SIGN_CONTEXTS);
}

// 1 where the strip codes a row in the round
static __device__ inline int floors_strip_active(const KcrStrip &one, unsigned long long round)
{
    const unsigned long long first = one.start / KCR_STRIP_COLUMNS;
    return (round >= first) && ((round - first) < one.rows);
}

// One round of one strip in one role by the 32 threads of the block's warp. Where `first` is 1, it codes its first
// column alone, else the rest of its row. Each thread holds a copy of the strip's range, and the first thread writes
// it back.
// Each value's index and contexts go to the strip's lists for the round's counts
static __device__ inline void floors_strip_row(const FloorsJob &floors, const KcrStrip &one, unsigned int strip,
                                             unsigned long long round, int first, unsigned int role)
{
    const KcrBand *const band = &floors.bands[one.band];
    KcrStripRow found;
    kcr_strip_row_found(floors.stride, band, round - (one.start / KCR_STRIP_COLUMNS), &found);
    unsigned long long *const at = floors.at + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    KcrContexts *const contexts = floors.contexts + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    const unsigned long long from = (first != 0) ? 0ULL : 1ULL;
    const unsigned long long to = (first != 0) ? 1ULL : one.columns;
    KcrRange range = floors.ranges[strip];
    for (unsigned long long column = from; column < to; column += 1ULL)
    {
        KcrContexts value_contexts;
        const unsigned long long index = kcr_strip_contexts(floors.stride, band, floors.values, floors.previous, &found,
                                                            one.column + column, &value_contexts);
        kcr_strip_value_warp(&range, &floors.own[strip], floors.shared, &value_contexts, &floors.values[index], role);
        if (threadIdx.x == 0u)
        {
            at[column] = index;
            contexts[column] = value_contexts;
        }
    }
    if (threadIdx.x == 0u)
    {
        floors.ranges[strip] = range;
    }
    __syncwarp();
}

// The 0s and 1s of each shared cell that the strip's row of the round touched. Each thread of the warp counts the
// columns whose order is its lane over the warp. The counts need no answer, and the threads do not wait on them
static __device__ inline void floors_strip_counted(const FloorsJob &floors, const KcrStrip &one, unsigned int strip)
{
    const unsigned long long *const at = floors.at + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    const KcrContexts *const contexts = floors.contexts + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    for (unsigned long long column = threadIdx.x; column < one.columns; column += blockDim.x)
    {
        unsigned int cells[KCR_VALUE_DECISIONS];
        unsigned char bits[KCR_VALUE_DECISIONS];
        const unsigned int decisions = kcr_strip_decisions(&contexts[column], floors.values[at[column]], cells, bits);
        for (unsigned int decision = 0u; decision < decisions; decision += 1u)
        {
            atomicAdd((bits[decision] != 0u) ? &floors.ones[cells[decision]] : &floors.zeros[cells[decision]], 1u);
        }
    }
}

// The strip's model from the strip to its left and the shared model, by every thread of the grid. The host's
// kcr_strip_model_taken takes it the same way
static __device__ inline void floors_strip_model_taken(const PlatformDeviceGrid &grid, const FloorsJob &floors,
                                                     unsigned int strip, unsigned int class_at)
{
    KcrStripModel *const own = &floors.own[strip];
    const KcrStripModel *const left = &floors.own[strip - 1u];
    floors_strip_probs_taken(grid, own, floors.shared, class_at);
    floors_grid_copied(grid, &own->weight[0][0], &left->weight[0][0], KCR_TOKENS * KCR_STRIP_INPUTS);
    floors_grid_copied(grid, &own->mantissa_weight[0][0][0], &left->mantissa_weight[0][0][0],
                     KCR_TOKENS * 3u * KCR_SMALL_INPUTS);
    floors_grid_copied(grid, &own->sign_weight[0][0], &left->sign_weight[0][0], KCR_SIGN_CONTEXTS * KCR_SMALL_INPUTS);
    floors_grid_copied(grid, &own->apm[0][0][0], &left->apm[0][0][0], KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
}
#endif

// One plane's large floors in one role, over the grid. The warp of each block codes the strips whose order is the
// block's over the count of blocks. In each round every strip codes its first column, then the rest of its row. A
// strip's last column thus reads the first column of the strip to its right. Then the block's warp counts each strip's
// decisions, and each touched cell of the shared model learns its counts. Then each strip that starts in the next
// round takes its model.
//
// Every thread of the grid shares the merge and the copies
PLATFORM_DEVICE_JOB_KERNEL(COMPRESSION_FLOOR_THREADS, compression_floors_kernel, FloorsJob floors)
#if defined(__CUDACC__)
{
    const PlatformDeviceGrid grid = platform_device_this_grid();
    const unsigned int coder = blockIdx.x;
    const unsigned int coders = gridDim.x;
    const int first_thread = threadIdx.x == 0u;
    const unsigned int role = floors.role;
    for (unsigned int level = floors.cut; level >= 1u; level -= 1u)
    {
        const unsigned int count = floors.level_count[level];
        const unsigned int first_strip = floors.level_first[level];
        const KcrStrip *const strips = floors.strips + first_strip;
        for (unsigned int strip = coder; first_thread && (strip < count); strip += coders)
        {
            kcr_range_opened(&floors.ranges[strip], role, floors.bytes + floors.segment_at[first_strip + strip],
                             floors.segment_room[first_strip + strip]);
            if (strips[strip].start == 0ULL)
            {
                kcr_strip_mixers_begun(&floors.own[strip]);
            }
        }
        for (unsigned int strip = 0u; strip < count; strip += 1u)
        {
            if (strips[strip].start == 0ULL)
            {
                floors_strip_probs_taken(grid, &floors.own[strip], floors.shared, strips[strip].class_at);
                floors_grid_copied(grid, &floors.own[strip].apm[0][0][0], &(*floors.head)[0][0][0],
                                 KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
            }
        }
        grid.sync();
        const unsigned long long rounds = floors.level_steps[level] / KCR_STRIP_COLUMNS;
        for (unsigned long long round = 0ULL; round < rounds; round += 1ULL)
        {
            for (unsigned int strip = coder; strip < count; strip += coders)
            {
                if (floors_strip_active(strips[strip], round))
                {
                    floors_strip_row(floors, strips[strip], strip, round, 1, role);
                }
            }
            grid.sync();
            for (unsigned int strip = coder; strip < count; strip += coders)
            {
                const int active = floors_strip_active(strips[strip], round);
                if (active)
                {
                    floors_strip_row(floors, strips[strip], strip, round, 0, role);
                }
                __syncwarp();
                if (active)
                {
                    floors_strip_counted(floors, strips[strip], strip);
                }
            }
            grid.sync();
            // each cell that the round touched learns its counts, and its counts go back to 0
            for (unsigned long long cell = grid.thread_rank(); cell < KCR_CELLS; cell += grid.size())
            {
                const unsigned int zeros = floors.zeros[cell];
                const unsigned int ones = floors.ones[cell];
                if ((zeros | ones) != 0u)
                {
                    kcr_prob_merged(kcr_cell_prob(floors.shared, (unsigned int)cell), zeros, ones);
                    floors.zeros[cell] = 0u;
                    floors.ones[cell] = 0u;
                }
            }
            grid.sync();
            for (unsigned int strip = 1u; strip < count; strip += 1u)
            {
                if (strips[strip].start == ((round + 1ULL) * KCR_STRIP_COLUMNS))
                {
                    floors_strip_model_taken(grid, floors, strip, strips[strip].class_at);
                }
            }
            grid.sync();
        }
        for (unsigned int strip = coder; first_thread && (role == KCR_ROLE_ENCODE) && (strip < count); strip += coders)
        {
            kcr_range_close(&floors.ranges[strip]);
            floors.segment_length[first_strip + strip] = floors.ranges[strip].at;
            floors.segment_overflow[first_strip + strip] = floors.ranges[strip].overflow;
        }
        grid.sync();
    }
}
#endif

// the cells of one plane's floors on the device, in the order that the job takes them
struct FloorsCells
{
    void *bands;
    void *strips;
    void *values;
    void *previous;
    void *shared;
    void *head;
    void *own;
    void *ranges;
    void *contexts;
    void *at;
    void *bytes;
    void *segments;
    void *counts;
};

// the cells of the job back to the pool of the device, the last taken first
static void floors_cells_given(FloorsCells *cells)
{
    void *const order[] = {cells->counts,  cells->segments, cells->bytes, cells->at,       cells->contexts,
                           cells->ranges,  cells->own,      cells->head,  cells->shared,   cells->previous,
                           cells->values,  cells->strips,   cells->bands};
    for (unsigned int at = 0u; at < (sizeof(order) / sizeof(order[0])); at += 1u)
    {
        floors_given(order[at]);
    }
}

// One plane's large floors on the device (kcr_strip.h). The plane's values, the model and the head's APM cross in.
// An encode carries each strip's bytes, length and overflow out. A decode carries the plane's values out. The host
// waits only for the bytes that it carries out.
//
// The answer is 1 where the pool of the device refuses a cell. The job then changes nothing on the host
extern "C" long compression_floors_job(const KcrFloorsJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long lanes = (request->plane[0] * request->plane[1] * request->plane[2] * request->plane[3]);
    if (!COMPRESSION_CHECK((request->cut >= 1u) && (request->cut < COMPRESSION_FLOORS_MAX) && (request->strips_most != 0u) &&
                              (lanes != 0ULL),
                          request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    const unsigned long long most = request->strips_most;
    const unsigned long long strips = request->strip_count;
    const unsigned long long segment_bytes = (3ULL * strips * sizeof(unsigned long long)) + (strips * sizeof(int));
    const unsigned long long cell_words = 2ULL * KCR_CELLS;
    FloorsCells cells = {};
    int ok = floors_taken(request->band_count * sizeof(KcrBand), &cells.bands) &&
             floors_taken(strips * sizeof(KcrStrip), &cells.strips) && floors_taken(lanes * sizeof(int), &cells.values) &&
             ((request->previous == NULL) || floors_taken(lanes * sizeof(int), &cells.previous)) &&
             floors_taken(sizeof(KcrModel), &cells.shared) && floors_taken(sizeof(KcrApm), &cells.head) &&
             floors_taken(most * sizeof(KcrStripModel), &cells.own) && floors_taken(most * sizeof(KcrRange), &cells.ranges) &&
             floors_taken(most * KCR_STRIP_COLUMNS * sizeof(KcrContexts), &cells.contexts) &&
             floors_taken(most * KCR_STRIP_COLUMNS * sizeof(unsigned long long), &cells.at) &&
             floors_taken(request->bytes_count + 1ULL, &cells.bytes) && floors_taken(segment_bytes, &cells.segments) &&
             floors_taken(cell_words * sizeof(unsigned int), &cells.counts);
    if (ok == 0)
    {
        // the pool lacks the room, and the host codes the floors
        floors_cells_given(&cells);
        return 1L;
    }
    // Explicit casts read the cell of the segments as its four lists and the cell of the counts as its two parts
    unsigned long long *const segment_at = (unsigned long long *)cells.segments;
    unsigned long long *const segment_room = segment_at + strips;
    unsigned long long *const segment_length = segment_at + (2ULL * strips);
    int *const segment_overflow = (int *)(segment_at + (3ULL * strips));
    unsigned int *const counts = (unsigned int *)cells.counts;
    ok = ok && floors_carried_in(cells.bands, request->bands, request->band_count * sizeof(KcrBand)) &&
         floors_carried_in(cells.strips, request->strips, strips * sizeof(KcrStrip)) &&
         floors_carried_in(cells.values, request->values, lanes * sizeof(int)) &&
         ((request->previous == NULL) || floors_carried_in(cells.previous, request->previous, lanes * sizeof(int))) &&
         floors_carried_in(cells.shared, request->shared, sizeof(KcrModel)) &&
         floors_carried_in(cells.head, request->head, sizeof(KcrApm)) &&
         floors_carried_in(segment_at, request->segment_at, strips * sizeof(unsigned long long)) &&
         floors_carried_in(segment_room, request->segment_room, strips * sizeof(unsigned long long));
    // A decode crosses each floor's bytes in, from its first strip's segment to the end of its last. The plane's
    // strips of a floor lie in order in the plan, each segment after the one before it
    for (unsigned int level = 1u; ok && (request->role == KCR_ROLE_DECODE) && (level <= request->cut); level += 1u)
    {
        const unsigned int first = request->level_first[level];
        const unsigned int last = first + request->level_count[level] - 1u;
        const unsigned long long from = request->segment_at[first];
        const unsigned long long to = request->segment_at[last] + request->segment_room[last];
        ok = (request->level_count[level] == 0u) ||
             floors_carried_in((unsigned char *)cells.bytes + from, request->bytes + from, to - from);
    }
    FloorsJob floors = {};
    floors.role = request->role;
    floors.cut = request->cut;
    floors.stride[0] = request->plane[1] * request->plane[2] * request->plane[3];
    floors.stride[1] = request->plane[2] * request->plane[3];
    floors.stride[2] = request->plane[3];
    floors.stride[3] = 1ULL;
    floors.bands = (const KcrBand *)cells.bands;
    floors.strips = (const KcrStrip *)cells.strips;
    for (unsigned int level = 1u; level <= request->cut; level += 1u)
    {
        floors.level_first[level] = request->level_first[level];
        floors.level_count[level] = request->level_count[level];
        floors.level_steps[level] = request->level_steps[level];
    }
    // Explicit casts read each cell as the part of the floors that it holds
    floors.values = (int *)cells.values;
    floors.previous = (const int *)cells.previous;
    floors.shared = (KcrModel *)cells.shared;
    floors.head = (const KcrApm *)cells.head;
    floors.own = (KcrStripModel *)cells.own;
    floors.ranges = (KcrRange *)cells.ranges;
    floors.contexts = (KcrContexts *)cells.contexts;
    floors.at = (unsigned long long *)cells.at;
    floors.bytes = (unsigned char *)cells.bytes;
    floors.segment_at = segment_at;
    floors.segment_room = segment_room;
    floors.segment_length = segment_length;
    floors.segment_overflow = segment_overflow;
    floors.zeros = counts;
    floors.ones = counts + KCR_CELLS;
    // a block for each strip of the widest floor, at max the blocks that the device holds at once
    unsigned int blocks = 0u;
    ok = ok && platform_device_grid_begun(request->strips_most, COMPRESSION_FLOOR_THREADS, &blocks) &&
         PLATFORM_DEVICE_LAUNCH(compression_floors_kernel, blocks, COMPRESSION_FLOOR_THREADS, 0u, floors);
    if (request->role == KCR_ROLE_ENCODE)
    {
        ok = ok && floors_carried_out(request->segment_length, segment_length, strips * sizeof(unsigned long long)) &&
             floors_carried_out(request->segment_overflow, segment_overflow, strips * sizeof(int));
        // Each floor's bytes in one copy, from its first strip's segment to the end of its last. A floor's strips lie
        // in order in the plan, each segment after the one before it
        for (unsigned int level = 1u; ok && (level <= request->cut); level += 1u)
        {
            const unsigned int first = request->level_first[level];
            const unsigned int last = first + request->level_count[level] - 1u;
            const unsigned long long from = request->segment_at[first];
            const unsigned long long to = request->segment_at[last] + request->segment_length[last];
            ok = (request->level_count[level] == 0u) ||
                 floors_carried_out(request->bytes + from, floors.bytes + from, to - from);
        }
        // the 0s at the end of each strip, which the range's finish leaves out as kcr_range_finish does
        for (unsigned long long strip = 0ULL; ok && (strip < strips); strip += 1ULL)
        {
            unsigned long long *const length = &request->segment_length[strip];
            if ((request->segment_overflow[strip] == 0) && (*length != 0ULL))
            {
                *length -= EMBED_CALL(memor.run_last, MemoriaCfg, .src = request->bytes + request->segment_at[strip],
                                      .bytes = (size_t)*length, .val = 0u);
            }
        }
    }
    else
    {
        ok = ok && floors_carried_out(request->values, cells.values, lanes * sizeof(int));
    }
    floors_cells_given(&cells);
    return COMPRESSION_CHECK(ok != 0, request, error, ENGINE_ERROR_RESOURCE) ? 0L : COMPRESSION_ERROR;
}
