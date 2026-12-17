// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_context.c: the crystal's code. The context coder of kcr_context.c codes the coefficients of the
// engine's tower, lifted over every floor, on the host with its model mixed. The stream is segments, and the
// segments of one floor code at once on the threads of the host. The bytes go out as the limbs of the stream, least
// byte first, into the caller's host cells. The file keeps no state, and two threads code two lattices at once, each
// into cells of its own. A chunk is a span of the stream that the seal hashes.
//
// The file is C and reads no device. A program codes and decodes a crystal's stream with this file, the coder and the
// host's tower, and with no other part of the engine
#include "../../../../../includes/platform/platform.h"
#include "compression_internal.h"
#include "kcr_codec.h"
#include "../tower/tower_lifting.h"
#include "embed_atomic.h"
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
        cells->offsets = (unsigned long long *)platform_cell_taken((size_t)(chunks + 1ULL) * sizeof(unsigned long long),
                                                                   COMPRESSION_CONTEXT_PLACE, 0);
        cells->offsets_room = (cells->offsets != 0) ? (chunks + 1ULL) : 0ULL;
    }
    if ((limbs + 1ULL) > cells->stream_room)
    {
        platform_cell_released(cells->stream, COMPRESSION_CONTEXT_PLACE);
        cells->stream = (unsigned int *)platform_cell_taken((size_t)(limbs + 1ULL) * sizeof(unsigned int),
                                                            COMPRESSION_CONTEXT_PLACE, 0);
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

// The stream is segments, each a range of its own, and the threads code the segments of one floor at once. Each plane
// of the word has a head segment. The head holds the root and each floor under COMPRESSION_SEGMENT_LANES values. Each
// larger floor has a segment for each of its classes. The large floors go after the head, coarse floor first.
//
// A segment starts from the model of its plane that the floors above it left, and it adapts a copy of that model. No
// other class of the floor reads the cells of the segment's class. Thus they go back into the plane's model after the
// floor, and the next floor reads each class as one thread leaves it. The second and the third models go
// back from the largest segment of the floor.
//
// The stream opens with the length of each segment but the last, 7 bits a byte, the low bits first. The segments
// follow in their order: each plane's head, then each large floor, a plane at a time, and its classes in walk order
#define COMPRESSION_SEGMENT_LANES (1ULL << 16)

// the bytes of one length at max, 7 bits a byte
#define COMPRESSION_LENGTH_BYTES 10u

// the batches of one code at max: the heads, then one batch for each large floor
#define COMPRESSION_BATCHES_MAX (TOWER_FLOORS_MAX + 2u)

// the threads of one batch at max, the one that calls among them
#define COMPRESSION_WORKERS_MAX 64u

// One segment: the plane, the floor and the class that it codes, the model that it adapts, and its bytes. A head has
// floor 0 and codes each band above the large floors
typedef struct
{
    unsigned int plane;
    unsigned int level;
    unsigned int class_at;
    unsigned int slot;
    unsigned long long lanes;
    unsigned long long at;
    unsigned long long capacity;
    unsigned long long length;
    int overflow;
} CompressionSegment;

// The segments of one code. `cut` is the count of large floors, 1 to cut. `slots` is the models of each plane: its
// own, then one for each class of its widest floor. Batch b is the segments from batch_first[b] to batch_first[b + 1]
typedef struct
{
    unsigned long long plane[4];
    unsigned long long plane_lanes;
    unsigned int planes;
    KcrBand *bands;
    unsigned int band_count;
    unsigned int cut;
    unsigned int slots;
    CompressionSegment *segments;
    unsigned int segment_count;
    unsigned int batch_count;
    unsigned int batch_first[COMPRESSION_BATCHES_MAX + 1u];
} CompressionPlan;

// the classes of the floor `level` in walk order into `classes`, and their count
static unsigned int compression_floor_classes(const CompressionPlan *plan, unsigned int level,
                                              unsigned int classes[KCR_ORIENTS])
{
    unsigned int count = 0u;
    for (unsigned int at = 1u; at < plan->band_count; at += 1u)
    {
        const KcrBand *const band = &plan->bands[at];
        unsigned int seen = 0u;
        while ((seen < count) && (classes[seen] != band->class_at))
        {
            seen += 1u;
        }
        if ((band->level == level) && (seen == count) && (count < KCR_ORIENTS))
        {
            classes[count] = band->class_at;
            count += 1u;
        }
    }
    return count;
}

// 1 where the segment codes the band
static int compression_segment_band(const CompressionPlan *plan, const CompressionSegment *segment,
                                    const KcrBand *band)
{
    return (segment->level == 0u) ? (band->level > plan->cut)
                                   : ((band->level == segment->level) && (band->class_at == segment->class_at));
}

// The plan of a code of `planes` planes of `plane` each: its bands and its segments, each in one cell. 1, or 0 with
// the error set
static int compression_plan_made(CompressionPlan *plan, const unsigned long long plane[4], unsigned int planes,
                                 EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = plan, .bytes = sizeof(*plan), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = plan->plane, .src = plane, .bytes = sizeof(plan->plane));
    plan->plane_lanes = compression_context_lanes(plane);
    plan->planes = planes;
    plan->band_count = kcr_context_bands(plane, TOWER_FLOORS_MAX, 0, 0u);
    plan->bands = (KcrBand *)platform_cell_taken((size_t)plan->band_count * sizeof(KcrBand),
                                                 COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!COMPRESSION_CHECK(plan->bands != 0, &plan->bands, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    (void)kcr_context_bands(plane, TOWER_FLOORS_MAX, plan->bands, plan->band_count);
    // the values of each floor, the root aside, and the large floors: each floor from 1 up to the first small one
    unsigned long long floor_lanes[COMPRESSION_BATCHES_MAX] = {0ULL};
    for (unsigned int at = 1u; at < plan->band_count; at += 1u)
    {
        floor_lanes[plan->bands[at].level] += kcr_band_lanes(&plan->bands[at]);
    }
    while (((plan->cut + 1u) <= TOWER_FLOORS_MAX) && (floor_lanes[plan->cut + 1u] >= COMPRESSION_SEGMENT_LANES))
    {
        plan->cut += 1u;
    }
    unsigned int per_plane = 1u;
    unsigned int widest = 0u;
    for (unsigned int level = 1u; level <= plan->cut; level += 1u)
    {
        unsigned int classes[KCR_ORIENTS];
        const unsigned int count = compression_floor_classes(plan, level, classes);
        per_plane += count;
        widest = (count > widest) ? count : widest;
    }
    plan->slots = 1u + widest;
    plan->segment_count = per_plane * planes;
    plan->segments = (CompressionSegment *)platform_cell_taken(
        (size_t)plan->segment_count * sizeof(CompressionSegment), COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    if (!COMPRESSION_CHECK(plan->segments != 0, &plan->segments, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    unsigned int next = 0u;
    plan->batch_first[0] = 0u;
    for (unsigned int at = 0u; at < planes; at += 1u)
    {
        CompressionSegment *const head = &plan->segments[next];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = head, .bytes = sizeof(*head), .val = 0);
        head->plane = at;
        next += 1u;
    }
    plan->batch_count = 1u;
    for (unsigned int level = plan->cut; level >= 1u; level -= 1u)
    {
        plan->batch_first[plan->batch_count] = next;
        plan->batch_count += 1u;
        unsigned int classes[KCR_ORIENTS];
        const unsigned int count = compression_floor_classes(plan, level, classes);
        for (unsigned int at = 0u; at < planes; at += 1u)
        {
            for (unsigned int slot = 0u; slot < count; slot += 1u)
            {
                CompressionSegment *const segment = &plan->segments[next];
                EMBED_CALL(memor.set, MemoriaCfg, .dst = segment, .bytes = sizeof(*segment), .val = 0);
                segment->plane = at;
                segment->level = level;
                segment->class_at = classes[slot];
                segment->slot = 1u + slot;
                next += 1u;
            }
        }
    }
    plan->batch_first[plan->batch_count] = next;
    for (unsigned int at = 0u; at < plan->segment_count; at += 1u)
    {
        CompressionSegment *const segment = &plan->segments[at];
        for (unsigned int band = 0u; band < plan->band_count; band += 1u)
        {
            segment->lanes += compression_segment_band(plan, segment, &plan->bands[band])
                                  ? kcr_band_lanes(&plan->bands[band])
                                  : 0ULL;
        }
    }
    return 1;
}

static void compression_plan_released(CompressionPlan *plan)
{
    platform_cell_released(plan->segments, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(plan->bands, COMPRESSION_CONTEXT_PLACE);
    plan->segments = 0;
    plan->bands = 0;
}

// What the threads of one batch share: the counter of the next segment, and the work
typedef struct
{
    embed_atomic_u64 next;
    unsigned int first;
    unsigned int count;
    CompressionPlan *plan;
    int *coefficients;
    unsigned char *bytes;
    KcrModel *models;
    unsigned int role;
} CompressionBatch;

// One segment coded. A head starts its plane's model. Another segment adapts a copy of it in a model of its own
static void compression_segment_coded(const CompressionBatch *batch, CompressionSegment *segment)
{
    const CompressionPlan *const plan = batch->plan;
    KcrModel *const base = &batch->models[(unsigned long long)segment->plane * plan->slots];
    KcrModel *const model = base + segment->slot;
    if (segment->level == 0u)
    {
        kcr_model_reset(base, 1u);
    }
    else
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = model, .src = base, .bytes = sizeof(*model));
    }
    int *const values = batch->coefficients + ((unsigned long long)segment->plane * plan->plane_lanes);
    const KcrContextSource source = {0};
    KcrRange range;
    kcr_range_start(&range, batch->role, batch->bytes + segment->at,
                    (batch->role == KCR_ROLE_ENCODE) ? segment->capacity : segment->length);
    for (unsigned int at = 0u; at < plan->band_count; at += 1u)
    {
        if (compression_segment_band(plan, segment, &plan->bands[at]) != 0)
        {
            kcr_context_band_code(plan->plane, &plan->bands[at], values, &source, model, &range);
        }
    }
    if (batch->role == KCR_ROLE_ENCODE)
    {
        segment->length = kcr_range_finish(&range);
        segment->overflow = range.overflow;
    }
}

// one thread: the next segment of the batch from the counter, until none remains
static void compression_batch_run(void *supplied)
{
    // Explicit cast takes the pointer that the batch gave as the state that its threads share
    CompressionBatch *const batch = (CompressionBatch *)supplied;
    for (;;)
    {
        const EmbedAtomicU64FetchAddCfg take = {&batch->next, 1ULL};
        const unsigned long long item = embed_atomic_u64_fetch_add(&take);
        if (item >= batch->count)
        {
            return;
        }
        compression_segment_coded(batch, &batch->plan->segments[batch->first + item]);
    }
}

// The segments of one batch on the threads, as entry_each runs its items. A thread that the system refuses leaves its
// share to the ones that run. Then each plane's model takes back the cells of each class of the batch
static void compression_batch_coded(CompressionBatch *batch, unsigned int index)
{
    CompressionPlan *const plan = batch->plan;
    const EmbedAtomicU64StoreCfg zero = {&batch->next, 0ULL};
    embed_atomic_u64_store(&zero);
    batch->first = plan->batch_first[index];
    batch->count = plan->batch_first[index + 1u] - batch->first;
    const unsigned int processors = platform_processors();
    unsigned int workers = (processors < batch->count) ? processors : batch->count;
    workers = (workers < COMPRESSION_WORKERS_MAX) ? workers : COMPRESSION_WORKERS_MAX;
    PlatformWorker started[COMPRESSION_WORKERS_MAX];
    int running[COMPRESSION_WORKERS_MAX] = {0};
    for (unsigned int worker = 1u; worker < workers; worker += 1u)
    {
        running[worker] = platform_worker_started(&started[worker], compression_batch_run, batch);
    }
    compression_batch_run(batch);
    for (unsigned int worker = 1u; worker < workers; worker += 1u)
    {
        if (running[worker] != 0)
        {
            platform_worker_joined(&started[worker]);
        }
    }
    if (index == 0u)
    {
        return;
    }
    for (unsigned int plane = 0u; plane < plan->planes; plane += 1u)
    {
        KcrModel *const base = &batch->models[(unsigned long long)plane * plan->slots];
        const CompressionSegment *largest = 0;
        for (unsigned int at = batch->first; at < (batch->first + batch->count); at += 1u)
        {
            const CompressionSegment *const segment = &plan->segments[at];
            if (segment->plane == plane)
            {
                kcr_model_class_taken(base, base + segment->slot, segment->class_at);
                largest = ((largest == 0) || (segment->lanes > largest->lanes)) ? segment : largest;
            }
        }
        if (largest != 0)
        {
            kcr_model_shared_taken(base, base + largest->slot);
        }
    }
}

// each batch of the plan in turn, the heads first
static void compression_plan_coded(CompressionBatch *batch)
{
    for (unsigned int index = 0u; index < batch->plan->batch_count; index += 1u)
    {
        compression_batch_coded(batch, index);
    }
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

long compression_context_encode(const CompressionContextEncodeRequest *request)
{
    if ((request == 0) || (request->error == 0))
    {
        return COMPRESSION_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned long long lanes = compression_context_lanes(request->extent);
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && (request->chunks != 0) && (request->bits != 0) &&
                               (request->offsets != 0) && (request->stream != 0) && (request->cells != 0) &&
                               (lanes != 0ULL) && compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    CompressionPlan plan;
    int ok = compression_plan_made(&plan, plane, request->planes, error);
    KcrModel *const models =
        ok ? (KcrModel *)platform_cell_taken((size_t)request->planes * plan.slots * sizeof(KcrModel),
                                             COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
           : 0;
    ok = ok && COMPRESSION_CHECK(models != 0, &models, error, ENGINE_ERROR_RESOURCE);
    const unsigned long long head_room =
        ok ? ((unsigned long long)(plan.segment_count - 1u) * COMPRESSION_LENGTH_BYTES) : 0ULL;
    unsigned char *bytes = 0;
    unsigned long long length = 0ULL;
    int coded = 0;
    for (unsigned long long room = COMPRESSION_CONTEXT_ROOM_BYTES; ok && !coded && (room <= COMPRESSION_CONTEXT_ROOM_MAX);
         room *= 2ULL)
    {
        unsigned long long capacity = head_room;
        for (unsigned int at = 0u; at < plan.segment_count; at += 1u)
        {
            plan.segments[at].at = capacity;
            plan.segments[at].capacity = (plan.segments[at].lanes * room) + 4096ULL;
            capacity += plan.segments[at].capacity;
        }
        platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
        bytes = (unsigned char *)platform_cell_taken((size_t)capacity, COMPRESSION_CONTEXT_PLACE,
                                                     PLATFORM_TIER_TEMPORARY);
        ok = COMPRESSION_CHECK(bytes != 0, &bytes, error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            CompressionBatch batch = {EMBED_ATOMIC_INIT(0ULL), 0u, 0u, &plan, request->coefficients, bytes, models,
                                      KCR_ROLE_ENCODE};
            compression_plan_coded(&batch);
            coded = 1;
            for (unsigned int at = 0u; at < plan.segment_count; at += 1u)
            {
                coded = coded && (plan.segments[at].overflow == 0);
            }
        }
    }
    ok = ok && COMPRESSION_CHECK(coded != 0, &length, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        // the lengths, then each segment down against the one before it
        for (unsigned int at = 0u; (at + 1u) < plan.segment_count; at += 1u)
        {
            length = compression_length_put(bytes, length, plan.segments[at].length);
        }
        for (unsigned int at = 0u; at < plan.segment_count; at += 1u)
        {
            EMBED_CALL(memor.move_down, MemoriaCfg, .dst = bytes + length, .src = bytes + plan.segments[at].at,
                       .bytes = (size_t)plan.segments[at].length);
            length += plan.segments[at].length;
        }
    }
    const unsigned long long bits = 8ULL * length;
    const unsigned long long chunks = (bits + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS;
    const unsigned long long limbs = (bits + 31ULL) / 32ULL;
    ok = ok && compression_context_room(request->cells, chunks, limbs, error);
    unsigned long long *const offsets = ok ? request->cells->offsets : 0;
    unsigned int *const stream = ok ? request->cells->stream : 0;
    for (unsigned long long chunk = 0ULL; ok && (chunk < chunks); chunk += 1ULL)
    {
        offsets[chunk] = chunk * COMPRESSION_CONTEXT_CHUNK_BITS;
    }
    for (unsigned long long limb = 0ULL; ok && (limb <= limbs); limb += 1ULL)
    {
        unsigned int word = 0u;
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            const unsigned long long at = (4ULL * limb) + part;
            word |= (at < length) ? ((unsigned int)bytes[at] << (8u * part)) : 0u;
        }
        stream[limb] = word;
    }
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(models, COMPRESSION_CONTEXT_PLACE);
    compression_plan_released(&plan);
    if (ok == 0)
    {
        return COMPRESSION_ERROR;
    }
    *request->chunks = chunks;
    *request->bits = bits;
    *request->offsets = offsets;
    *request->stream = stream;
    return 0L;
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
    int ok = compression_plan_made(&plan, plane, request->planes, error);
    KcrModel *const models =
        ok ? (KcrModel *)platform_cell_taken((size_t)request->planes * plan.slots * sizeof(KcrModel),
                                             COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY)
           : 0;
    unsigned char *const bytes =
        ok ? (unsigned char *)platform_cell_taken((size_t)length + 1u, COMPRESSION_CONTEXT_PLACE,
                                                  PLATFORM_TIER_TEMPORARY)
           : 0;
    ok = ok && COMPRESSION_CHECK((models != 0) && (bytes != 0), &models, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        // the limbs, least byte first, back to the bytes that the coder wrote
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            bytes[at] = (unsigned char)((request->stream[at / 4ULL] >> (8u * (unsigned int)(at % 4ULL))) & 0xFFu);
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->coefficients, .bytes = (size_t)lanes * sizeof(int), .val = 0);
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
            CompressionBatch batch = {EMBED_ATOMIC_INIT(0ULL), 0u, 0u, &plan, request->coefficients, bytes, models,
                                      KCR_ROLE_DECODE};
            compression_plan_coded(&batch);
        }
    }
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(models, COMPRESSION_CONTEXT_PLACE);
    compression_plan_released(&plan);
    return (ok != 0) ? 0L : COMPRESSION_ERROR;
}
