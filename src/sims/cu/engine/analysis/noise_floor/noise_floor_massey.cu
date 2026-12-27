// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_floor_massey.cu: bits, Massey, the mock and the transfer kernel
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "noise_floor_internal.h"

static inline EMBED_HOST_DEVICE unsigned int floor_bit(const FloorStream *stream, unsigned int at)
{
    // a bit is 0 or 1
    return (unsigned int)((stream->word[at / 64u] >> (at % 64u)) & 1ULL);
}

static inline EMBED_HOST_DEVICE void floor_flip(FloorStream *stream, unsigned int at)
{
    stream->word[at / 64u] ^= 1ULL << (at % 64u);
}

static inline EMBED_HOST_DEVICE void floor_shifted_add(FloorStream *into, const FloorStream *from, unsigned int shift)
{
    for (unsigned int at = 0u; (at + shift) < FLOOR_STREAM_BITS; at += 1u)
    {
        if (floor_bit(from, at) != 0u)
        {
            floor_flip(into, at + shift);
        }
    }
}

PLATFORM_DEVICE_KERNEL(floor_massey_kernel, const FloorStream *streams, unsigned int count, unsigned int *lengths,
                       unsigned int *regenerated)
#if defined(__CUDACC__)
{
    const unsigned int index = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (index >= count)
    {
        return;
    }
    const FloorStream *const bits = &streams[index];
    FloorStream connection;
    FloorStream before;
    FloorStream saved;
    for (unsigned int word = 0u; word < FLOOR_STREAM_WORDS; word += 1u)
    {
        connection.word[word] = 0ULL;
        before.word[word] = 0ULL;
    }
    connection.word[0] = 1ULL;
    before.word[0] = 1ULL;
    unsigned int length = 0u;
    unsigned int gap = 1u;
    for (unsigned int at = 0u; at < FLOOR_STREAM_BITS; at += 1u)
    {
        unsigned int discrepancy = floor_bit(bits, at);
        for (unsigned int tap = 1u; tap <= length; tap += 1u)
        {
            discrepancy ^= floor_bit(&connection, tap) & floor_bit(bits, at - tap);
        }
        if (discrepancy == 0u)
        {
            gap += 1u;
        }
        else if ((2u * length) <= at)
        {
            saved = connection;
            floor_shifted_add(&connection, &before, gap);
            length = at + 1u - length;
            before = saved;
            gap = 1u;
        }
        else
        {
            floor_shifted_add(&connection, &before, gap);
            gap += 1u;
        }
    }
    unsigned int matches = 1u;
    for (unsigned int at = length; at < FLOOR_STREAM_BITS; at += 1u)
    {
        unsigned int next = 0u;
        for (unsigned int tap = 1u; tap <= length; tap += 1u)
        {
            next ^= floor_bit(&connection, tap) & floor_bit(bits, at - tap);
        }
        matches &= (next == floor_bit(bits, at)) ? 1u : 0u;
    }
    lengths[index] = length;
    regenerated[index] = matches;
}
#endif

unsigned long long floor_massey_bytes(unsigned int count)
{
    return platform_cell_bytes(count * EMBED_SIZEOF(FloorStream)) +
           (2ULL * platform_cell_bytes(count * EMBED_SIZEOF(unsigned int)));
}

unsigned int floor_plane_streams(unsigned long long lanes_count)
{
    // the lane count over a stream's bits is far below 2^32 here
    return (unsigned int)(lanes_count / FLOOR_STREAM_BITS) * FLOOR_PLANES;
}

static int floor_massey(SimResults *results, const FloorStream *streams, unsigned int count, unsigned int *lengths,
                        unsigned int *regenerated)
{
    FloorStream *device_streams = EMBED_NULL;
    unsigned int *device_lengths = EMBED_NULL;
    unsigned int *device_regenerated = EMBED_NULL;
    int ok = sim_status_check(results,
                              !platform_device_room_taken(count * EMBED_SIZEOF(FloorStream),
                                                          platform_place_g_program_owner, 1, (void **)&device_streams),
                              "massey: streams");
    ok =
        ok && sim_status_check(results,
                               !platform_device_room_taken(count * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, 1, (void **)&device_lengths),
                               "massey: lengths");
    ok = ok &&
         sim_status_check(results,
                          !platform_device_room_taken(count * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&device_regenerated),
                          "massey: regenerated");
    ok = ok && sim_status_check(
                   results, !platform_device_crossed_into(device_streams, streams, count * EMBED_SIZEOF(FloorStream)),
                   "massey: upload");
    if (ok)
    {
        // the stream count is far below 2^31
        const unsigned int blocks = (unsigned int)sim_launch_blocks(count, FLOOR_THREADS);
        PLATFORM_DEVICE_LAUNCH(floor_massey_kernel, blocks, (unsigned int)FLOOR_THREADS, 0u, device_streams, count,
                               device_lengths, device_regenerated);
        ok = sim_status_check(results, !platform_device_waited(), "massey: launch");
        ok = ok && sim_status_check(results, !platform_device_waited(), "massey: run");
    }
    ok = ok && sim_status_check(
                   results, !platform_device_crossed_out(lengths, device_lengths, count * EMBED_SIZEOF(unsigned int)),
                   "massey: lengths read");
    ok = ok &&
         sim_status_check(
             results, !platform_device_crossed_out(regenerated, device_regenerated, count * EMBED_SIZEOF(unsigned int)),
             "massey: regenerated read");
    platform_device_given(device_regenerated, platform_place_g_program_owner);
    platform_device_given(device_lengths, platform_place_g_program_owner);
    platform_device_given(device_streams, platform_place_g_program_owner);
    return ok;
}

static void floor_seeded_stream(FloorStream *stream, unsigned int degree, unsigned long long key,
                                unsigned long long index)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    const unsigned long long range = (degree == 64u) ? 0xFFFFFFFFFFFFFFFFULL : ((1ULL << degree) - 1ULL);
    const unsigned long long taps = (sim_draw(key, (index * 4ULL) + 0ULL) & range) | (1ULL << (degree - 1u));
    unsigned long long state = sim_draw(key, (index * 4ULL) + 1ULL) & range;
    state = (state == 0ULL) ? 1ULL : state;
    for (unsigned int at = 0u; at < FLOOR_STREAM_BITS; at += 1u)
    {
        if (at < degree)
        {
            if (((state >> at) & 1ULL) != 0ULL)
            {
                floor_flip(stream, at);
            }
            continue;
        }
        unsigned int next = 0u;
        for (unsigned int tap = 1u; tap <= degree; tap += 1u)
        {
            // one tap bit, 0 or 1
            next ^= (unsigned int)((taps >> (tap - 1u)) & 1ULL) & floor_bit(stream, at - tap);
        }
        if (next != 0u)
        {
            floor_flip(stream, at);
        }
    }
}

void floor_mock(SimResults *results, FloorStream *streams, unsigned int *lengths, unsigned int *regenerated)
{
    unsigned int degree[FLOOR_STREAMS];
    for (unsigned int index = 0u; index < FLOOR_STREAMS; index += 1u)
    {
        // the draw is below the degree span, far under 2^32
        degree[index] = FLOOR_DEGREE_LEAST +
                        (unsigned int)sim_draw_below(FLOOR_KEY, index, (FLOOR_DEGREE_MAX - FLOOR_DEGREE_LEAST) + 1u);
        floor_seeded_stream(&streams[index], degree[index], FLOOR_KEY ^ 0x5EEDULL, index);
    }
    if (floor_massey(results, streams, FLOOR_STREAMS, lengths, regenerated) == 0)
    {
        return;
    }
    unsigned long long within = 0ULL;
    unsigned long long rebuilt = 0ULL;
    unsigned long long description = 0ULL;
    for (unsigned int index = 0u; index < FLOOR_STREAMS; index += 1u)
    {
        within += (lengths[index] <= degree[index]) ? 1ULL : 0ULL;
        rebuilt += regenerated[index];
        description += 2ULL * lengths[index];
    }
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  the Kolmogorov mock: ");
    mmgr_line_decimal(line, FLOOR_STREAMS, 1u);
    mmgr_line_put(line, " streams of ");
    mmgr_line_decimal(line, FLOOR_STREAM_BITS, 1u);
    mmgr_line_put(line, " bits, each from a linear generator of degree ");
    mmgr_line_decimal(line, FLOOR_DEGREE_LEAST, 1u);
    mmgr_line_put(line, " to ");
    mmgr_line_decimal(line, FLOOR_DEGREE_MAX, 1u);
    mmgr_line_put(line, " and a drawn seed\n    Berlekamp-Massey: complexity within the degree on ");
    mmgr_line_decimal(line, within, 1u);
    mmgr_line_put(line, ", the whole stream regenerated from its first L bits on ");
    mmgr_line_decimal(line, rebuilt, 1u);
    mmgr_line_put(line, "\n    the streams' description, 2L bits each: ");
    mmgr_line_decimal(line, description, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, (unsigned long long)FLOOR_STREAMS * FLOOR_STREAM_BITS, 1u);
    mmgr_line_put(line, " bits (");
    sim_fraction_print(line, description * 100ULL, (unsigned long long)FLOOR_STREAMS * FLOOR_STREAM_BITS, 2u);
    mmgr_line_put(line, "%)\n");
    sim_check(results, within == FLOOR_STREAMS, "every seeded stream's complexity lies within its degree");
    sim_check(results, rebuilt == FLOOR_STREAMS, "every seeded stream regenerates from its recovered seed");
}

void floor_random(SimResults *results, FloorStream *streams, unsigned int *lengths, unsigned int *regenerated)
{
    for (unsigned int index = 0u; index < FLOOR_STREAMS; index += 1u)
    {
        for (unsigned int word = 0u; word < FLOOR_STREAM_WORDS; word += 1u)
        {
            streams[index].word[word] = sim_draw(FLOOR_KEY ^ 0xD1CEULL, (index * FLOOR_STREAM_WORDS) + word);
        }
    }
    if (floor_massey(results, streams, FLOOR_STREAMS, lengths, regenerated) == 0)
    {
        return;
    }
    unsigned int least = FLOOR_STREAM_BITS;
    unsigned int max = 0u;
    for (unsigned int index = 0u; index < FLOOR_STREAMS; index += 1u)
    {
        least = (lengths[index] < least) ? lengths[index] : least;
        max = (lengths[index] > max) ? lengths[index] : max;
    }
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  keyed draws, the same count: complexity from ");
    mmgr_line_decimal(line, least, 1u);
    mmgr_line_put(line, " to ");
    mmgr_line_decimal(line, max, 1u);
    mmgr_line_put(line, " against n/2 = ");
    mmgr_line_decimal(line, FLOOR_STREAM_BITS / 2u, 1u);
    mmgr_line_ch(line, '\n');
    sim_check(results,
              ((least + FLOOR_RANDOM_RANGE) >= (FLOOR_STREAM_BITS / 2u)) &&
                  (max <= ((FLOOR_STREAM_BITS / 2u) + FLOOR_RANDOM_RANGE)),
              "every keyed stream's complexity lies within 16 of n/2");
}

void floor_planes(SimResults *results, const unsigned short *lanes, unsigned long long lanes_count)
{
    const unsigned int count = floor_plane_streams(lanes_count);
    const unsigned int per_plane = count / FLOOR_PLANES;
    FloorStream *const streams = (FloorStream *)platform_cell_cleared(
        (unsigned long long)(count), (unsigned long long)(EMBED_SIZEOF(FloorStream)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const lengths =
        (unsigned int *)platform_cell_taken((unsigned long long)(count * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const regenerated =
        (unsigned int *)platform_cell_taken((unsigned long long)(count * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = (streams != EMBED_NULL) && (lengths != EMBED_NULL) && (regenerated != EMBED_NULL);
    sim_check(results, ok, "plane buffers");
    if (ok)
    {
        for (unsigned int plane = 0u; plane < FLOOR_PLANES; plane += 1u)
        {
            for (unsigned int stream = 0u; stream < per_plane; stream += 1u)
            {
                FloorStream *const into = &streams[(plane * per_plane) + stream];
                for (unsigned int at = 0u; at < FLOOR_STREAM_BITS; at += 1u)
                {
                    if (((lanes[((unsigned long long)stream * FLOOR_STREAM_BITS) + at] >> plane) & 1u) != 0u)
                    {
                        floor_flip(into, at);
                    }
                }
            }
        }
    }
    if (ok && (floor_massey(results, streams, count, lengths, regenerated) != 0))
    {
        VerbaLinea *const line = &results->line;
        mmgr_line_put(line, "  the camera lattice's bit planes, ");
        mmgr_line_decimal(line, per_plane, 1u);
        mmgr_line_put(line, " streams of ");
        mmgr_line_decimal(line, FLOOR_STREAM_BITS, 1u);
        mmgr_line_put(line, " consecutive lanes a plane\n    plane  mean complexity / n   streams read as random (at "
                            "least n/2 - 16)\n");
        unsigned long long random_low_planes = 0ULL;
        for (unsigned int plane = 0u; plane < FLOOR_PLANES; plane += 1u)
        {
            unsigned long long total = 0ULL;
            unsigned long long random = 0ULL;
            for (unsigned int stream = 0u; stream < per_plane; stream += 1u)
            {
                const unsigned int length = lengths[(plane * per_plane) + stream];
                total += length;
                random += ((length + FLOOR_RANDOM_RANGE) >= (FLOOR_STREAM_BITS / 2u)) ? 1ULL : 0ULL;
            }
            mmgr_line_put(line, "    ");
            mmgr_line_decimal_columns(line, plane, 5u);
            mmgr_line_put(line, "  ");
            sim_fraction_print(line, total, (unsigned long long)per_plane * FLOOR_STREAM_BITS, 4u);
            mmgr_line_put(line, "              ");
            mmgr_line_decimal(line, random, 1u);
            mmgr_line_put(line, " of ");
            mmgr_line_decimal(line, per_plane, 1u);
            mmgr_line_ch(line, '\n');
            random_low_planes += ((plane == 0u) && (random == per_plane)) ? 1ULL : 0ULL;
        }
        sim_check(results, random_low_planes == 1ULL, "the lowest bit plane reads as random on every stream");
    }
    platform_cell_released(regenerated, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(lengths, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(streams, (unsigned int)platform_place_g_program_owner);
}

PLATFORM_DEVICE_KERNEL(floor_transfer_kernel, unsigned short *lanes, const unsigned int *signal,
                       unsigned long long frames, unsigned long long voxels, unsigned long long columns,
                       FloorBins truth, FloorBins level, FloorBins coherent, FloorCoherence *coherence)
#if defined(__CUDACC__)
{
    const unsigned long long index = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (index >= ((frames - 1ULL) * voxels))
    {
        return;
    }
    const unsigned long long later = index + voxels;
    // two u16 lanes differ by less than 2^16 in magnitude
    const long long difference = (long long)lanes[later] - (long long)lanes[index];
    // the square of a difference below 2^16 in magnitude is below 2^32
    const unsigned long long square = (unsigned long long)(difference * difference);
    const unsigned long long sum = (unsigned long long)lanes[later] + (unsigned long long)lanes[index];
    const int ok = signal[later] == signal[index];
    atomicAdd(&coherence->pairs, 1ULL);
    if (ok)
    {
        atomicAdd(&truth.count[signal[index]], 1ULL);
        atomicAdd(&truth.total[signal[index]], square);
    }
    atomicAdd(&level.count[sum], 1ULL);
    atomicAdd(&level.total[sum], square);
    if (((index % voxels) % columns) + 1ULL >= columns)
    {
        return;
    }
    // the neighbor's difference, like this one, is below 2^16 in magnitude
    const long long beside = (long long)lanes[later + 1ULL] - (long long)lanes[index + 1ULL];
    const long long across = difference - beside;
    const unsigned long long quad =
        sum + (unsigned long long)lanes[later + 1ULL] + (unsigned long long)lanes[index + 1ULL];
    // the square of a difference of two differences is below 2^34
    atomicAdd(&coherent.count[quad], 1ULL);
    atomicAdd(&coherent.total[quad], (unsigned long long)(across * across));
    // a product of two differences is below 2^32 in magnitude; added modulo 2^64 it preserves its sign in the total
    const unsigned long long product = (unsigned long long)(difference * beside);
    // a square of a difference is non-negative
    const unsigned long long beside_square = (unsigned long long)(beside * beside);
    atomicAdd(&coherence->neighbor_product_all, product);
    atomicAdd(&coherence->square_here_all, square);
    atomicAdd(&coherence->square_beside_all, beside_square);
    if (ok && (signal[later + 1ULL] == signal[index + 1ULL]))
    {
        atomicAdd(&coherence->both_static, 1ULL);
        atomicAdd(&coherence->neighbor_product, product);
        atomicAdd(&coherence->square_here, square);
        atomicAdd(&coherence->square_beside, beside_square);
    }
}
#endif
