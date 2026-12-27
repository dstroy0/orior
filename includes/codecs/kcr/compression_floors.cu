// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_floors.cu: the large floors of a plane on the device, as the host codes them in compression_context.c.
// A warp codes each strip, and the blocks of the grid spread the strips over the processors. The host codes the heads
// and carries the model in. The job carries the bytes or the values out. It reaches the device through the platform
// alone, and thus an engine and arto both link it
#include "compression_floors.h"
#include "compression_internal.h"

#include "../../platform/platform_device.h"
#include "../tower/tower_lifting.h"
#include "kcr_strip.h"
#include "memoria_operor/memoria_operor.h"

// An empty cell of `bytes` in the pool of the device, every byte 0, on the temporary tier where `ephemeral` is 1, else
// on the persistent tier. 1, or 0 where the pool refuses it
static int floors_taken(unsigned long long bytes, int ephemeral, void **cell)
{
    return platform_device_room_taken(bytes, platform_place_g_program_owner, ephemeral, cell);
}

// the cell given back to the pool of the device. A cell that the call did not take is EMBED_NULL, and goes nowhere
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

// The jobs of one launch in the pool of the device and their count. `cut` is the highest floor of any job, and
// `rounds` holds the most rounds of each floor over the jobs
struct FloorsLaunch
{
    const FloorsJob *jobs;
    unsigned int count;
    unsigned int cut;
    unsigned long long rounds[COMPRESSION_FLOORS_MAX];
};

#if defined(__CUDACC__)
// The strips of floor `level` of each job that start in round 0, by every thread of the grid. They take their
// probabilities from the job's shared model, and their APM from the job's head
static __device__ inline void floors_jobs_begun(const PlatformDeviceGrid &grid, const FloorsLaunch &launch,
                                                unsigned int level)
{
    for (unsigned int job = 0u; job < launch.count; job += 1u)
    {
        const FloorsJob &floors = launch.jobs[job];
        const unsigned int count = (level <= floors.cut) ? floors.level_count[level] : 0u;
        const KcrStrip *const strips = floors.strips + floors.level_first[level];
        for (unsigned int strip = 0u; strip < count; strip += 1u)
        {
            if (strips[strip].start == 0ULL)
            {
                floors_strip_probs_taken(grid, &floors.own[strip], floors.shared, strips[strip].class_at);
                floors_grid_copied(grid, &floors.own[strip].apm[0][0][0], &(*floors.head)[0][0][0],
                                   KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
            }
        }
    }
}

// Each cell of each job's shared model that the round touched learns its counts, and its counts go back to 0. The
// threads of the grid take the cells of one job, then the cells of the next
static __device__ inline void floors_jobs_merged(const PlatformDeviceGrid &grid, const FloorsLaunch &launch)
{
    for (unsigned int job = 0u; job < launch.count; job += 1u)
    {
        KcrModel *const shared = launch.jobs[job].shared;
        unsigned int *const zeros = launch.jobs[job].zeros;
        unsigned int *const ones = launch.jobs[job].ones;
        for (unsigned long long cell = grid.thread_rank(); cell < KCR_CELLS; cell += grid.size())
        {
            const unsigned int zero_count = zeros[cell];
            const unsigned int one_count = ones[cell];
            if ((zero_count | one_count) != 0u)
            {
                kcr_prob_merged(kcr_cell_prob(shared, (unsigned int)cell), zero_count, one_count);
                zeros[cell] = 0u;
                ones[cell] = 0u;
            }
        }
    }
}

// Each strip of floor `level` of each job that starts in the round after `round`, by every thread of the grid. It
// takes its model from the strip to its left and the job's shared model
static __device__ inline void floors_jobs_taken(const PlatformDeviceGrid &grid, const FloorsLaunch &launch,
                                                unsigned int level, unsigned long long round)
{
    for (unsigned int job = 0u; job < launch.count; job += 1u)
    {
        const FloorsJob &floors = launch.jobs[job];
        const unsigned int count = (level <= floors.cut) ? floors.level_count[level] : 0u;
        const KcrStrip *const strips = floors.strips + floors.level_first[level];
        for (unsigned int strip = 1u; strip < count; strip += 1u)
        {
            if (strips[strip].start == ((round + 1ULL) * KCR_STRIP_COLUMNS))
            {
                floors_strip_model_taken(grid, floors, strip, strips[strip].class_at);
            }
        }
    }
}
#endif

// The large floors of the launch's jobs, each one plane's floors in one role, over one grid. Each job takes an equal
// part of the blocks. The warp of each block codes the strips of its job whose order is the block's over the job's
// blocks. A block past the jobs' parts codes nothing, and it meets each barrier.
//
// In each round every strip codes its first column, then the rest of its row. A strip's last column thus reads the
// first column of the strip to its right. Then the block's warp counts each strip's decisions, and each touched cell
// of its job's shared model learns its counts. Then each strip that starts in the next round takes its model.
//
// Every thread of the grid shares the merges and the copies. A job takes no part in a floor above its cut. It takes
// no part in a round past its rows. Thus its bytes do not depend on the other jobs
PLATFORM_DEVICE_JOB_KERNEL(COMPRESSION_FLOOR_THREADS, compression_floors_kernel, FloorsLaunch launch)
#if defined(__CUDACC__)
{
    const PlatformDeviceGrid grid = platform_device_this_grid();
    const unsigned int coders = gridDim.x / launch.count;
    const unsigned int job = blockIdx.x / coders;
    const unsigned int coder = blockIdx.x % coders;
    const int coding = job < launch.count;
    const int first_thread = threadIdx.x == 0u;
    // The block's warp reads its job from shared memory, and not from the list in the pool, at each step of a value
    __shared__ FloorsJob block_job;
    if (first_thread)
    {
        block_job = launch.jobs[coding ? job : 0u];
    }
    __syncwarp();
    const FloorsJob &floors = block_job;
    const unsigned int role = floors.role;
    for (unsigned int level = launch.cut; level >= 1u; level -= 1u)
    {
        const unsigned int count = (coding && (level <= floors.cut)) ? floors.level_count[level] : 0u;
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
        floors_jobs_begun(grid, launch, level);
        grid.sync();
        for (unsigned long long round = 0ULL; round < launch.rounds[level]; round += 1ULL)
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
            floors_jobs_merged(grid, launch);
            grid.sync();
            floors_jobs_taken(grid, launch, level, round);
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
    void *const order[] = {cells->counts, cells->segments, cells->bytes, cells->at,     cells->contexts,
                           cells->ranges, cells->own,      cells->head,  cells->shared, cells->previous,
                           cells->values, cells->strips,   cells->bands};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(order) / EMBED_SIZEOF(order[0])); at += 1u)
    {
        floors_given(order[at]);
    }
}

// One plane's floors on the device from the fill of its slot to its give. The slot keeps its cells and its job. It
// also keeps the strips of its widest floor, and the tier of its cells. A slot that lasts past the call that fills it
// holds its cells on the persistent tier, and its `ephemeral` is 0
struct FloorsSlot
{
    FloorsCells cells;
    FloorsJob job;
    unsigned int strips_most;
    int ephemeral;
};

// The cells of the request's floors taken in the pool of the device, and its plane, its model and its head's APM
// crossed into them. A decode crosses each floor's bytes in too. The slot keeps the job that reads the cells. 1 where
// the slot keeps them, 2 where the pool refuses a cell, or 0 where a crossing fails. A slot that does not answer 1
// holds no cell
static int floors_slot_filled(const KcrFloorsJobRequest *request, FloorsSlot *slot)
{
    const unsigned long long lanes = (request->plane[0] * request->plane[1] * request->plane[2] * request->plane[3]);
    const unsigned long long most = request->strips_most;
    const unsigned long long strips = request->strip_count;
    const unsigned long long segment_bytes =
        (3ULL * strips * EMBED_SIZEOF(unsigned long long)) + (strips * EMBED_SIZEOF(int));
    const unsigned long long cell_words = 2ULL * KCR_CELLS;
    FloorsCells *const cells = &slot->cells;
    *cells = {};
    slot->job = {};
    slot->strips_most = request->strips_most;
    const int tier = slot->ephemeral;
    const int taken =
        floors_taken(request->band_count * EMBED_SIZEOF(KcrBand), tier, &cells->bands) &&
        floors_taken(strips * EMBED_SIZEOF(KcrStrip), tier, &cells->strips) &&
        floors_taken(lanes * EMBED_SIZEOF(int), tier, &cells->values) &&
        ((request->previous == EMBED_NULL) || floors_taken(lanes * EMBED_SIZEOF(int), tier, &cells->previous)) &&
        floors_taken(EMBED_SIZEOF(KcrModel), tier, &cells->shared) &&
        floors_taken(EMBED_SIZEOF(KcrApm), tier, &cells->head) &&
        floors_taken(most * EMBED_SIZEOF(KcrStripModel), tier, &cells->own) &&
        floors_taken(most * EMBED_SIZEOF(KcrRange), tier, &cells->ranges) &&
        floors_taken(most * KCR_STRIP_COLUMNS * EMBED_SIZEOF(KcrContexts), tier, &cells->contexts) &&
        floors_taken(most * KCR_STRIP_COLUMNS * EMBED_SIZEOF(unsigned long long), tier, &cells->at) &&
        floors_taken(request->bytes_count + 1ULL, tier, &cells->bytes) &&
        floors_taken(segment_bytes, tier, &cells->segments) &&
        floors_taken(cell_words * EMBED_SIZEOF(unsigned int), tier, &cells->counts);
    if (taken == 0)
    {
        floors_cells_given(cells);
        *cells = {};
        return 2;
    }
    // Explicit casts read the cell of the segments as its four lists and the cell of the counts as its two parts
    unsigned long long *const segment_at = (unsigned long long *)cells->segments;
    unsigned long long *const segment_room = segment_at + strips;
    unsigned int *const counts = (unsigned int *)cells->counts;
    int ok = floors_carried_in(cells->bands, request->bands, request->band_count * EMBED_SIZEOF(KcrBand)) &&
             floors_carried_in(cells->strips, request->strips, strips * EMBED_SIZEOF(KcrStrip)) &&
             floors_carried_in(cells->values, request->values, lanes * EMBED_SIZEOF(int)) &&
             ((request->previous == EMBED_NULL) ||
              floors_carried_in(cells->previous, request->previous, lanes * EMBED_SIZEOF(int))) &&
             floors_carried_in(cells->shared, request->shared, EMBED_SIZEOF(KcrModel)) &&
             floors_carried_in(cells->head, request->head, EMBED_SIZEOF(KcrApm)) &&
             floors_carried_in(segment_at, request->segment_at, strips * EMBED_SIZEOF(unsigned long long)) &&
             floors_carried_in(segment_room, request->segment_room, strips * EMBED_SIZEOF(unsigned long long));
    // A decode crosses each floor's bytes in, from its first strip's segment to the end of its last. The plane's
    // strips of a floor lie in order in the plan, each segment after the one before it
    for (unsigned int level = 1u; ok && (request->role == KCR_ROLE_DECODE) && (level <= request->cut); level += 1u)
    {
        // a floor with no strips has no segment to read
        if (request->level_count[level] == 0u)
        {
            continue;
        }
        const unsigned int first = request->level_first[level];
        const unsigned int last = first + request->level_count[level] - 1u;
        const unsigned long long from = request->segment_at[first];
        const unsigned long long to = request->segment_at[last] + request->segment_room[last];
        ok = floors_carried_in((unsigned char *)cells->bytes + from, request->bytes + from, to - from);
    }
    if (ok == 0)
    {
        floors_cells_given(cells);
        *cells = {};
        return 0;
    }
    FloorsJob *const floors = &slot->job;
    floors->role = request->role;
    floors->cut = request->cut;
    floors->stride[0] = request->plane[1] * request->plane[2] * request->plane[3];
    floors->stride[1] = request->plane[2] * request->plane[3];
    floors->stride[2] = request->plane[3];
    floors->stride[3] = 1ULL;
    floors->bands = (const KcrBand *)cells->bands;
    floors->strips = (const KcrStrip *)cells->strips;
    for (unsigned int level = 1u; level <= request->cut; level += 1u)
    {
        floors->level_first[level] = request->level_first[level];
        floors->level_count[level] = request->level_count[level];
        floors->level_steps[level] = request->level_steps[level];
    }
    // Explicit casts read each cell as the part of the floors that it holds
    floors->values = (int *)cells->values;
    floors->previous = (const int *)cells->previous;
    floors->shared = (KcrModel *)cells->shared;
    floors->head = (const KcrApm *)cells->head;
    floors->own = (KcrStripModel *)cells->own;
    floors->ranges = (KcrRange *)cells->ranges;
    floors->contexts = (KcrContexts *)cells->contexts;
    floors->at = (unsigned long long *)cells->at;
    floors->bytes = (unsigned char *)cells->bytes;
    floors->segment_at = segment_at;
    floors->segment_room = segment_room;
    floors->segment_length = segment_at + (2ULL * strips);
    floors->segment_overflow = (int *)(segment_at + (3ULL * strips));
    floors->zeros = counts;
    floors->ones = counts + KCR_CELLS;
    return 1;
}

// The jobs of `count` filled slots in one launch, which does not wait. The launch takes a block for each strip of the
// widest floor of each job. It takes at max the blocks that the device holds at once. Each job takes an equal part. The
// cell of the jobs goes back after the launch ends. 1, or 0 where the pool refuses a cell, the grid holds fewer blocks
// than jobs, or the launch or a crossing fails
static int floors_slots_ran(const FloorsSlot *const *slots, unsigned int count)
{
    FloorsLaunch launch = {};
    launch.count = count;
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const FloorsJob *const job = &slots[at]->job;
        launch.cut = (job->cut > launch.cut) ? job->cut : launch.cut;
        most = (slots[at]->strips_most > most) ? slots[at]->strips_most : most;
        for (unsigned int level = 1u; level <= job->cut; level += 1u)
        {
            const unsigned long long rounds = job->level_steps[level] / KCR_STRIP_COLUMNS;
            launch.rounds[level] = (rounds > launch.rounds[level]) ? rounds : launch.rounds[level];
        }
    }
    // The jobs go to the device as one list, from a temporary cell of the host that goes back before the call returns
    FloorsJob *const jobs = (FloorsJob *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(FloorsJob),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    void *cell = EMBED_NULL;
    int ok = (jobs != EMBED_NULL) && floors_taken((unsigned long long)count * EMBED_SIZEOF(FloorsJob), 1, &cell);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        jobs[at] = slots[at]->job;
    }
    ok = ok && floors_carried_in(cell, jobs, (unsigned long long)count * EMBED_SIZEOF(FloorsJob));
    launch.jobs = (const FloorsJob *)cell;
    // Explicit cast narrows the blocks that the jobs want, which the grid caps at the blocks that the device holds
    const unsigned long long wanted = (unsigned long long)count * most;
    unsigned int blocks = 0u;
    ok = ok &&
         platform_device_grid_begun((wanted < 0xFFFFFFFFULL) ? (unsigned int)wanted : 0xFFFFFFFFu,
                                    COMPRESSION_FLOOR_THREADS, &blocks) &&
         (blocks >= count) &&
         PLATFORM_DEVICE_LAUNCH(compression_floors_kernel, blocks, COMPRESSION_FLOOR_THREADS, 0u, launch);
    floors_given(cell);
    platform_cell_released(jobs, platform_place_g_program_owner);
    return ok;
}

// The request's results crossed out of its slot after its launch. An encode carries each strip's bytes, length and
// overflow out, and a decode carries the plane's values out. The host waits only for the bytes that it carries out.
// The slot keeps its cells. 1, or 0 where a crossing fails
static int floors_slot_emptied(const KcrFloorsJobRequest *request, FloorsSlot *slot)
{
    const unsigned long long lanes = (request->plane[0] * request->plane[1] * request->plane[2] * request->plane[3]);
    const unsigned long long strips = request->strip_count;
    const FloorsJob *const floors = &slot->job;
    int ok = 1;
    if (request->role == KCR_ROLE_ENCODE)
    {
        ok = floors_carried_out(request->segment_length, floors->segment_length,
                                strips * EMBED_SIZEOF(unsigned long long)) &&
             floors_carried_out(request->segment_overflow, floors->segment_overflow, strips * EMBED_SIZEOF(int));
        // Each floor's bytes in one copy, from its first strip's segment to the end of its last. A floor's strips lie
        // in order in the plan, each segment after the one before it. The length of a strip that overflows counts
        // past its room, and the copy then stops at the end of the room. The host codes that floor again
        for (unsigned int level = 1u; ok && (level <= request->cut); level += 1u)
        {
            // a floor with no strips has no segment to read
            if (request->level_count[level] == 0u)
            {
                continue;
            }
            const unsigned int first = request->level_first[level];
            const unsigned int last = first + request->level_count[level] - 1u;
            const unsigned long long from = request->segment_at[first];
            const unsigned long long to =
                request->segment_at[last] +
                ((request->segment_overflow[last] == 0) ? request->segment_length[last] : request->segment_room[last]);
            ok = floors_carried_out(request->bytes + from, floors->bytes + from, to - from);
        }
        // the 0s at the end of each strip, which the range's finish leaves out as kcr_range_finish does
        for (unsigned long long strip = 0ULL; ok && (strip < strips); strip += 1ULL)
        {
            unsigned long long *const length = &request->segment_length[strip];
            if ((request->segment_overflow[strip] == 0) && (*length != 0ULL))
            {
                *length -= EMBED_CALL(memor.run_last, MemoriaCfg, .src = request->bytes + request->segment_at[strip],
                                      .bytes = (embed_word)*length, .val = 0u);
            }
        }
    }
    else
    {
        ok = floors_carried_out(request->values, floors->values, lanes * EMBED_SIZEOF(int));
    }
    return ok;
}

// the cells of the slot back to the pool of the device, and the slot then holds none
static void floors_slot_given(FloorsSlot *slot)
{
    floors_cells_given(&slot->cells);
    slot->cells = {};
}

// One plane's large floors on the device (kcr_strip.h): its slot filled on the temporary tier, its launch, its slot
// emptied and given back.
//
// The answer is 1 where the pool of the device refuses a cell. The job then changes nothing on the host
extern "C" long compression_floors_job(const KcrFloorsJobRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long lanes = (request->plane[0] * request->plane[1] * request->plane[2] * request->plane[3]);
    if (!COMPRESSION_CHECK((request->cut >= 1u) && (request->cut < COMPRESSION_FLOORS_MAX) &&
                               (request->strips_most != 0u) && (lanes != 0ULL),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    FloorsSlot slot;
    slot.ephemeral = 1;
    const int filled = floors_slot_filled(request, &slot);
    if (filled == 2)
    {
        // the pool lacks the room, and the host codes the floors
        return 1L;
    }
    const FloorsSlot *const slots[1] = {&slot};
    int ok = (filled == 1) && floors_slots_ran(slots, 1u);
    if (filled == 1)
    {
        ok = floors_slot_emptied(request, &slot) && ok;
        floors_slot_given(&slot);
    }
    return COMPRESSION_CHECK(ok != 0, request, error, ENGINE_ERROR_RESOURCE) ? 0L : COMPRESSION_ERROR;
}

// The table's fill of a slot that lasts past the call: its cells on the persistent tier
static int floors_table_filled(const KcrFloorsJobRequest *request, void *slot)
{
    // Explicit cast reads the caller's record of slot_bytes as the slot
    FloorsSlot *const own = (FloorsSlot *)slot;
    own->ephemeral = 0;
    return floors_slot_filled(request, own);
}

// The table's launch of `count` filled slots. The slots are the list's records
static int floors_table_ran(void *const *slots, unsigned int count)
{
    // Explicit cast reads the list of the caller's records as the list of the slots
    return (count == 0u) || floors_slots_ran((const FloorsSlot *const *)slots, count);
}

static int floors_table_emptied(const KcrFloorsJobRequest *request, void *slot)
{
    // Explicit cast reads the caller's record of slot_bytes as the slot
    return floors_slot_emptied(request, (FloorsSlot *)slot);
}

static int floors_table_values_read(void *slot, int *values, unsigned long long count)
{
    // Explicit cast reads the caller's record of slot_bytes as the slot
    const FloorsSlot *const own = (const FloorsSlot *)slot;
    return floors_carried_out(values, own->job.values, count * EMBED_SIZEOF(int));
}

static void floors_table_given(void *slot)
{
    // Explicit cast reads the caller's record of slot_bytes as the slot
    floors_slot_given((FloorsSlot *)slot);
}

static const CompressionFloorsSlots s_floors_slots = {floors_table_filled,  floors_table_ran,
                                                      floors_table_emptied, floors_table_values_read,
                                                      floors_table_given,   EMBED_SIZEOF(FloorsSlot)};

extern "C" const CompressionFloorsSlots *compression_floors_slots(void)
{
    return &s_floors_slots;
}
