// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_match.cu: the match retained on the device. A chunk's lanes, each a query peak against a reference peak, have
// their index built on the device and the match program run over them. The record machine's sum counts the lanes
// whose matched output is 1, and its sort orders them after the others. Only those lanes' numbers and records come back
#include "rank_internal.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define RANK_MATCH_THREADS 256u

// Lane l of a chunk: the chunk's spectrum s whose lanes contain it, lane_first[s] <= l < lane_first[s + 1]. Its
// query peak q and reference peak p, l - lane_first[s] = q peaks[s] + p. Its index is the query's peak q, the chunk's
// peak atom_first[s] + p, and the mode's envelope
PLATFORM_DEVICE_KERNEL(rank_match_index_kernel, const unsigned long long *lane_first, const unsigned int *atom_first,
                       const unsigned int *peaks, unsigned int spectra, unsigned long long lanes, unsigned int mode,
                       unsigned int *index)
#if defined(__CUDACC__)
{
    const unsigned long long lane = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (lane >= lanes)
    {
        return;
    }
    unsigned int low = 0u;
    unsigned int high = spectra;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (lane_first[middle] <= lane)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    const unsigned long long local = lane - lane_first[low];
    index[3ULL * lane] = (unsigned int)(local / peaks[low]);
    index[(3ULL * lane) + 1ULL] = atom_first[low] + (unsigned int)(local % peaks[low]);
    index[(3ULL * lane) + 2ULL] = mode;
}
#endif

// record `order[r]`'s limbs written as record r of `out`, for each of `count` records
PLATFORM_DEVICE_KERNEL(rank_match_gather_kernel, const unsigned int *records, unsigned int limbs,
                       const unsigned int *order, unsigned long long count, unsigned int *out)
#if defined(__CUDACC__)
{
    const unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (at >= (count * limbs))
    {
        return;
    }
    const unsigned long long record = at / limbs;
    out[at] = records[((unsigned long long)order[record] * limbs) + (at % limbs)];
}
#endif

static unsigned int rank_match_blocks(unsigned long long threads)
{
    return (unsigned int)((threads + RANK_MATCH_THREADS - 1ULL) / RANK_MATCH_THREADS);
}

int rank_match_open(RankMatchDevice *device, const unsigned int *envelope, embed_word envelope_limbs)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
    const embed_word bytes = envelope_limbs * EMBED_SIZEOF(unsigned int);
    return rank_device_taken((void **)&device->envelope, &device->envelope_room, bytes) &&
           (platform_device_crossed_into(device->envelope, envelope, bytes));
}

void rank_match_close(RankMatchDevice *device)
{
    platform_device_given(device->matched, platform_place_g_program_owner);
    platform_device_given(device->order, platform_place_g_program_owner);
    platform_device_given(device->out, platform_place_g_program_owner);
    platform_device_given(device->index, platform_place_g_program_owner);
    platform_device_given(device->peaks, platform_place_g_program_owner);
    platform_device_given(device->atom_first, platform_place_g_program_owner);
    platform_device_given(device->lane_first, platform_place_g_program_owner);
    platform_device_given(device->reference, platform_place_g_program_owner);
    platform_device_given(device->query, platform_place_g_program_owner);
    platform_device_given(device->envelope, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
}

int rank_match_sized(RankMatchDevice *device, unsigned long long query_peaks_max, unsigned int peak_limbs,
                     unsigned int out_limbs)
{
    // A chunk's reference peaks, its spectra and its retained lanes each number its lanes at max. Each cell takes its
    // bound here once for the stage, and no chunk grows a cell
    const embed_word lanes = (embed_word)RANK_CHUNK_LANES;
    return rank_device_taken((void **)&device->query, &device->query_room,
                             ((embed_word)query_peaks_max * peak_limbs * EMBED_SIZEOF(unsigned int)) + 4u) &&
           rank_device_taken((void **)&device->reference, &device->reference_room,
                             (lanes * peak_limbs * EMBED_SIZEOF(unsigned int)) + 4u) &&
           rank_device_taken((void **)&device->lane_first, &device->lane_first_room,
                             (lanes + 1u) * EMBED_SIZEOF(unsigned long long)) &&
           rank_device_taken((void **)&device->atom_first, &device->atom_first_room,
                             lanes * EMBED_SIZEOF(unsigned int)) &&
           rank_device_taken((void **)&device->peaks, &device->peaks_room, lanes * EMBED_SIZEOF(unsigned int)) &&
           rank_device_taken((void **)&device->index, &device->index_room, 3u * lanes * EMBED_SIZEOF(unsigned int)) &&
           rank_device_taken((void **)&device->out, &device->out_room,
                             lanes * out_limbs * EMBED_SIZEOF(unsigned int)) &&
           rank_device_taken((void **)&device->order, &device->order_room, lanes * EMBED_SIZEOF(unsigned int)) &&
           rank_device_taken((void **)&device->matched, &device->matched_room,
                             lanes * out_limbs * EMBED_SIZEOF(unsigned int));
}

int rank_match_query(RankMatchDevice *device, const unsigned int *atoms, embed_word limbs)
{
    const embed_word bytes = limbs * EMBED_SIZEOF(unsigned int);
    return rank_device_taken((void **)&device->query, &device->query_room, bytes + 4u) &&
           (platform_device_crossed_into(device->query, atoms, bytes));
}

int rank_match_chunk(SimResults *results, RankMatchDevice *device, const RankMatchChunk *chunk,
                     unsigned int *matched_lanes, unsigned int *matched_records, unsigned long long *matched_count,
                     unsigned long long *microseconds)
{
    const RankMachine *const machine = chunk->machine;
    const unsigned int out_limbs = machine->layout.out_limbs;
    const unsigned long long lanes = chunk->lanes;
    const embed_word reference_bytes =
        (embed_word)(chunk->reference_peaks * machine->limbs[1]) * EMBED_SIZEOF(unsigned int);
    const embed_word spectra = chunk->spectra;
    // each cell holds the chunk where the chunk keeps to RANK_CHUNK_LANES, and the check refuses any other
    int ok =
        (lanes <= RANK_CHUNK_LANES) &&
        rank_device_taken((void **)&device->reference, &device->reference_room, reference_bytes + 4u) &&
        rank_device_taken((void **)&device->lane_first, &device->lane_first_room,
                          (spectra + 1u) * EMBED_SIZEOF(unsigned long long)) &&
        rank_device_taken((void **)&device->atom_first, &device->atom_first_room,
                          spectra * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device->peaks, &device->peaks_room, spectra * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device->index, &device->index_room,
                          (embed_word)(3ULL * lanes) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device->out, &device->out_room,
                          (embed_word)(lanes * out_limbs) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device->order, &device->order_room,
                          (embed_word)lanes * EMBED_SIZEOF(unsigned int)) &&
        (platform_device_crossed_into(device->reference, chunk->reference_atoms, reference_bytes)) &&
        (platform_device_crossed_into(device->lane_first, chunk->lane_first,
                                      (spectra + 1u) * EMBED_SIZEOF(unsigned long long))) &&
        (platform_device_crossed_into(device->atom_first, chunk->atom_first, spectra * EMBED_SIZEOF(unsigned int))) &&
        (platform_device_crossed_into(device->peaks, chunk->peaks, spectra * EMBED_SIZEOF(unsigned int)));
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long started = engine_clock_microseconds();
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(rank_match_index_kernel, rank_match_blocks(lanes), RANK_MATCH_THREADS, 0u,
                               device->lane_first, device->atom_first, device->peaks, (unsigned int)spectra, lanes,
                               chunk->mode, device->index);
        ok = platform_device_waited();
    }
    if (ok)
    {
        // the query member starts at the chunk's first query peak, and the index counts the chunk's peaks from it
        const CycleRecordRunRequest run = {
            machine->record,
            {device->query + (chunk->query_first * machine->limbs[0]), device->reference, device->envelope},
            {chunk->query_peaks, chunk->reference_peaks, chunk->envelopes},
            device->index,
            lanes,
            device->out,
            &error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
    }
    // The retained lanes' count, then the lanes in order of their retained output, each run of equal outputs in lane
    // order. The last `matched` of the order are the retained lanes, least first
    unsigned int sums[2] = {0u, 0u};
    if (ok)
    {
        const CycleRecordSumRequest count = {device->out,         lanes, lanes, out_limbs, chunk->matched.offset,
                                             chunk->matched.bits, 2u,    sums,  &error};
        ok = cycle_record_sum(&count) != CYCLE_ERROR;
    }
    const unsigned long long retained = ok ? (((unsigned long long)sums[1] << 32u) | sums[0]) : 0ULL;
    *matched_count = retained;
    if (ok && (retained != 0ULL))
    {
        const CycleRecordSortRequest sort = {
            device->out, lanes, lanes, out_limbs, chunk->matched.offset, chunk->matched.bits, device->order, &error};
        ok = (cycle_record_sort(&sort) != CYCLE_ERROR) &&
             rank_device_taken((void **)&device->matched, &device->matched_room,
                               (embed_word)(retained * out_limbs) * EMBED_SIZEOF(unsigned int));
        const unsigned int *const tail = device->order + (lanes - retained);
        if (ok)
        {
            PLATFORM_DEVICE_LAUNCH(rank_match_gather_kernel, rank_match_blocks(retained * out_limbs),
                                   RANK_MATCH_THREADS, 0u, device->out, out_limbs, tail, retained, device->matched);
            ok =
                (platform_device_waited()) &&
                (platform_device_crossed_out(matched_lanes, tail, (embed_word)retained * EMBED_SIZEOF(unsigned int))) &&
                (platform_device_crossed_out(matched_records, device->matched,
                                             (embed_word)(retained * out_limbs) * EMBED_SIZEOF(unsigned int)));
        }
    }
    *microseconds += engine_clock_microseconds() - started;
    if (!ok)
    {
        rank_error_line(results, "  the match's chunk errored", &error);
    }
    return ok;
}
