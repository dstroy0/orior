// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_context.c: the crystal's code. The context coder of kcr_context.c codes the coefficients of the
// engine's tower, lifted over every floor, on the host with its model mixed. The stream is segments: each plane's
// head, then the strips of each large floor (kcr_strip.h), which the workers of a ticket ring code at once. The bytes
// go out as the limbs of the stream, least byte first, into the caller's host cells.
//
// The file keeps one count, the calls that run at once, and it shares the processors by it. Two threads code two
// lattices at once, each into cells of its own. A chunk is a span of the stream that the seal hashes.
//
// The file is C and reads no device. A program codes and decodes a crystal's stream with this file, the coder and the
// host's tower, and with no other part of the engine
#include "../../base/ticket_order/ticket_order.h"
#include "../../file_defs/kcr/kcr_codec.h"
#include "../../platform/platform.h"
#include "../tower/tower_lifting.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compression_internal.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "kcr_strip.h"
#include "memoria_operor/memoria_operor.h"

#define COMPRESSION_CONTEXT_PLACE platform_place_g_program_owner

// Room for `chunks` offsets and `limbs` + 1 words of the stream: the cells grow and never shrink until the release. 1,
// or 0 with the error set
static int compression_context_room(CompressionCells *cells, unsigned long long chunks, unsigned long long limbs,
                                    EngineError *error)
{
    if ((chunks + 1ULL) > cells->offsets_room)
    {
        platform_cell_released(cells->offsets, COMPRESSION_CONTEXT_PLACE);
        // The cells last past this call until compression_cells_release. No call below the caller holds that life:
        // the persistent tier
        cells->offsets =
            (unsigned long long *)platform_cell_taken((embed_word)(chunks + 1ULL) * EMBED_SIZEOF(unsigned long long),
                                                      COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_PERSISTENT);
        cells->offsets_room = (cells->offsets != 0) ? (chunks + 1ULL) : 0ULL;
    }
    if ((limbs + 1ULL) > cells->stream_room)
    {
        platform_cell_released(cells->stream, COMPRESSION_CONTEXT_PLACE);
        cells->stream = (unsigned int *)platform_cell_taken((embed_word)(limbs + 1ULL) * EMBED_SIZEOF(unsigned int),
                                                            COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_PERSISTENT);
        cells->stream_room = (cells->stream != 0) ? (limbs + 1ULL) : 0ULL;
    }
    return COMPRESSION_CHECK((cells->offsets != 0) && (cells->stream != 0), cells, error, ENGINE_ERROR_RESOURCE);
}

void compression_cells_release(CompressionCells *cells)
{
    platform_cell_released(cells->offsets, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(cells->stream, COMPRESSION_CONTEXT_PLACE);
    cells->offsets = 0;
    cells->stream = 0;
    cells->offsets_room = 0ULL;
    cells->stream_room = 0ULL;
}

// The room of the first encode, in bytes a value. The coefficients of 16-bit samples code under it, and an encode
// that passes it takes a room twice as large and codes again
#define COMPRESSION_CONTEXT_ROOM_BYTES 2ULL

// the largest room, in bytes a value: a coefficient below 2^30 takes its tokens and its 30 low bits under it
#define COMPRESSION_CONTEXT_ROOM_MAX 16ULL

static unsigned long long compression_context_lanes(const unsigned long long extent[4])
{
    unsigned long long lanes = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if ((extent[axis] == 0ULL) || (extent[axis] > (1ULL << 40u)) || (lanes > ((1ULL << 40u) / extent[axis])))
        {
            return 0ULL;
        }
        lanes *= extent[axis];
    }
    return lanes;
}

int compression_plane_extent(const unsigned long long extent[4], unsigned int planes, unsigned long long plane[4])
{
    if ((planes == 0u) || ((extent[0] % planes) != 0ULL))
    {
        return 0;
    }
    plane[0] = extent[0] / planes;
    plane[1] = extent[1];
    plane[2] = extent[2];
    plane[3] = extent[3];
    return 1;
}

// The stream is segments, each a range of its own. Each plane of the word has a head segment. The head holds each
// floor under COMPRESSION_SEGMENT_LANES values, the root among them, and it codes them in walk order. Each larger
// floor goes in strips (kcr_strip.h), and each strip is a segment. The large floors go after the heads, coarse floor
// first, a plane at a time, and each plane's strips in their order.
//
// Each plane has one model. The head starts it, and each large floor's strips share it. The ring codes the planes of
// a floor in turn. In each round of a plane's floor, the ring has one job for each strip.
//
// The stream opens with the length of each segment but the last, 7 bits a byte, the low bits first. The segments
// follow in their order
#define COMPRESSION_SEGMENT_LANES (1ULL << 16)

// the bytes of one length at max, 7 bits a byte
#define COMPRESSION_LENGTH_BYTES 10u

// the batches of one code at max: the heads, then one batch for each large floor, the root among them
#define COMPRESSION_BATCHES_MAX (TOWER_FLOORS_MAX + 2u)

// the workers of one code at max
#define COMPRESSION_WORKERS_MAX 64u

// One segment: the plane, the floor and the strip that it codes, and its bytes. A head has floor 0
typedef struct
{
    unsigned int plane;
    unsigned int level;
    unsigned int strip;
    unsigned long long lanes;
    unsigned long long at;
    unsigned long long capacity;
    unsigned long long length;
    int overflow;
} CompressionSegment;

// The segments of one code. The large floors are 1 to `cut`. `strips` holds each large floor's strips, those of floor
// l from level_first[l], level_count[l] of them, in level_steps[l] steps. Batch b is the segments from
// batch_first[b] to batch_first[b + 1], and batch_level[b] is its floor
typedef struct
{
    unsigned long long plane[4];
    unsigned long long plane_lanes;
    unsigned int planes;
    KcrBand *bands;
    unsigned int band_count;
    unsigned int cut;
    KcrStrip *strips;
    unsigned int strip_count;
    unsigned int strips_most;
    unsigned int level_first[COMPRESSION_BATCHES_MAX];
    unsigned int level_count[COMPRESSION_BATCHES_MAX];
    unsigned long long level_steps[COMPRESSION_BATCHES_MAX];
    CompressionSegment *segments;
    unsigned int segment_count;
    unsigned int batch_count;
    unsigned int batch_first[COMPRESSION_BATCHES_MAX + 1u];
    unsigned int batch_level[COMPRESSION_BATCHES_MAX];
} CompressionPlan;

// The plan of a code of `planes` planes of `plane` each, lifted over `floors` floors: its bands, its strips and its
// segments. Each is in one cell on the tier `tier`. 1, or 0 with the error set
static int compression_plan_made(CompressionPlan *plan, const unsigned long long plane[4], unsigned int planes,
                                 unsigned int floors, int tier, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = plan, .bytes = EMBED_SIZEOF(*plan), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = plan->plane, .src = plane, .bytes = EMBED_SIZEOF(plan->plane));
    plan->plane_lanes = compression_context_lanes(plane);
    plan->planes = planes;
    plan->band_count = kcr_context_bands(plane, floors, 0, 0u);
    plan->bands = (KcrBand *)platform_cell_taken((embed_word)plan->band_count * EMBED_SIZEOF(KcrBand),
                                                 COMPRESSION_CONTEXT_PLACE, tier);
    if (!COMPRESSION_CHECK(plan->bands != 0, &plan->bands, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    (void)kcr_context_bands(plane, floors, plan->bands, plan->band_count);
    // the values of each floor, the root's among them, and the large floors: each floor from 1 up to the first small
    // one
    unsigned long long floor_lanes[COMPRESSION_BATCHES_MAX] = {0ULL};
    for (unsigned int at = 0u; at < plan->band_count; at += 1u)
    {
        floor_lanes[plan->bands[at].level] += kcr_band_lanes(&plan->bands[at]);
    }
    while (((plan->cut + 1u) < COMPRESSION_BATCHES_MAX) && (floor_lanes[plan->cut + 1u] >= COMPRESSION_SEGMENT_LANES))
    {
        plan->cut += 1u;
    }
    for (unsigned int level = 1u; level <= plan->cut; level += 1u)
    {
        plan->level_first[level] = plan->strip_count;
        plan->level_count[level] =
            kcr_strips_of_level(plan->bands, plan->band_count, level, 0, 0u, &plan->level_steps[level]);
        plan->strip_count += plan->level_count[level];
        plan->strips_most =
            (plan->level_count[level] > plan->strips_most) ? plan->level_count[level] : plan->strips_most;
    }
    plan->strips = (KcrStrip *)platform_cell_taken((embed_word)(plan->strip_count + 1u) * EMBED_SIZEOF(KcrStrip),
                                                   COMPRESSION_CONTEXT_PLACE, tier);
    plan->segment_count = planes * (1u + plan->strip_count);
    plan->segments = (CompressionSegment *)platform_cell_taken(
        (embed_word)plan->segment_count * EMBED_SIZEOF(CompressionSegment), COMPRESSION_CONTEXT_PLACE, tier);
    if (!COMPRESSION_CHECK((plan->strips != 0) && (plan->segments != 0), &plan->segments, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = plan->segments,
               .bytes = (embed_word)plan->segment_count * EMBED_SIZEOF(CompressionSegment), .val = 0);
    for (unsigned int level = 1u; level <= plan->cut; level += 1u)
    {
        unsigned long long steps = 0ULL;
        (void)kcr_strips_of_level(plan->bands, plan->band_count, level, plan->strips + plan->level_first[level],
                                  plan->level_count[level], &steps);
    }
    unsigned int next = 0u;
    plan->batch_first[0] = 0u;
    for (unsigned int at = 0u; at < planes; at += 1u)
    {
        CompressionSegment *const head = &plan->segments[next];
        head->plane = at;
        for (unsigned int band = 0u; band < plan->band_count; band += 1u)
        {
            head->lanes += (plan->bands[band].level > plan->cut) ? kcr_band_lanes(&plan->bands[band]) : 0ULL;
        }
        next += 1u;
    }
    plan->batch_count = 1u;
    for (unsigned int level = plan->cut; level >= 1u; level -= 1u)
    {
        plan->batch_first[plan->batch_count] = next;
        plan->batch_level[plan->batch_count] = level;
        plan->batch_count += 1u;
        for (unsigned int at = 0u; at < planes; at += 1u)
        {
            for (unsigned int strip = 0u; strip < plan->level_count[level]; strip += 1u)
            {
                const KcrStrip *const one = &plan->strips[plan->level_first[level] + strip];
                CompressionSegment *const segment = &plan->segments[next];
                segment->plane = at;
                segment->level = level;
                segment->strip = plan->level_first[level] + strip;
                segment->lanes = one->rows * one->columns;
                next += 1u;
            }
        }
    }
    plan->batch_first[plan->batch_count] = next;
    return 1;
}

static void compression_plan_released(CompressionPlan *plan)
{
    platform_cell_released(plan->segments, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(plan->strips, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(plan->bands, COMPRESSION_CONTEXT_PLACE);
    plan->segments = 0;
    plan->strips = 0;
    plan->bands = 0;
}

// The data that the jobs of a floor share for one plane's strips. Each strip has its model and its range. Each value
// that a strip coded in the round has its index and its contexts. Each strip lists the decisions of its row in the
// round, `decided_count` of them: the cell, with the bit in the top bit. The merge takes the 0s and 1s of each shared
// cell in the round. Each part of the merge lists the cells of its own that the round touched
typedef struct
{
    KcrStripModel *own;
    KcrRange *ranges;
    KcrContexts *contexts;
    unsigned long long *at;
    unsigned int *zeros;
    unsigned int *ones;
    unsigned int *touched;
    unsigned int *decided;
    unsigned int *decided_count;
} CompressionFloor;

// the decisions of one strip's row at most, and the top bit of a listed decision, which holds its bit
#define COMPRESSION_ROW_DECISIONS (KCR_STRIP_COLUMNS * KCR_VALUE_DECISIONS)
#define COMPRESSION_DECISION_BIT 0x80000000u

// The parts of the merge of a round at most, one job to each. The count of parts is a power of two, the largest at
// or below the ring's threads. A part takes each block of 64 cells whose order is the part over the count of parts.
// Thus no two parts write one line, and a mask finds the part of a cell
#define COMPRESSION_MERGE_PARTS 16u
#define COMPRESSION_MERGE_BLOCK_SHIFT 6u
#define COMPRESSION_MERGE_BLOCKS                                                                                       \
    ((KCR_CELLS + (1u << COMPRESSION_MERGE_BLOCK_SHIFT) - 1u) >> COMPRESSION_MERGE_BLOCK_SHIFT)

// The cells of one part of `parts` at most, and so the room of its list of touched cells. The lists of every part
// take KCR_CELLS and one block for each part at most
#define COMPRESSION_MERGE_CELLS(parts_)                                                                                \
    (((COMPRESSION_MERGE_BLOCKS + (parts_) - 1u) / (parts_)) << COMPRESSION_MERGE_BLOCK_SHIFT)
#define COMPRESSION_MERGE_ROOM (KCR_CELLS + ((COMPRESSION_MERGE_PARTS + 1u) << COMPRESSION_MERGE_BLOCK_SHIFT))
EMBED_STATIC_ASSERT(KCR_CELLS < COMPRESSION_DECISION_BIT, "a cell's index leaves the top bit of a listed decision");

// One block of the byte form (kcr.h): its bytes, its room and the length of its code. An encode reads `bytes` bytes at
// `in` and puts their code at `out`. A decode reads `length` bytes of code at `in` and puts `bytes` bytes at `out`. A
// decode that fails sets the length to ~0
typedef struct
{
    const unsigned char *in;
    unsigned char *out;
    unsigned long long bytes;
    unsigned long long length;
} CompressionBlock;

// The blocks of the byte form in one role, from one input or more, of COMPRESSION_BYTES_BLOCK bytes at most. Job `job`
// codes the blocks `job`, `job` + `jobs` and so on, over its own part of `work`
typedef struct
{
    unsigned int role;
    unsigned int jobs;
    CompressionBlock *table;
    unsigned long long blocks;
    unsigned char *work;
    unsigned long long work_bytes;
} CompressionBlocks;

// The data that the jobs of one code read. It holds the batch, the plane and the round of the jobs in the ring, the
// parts of the merge, and the work. The grantor sets them before it pushes a job. The push releases them to the pop.
// Each plane has its model and its head's APM. A run of the byte form holds its blocks alone
typedef struct
{
    unsigned int index;
    unsigned int plane;
    unsigned long long round;
    unsigned int parts;
    CompressionPlan *plan;
    int *coefficients;
    const int *previous;
    unsigned char *bytes;
    KcrModel *models;
    KcrApm *apms;
    CompressionFloor *floor;
    unsigned int role;
    CompressionBlocks *blocks;
} CompressionBatch;

// The head's visit: one value of the walk through the plane's model and its APM, in one role
typedef struct
{
    KcrModel *model;
    KcrApm *apm;
    KcrRange *range;
} CompressionHeadVisit;

static void compression_head_encoded(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    const CompressionHeadVisit *const head = (const CompressionHeadVisit *)user;
    kcr_head_value(head->range, head->model, head->apm, contexts, &values[at], KCR_ROLE_ENCODE);
}

static void compression_head_decoded(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    const CompressionHeadVisit *const head = (const CompressionHeadVisit *)user;
    kcr_head_value(head->range, head->model, head->apm, contexts, &values[at], KCR_ROLE_DECODE);
}

// the bytes of the code of `segment` in the batch, or 0 where the batch counts the bytes of its code alone
static unsigned char *compression_segment_bytes(const CompressionBatch *batch, const CompressionSegment *segment)
{
    return (batch->bytes != 0) ? (batch->bytes + segment->at) : 0;
}

// One plane's head: its model and its APM start, and the head codes each band above the large floors
static void compression_head_coded(const CompressionBatch *batch, unsigned int plane)
{
    const CompressionPlan *const plan = batch->plan;
    CompressionSegment *const segment = &plan->segments[plane];
    KcrModel *const model = &batch->models[plane];
    KcrApm *const apm = &batch->apms[plane];
    kcr_model_reset(model, 1u);
    kcr_apm_reset(&(*apm)[0][0][0], (unsigned long long)KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
    int *const values = batch->coefficients + ((unsigned long long)plane * plan->plane_lanes);
    const KcrContextSource source = {
        (batch->previous != 0) ? (batch->previous + ((unsigned long long)plane * plan->plane_lanes)) : 0};
    KcrRange range;
    kcr_range_start(&range, batch->role, compression_segment_bytes(batch, segment),
                    (batch->role == KCR_ROLE_ENCODE) ? segment->capacity : segment->length);
    CompressionHeadVisit head = {model, apm, &range};
    for (unsigned int at = 0u; at < plan->band_count; at += 1u)
    {
        if (plan->bands[at].level > plan->cut)
        {
            kcr_context_band_walk(
                plan->plane, &plan->bands[at], values, &source,
                (batch->role == KCR_ROLE_ENCODE) ? compression_head_encoded : compression_head_decoded, &head);
        }
    }
    if (batch->role == KCR_ROLE_ENCODE)
    {
        segment->length = kcr_range_finish(&range);
        segment->overflow = range.overflow;
    }
}

// The ring of the coder's jobs, as a shift: 2^8 places, the jobs in flight at most. The grantor pushes the jobs of one
// run. A run has one job for each strip of a floor, each part of a merge, or each plane of the heads. A push whose
// place still holds the job a lap back waits for its release
#define COMPRESSION_RING_SHIFT 8u
#define COMPRESSION_RING_PLACES (1u << COMPRESSION_RING_SHIFT)

// the tickets of the ring fill the ticket field of a stamp, as ticket_order.h reads it
EMBED_STATIC_ASSERT(EMBED_TICKET_BITS == 32u, "the coder's ring takes 32-bit tickets");

// One job of the ring: its call, the data that the call reads, and its item. The item is a plane of the heads or a
// strip of a floor. A job with no call ends the worker that pops it
typedef struct
{
    void (*run)(const CompressionBatch *batch, unsigned int item);
    const CompressionBatch *batch;
    unsigned int item;
} CompressionJob;

// The ring of one code: its places, its turnstiles, the job of each place, and the workers that pop the jobs. The
// lane `pushed` moves after the pushes of a run, and a worker sleeps on it. The lane `released` moves at each
// release, and the grantor sleeps on it.
//
// The grantor is the thread of the code. It grants and pushes the ticket `granted`. A worker takes the next ticket
// from `taken` by one fetch-add, and the grantor does the same in a run. Where the grantor takes a ticket past its
// pushes, it keeps that ticket in `held` and pops it after its push. `refused` counts the pops that the ring refused
typedef struct
{
    EmbedTicketRingSlot places[COMPRESSION_RING_PLACES];
    EmbedTicketRing ring;
    EmbedTurnstiles turnstiles;
    EmbedTurnstileLane pushed;
    EmbedTurnstileLane released;
    CompressionJob jobs[COMPRESSION_RING_PLACES];
    EMBED_ALIGN(64u) embed_atomic_u32 taken;
    embed_atomic_u32 refused;
    embed_u32 granted;
    embed_u32 held;
    int holds;
    embed_u16 epoch;
    unsigned int workers;
    PlatformWorker started[COMPRESSION_WORKERS_MAX];
} CompressionRing;

// whether the place of `ticket` holds that ticket, pushed and not popped
static int compression_ring_pushed_at(const EmbedTicketRing *ring, embed_u32 ticket)
{
    embed_word stamp = 0u;
    return ticket_order_pushed(ring, ticket, &stamp);
}

// The wait of the thread that calls until `ready` holds for `ticket`. Each step is a step of the backoff of the
// turnstiles on `lane`. The step is a pause in the first unit, then a sleep that the next move of the lane ends
static void compression_ring_waited(CompressionRing *ring, EmbedTurnstileLane *lane, embed_u32 ticket,
                                    int (*ready)(const EmbedTicketRing *ring, embed_u32 ticket))
{
    EmbedTurnstileBackoff backoff;
    EMBED_CALL(embed_turnstile_backoff_begin, EmbedTurnstileBackoffBeginCfg, &backoff);
    for (;;)
    {
        const embed_atomic_word_value seen = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &lane->word);
        if (ready(&ring->ring, ticket))
        {
            return;
        }
        EMBED_CALL(embed_turnstile_backoff_step, EmbedTurnstileBackoffStepCfg, &lane->word, seen,
                   EMBED_TURNSTILE_SLEEPER_BIT, &backoff, 1);
    }
}

// `lane` moved, and each thread asleep on it woken
static void compression_ring_woken(EmbedTurnstileLane *lane)
{
    EMBED_CALL(embed_turnstile_lane_add, EmbedTurnstileLaneAddCfg, lane, EMBED_TURNSTILE_GENERATION_UNIT);
}

// The pushed ticket `ticket` popped inside a pass at `address`, its job run, then its place drained and released.
// 1 where the job has no call, which ends a worker
static int compression_ring_one(CompressionRing *ring, embed_u32 ticket, embed_atomic_uptr_value address)
{
    embed_word stamp = 0u;
    (void)ticket_order_pushed(&ring->ring, ticket, &stamp);
    void *popped = EMBED_NULL;
    embed_word found = 0u;
    const embed_bool landed = EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &ring->turnstiles,
                                         address, &ring->ring, stamp, &popped, &found);
    // Explicit cast reads the job of the place as the job that the grantor pushed
    const CompressionJob *const job = (const CompressionJob *)popped;
    const int end = landed && (job != EMBED_NULL) && (job->run == 0);
    if (landed && (job != EMBED_NULL) && (job->run != 0))
    {
        job->run(job->batch, job->item);
    }
    else if (!landed || (job == EMBED_NULL))
    {
        (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &ring->refused, 1u);
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &ring->turnstiles, &ring->ring,
                     stamp, &found);
    compression_ring_woken(&ring->released);
    return end;
}

// One worker: it takes the next ticket, waits for its push, and runs its job. A job with no call ends the worker
static void compression_ring_worked(void *supplied)
{
    // Explicit cast takes the pointer that the grantor gave as the ring that the code owns until its workers end
    CompressionRing *const ring = (CompressionRing *)supplied;
    embed_word mark = 0u;
    // Explicit cast carries the address of a local of this worker as the place that its passes enter at
    const embed_atomic_uptr_value worker = (embed_atomic_uptr_value)(embed_word)&mark;
    for (;;)
    {
        const embed_u32 ticket = EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &ring->taken, 1u);
        compression_ring_waited(ring, &ring->pushed, ticket, compression_ring_pushed_at);
        if (compression_ring_one(ring, ticket, worker))
        {
            return;
        }
    }
}

// The job `run` on `item` granted and pushed at the grantor's next ticket, once its place is free. A wait for the
// place first wakes the workers, as the job a lap back can still wait for them. The answer is the ticket
static embed_u32 compression_ring_pushed(CompressionRing *ring, void (*run)(const CompressionBatch *, unsigned int),
                                         const CompressionBatch *batch, unsigned int item)
{
    const embed_u32 ticket = ring->granted;
    ring->granted += 1u;
    // the grantor's own ticket a lap back has its push, and the grantor frees its place before the wait
    if ((ring->holds != 0) && ((embed_u32)(ticket - ring->held) == COMPRESSION_RING_PLACES))
    {
        ring->holds = 0;
        // Explicit cast carries the address of the ring as the place that the grantor's passes enter at
        (void)compression_ring_one(ring, ring->held, (embed_atomic_uptr_value)(embed_word)ring);
    }
    if (!ticket_order_room(&ring->ring, ticket))
    {
        compression_ring_woken(&ring->pushed);
        compression_ring_waited(ring, &ring->released, ticket, ticket_order_room);
    }
    CompressionJob *const job = &ring->jobs[ticket & (COMPRESSION_RING_PLACES - 1u)];
    job->run = run;
    job->batch = batch;
    job->item = item;
    const embed_word stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ring->epoch, ticket);
    embed_word found = 0u;
    // Explicit cast carries the address of a local of the grantor as the place that its passes enter at
    const embed_atomic_uptr_value grantor = (embed_atomic_uptr_value)(embed_word)&found;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &ring->turnstiles, grantor, &ring->ring,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &ring->turnstiles, grantor, &ring->ring,
                     stamp, job, &found);
    return ticket;
}

// The run of each ticket from `first` up to the grantor's next ticket. The workers wake. The grantor pops a ticket
// that it holds, then takes tickets as a worker does until it takes one past its pushes, which it holds. Then it waits
// until the workers release each ticket of the run
static void compression_ring_drained(CompressionRing *ring, embed_u32 first)
{
    compression_ring_woken(&ring->pushed);
    // Explicit cast carries the address of the ring as the place that the grantor's passes enter at
    const embed_atomic_uptr_value grantor = (embed_atomic_uptr_value)(embed_word)ring;
    for (;;)
    {
        const embed_u32 ticket =
            (ring->holds != 0) ? ring->held
                               : EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &ring->taken, 1u);
        ring->holds = 0;
        if ((embed_u32)(ticket - first) >= (embed_u32)(ring->granted - first))
        {
            ring->held = ticket;
            ring->holds = 1;
            break;
        }
        (void)compression_ring_one(ring, ticket, grantor);
    }
    for (embed_u32 ticket = first; ticket != ring->granted; ticket += 1u)
    {
        compression_ring_waited(ring, &ring->released, ticket, ticket_order_done);
    }
}

// The ring of one code at `ring`, and its workers: `threads` less 1, as the grantor runs jobs too. A worker that the
// system refused leaves the jobs to the others and the grantor
static void compression_ring_begun(CompressionRing *ring, unsigned int threads)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ring, .bytes = EMBED_SIZEOF(*ring), .val = 0);
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &ring->ring, ring->places, COMPRESSION_RING_SHIFT);
    ring->epoch = ticket_order_epoch();
    const unsigned int asked = (threads < COMPRESSION_WORKERS_MAX) ? threads : COMPRESSION_WORKERS_MAX;
    for (unsigned int worker = 1u; worker < asked; worker += 1u)
    {
        if (platform_worker_started(&ring->started[ring->workers], compression_ring_worked, ring) != 0)
        {
            ring->workers += 1u;
        }
    }
}

// One job with no call for each worker and for a ticket that the grantor holds, then the wait for each worker to end.
// 1, or 0 where the ring refused a pop
static int compression_ring_ended(CompressionRing *ring)
{
    const unsigned int ends = ring->workers + ((ring->holds != 0) ? 1u : 0u);
    for (unsigned int end = 0u; end < ends; end += 1u)
    {
        (void)compression_ring_pushed(ring, 0, 0, 0u);
    }
    compression_ring_woken(&ring->pushed);
    if (ring->holds != 0)
    {
        ring->holds = 0;
        // Explicit cast carries the address of the ring as the place that the grantor's passes enter at
        (void)compression_ring_one(ring, ring->held, (embed_atomic_uptr_value)(embed_word)ring);
    }
    for (unsigned int worker = 0u; worker < ring->workers; worker += 1u)
    {
        platform_worker_joined(&ring->started[worker]);
    }
    return EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &ring->refused) == 0u;
}

// the heads of each plane, a job to each plane
static void compression_heads_ran(CompressionRing *ring, CompressionBatch *batch)
{
    const embed_u32 first = ring->granted;
    for (unsigned int plane = 0u; plane < batch->plan->planes; plane += 1u)
    {
        (void)compression_ring_pushed(ring, compression_head_coded, batch, plane);
    }
    compression_ring_drained(ring, first);
}

// The strip `strip` of the batch's floor and plane in the batch's round, columns `from` to `to`, in one role. The strip
// codes its row from its own model and the shared slow estimates, and it lists the decisions of each value. Its last
// column reads the first column of the strip to its right in the same round. The grantor codes each first column
// before the run
EMBED_INLINE void compression_row_coded_as(const CompressionBatch *batch, unsigned int strip, unsigned long long from,
                                           unsigned long long to, unsigned int role)
{
    const CompressionPlan *const plan = batch->plan;
    CompressionFloor *const floor = batch->floor;
    const unsigned int level = plan->batch_level[batch->index];
    const KcrStrip *const one = &plan->strips[plan->level_first[level] + strip];
    const KcrBand *const band = &plan->bands[one->band];
    const unsigned long long *const extent = plan->plane;
    const unsigned long long stride[4] = {extent[1] * extent[2] * extent[3], extent[2] * extent[3], extent[3], 1ULL};
    const unsigned long long from_plane = (unsigned long long)batch->plane * plan->plane_lanes;
    int *const values = batch->coefficients + from_plane;
    const int *const previous = (batch->previous != 0) ? (batch->previous + from_plane) : 0;
    KcrModel *const shared = &batch->models[batch->plane];
    unsigned long long *const at = floor->at + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    KcrContexts *const contexts = floor->contexts + ((unsigned long long)strip * KCR_STRIP_COLUMNS);
    KcrStripRow found;
    kcr_strip_row_found(stride, band, batch->round - (one->start / KCR_STRIP_COLUMNS), &found);
    for (unsigned long long column = from; column < to; column += 1ULL)
    {
        at[column] =
            kcr_strip_contexts(stride, band, values, previous, &found, one->column + column, &contexts[column]);
        kcr_strip_value(&floor->ranges[strip], &floor->own[strip], shared, &contexts[column], &values[at[column]],
                        role);
        unsigned int cells[KCR_VALUE_DECISIONS];
        unsigned char bits[KCR_VALUE_DECISIONS];
        const unsigned int decisions = kcr_strip_decisions(&contexts[column], values[at[column]], cells, bits);
        unsigned int *const listed = floor->decided + ((unsigned long long)strip * COMPRESSION_ROW_DECISIONS);
        unsigned int count = floor->decided_count[strip];
        for (unsigned int decision = 0u; decision < decisions; decision += 1u)
        {
            listed[count] = cells[decision] | ((bits[decision] != 0u) ? COMPRESSION_DECISION_BIT : 0u);
            count += 1u;
        }
        floor->decided_count[strip] = count;
    }
}

// The role is a constant in each copy of the row's code, as in kcr_value_code
static void compression_row_coded(const CompressionBatch *batch, unsigned int strip, unsigned long long from,
                                  unsigned long long to)
{
    if (batch->role == KCR_ROLE_ENCODE)
    {
        compression_row_coded_as(batch, strip, from, to, KCR_ROLE_ENCODE);
    }
    else
    {
        compression_row_coded_as(batch, strip, from, to, KCR_ROLE_DECODE);
    }
}

// the job of one strip in the round: each column of its row after the first
static void compression_row_job(const CompressionBatch *batch, unsigned int strip)
{
    const CompressionPlan *const plan = batch->plan;
    const KcrStrip *const one = &plan->strips[plan->level_first[plan->batch_level[batch->index]] + strip];
    compression_row_coded(batch, strip, 1ULL, one->columns);
}

// The job of one part of the merge of the round. It counts the 0s and 1s of its cells from each strip's list. Then
// each cell of its own that the round touched learns its counts
static void compression_merge_job(const CompressionBatch *batch, unsigned int part)
{
    const CompressionPlan *const plan = batch->plan;
    CompressionFloor *const floor = batch->floor;
    const unsigned int count = plan->level_count[plan->batch_level[batch->index]];
    KcrModel *const shared = &batch->models[batch->plane];
    unsigned int *const touched = floor->touched + ((unsigned long long)part * COMPRESSION_MERGE_CELLS(batch->parts));
    unsigned int touches = 0u;
    for (unsigned int strip = 0u; strip < count; strip += 1u)
    {
        const unsigned int *const listed = floor->decided + ((unsigned long long)strip * COMPRESSION_ROW_DECISIONS);
        for (unsigned int decision = 0u; decision < floor->decided_count[strip]; decision += 1u)
        {
            const unsigned int cell = listed[decision] & ~COMPRESSION_DECISION_BIT;
            if (((cell >> COMPRESSION_MERGE_BLOCK_SHIFT) & (batch->parts - 1u)) == part)
            {
                if ((floor->zeros[cell] == 0u) && (floor->ones[cell] == 0u))
                {
                    touched[touches] = cell;
                    touches += 1u;
                }
                const unsigned int bit = ((listed[decision] & COMPRESSION_DECISION_BIT) != 0u) ? 1u : 0u;
                floor->zeros[cell] += 1u - bit;
                floor->ones[cell] += bit;
            }
        }
    }
    for (unsigned int at = 0u; at < touches; at += 1u)
    {
        const unsigned int cell = touched[at];
        kcr_prob_merged(kcr_cell_prob(shared, cell), floor->zeros[cell], floor->ones[cell]);
        floor->zeros[cell] = 0u;
        floor->ones[cell] = 0u;
    }
}

// whether the strip `one` has a row in `round`
static int compression_strip_active(const KcrStrip *one, unsigned long long round)
{
    const unsigned long long first = one->start / KCR_STRIP_COLUMNS;
    return (round >= first) && ((round - first) < one->rows);
}

// One plane's large floor, the floor of the batch at `index`, through the ring. Each strip starts its range, and a
// strip that starts in round 0 takes its model from the head's. In each round the grantor codes the first column of
// each strip. Then the ring runs one job for each strip, which codes the rest of its row.
//
// After the run, the ring runs the parts of the merge, and each cell that the round touched learns its counts. The
// grantor then starts each strip that starts in the next round. The bytes do not depend on the workers
static void compression_floor_ran(CompressionRing *ring, CompressionBatch *batch, unsigned int index,
                                  unsigned int plane)
{
    const CompressionPlan *const plan = batch->plan;
    CompressionFloor *const floor = batch->floor;
    const unsigned int level = plan->batch_level[index];
    const unsigned int count = plan->level_count[level];
    const KcrStrip *const strips = plan->strips + plan->level_first[level];
    CompressionSegment *const segments = &plan->segments[plan->batch_first[index] + (plane * count)];
    KcrModel *const shared = &batch->models[plane];
    batch->index = index;
    batch->plane = plane;
    for (unsigned int strip = 0u; strip < count; strip += 1u)
    {
        kcr_range_start(&floor->ranges[strip], batch->role, compression_segment_bytes(batch, &segments[strip]),
                        (batch->role == KCR_ROLE_ENCODE) ? segments[strip].capacity : segments[strip].length);
        if (strips[strip].start == 0ULL)
        {
            kcr_strip_model_begun(&floor->own[strip], shared, &batch->apms[plane], strips[strip].class_at);
        }
    }
    const unsigned long long rounds = plan->level_steps[level] / KCR_STRIP_COLUMNS;
    for (unsigned long long round = 0ULL; round < rounds; round += 1ULL)
    {
        batch->round = round;
        for (unsigned int strip = 0u; strip < count; strip += 1u)
        {
            floor->decided_count[strip] = 0u;
            if (compression_strip_active(&strips[strip], round))
            {
                compression_row_coded(batch, strip, 0ULL, 1ULL);
            }
        }
        const embed_u32 first = ring->granted;
        for (unsigned int strip = 0u; strip < count; strip += 1u)
        {
            if (compression_strip_active(&strips[strip], round) && (strips[strip].columns > 1ULL))
            {
                (void)compression_ring_pushed(ring, compression_row_job, batch, strip);
            }
        }
        compression_ring_drained(ring, first);
        // the parts of the merge of the round, a job to each
        const embed_u32 merges = ring->granted;
        for (unsigned int part = 0u; part < batch->parts; part += 1u)
        {
            (void)compression_ring_pushed(ring, compression_merge_job, batch, part);
        }
        compression_ring_drained(ring, merges);
        // each strip that starts in the next round takes the shared model after the whole round
        for (unsigned int strip = 1u; strip < count; strip += 1u)
        {
            if (strips[strip].start == ((round + 1ULL) * KCR_STRIP_COLUMNS))
            {
                kcr_strip_model_taken(&floor->own[strip], shared, &floor->own[strip - 1u], strips[strip].class_at);
            }
        }
    }
    if (batch->role == KCR_ROLE_ENCODE)
    {
        for (unsigned int strip = 0u; strip < count; strip += 1u)
        {
            segments[strip].length = kcr_range_finish(&floor->ranges[strip]);
            segments[strip].overflow = floor->ranges[strip].overflow;
        }
    }
}

// each large floor of the plan, the coarse floor first, and each plane's floor in turn
static void compression_floors_ran(CompressionRing *ring, CompressionBatch *batch)
{
    for (unsigned int index = 1u; index < batch->plan->batch_count; index += 1u)
    {
        for (unsigned int plane = 0u; plane < batch->plan->planes; plane += 1u)
        {
            compression_floor_ran(ring, batch, index, plane);
        }
    }
}

// The coder's calls that run at once in this process. Each call takes the processors over that count as its workers.
// The count changes no byte of a code
static embed_atomic_u64 s_compression_running = EMBED_ATOMIC_INIT(0ULL);

// the processors of the run: $TESSERA_RUN_PROCESSORS where tessera_run passed it on, else the machine's, as the
// engine's runs of items take them
static unsigned long long compression_processors(void)
{
    char named[PLATFORM_ENVIRONMENT_BYTES];
    const char *end = 0;
    const unsigned long long asked =
        ((platform_environment("TESSERA_RUN_PROCESSORS", named, EMBED_SIZEOF(named)) != 0ULL) && (named[0] >= '1') &&
         (named[0] <= '9'))
            ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = named, .end = &end, .base = 10)
            : 0ULL;
    return ((asked != 0ULL) && (end != 0) && (*end == '\0')) ? asked : (unsigned long long)platform_processors();
}

// the workers of one call, at least 1, and its place among the calls that run
static unsigned int compression_threads_begun(void)
{
    const EmbedAtomicU64FetchAddCfg enter = {&s_compression_running, 1ULL};
    const unsigned long long running = embed_atomic_u64_fetch_add(&enter) + 1ULL;
    const unsigned long long share = compression_processors() / running;
    return (share < 1ULL) ? 1u : ((share < COMPRESSION_WORKERS_MAX) ? (unsigned int)share : COMPRESSION_WORKERS_MAX);
}

static void compression_threads_ended(void)
{
    const EmbedAtomicU64FetchSubCfg leave = {&s_compression_running, 1ULL};
    (void)embed_atomic_u64_fetch_sub(&leave);
}

// The lists of one plane's strips' segments, as a job of the floors reads them. The lists are their places, their
// rooms, their lengths and their overflows. Each is `count` long, in the plan's order of the strips
typedef struct
{
    unsigned long long *at;
    unsigned long long *room;
    unsigned long long *length;
    int *overflow;
} CompressionLists;

// the bytes of the lists of `count` strips: three lists of words, then the list of the overflows
static unsigned long long compression_lists_bytes(unsigned long long count)
{
    return (3ULL * count * EMBED_SIZEOF(unsigned long long)) + (count * EMBED_SIZEOF(int));
}

// The four lists of `count` strips at the start of `words`, a cell of compression_lists_bytes(count) bytes at least
static CompressionLists compression_lists_over(unsigned long long *words, unsigned long long count)
{
    // Explicit cast takes the part of the cell after the three lists of words as the list of the overflows
    const CompressionLists lists = {words, words + count, words + (2ULL * count), (int *)(words + (3ULL * count))};
    return lists;
}

// The lists of one plane's strips from its segments in the role `role`. An encode's room is a segment's capacity, and
// a decode's room is its length
static void compression_lists_set(const CompressionPlan *plan, unsigned int role, unsigned int plane,
                                  const CompressionLists *lists)
{
    for (unsigned int index = 1u; index < plan->batch_count; index += 1u)
    {
        const unsigned int level = plan->batch_level[index];
        const unsigned int strips = plan->level_count[level];
        const CompressionSegment *const segments = &plan->segments[plan->batch_first[index] + (plane * strips)];
        for (unsigned int strip = 0u; strip < strips; strip += 1u)
        {
            const unsigned int global = plan->level_first[level] + strip;
            lists->at[global] = segments[strip].at;
            lists->room[global] = (role == KCR_ROLE_ENCODE) ? segments[strip].capacity : segments[strip].length;
            lists->length[global] = 0ULL;
            lists->overflow[global] = 0;
        }
    }
}

// the lengths and the overflows of an encode's lists back to one plane's segments
static void compression_lists_taken(const CompressionPlan *plan, unsigned int plane, const CompressionLists *lists)
{
    for (unsigned int index = 1u; index < plan->batch_count; index += 1u)
    {
        const unsigned int level = plan->batch_level[index];
        const unsigned int strips = plan->level_count[level];
        CompressionSegment *const segments = &plan->segments[plan->batch_first[index] + (plane * strips)];
        for (unsigned int strip = 0u; strip < strips; strip += 1u)
        {
            const unsigned int global = plan->level_first[level] + strip;
            segments[strip].length = lists->length[global];
            segments[strip].overflow = lists->overflow[global];
        }
    }
}

// The request of one plane's large floors in the role `role`. It holds the plan's strips and the plane's values in
// `coefficients`, its model and its head's APM. It also holds the code's `bytes`, `bytes_count` of them, and the
// plane's lists. Where `coefficients` is 0, the request has no values
static KcrFloorsJobRequest compression_request_made(const CompressionPlan *plan, unsigned int role, unsigned int plane,
                                                    int *coefficients, const int *previous, const KcrModel *model,
                                                    const KcrApm *apm, unsigned char *bytes,
                                                    unsigned long long bytes_count, const CompressionLists *lists,
                                                    EngineError *error)
{
    const unsigned long long from = (unsigned long long)plane * plan->plane_lanes;
    const KcrFloorsJobRequest request = {role,
                                         {plan->plane[0], plan->plane[1], plan->plane[2], plan->plane[3]},
                                         plan->bands,
                                         plan->band_count,
                                         plan->strips,
                                         plan->strip_count,
                                         plan->strips_most,
                                         plan->cut,
                                         plan->level_first,
                                         plan->level_count,
                                         plan->level_steps,
                                         (coefficients != 0) ? (coefficients + from) : 0,
                                         (previous != 0) ? (previous + from) : 0,
                                         model,
                                         apm,
                                         bytes,
                                         bytes_count,
                                         lists->at,
                                         lists->room,
                                         lists->length,
                                         lists->overflow,
                                         error};
    return request;
}

// One plane's large floors through the device's job `job`, in the batch's role. The job's lists of segments hold the
// plane's strips in the plan's order. `bytes_count` is the span of the batch's bytes. 1 where the job codes them, 2
// where the device lacks the room, or 0 with the error set
static int compression_floors_carried(const CompressionBatch *batch, CompressionFloorsJob job, unsigned int plane,
                                      unsigned long long bytes_count, EngineError *error)
{
    const CompressionPlan *const plan = batch->plan;
    const unsigned long long count = plan->strip_count;
    unsigned long long *const words = (unsigned long long *)platform_cell_taken(
        (embed_word)compression_lists_bytes(count) + 1u, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!COMPRESSION_CHECK(words != 0, &words, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const CompressionLists lists = compression_lists_over(words, count);
    compression_lists_set(plan, batch->role, plane, &lists);
    const KcrFloorsJobRequest request =
        compression_request_made(plan, batch->role, plane, batch->coefficients, batch->previous, &batch->models[plane],
                                 &batch->apms[plane], batch->bytes, bytes_count, &lists, error);
    const long answer = job(&request);
    const int ok = answer == 0L;
    if (ok && (batch->role == KCR_ROLE_ENCODE))
    {
        compression_lists_taken(plan, plane, &lists);
    }
    platform_cell_released(words, COMPRESSION_CONTEXT_PLACE);
    return ok ? 1 : ((answer == 1L) ? 2 : 0);
}

// The job of compression_plan_run that codes the heads alone. The run compares its address and never calls it
static long compression_heads_only(const struct KcrFloorsJobRequest *request)
{
    (void)request;
    return COMPRESSION_ERROR;
}
#define COMPRESSION_HEADS_ONLY compression_heads_only

// The plan in the batch's role. The ring's workers code the heads. The device codes the large floors where `job` is
// not 0, else the ring's workers code them. `bytes_count` is the span of the batch's bytes. 1, or 0 with the error set.
//
// The job changes no model of the host. The device can lack the room for a plane. The ring then codes every plane's
// floors again from the same models, and the bytes and the values are the same
static int compression_plan_run(CompressionBatch *batch, unsigned int threads, CompressionFloorsJob job,
                                unsigned long long bytes_count, EngineError *error)
{
    // the ring's turnstiles take lines of 64 bytes, and a cell starts on a boundary of 16
    unsigned char *const cell = (unsigned char *)platform_cell_taken(
        EMBED_SIZEOF(CompressionRing) + 64ULL, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!COMPRESSION_CHECK(cell != 0, &cell, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    // Explicit cast takes the first boundary of 64 bytes in the cell as the ring
    CompressionRing *const ring = (CompressionRing *)(void *)(cell + ((64u - ((embed_address)cell & 63u)) & 63u));
    compression_ring_begun(ring, threads);
    batch->parts = 1u;
    while (((batch->parts * 2u) <= (ring->workers + 1u)) && (batch->parts < COMPRESSION_MERGE_PARTS))
    {
        batch->parts *= 2u;
    }
    compression_heads_ran(ring, batch);
    // a job of COMPRESSION_HEADS_ONLY leaves the large floors to the caller
    int answer = (job == COMPRESSION_HEADS_ONLY) ? 1 : (((job == 0) || (batch->plan->cut == 0u)) ? 2 : 1);
    for (unsigned int plane = 0u; (job != COMPRESSION_HEADS_ONLY) && (answer == 1) && (plane < batch->plan->planes);
         plane += 1u)
    {
        answer = compression_floors_carried(batch, job, plane, bytes_count, error);
    }
    if (answer == 2)
    {
        compression_floors_ran(ring, batch);
    }
    const int ended = compression_ring_ended(ring);
    answer = ((answer != 0) && COMPRESSION_CHECK(ended, ring, error, ENGINE_ERROR_RESOURCE)) ? 1 : 0;
    platform_cell_released(cell, COMPRESSION_CONTEXT_PLACE);
    return answer;
}

// The cells of a code: each plane's model and its head's APM, and the floor's strips' models, ranges, contexts and
// indices in one cell. 1, or 0 with the error set
typedef struct
{
    KcrModel *models;
    KcrApm *apms;
    CompressionFloor floor;
    unsigned char *room;
} CompressionWork;

static int compression_work_taken(CompressionWork *work, const CompressionPlan *plan, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .bytes = EMBED_SIZEOF(*work), .val = 0);
    const unsigned long long most = (unsigned long long)plan->strips_most + 1ULL;
    const unsigned long long values = most * KCR_STRIP_COLUMNS;
    // the 8-byte parts first
    const unsigned long long room_bytes = (most * (EMBED_SIZEOF(KcrRange) + EMBED_SIZEOF(KcrStripModel))) +
                                          (values * (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(KcrContexts))) +
                                          (2ULL * KCR_CELLS * EMBED_SIZEOF(unsigned int)) +
                                          ((unsigned long long)COMPRESSION_MERGE_ROOM * EMBED_SIZEOF(unsigned int)) +
                                          (most * (COMPRESSION_ROW_DECISIONS + 1ULL) * EMBED_SIZEOF(unsigned int));
    work->models = (KcrModel *)platform_cell_taken((embed_word)plan->planes * EMBED_SIZEOF(KcrModel),
                                                   COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    work->apms = (work->models != 0) ? (KcrApm *)platform_cell_taken((embed_word)plan->planes * EMBED_SIZEOF(KcrApm),
                                                                     COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
                                     : 0;
    work->room = (work->apms != 0) ? (unsigned char *)platform_cell_taken(
                                         (embed_word)room_bytes, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
                                   : 0;
    if (!COMPRESSION_CHECK(work->room != 0, &work->room, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    CompressionFloor *const floor = &work->floor;
    unsigned char *at = work->room;
    // Explicit casts take the parts of the room, each at a multiple of its own alignment
    floor->ranges = (KcrRange *)at;
    at += most * EMBED_SIZEOF(KcrRange);
    floor->at = (unsigned long long *)at;
    at += values * EMBED_SIZEOF(unsigned long long);
    floor->own = (KcrStripModel *)at;
    at += most * EMBED_SIZEOF(KcrStripModel);
    floor->contexts = (KcrContexts *)at;
    at += values * EMBED_SIZEOF(KcrContexts);
    floor->zeros = (unsigned int *)at;
    floor->ones = floor->zeros + KCR_CELLS;
    floor->touched = floor->ones + KCR_CELLS;
    floor->decided = floor->touched + COMPRESSION_MERGE_ROOM;
    floor->decided_count = floor->decided + (most * COMPRESSION_ROW_DECISIONS);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = floor->zeros, .bytes = 2ULL * KCR_CELLS * EMBED_SIZEOF(unsigned int),
               .val = 0);
    return 1;
}

// the cells of a code back to the pool, the last taken first
static void compression_work_released(CompressionWork *work)
{
    platform_cell_released(work->room, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(work->apms, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(work->models, COMPRESSION_CONTEXT_PLACE);
    work->room = 0;
    work->apms = 0;
    work->models = 0;
}

// `value` into `bytes` from `at`, 7 bits a byte, the low bits first. The answer is the byte after it
static unsigned long long compression_length_put(unsigned char *bytes, unsigned long long at, unsigned long long value)
{
    while (value >= 0x80ULL)
    {
        bytes[at] = (unsigned char)((value & 0x7FULL) | 0x80ULL);
        value >>= 7u;
        at += 1ULL;
    }
    bytes[at] = (unsigned char)value;
    return at + 1ULL;
}

// One length from `bytes` at `*at`, before `end`. 1, or 0 where the length runs past `end` or past
// COMPRESSION_LENGTH_BYTES
static int compression_length_read(const unsigned char *bytes, unsigned long long end, unsigned long long *at,
                                   unsigned long long *value)
{
    unsigned long long read = 0ULL;
    for (unsigned int part = 0u; (part < COMPRESSION_LENGTH_BYTES) && (*at < end); part += 1u)
    {
        const unsigned char byte = bytes[*at];
        *at += 1ULL;
        read |= (unsigned long long)(byte & 0x7Fu) << (7u * part);
        if ((byte & 0x80u) == 0u)
        {
            *value = read;
            return 1;
        }
    }
    return 0;
}

// The stream of an encode whose segments all fit. The lengths of the segments but the last come first. Then each
// segment goes down against the one before it in `bytes`. The limbs of the stream then go into the request's cells, and
// the request's answers take the stream. 1, or 0 with the error set
static int compression_stream_put(const CompressionPlan *plan, unsigned char *bytes,
                                  const CompressionContextEncodeRequest *request, EngineError *error)
{
    unsigned long long length = 0ULL;
    for (unsigned int at = 0u; (at + 1u) < plan->segment_count; at += 1u)
    {
        length = compression_length_put(bytes, length, plan->segments[at].length);
    }
    for (unsigned int at = 0u; at < plan->segment_count; at += 1u)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = bytes + length, .src = bytes + plan->segments[at].at,
                   .bytes = (embed_word)plan->segments[at].length);
        length += plan->segments[at].length;
    }
    return compression_stream_given(bytes, length, request->cells, request->chunks, request->bits, request->offsets,
                                    request->stream, error);
}

// the bytes that compression_length_put writes for `value`
static unsigned long long compression_length_bytes(unsigned long long value)
{
    unsigned long long bytes = 1ULL;
    while (value >= 0x80ULL)
    {
        value >>= 7u;
        bytes += 1ULL;
    }
    return bytes;
}

// The counts of the stream of an encode that counts its bytes alone, as compression_stream_put lays the stream out.
// The request's chunks and bits take them
static void compression_stream_counted(const CompressionPlan *plan, const CompressionContextEncodeRequest *request)
{
    unsigned long long length = 0ULL;
    for (unsigned int at = 0u; at < plan->segment_count; at += 1u)
    {
        length += plan->segments[at].length;
        length += ((at + 1u) < plan->segment_count) ? compression_length_bytes(plan->segments[at].length) : 0ULL;
    }
    *request->bits = 8ULL * length;
    *request->chunks = ((8ULL * length) + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS;
}

int compression_stream_given(const unsigned char *bytes, unsigned long long length, CompressionCells *cells,
                             unsigned long long *chunks, unsigned long long *bits, const unsigned long long **offsets,
                             const unsigned int **stream, EngineError *error)
{
    const unsigned long long count = 8ULL * length;
    const unsigned long long chunk_count =
        (count + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS;
    const unsigned long long limbs = (count + 31ULL) / 32ULL;
    if (!compression_context_room(cells, chunk_count, limbs, error))
    {
        return 0;
    }
    unsigned long long *const chunk_offsets = cells->offsets;
    unsigned int *const words = cells->stream;
    for (unsigned long long chunk = 0ULL; chunk < chunk_count; chunk += 1ULL)
    {
        chunk_offsets[chunk] = chunk * COMPRESSION_CONTEXT_CHUNK_BITS;
    }
    for (unsigned long long limb = 0ULL; limb <= limbs; limb += 1ULL)
    {
        unsigned int word = 0u;
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            const unsigned long long at = (4ULL * limb) + part;
            word |= (at < length) ? ((unsigned int)bytes[at] << (8u * part)) : 0u;
        }
        words[limb] = word;
    }
    *chunks = chunk_count;
    *bits = count;
    *offsets = chunk_offsets;
    *stream = words;
    return 1;
}

// The most works of the byte form that code at once. Each work holds a model and a matcher of about 900 KB
#define COMPRESSION_BYTES_WORKS 8u

// the blocks of `count` bytes of the byte form, 1 at least
static unsigned long long compression_blocks_count(unsigned long long count)
{
    const unsigned long long blocks = (count + COMPRESSION_BYTES_BLOCK - 1ULL) / COMPRESSION_BYTES_BLOCK;
    return (blocks == 0ULL) ? 1ULL : blocks;
}

// the bytes of block `block` of `count` bytes
static unsigned long long compression_block_bytes(unsigned long long count, unsigned long long block)
{
    const unsigned long long from = block * COMPRESSION_BYTES_BLOCK;
    const unsigned long long left = (count > from) ? (count - from) : 0ULL;
    return (left < COMPRESSION_BYTES_BLOCK) ? left : COMPRESSION_BYTES_BLOCK;
}

// One job of the byte form: each of its blocks in the run's role, over its own part of the work.
static void compression_blocks_job(const CompressionBatch *batch, unsigned int job)
{
    CompressionBlocks *const run = batch->blocks;
    unsigned char *const work = run->work + ((unsigned long long)job * run->work_bytes);
    for (unsigned long long block = job; block < run->blocks; block += run->jobs)
    {
        CompressionBlock *const one = &run->table[block];
        if (run->role == KCR_ROLE_ENCODE)
        {
            // a block with no out counts the bytes of its code alone
            one->length = kcr_bytes_encode_in(one->in, one->bytes, one->out,
                                              (one->out != 0) ? kcr_bytes_bound(one->bytes) : 0ULL, work);
        }
        else
        {
            const int decoded = kcr_bytes_decode_in(one->in, one->length, one->out, one->bytes, work);
            one->length = decoded ? one->length : ~0ULL;
        }
    }
}

// The state of a run of blocks in one cell. The ring starts at the first boundary of 64 bytes, as its turnstiles take
// lines of 64 bytes. The state, the table of the blocks and the works follow it. An encode keeps its `inputs`
typedef struct
{
    CompressionBlocks run;
    CompressionBatch batch;
    CompressionRing *ring;
    embed_u32 first;
    CompressionBytesInput *inputs;
    unsigned int count;
    unsigned char *cell;
} CompressionBlocksState;

// `bytes_` up to the next line of 64 bytes
#define COMPRESSION_LINE_ROUNDED(bytes_) (((bytes_) + 63ULL) & ~63ULL)

// The state of `blocks` blocks of `role`, each `most` bytes at most, in one cell of the temporary tier. The call counts
// among the calls that run (compression_threads_begun) until its release. The caller fills the table. EMBED_NULL with
// the error set
static CompressionBlocksState *compression_blocks_taken(unsigned int role, unsigned long long blocks,
                                                        unsigned long long most, EngineError *error)
{
    const unsigned int threads = compression_threads_begun();
    const unsigned int works = (threads < COMPRESSION_BYTES_WORKS) ? threads : COMPRESSION_BYTES_WORKS;
    // Explicit cast: the jobs are at most COMPRESSION_BYTES_WORKS on this side, an unsigned int
    const unsigned int jobs = (blocks < works) ? (unsigned int)blocks : works;
    const unsigned long long work_bytes = kcr_bytes_work_bytes(most);
    const unsigned long long ring_bytes = COMPRESSION_LINE_ROUNDED(EMBED_SIZEOF(CompressionRing));
    const unsigned long long state_bytes = COMPRESSION_LINE_ROUNDED(EMBED_SIZEOF(CompressionBlocksState));
    const unsigned long long table_bytes = COMPRESSION_LINE_ROUNDED(blocks * EMBED_SIZEOF(CompressionBlock));
    unsigned char *const cell = (unsigned char *)platform_cell_taken(
        (embed_word)(64ULL + ring_bytes + state_bytes + table_bytes + (jobs * work_bytes)), COMPRESSION_CONTEXT_PLACE,
        PLATFORM_TIER_TEMPORARY);
    if (COMPRESSION_CHECK(cell != 0, &cell, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        compression_threads_ended();
        return 0;
    }
    // Explicit casts take the first boundary of 64 bytes in the cell as the ring, and each part after it as its array
    unsigned char *const lined = cell + ((64u - ((embed_address)cell & 63u)) & 63u);
    CompressionBlocksState *const state = (CompressionBlocksState *)(void *)(lined + ring_bytes);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .bytes = EMBED_SIZEOF(*state), .val = 0);
    state->ring = (CompressionRing *)(void *)lined;
    state->cell = cell;
    state->run.role = role;
    state->run.jobs = jobs;
    state->run.blocks = blocks;
    state->run.table = (CompressionBlock *)(void *)(lined + ring_bytes + state_bytes);
    state->run.work = lined + ring_bytes + state_bytes + table_bytes;
    state->run.work_bytes = work_bytes;
    state->batch.blocks = &state->run;
    return state;
}

// The jobs of the state pushed on its ring, and its workers woken. `beside` is 1 where the caller runs other work until
// the end. A worker then starts for each job. Else the caller runs jobs at the end beside one worker less
static void compression_blocks_started(CompressionBlocksState *state, int beside)
{
    CompressionRing *const ring = state->ring;
    compression_ring_begun(ring, state->run.jobs + ((beside != 0) ? 1u : 0u));
    state->first = ring->granted;
    for (unsigned int job = 0u; job < state->run.jobs; job += 1u)
    {
        (void)compression_ring_pushed(ring, compression_blocks_job, &state->batch, job);
    }
    compression_ring_woken(&ring->pushed);
}

// The wait for each job of the state, with the caller's run of the jobs still in the ring, then the end of its
// workers. 1, or 0 with the error set
static int compression_blocks_ended(CompressionBlocksState *state, EngineError *error)
{
    compression_ring_drained(state->ring, state->first);
    return COMPRESSION_CHECK(compression_ring_ended(state->ring), state->ring, error, ENGINE_ERROR_RESOURCE);
}

// the state's cell back to its pool, and the call no more among the calls that run
static void compression_blocks_released(const CompressionBlocksState *state)
{
    unsigned char *const cell = state->cell;
    platform_cell_released(cell, COMPRESSION_CONTEXT_PLACE);
    compression_threads_ended();
}

// The encode of compression_bytes_begun. `beside` is 1 where the caller runs other work until the end (compression_
// blocks_started). 1, or 0 with the error set and nothing pending
static int compression_bytes_started(CompressionBytesInput *inputs, unsigned int count, int beside,
                                     CompressionBytesPending *pending, EngineError *error)
{
    pending->state = 0;
    unsigned long long blocks = 0ULL;
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long first = compression_block_bytes(inputs[at].count, 0ULL);
        blocks += compression_blocks_count(inputs[at].count);
        most = (first > most) ? first : most;
    }
    CompressionBlocksState *const state =
        (count != 0u) ? compression_blocks_taken(KCR_ROLE_ENCODE, blocks, most, error) : 0;
    if (state == 0)
    {
        return count == 0u;
    }
    // each block codes at a room of its bound, after room for the lengths of its input's blocks but the last
    unsigned long long block = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long own = compression_blocks_count(inputs[at].count);
        unsigned long long place = (own - 1ULL) * COMPRESSION_LENGTH_BYTES;
        for (unsigned long long part = 0ULL; part < own; part += 1ULL)
        {
            CompressionBlock *const one = &state->run.table[block + part];
            one->in = inputs[at].in + (part * COMPRESSION_BYTES_BLOCK);
            one->bytes = compression_block_bytes(inputs[at].count, part);
            one->out = (inputs[at].out != 0) ? (inputs[at].out + place) : 0;
            one->length = 0ULL;
            place += kcr_bytes_bound(one->bytes);
        }
        inputs[at].length = ~0ULL;
        block += own;
    }
    state->inputs = inputs;
    state->count = count;
    compression_blocks_started(state, beside);
    pending->state = state;
    return 1;
}

int compression_bytes_begun(CompressionBytesInput *inputs, unsigned int count, CompressionBytesPending *pending,
                            EngineError *error)
{
    return compression_bytes_started(inputs, count, 1, pending, error);
}

int compression_bytes_ended(CompressionBytesPending *pending, EngineError *error)
{
    // Explicit cast reads the pending state as the state that compression_bytes_started gave it
    CompressionBlocksState *const state = (CompressionBlocksState *)pending->state;
    pending->state = 0;
    if (state == 0)
    {
        return 1;
    }
    int ok = compression_blocks_ended(state, error);
    unsigned long long block = 0ULL;
    for (unsigned int at = 0u; at < state->count; at += 1u)
    {
        CompressionBytesInput *const input = &state->inputs[at];
        const unsigned long long own = compression_blocks_count(input->count);
        const CompressionBlock *const table = &state->run.table[block];
        for (unsigned long long part = 0ULL; (ok != 0) && (part < own); part += 1ULL)
        {
            ok = COMPRESSION_CHECK(table[part].length <= kcr_bytes_bound(table[part].bytes), &table[part].length, error,
                                   ENGINE_ERROR_LOGIC);
        }
        // The lengths but the last come first. Then each block's code goes down after the one before it. No code goes
        // up, since each length takes no more bytes than its room. An input with no out counts the same bytes
        unsigned long long length = 0ULL;
        for (unsigned long long part = 0ULL; (ok != 0) && ((part + 1ULL) < own); part += 1ULL)
        {
            length = (input->out != 0) ? compression_length_put(input->out, length, table[part].length)
                                       : (length + compression_length_bytes(table[part].length));
        }
        for (unsigned long long part = 0ULL; (ok != 0) && (part < own); part += 1ULL)
        {
            if (input->out != 0)
            {
                EMBED_CALL(memor.move_down, MemoriaCfg, .dst = input->out + length, .src = table[part].out,
                           .bytes = (embed_word)table[part].length);
            }
            length += table[part].length;
        }
        input->length = (ok != 0) ? length : ~0ULL;
        block += own;
    }
    compression_blocks_released(state);
    return ok;
}

unsigned long long compression_bytes_bound(unsigned long long count)
{
    const unsigned long long blocks = compression_blocks_count(count);
    return ((blocks - 1ULL) * (COMPRESSION_LENGTH_BYTES + kcr_bytes_bound(COMPRESSION_BYTES_BLOCK))) +
           kcr_bytes_bound(compression_block_bytes(count, blocks - 1ULL));
}

unsigned long long compression_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                            unsigned long long capacity, EngineError *error)
{
    CompressionBytesInput input = {in, count, out, ~0ULL};
    CompressionBytesPending pending = {0};
    const int ok = COMPRESSION_CHECK((out == 0) || (capacity >= compression_bytes_bound(count)), &capacity, error,
                                     ENGINE_ERROR_REQUEST) &&
                   compression_bytes_started(&input, 1u, 0, &pending, error) &&
                   compression_bytes_ended(&pending, error);
    return (ok != 0) ? input.length : ~0ULL;
}

int compression_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out,
                             unsigned long long count, EngineError *error)
{
    const unsigned long long blocks = compression_blocks_count(count);
    CompressionBlocksState *const state =
        compression_blocks_taken(KCR_ROLE_DECODE, blocks, compression_block_bytes(count, 0ULL), error);
    int ok = (state != 0);
    // the lengths of the blocks but the last, then the place of each code. The last takes the bytes that remain
    unsigned long long place = 0ULL;
    for (unsigned long long block = 0ULL; (ok != 0) && ((block + 1ULL) < blocks); block += 1ULL)
    {
        ok = COMPRESSION_CHECK(compression_length_read(code, length, &place, &state->run.table[block].length), &place,
                               error, ENGINE_ERROR_REQUEST);
    }
    for (unsigned long long block = 0ULL; (ok != 0) && (block < blocks); block += 1ULL)
    {
        CompressionBlock *const one = &state->run.table[block];
        ok = COMPRESSION_CHECK(place <= length, &place, error, ENGINE_ERROR_REQUEST);
        if ((ok != 0) && ((block + 1ULL) == blocks))
        {
            one->length = length - place;
        }
        ok = ok && COMPRESSION_CHECK(one->length <= (length - place), &place, error, ENGINE_ERROR_REQUEST);
        if (ok != 0)
        {
            one->in = code + place;
            one->out = out + (block * COMPRESSION_BYTES_BLOCK);
            one->bytes = compression_block_bytes(count, block);
            place += one->length;
        }
    }
    if (ok != 0)
    {
        compression_blocks_started(state, 0);
        ok = compression_blocks_ended(state, error);
    }
    for (unsigned long long block = 0ULL; (ok != 0) && (block < blocks); block += 1ULL)
    {
        ok = COMPRESSION_CHECK(state->run.table[block].length != ~0ULL, &state->run.table[block].length, error,
                               ENGINE_ERROR_REQUEST);
    }
    if (state != 0)
    {
        compression_blocks_released(state);
    }
    return ok;
}

void compression_stream_taken(const unsigned int *stream, unsigned long long length, unsigned char *bytes)
{
    // the limbs, least byte first, back to the bytes that the coder wrote
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        bytes[at] = (unsigned char)((stream[at / 4ULL] >> (8u * (unsigned int)(at % 4ULL))) & 0xFFu);
    }
}

long compression_context_encode(const CompressionContextEncodeRequest *request)
{
    if ((request == 0) || (request->error == 0))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long lanes = compression_context_lanes(request->extent);
    const int counted = request->counted != 0u;
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && (request->chunks != 0) && (request->bits != 0) &&
                               (request->offsets != 0) && (request->stream != 0) &&
                               ((request->cells != 0) || counted) && (lanes != 0ULL) &&
                               compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    CompressionPlan plan;
    CompressionWork work = {0};
    int ok = compression_plan_made(&plan, plane, request->planes, (request->flat != 0u) ? 0u : TOWER_FLOORS_MAX,
                                   PLATFORM_TIER_TEMPORARY, error);
    ok = ok && compression_work_taken(&work, &plan, error);
    const unsigned int threads = compression_threads_begun();
    const unsigned long long head_room =
        ok ? ((unsigned long long)(plan.segment_count - 1u) * COMPRESSION_LENGTH_BYTES) : 0ULL;
    unsigned char *bytes = 0;
    unsigned long long length = 0ULL;
    int coded = 0;
    for (unsigned long long room = COMPRESSION_CONTEXT_ROOM_BYTES;
         ok && !coded && (room <= COMPRESSION_CONTEXT_ROOM_MAX); room *= 2ULL)
    {
        unsigned long long capacity = head_room;
        for (unsigned int at = 0u; at < plan.segment_count; at += 1u)
        {
            plan.segments[at].at = capacity;
            // a count writes no byte, and so its segments take no room
            plan.segments[at].capacity = counted ? 0ULL : ((plan.segments[at].lanes * room) + 4096ULL);
            capacity += plan.segments[at].capacity;
        }
        platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
        bytes = counted ? 0
                        : (unsigned char *)platform_cell_taken((embed_word)capacity, COMPRESSION_CONTEXT_PLACE,
                                                               PLATFORM_TIER_TEMPORARY);
        ok = counted || COMPRESSION_CHECK(bytes != 0, &bytes, error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            CompressionBatch batch = {0u,
                                      0u,
                                      0ULL,
                                      1u,
                                      &plan,
                                      request->coefficients,
                                      request->previous,
                                      bytes,
                                      work.models,
                                      work.apms,
                                      &work.floor,
                                      KCR_ROLE_ENCODE,
                                      0};
            // the device's job writes into the bytes, and thus a count codes every floor on the host
            ok = compression_plan_run(&batch, threads, counted ? 0 : request->floors, capacity, error);
            coded = ok;
            for (unsigned int at = 0u; at < plan.segment_count; at += 1u)
            {
                coded = coded && (plan.segments[at].overflow == 0);
            }
        }
    }
    ok = ok && COMPRESSION_CHECK(coded != 0, &length, error, ENGINE_ERROR_RESOURCE);
    if ((ok != 0) && counted)
    {
        compression_stream_counted(&plan, request);
    }
    ok = ok && (counted || compression_stream_put(&plan, bytes, request, error));
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    compression_work_released(&work);
    compression_threads_ended();
    compression_plan_released(&plan);
    return (ok != 0) ? 0L : COMPRESSION_ERROR;
}

long compression_context_decode(const CompressionContextDecodeRequest *request)
{
    if ((request == 0) || (request->error == 0))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long lanes = compression_context_lanes(request->extent);
    const unsigned long long length = request->bits / 8ULL;
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && ((request->stream != 0) || (length == 0ULL)) &&
                               (lanes != 0ULL) && ((request->bits % 8ULL) == 0ULL) &&
                               compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    CompressionPlan plan;
    CompressionWork work = {0};
    int ok = compression_plan_made(&plan, plane, request->planes, (request->flat != 0u) ? 0u : TOWER_FLOORS_MAX,
                                   PLATFORM_TIER_TEMPORARY, error);
    ok = ok && compression_work_taken(&work, &plan, error);
    const unsigned int threads = compression_threads_begun();
    unsigned char *const bytes = ok ? (unsigned char *)platform_cell_taken(
                                          (embed_word)length + 1u, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
                                    : 0;
    ok = ok && COMPRESSION_CHECK(bytes != 0, &bytes, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        compression_stream_taken(request->stream, length, bytes);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->coefficients, .bytes = (embed_word)lanes * EMBED_SIZEOF(int),
                   .val = 0);
        // each segment's bytes from the lengths at the head; the last takes the bytes that remain
        unsigned long long at = 0ULL;
        unsigned long long sum = 0ULL;
        for (unsigned int segment = 0u; ok && ((segment + 1u) < plan.segment_count); segment += 1u)
        {
            ok = COMPRESSION_CHECK(compression_length_read(bytes, length, &at, &plan.segments[segment].length), &at,
                                   error, ENGINE_ERROR_REQUEST);
            sum += ok ? plan.segments[segment].length : 0ULL;
        }
        ok = ok && COMPRESSION_CHECK(sum <= (length - at), &sum, error, ENGINE_ERROR_REQUEST);
        if (ok != 0)
        {
            plan.segments[plan.segment_count - 1u].length = length - at - sum;
            for (unsigned int segment = 0u; segment < plan.segment_count; segment += 1u)
            {
                plan.segments[segment].at = at;
                at += plan.segments[segment].length;
            }
            CompressionBatch batch = {0u,
                                      0u,
                                      0ULL,
                                      1u,
                                      &plan,
                                      request->coefficients,
                                      request->previous,
                                      bytes,
                                      work.models,
                                      work.apms,
                                      &work.floor,
                                      KCR_ROLE_DECODE,
                                      0};
            ok = compression_plan_run(&batch, threads, request->floors, length, error);
        }
    }
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    compression_work_released(&work);
    compression_threads_ended();
    compression_plan_released(&plan);
    return (ok != 0) ? 0L : COMPRESSION_ERROR;
}

// The state of a pending code in one cell of the persistent tier. It holds the plan, the table of the slots and the
// role. It also holds the count of the slots with cells, and the bytes of an encode with their span. The cell holds a
// slot record for each plane after the state, then the lists of each plane's strips
typedef struct
{
    CompressionPlan plan;
    const CompressionFloorsSlots *slots;
    unsigned int role;
    unsigned int filled;
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long record_bytes;
    unsigned long long list_words;
    unsigned char *records;
    unsigned long long *words;
} CompressionPendingState;

// the bytes of one record of the cell of a pending code, rounded up to a multiple of 16
#define COMPRESSION_PENDING_ROUND(bytes_) ((((bytes_) + 15ULL) / 16ULL) * 16ULL)

// The state of a pending code over the plan `plan`, which the state then owns, in a new cell of the persistent tier.
// 0 with the error set where the pool refuses the cell
static CompressionPendingState *compression_pending_made(const CompressionPlan *plan,
                                                         const CompressionFloorsSlots *slots, unsigned int role,
                                                         EngineError *error)
{
    const unsigned long long head = COMPRESSION_PENDING_ROUND(EMBED_SIZEOF(CompressionPendingState));
    const unsigned long long record_bytes = COMPRESSION_PENDING_ROUND(slots->slot_bytes);
    const unsigned long long list_words = (compression_lists_bytes(plan->strip_count) + 7ULL) / 8ULL;
    const unsigned long long bytes =
        head + ((unsigned long long)plan->planes * (record_bytes + (list_words * EMBED_SIZEOF(unsigned long long))));
    // Explicit cast reads the new cell as the state at its start
    CompressionPendingState *const state = (CompressionPendingState *)platform_cell_taken(
        (embed_word)bytes, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_PERSISTENT);
    if (!COMPRESSION_CHECK(state != 0, &state, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .bytes = (embed_word)bytes, .val = 0);
    state->plan = *plan;
    state->slots = slots;
    state->role = role;
    state->record_bytes = record_bytes;
    state->list_words = list_words;
    // Explicit casts take the parts of the cell after the state, each at a multiple of 16 bytes
    state->records = (unsigned char *)state + head;
    state->words = (unsigned long long *)(void *)(state->records + ((unsigned long long)plan->planes * record_bytes));
    return state;
}

// the slot record of the plane `plane`
static void *compression_pending_record(const CompressionPendingState *state, unsigned int plane)
{
    return state->records + ((unsigned long long)plane * state->record_bytes);
}

// the lists of the strips of the plane `plane`
static CompressionLists compression_pending_lists(const CompressionPendingState *state, unsigned int plane)
{
    return compression_lists_over(state->words + ((unsigned long long)plane * state->list_words),
                                  state->plan.strip_count);
}

// The state's slots, its bytes, its plan and its cell back to the pools
static void compression_pending_given(CompressionPendingState *state)
{
    for (unsigned int plane = 0u; plane < state->filled; plane += 1u)
    {
        state->slots->given(compression_pending_record(state, plane));
    }
    platform_cell_released(state->bytes, COMPRESSION_CONTEXT_PLACE);
    compression_plan_released(&state->plan);
    platform_cell_released(state, COMPRESSION_CONTEXT_PLACE);
}

// A slot filled for each plane of the state after its heads ran. A slot takes the plane's values in `coefficients`,
// its model and its head's APM in `work`. It also takes the code's `bytes`, `bytes_count` of them. 1 where every
// plane holds a slot, 2 where the pool of the device lacks the room, or 0 with the error set
static int compression_pending_filled(CompressionPendingState *state, const CompressionWork *work, int *coefficients,
                                      const int *previous, unsigned char *bytes, unsigned long long bytes_count,
                                      EngineError *error)
{
    int answer = 1;
    for (unsigned int plane = 0u; (answer == 1) && (plane < state->plan.planes); plane += 1u)
    {
        const CompressionLists lists = compression_pending_lists(state, plane);
        compression_lists_set(&state->plan, state->role, plane, &lists);
        const KcrFloorsJobRequest request =
            compression_request_made(&state->plan, state->role, plane, coefficients, previous, &work->models[plane],
                                     &work->apms[plane], bytes, bytes_count, &lists, error);
        answer = state->slots->filled(&request, compression_pending_record(state, plane));
        state->filled += (answer == 1) ? 1u : 0u;
    }
    if (answer == 0)
    {
        (void)COMPRESSION_CHECK(0, state, error, ENGINE_ERROR_RESOURCE);
    }
    return answer;
}

// The answers of each plane's slot after the launch. An encode's bytes go into the state's bytes, and each strip's
// length and overflow into the plan's segments. A decode's values go into `coefficients`. 1, or 0 with the error set
static int compression_pending_emptied(CompressionPendingState *state, int *coefficients, EngineError *error)
{
    int ok = 1;
    for (unsigned int plane = 0u; ok && (plane < state->plan.planes); plane += 1u)
    {
        const CompressionLists lists = compression_pending_lists(state, plane);
        const KcrFloorsJobRequest request = compression_request_made(
            &state->plan, state->role, plane, coefficients, 0, 0, 0, state->bytes, state->capacity, &lists, error);
        ok = COMPRESSION_CHECK(state->slots->emptied(&request, compression_pending_record(state, plane)), state, error,
                               ENGINE_ERROR_RESOURCE);
        if (ok && (state->role == KCR_ROLE_ENCODE))
        {
            compression_lists_taken(&state->plan, plane, &lists);
        }
    }
    return ok;
}

long compression_context_encode_begun(const CompressionContextEncodeRequest *request,
                                      const CompressionFloorsSlots *slots, CompressionPending *pending)
{
    if ((request == 0) || (request->error == 0) || (pending == 0))
    {
        return COMPRESSION_ERROR;
    }
    pending->state = 0;
    EngineError *const error = request->error;
    const unsigned long long lanes = compression_context_lanes(request->extent);
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && (slots != 0) && (lanes != 0ULL) &&
                               compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    CompressionPlan plan;
    if (!compression_plan_made(&plan, plane, request->planes, (request->flat != 0u) ? 0u : TOWER_FLOORS_MAX,
                               PLATFORM_TIER_PERSISTENT, error))
    {
        compression_plan_released(&plan);
        return COMPRESSION_ERROR;
    }
    if (plan.cut == 0u)
    {
        // no large floor, and the caller codes the lattice at once
        compression_plan_released(&plan);
        return 1L;
    }
    CompressionPendingState *const state = compression_pending_made(&plan, slots, KCR_ROLE_ENCODE, error);
    if (state == 0)
    {
        compression_plan_released(&plan);
        return COMPRESSION_ERROR;
    }
    CompressionPlan *const own = &state->plan;
    state->capacity = (unsigned long long)(own->segment_count - 1u) * COMPRESSION_LENGTH_BYTES;
    for (unsigned int at = 0u; at < own->segment_count; at += 1u)
    {
        own->segments[at].at = state->capacity;
        own->segments[at].capacity = (own->segments[at].lanes * COMPRESSION_CONTEXT_ROOM_BYTES) + 4096ULL;
        state->capacity += own->segments[at].capacity;
    }
    // The bytes last past this call, until the caller ends the pending stream: the persistent tier
    state->bytes = (unsigned char *)platform_cell_taken((embed_word)state->capacity, COMPRESSION_CONTEXT_PLACE,
                                                        PLATFORM_TIER_PERSISTENT);
    CompressionWork work = {0};
    int ok = COMPRESSION_CHECK(state->bytes != 0, &state->bytes, error, ENGINE_ERROR_RESOURCE) &&
             compression_work_taken(&work, own, error);
    const unsigned int threads = compression_threads_begun();
    CompressionBatch batch = {0u,
                              0u,
                              0ULL,
                              1u,
                              own,
                              request->coefficients,
                              request->previous,
                              state->bytes,
                              work.models,
                              work.apms,
                              &work.floor,
                              KCR_ROLE_ENCODE,
                              0};
    ok = ok && compression_plan_run(&batch, threads, COMPRESSION_HEADS_ONLY, state->capacity, error);
    // a head past its room leaves the code to the caller at once, as the room of the slots stays fixed
    int answer = ok ? 1 : 0;
    for (unsigned int at = 0u; ok && (at < own->planes); at += 1u)
    {
        answer = (own->segments[at].overflow == 0) ? answer : 2;
    }
    answer = (answer == 1) ? compression_pending_filled(state, &work, request->coefficients, request->previous,
                                                        state->bytes, state->capacity, error)
                           : answer;
    compression_work_released(&work);
    compression_threads_ended();
    if (answer != 1)
    {
        compression_pending_given(state);
        return (answer == 2) ? 1L : COMPRESSION_ERROR;
    }
    pending->state = state;
    return 0L;
}

long compression_context_encode_ended(const CompressionContextEncodeRequest *request, CompressionPending *pending)
{
    if ((request == 0) || (request->error == 0))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    // Explicit cast reads the state of the pending code, which compression_context_encode_begun made
    CompressionPendingState *const state = (pending != 0) ? (CompressionPendingState *)pending->state : 0;
    if (!COMPRESSION_CHECK((state != 0) && (state->role == KCR_ROLE_ENCODE) && (request->chunks != 0) &&
                               (request->bits != 0) && (request->offsets != 0) && (request->stream != 0) &&
                               (request->cells != 0),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    if (!compression_pending_emptied(state, 0, error))
    {
        return COMPRESSION_ERROR;
    }
    int coded = 1;
    for (unsigned int at = 0u; at < state->plan.segment_count; at += 1u)
    {
        coded = coded && (state->plan.segments[at].overflow == 0);
    }
    if (coded)
    {
        return compression_stream_put(&state->plan, state->bytes, request, error) ? 0L : COMPRESSION_ERROR;
    }
    // A floor past its room: the code again from the values in the slots, as compression_context_encode codes them
    const CompressionPlan *const plan = &state->plan;
    const unsigned long long lanes = (unsigned long long)plan->planes * plan->plane_lanes;
    int *const values = (int *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(int), COMPRESSION_CONTEXT_PLACE,
                                                   PLATFORM_TIER_TEMPORARY);
    int ok = COMPRESSION_CHECK(values != 0, &values, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int plane = 0u; ok && (plane < plan->planes); plane += 1u)
    {
        ok = COMPRESSION_CHECK(state->slots->values_read(compression_pending_record(state, plane),
                                                         values + ((unsigned long long)plane * plan->plane_lanes),
                                                         plan->plane_lanes),
                               state, error, ENGINE_ERROR_RESOURCE);
    }
    CompressionContextEncodeRequest again = *request;
    again.coefficients = values;
    const long answer = ok ? compression_context_encode(&again) : COMPRESSION_ERROR;
    platform_cell_released(values, COMPRESSION_CONTEXT_PLACE);
    return answer;
}

long compression_context_decode_begun(const CompressionContextDecodeRequest *request,
                                      const CompressionFloorsSlots *slots, CompressionPending *pending)
{
    if ((request == 0) || (request->error == 0) || (pending == 0))
    {
        return COMPRESSION_ERROR;
    }
    pending->state = 0;
    EngineError *const error = request->error;
    const unsigned long long lanes = compression_context_lanes(request->extent);
    const unsigned long long length = request->bits / 8ULL;
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && (slots != 0) &&
                               ((request->stream != 0) || (length == 0ULL)) && (lanes != 0ULL) &&
                               ((request->bits % 8ULL) == 0ULL) &&
                               compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    CompressionPlan plan;
    if (!compression_plan_made(&plan, plane, request->planes, (request->flat != 0u) ? 0u : TOWER_FLOORS_MAX,
                               PLATFORM_TIER_PERSISTENT, error))
    {
        compression_plan_released(&plan);
        return COMPRESSION_ERROR;
    }
    if (plan.cut == 0u)
    {
        // no large floor, and the caller decodes the lattice at once
        compression_plan_released(&plan);
        return 1L;
    }
    CompressionPendingState *const state = compression_pending_made(&plan, slots, KCR_ROLE_DECODE, error);
    if (state == 0)
    {
        compression_plan_released(&plan);
        return COMPRESSION_ERROR;
    }
    CompressionPlan *const own = &state->plan;
    CompressionWork work = {0};
    int ok = compression_work_taken(&work, own, error);
    const unsigned int threads = compression_threads_begun();
    unsigned char *const bytes = ok ? (unsigned char *)platform_cell_taken(
                                          (embed_word)length + 1u, COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
                                    : 0;
    ok = ok && COMPRESSION_CHECK(bytes != 0, &bytes, error, ENGINE_ERROR_RESOURCE);
    int answer = 0;
    if (ok != 0)
    {
        compression_stream_taken(request->stream, length, bytes);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->coefficients, .bytes = (embed_word)lanes * EMBED_SIZEOF(int),
                   .val = 0);
        // each segment's bytes from the lengths at the head; the last takes the bytes that remain
        unsigned long long at = 0ULL;
        unsigned long long sum = 0ULL;
        for (unsigned int segment = 0u; ok && ((segment + 1u) < own->segment_count); segment += 1u)
        {
            ok = COMPRESSION_CHECK(compression_length_read(bytes, length, &at, &own->segments[segment].length), &at,
                                   error, ENGINE_ERROR_REQUEST);
            sum += ok ? own->segments[segment].length : 0ULL;
        }
        ok = ok && COMPRESSION_CHECK(sum <= (length - at), &sum, error, ENGINE_ERROR_REQUEST);
        if (ok != 0)
        {
            own->segments[own->segment_count - 1u].length = length - at - sum;
            for (unsigned int segment = 0u; segment < own->segment_count; segment += 1u)
            {
                own->segments[segment].at = at;
                at += own->segments[segment].length;
            }
            CompressionBatch batch = {0u,
                                      0u,
                                      0ULL,
                                      1u,
                                      own,
                                      request->coefficients,
                                      request->previous,
                                      bytes,
                                      work.models,
                                      work.apms,
                                      &work.floor,
                                      KCR_ROLE_DECODE,
                                      0};
            ok = compression_plan_run(&batch, threads, COMPRESSION_HEADS_ONLY, length, error);
            answer = ok ? compression_pending_filled(state, &work, request->coefficients, request->previous, bytes,
                                                     length, error)
                        : 0;
        }
    }
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    compression_work_released(&work);
    compression_threads_ended();
    if (answer != 1)
    {
        compression_pending_given(state);
        return (answer == 2) ? 1L : COMPRESSION_ERROR;
    }
    pending->state = state;
    return 0L;
}

long compression_context_decode_ended(const CompressionContextDecodeRequest *request, CompressionPending *pending)
{
    if ((request == 0) || (request->error == 0))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    // Explicit cast reads the state of the pending code, which compression_context_decode_begun made
    CompressionPendingState *const state = (pending != 0) ? (CompressionPendingState *)pending->state : 0;
    if (!COMPRESSION_CHECK((state != 0) && (state->role == KCR_ROLE_DECODE) && (request->coefficients != 0), request,
                           error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    return compression_pending_emptied(state, request->coefficients, error) ? 0L : COMPRESSION_ERROR;
}

unsigned int compression_pending_slots(const CompressionPending *pending, void **slots, unsigned int at,
                                       unsigned int capacity)
{
    // Explicit cast reads the state of the pending code, which a begin made
    const CompressionPendingState *const state =
        ((pending != 0) && (slots != 0)) ? (const CompressionPendingState *)pending->state : 0;
    for (unsigned int plane = 0u; (state != 0) && (plane < state->filled) && (at < capacity); plane += 1u)
    {
        slots[at] = compression_pending_record(state, plane);
        at += 1u;
    }
    return at;
}

void compression_pending_released(CompressionPending *pending)
{
    if ((pending != 0) && (pending->state != 0))
    {
        // Explicit cast reads the state of the pending code, which a begin made
        compression_pending_given((CompressionPendingState *)pending->state);
        pending->state = 0;
    }
}
