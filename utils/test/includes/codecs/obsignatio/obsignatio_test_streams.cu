// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_test_streams.cu: lanes and bit streams
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "obsignatio_test_internal.h"

#if (defined(__CUDACC__))
static int test_lanes_host(const unsigned char *lane_bytes, const unsigned long long *extent, unsigned char *nodes)
{
    unsigned char keys[OBSIGNATIO_EXTENT_AXES][OBSIGNATIO_KEY_BYTES];
    const ObsignatioLevel levels[OBSIGNATIO_EXTENT_AXES] = {OBSIGNATIO_LEVEL_ROW, OBSIGNATIO_LEVEL_PLANE,
                                                            OBSIGNATIO_LEVEL_VOLUME, OBSIGNATIO_LEVEL_LANES};
    for (unsigned int level = 0u; level < OBSIGNATIO_EXTENT_AXES; level += 1u)
    {
        const char *const context = obsignatio_level_context(levels[level]);
        // the context's chars are hashed as the unsigned bytes they are stored as
        if (test_signum((const unsigned char *)context,
                        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = context, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                        EMBED_NULL, OBSIGNATIO_MODE_CONTEXT, keys[level], OBSIGNATIO_KEY_BYTES) != 0L)
        {
            return 0;
        }
    }
    const unsigned long long counts[OBSIGNATIO_EXTENT_AXES] = {extent[0] * extent[1] * extent[2], extent[0] * extent[1],
                                                               extent[0], 1ULL};
    const unsigned long long lengths[OBSIGNATIO_EXTENT_AXES] = {
        extent[3] * EMBED_SIZEOF(unsigned short), extent[2] * OBSIGNATIO_SIGNUM_BYTES,
        extent[1] * OBSIGNATIO_SIGNUM_BYTES, extent[0] * OBSIGNATIO_SIGNUM_BYTES};
    const unsigned char *from = lane_bytes;
    unsigned char *to = nodes;
    for (unsigned int level = 0u; level < OBSIGNATIO_EXTENT_AXES; level += 1u)
    {
        for (unsigned long long node = 0ULL; node < counts[level]; node += 1ULL)
        {
            if (test_signum(&from[node * lengths[level]], lengths[level], keys[level], OBSIGNATIO_MODE_KEYED,
                            &to[node * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES) != 0L)
            {
                return 0;
            }
        }
        from = to;
        to = &to[counts[level] * OBSIGNATIO_SIGNUM_BYTES];
    }
    return 1;
}

static long test_lanes_device(const unsigned short *device_lanes, const unsigned long long *extent,
                              unsigned char *device_nodes)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioLanesRequest request = {device_lanes, extent, device_nodes, &error};
    return obsignatio_lanes(&request);
}

void test_lanes_reference(TestResults *results)
{
    const unsigned long long extents[][OBSIGNATIO_EXTENT_AXES] = {
        {1ULL, 1ULL, 1ULL, 1ULL},    {1ULL, 1ULL, 1ULL, 512ULL},   {2ULL, 3ULL, 5ULL, 511ULL},
        {3ULL, 2ULL, 33ULL, 513ULL}, {2ULL, 33ULL, 3ULL, 1025ULL}, {33ULL, 1ULL, 2ULL, 7ULL},
        {1ULL, 65ULL, 1ULL, 3ULL}};
    for (unsigned int extent_index = 0u;
         extent_index < (unsigned int)(EMBED_SIZEOF(extents) / EMBED_SIZEOF(extents[0])); extent_index += 1u)
    {
        const unsigned long long *const extent = extents[extent_index];
        const unsigned long long lanes = extent[0] * extent[1] * extent[2] * extent[3];
        const unsigned long long bytes = lanes * EMBED_SIZEOF(unsigned short);
        const unsigned long long nodes = obsignatio_lanes_nodes(extent);
        const unsigned long long node_bytes = nodes * OBSIGNATIO_SIGNUM_BYTES;
        unsigned char *const lane_bytes = (unsigned char *)platform_cell_taken(
            (embed_word)bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *const host = (unsigned char *)platform_cell_taken(
            (embed_word)node_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *const device = (unsigned char *)platform_cell_taken(
            (embed_word)node_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned short *device_lanes = EMBED_NULL;
        unsigned char *device_nodes = EMBED_NULL;
        int ready = (lane_bytes != EMBED_NULL) && (host != EMBED_NULL) && (device != EMBED_NULL) && (nodes != 0ULL);
        for (unsigned long long byte = 0ULL; ready && (byte < bytes); byte += 1ULL)
        {
            // a byte index taken modulo 251 lies below 256
            lane_bytes[byte] = (unsigned char)(byte % TEST_PATTERN_PERIOD);
        }
        ready = ready &&
                (platform_device_room_taken((embed_word)bytes, platform_place_g_program_owner, 1,
                                            (void **)&device_lanes)) &&
                (platform_device_room_taken((embed_word)node_bytes, platform_place_g_program_owner, 1,
                                            (void **)&device_nodes)) &&
                (platform_device_crossed_into(device_lanes, lane_bytes, (embed_word)bytes)) &&
                (test_lanes_device(device_lanes, extent, device_nodes) == 0L) &&
                (platform_device_crossed_out(device, device_nodes, (embed_word)node_bytes)) &&
                test_lanes_host(lane_bytes, extent, host);
        test_count(results, ready && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host, .other = device,
                                                 .bytes = (embed_word)node_bytes) == 0));
        platform_device_given(device_nodes, platform_place_g_program_owner);
        platform_device_given(device_lanes, platform_place_g_program_owner);
        platform_cell_released(device, platform_place_g_program_owner);
        platform_cell_released(host, platform_place_g_program_owner);
        platform_cell_released(lane_bytes, platform_place_g_program_owner);
    }
}

void test_lanes_locality(TestResults *results)
{
    const unsigned long long extent[OBSIGNATIO_EXTENT_AXES] = {2ULL, 3ULL, 3ULL, 513ULL};
    const unsigned long long lanes = extent[0] * extent[1] * extent[2] * extent[3];
    const unsigned long long rows = extent[0] * extent[1] * extent[2];
    const unsigned long long planes = extent[0] * extent[1];
    const unsigned long long nodes = obsignatio_lanes_nodes(extent);
    const embed_word node_bytes = (embed_word)(nodes * OBSIGNATIO_SIGNUM_BYTES);
    unsigned short *const host_lanes = (unsigned short *)platform_cell_taken(
        (embed_word)lanes * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const base =
        (unsigned char *)platform_cell_taken(node_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const flipped =
        (unsigned char *)platform_cell_taken(node_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned char *device_nodes = EMBED_NULL;
    int ready = (host_lanes != EMBED_NULL) && (base != EMBED_NULL) && (flipped != EMBED_NULL);
    for (unsigned long long lane = 0ULL; ready && (lane < lanes); lane += 1ULL)
    {
        // a value taken modulo 65536 fits an unsigned short
        host_lanes[lane] = (unsigned short)((lane * TEST_PATTERN_PERIOD) % 65536ULL);
    }
    ready =
        ready &&
        (platform_device_room_taken((embed_word)lanes * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, 1,
                                    (void **)&device_lanes)) &&
        (platform_device_room_taken(node_bytes, platform_place_g_program_owner, 1, (void **)&device_nodes)) &&
        (platform_device_crossed_into(device_lanes, host_lanes, (embed_word)lanes * EMBED_SIZEOF(unsigned short))) &&
        (test_lanes_device(device_lanes, extent, device_nodes) == 0L) &&
        (platform_device_crossed_out(base, device_nodes, node_bytes));
    for (unsigned long long lane = 0ULL; lane < lanes; lane += 1ULL)
    {
        // a bit index below 16 selects one bit of a lane, and the XOR stays below 65536
        const unsigned short changed = (unsigned short)(host_lanes[lane] ^ (1u << (unsigned int)(lane % 16ULL)));
        const int ran = ready && (platform_device_crossed_into(&device_lanes[lane], &changed, EMBED_SIZEOF(changed))) &&
                        (test_lanes_device(device_lanes, extent, device_nodes) == 0L) &&
                        (platform_device_crossed_out(flipped, device_nodes, node_bytes)) &&
                        (platform_device_crossed_into(&device_lanes[lane], &host_lanes[lane], EMBED_SIZEOF(changed)));
        const unsigned long long row = lane / extent[3];
        const unsigned long long plane = row / extent[2];
        const unsigned long long volume = plane / extent[1];
        const unsigned long long path[OBSIGNATIO_EXTENT_AXES] = {row, rows + plane, rows + planes + volume,
                                                                 nodes - 1ULL};
        int local = ran;
        for (unsigned long long node = 0ULL; ran && (node < nodes); node += 1ULL)
        {
            const int on_path = (node == path[0]) || (node == path[1]) || (node == path[2]) || (node == path[3]);
            const int differs =
                EMBED_CALL(memor.cmp, MemoriaCfg, .src = &base[node * OBSIGNATIO_SIGNUM_BYTES],
                           .other = &flipped[node * OBSIGNATIO_SIGNUM_BYTES], .bytes = OBSIGNATIO_SIGNUM_BYTES) != 0;
            local = local && (on_path == differs);
        }
        test_count(results, local);
    }
    platform_device_given(device_nodes, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(flipped, platform_place_g_program_owner);
    platform_cell_released(base, platform_place_g_program_owner);
    platform_cell_released(host_lanes, platform_place_g_program_owner);
}

void test_lanes_closed(TestResults *results)
{
    const unsigned long long extent[OBSIGNATIO_EXTENT_AXES] = {1ULL, 1ULL, 1ULL, 2ULL};
    const unsigned long long zero_axes[OBSIGNATIO_EXTENT_AXES][OBSIGNATIO_EXTENT_AXES] = {
        {0ULL, 1ULL, 1ULL, 2ULL}, {1ULL, 0ULL, 1ULL, 2ULL}, {1ULL, 1ULL, 0ULL, 2ULL}, {1ULL, 1ULL, 1ULL, 0ULL}};
    unsigned short *device_lanes = EMBED_NULL;
    unsigned char *device_nodes = EMBED_NULL;
    unsigned char before[OBSIGNATIO_SIGNUM_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = before, .bytes = EMBED_SIZEOF(before), .val = 0xA5);
    const int ready = (platform_device_room_taken(2u * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, 1,
                                                  (void **)&device_lanes)) &&
                      (platform_device_room_taken(OBSIGNATIO_SIGNUM_BYTES, platform_place_g_program_owner, 1,
                                                  (void **)&device_nodes)) &&
                      (platform_device_filled(device_lanes, (unsigned char)(0), 2u * EMBED_SIZEOF(unsigned short))) &&
                      (platform_device_crossed_into(device_nodes, before, EMBED_SIZEOF(before)));
    EngineError error;
    const ObsignatioLanesRequest cases[] = {
        {device_lanes, zero_axes[0], device_nodes, &error}, {device_lanes, zero_axes[1], device_nodes, &error},
        {device_lanes, zero_axes[2], device_nodes, &error}, {device_lanes, zero_axes[3], device_nodes, &error},
        {EMBED_NULL, extent, device_nodes, &error},         {device_lanes, EMBED_NULL, device_nodes, &error},
        {device_lanes, extent, EMBED_NULL, &error}};
    for (unsigned int index = 0u; index < (unsigned int)(EMBED_SIZEOF(cases) / EMBED_SIZEOF(cases[0])); index += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const long status = obsignatio_lanes(&cases[index]);
        unsigned char after[OBSIGNATIO_SIGNUM_BYTES];
        const int read = platform_device_crossed_out(after, device_nodes, EMBED_SIZEOF(after));
        test_count(results, ready && (status == OBSIGNATIO_ERROR) && read &&
                                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = after, .other = before,
                                            .bytes = EMBED_SIZEOF(after)) == 0) &&
                                (error.type == ENGINE_ERROR_REQUEST) && (error.module == ENGINE_MODULE_OBSIGNATIO));
    }
    const ObsignatioLanesRequest unfinished = {device_lanes, extent, device_nodes, EMBED_NULL};
    test_count(results, obsignatio_lanes(&unfinished) == OBSIGNATIO_ERROR);
    test_count(results, obsignatio_lanes(EMBED_NULL) == OBSIGNATIO_ERROR);
    test_count(results, (obsignatio_lanes_nodes(EMBED_NULL) == 0ULL) &&
                            (obsignatio_lanes_nodes(zero_axes[3]) == 0ULL) && (obsignatio_lanes_nodes(extent) == 4ULL));
    platform_device_given(device_nodes, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
}

#define TEST_LENGTH_BYTES 8ULL

#define TEST_CHUNK_BITS ((1024ULL - TEST_LENGTH_BYTES) * 8ULL)

static void test_bit_stream_release(TestBitStream *stream)
{
    platform_cell_released(stream->limbs, platform_place_g_program_owner);
    platform_cell_released(stream->offsets, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
}

static int test_bit_stream_make(TestBitStream *stream)
{
    const unsigned long long lengths[] = {0ULL,
                                          1ULL,
                                          7ULL,
                                          8ULL,
                                          9ULL,
                                          31ULL,
                                          32ULL,
                                          33ULL,
                                          63ULL,
                                          64ULL,
                                          65ULL,
                                          TEST_CHUNK_BITS - 1ULL,
                                          TEST_CHUNK_BITS,
                                          TEST_CHUNK_BITS + 1ULL,
                                          2ULL * TEST_CHUNK_BITS,
                                          (2ULL * TEST_CHUNK_BITS) + 1ULL};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    stream->messages = (unsigned long long)(EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0]));
    const unsigned long long first = 5ULL;
    unsigned long long end = first;
    for (unsigned long long message = 0ULL; message < stream->messages; message += 1ULL)
    {
        end += lengths[message];
    }
    stream->bits = end;
    stream->limb_count = (end + 31ULL) / 32ULL;
    // The limbs and the offsets last past this call until test_bit_stream_release. No call below the caller holds
    // that life: the persistent tier
    stream->limbs = (unsigned int *)platform_cell_cleared((embed_word)stream->limb_count, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    stream->offsets =
        (unsigned long long *)platform_cell_cleared((embed_word)stream->messages, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((stream->limbs == EMBED_NULL) || (stream->offsets == EMBED_NULL))
    {
        test_bit_stream_release(stream);
        return 0;
    }
    unsigned long long at = first;
    for (unsigned long long message = 0ULL; message < stream->messages; message += 1ULL)
    {
        stream->offsets[message] = at;
        at += lengths[message];
    }
    for (unsigned long long limb = 0ULL; limb < stream->limb_count; limb += 1ULL)
    {
        // a value taken modulo 2^32 fits an unsigned int
        stream->limbs[limb] = (unsigned int)((limb * 2654435761ULL) % 4294967296ULL);
    }
    return 1;
}

static int test_bits_host(const TestBitStream *stream, const unsigned char *key, unsigned int mode,
                          unsigned char *signa)
{
    for (unsigned long long message = 0ULL; message < stream->messages; message += 1ULL)
    {
        const unsigned long long end =
            ((message + 1ULL) < stream->messages) ? stream->offsets[message + 1ULL] : stream->bits;
        const unsigned long long length = end - stream->offsets[message];
        const unsigned long long count = TEST_LENGTH_BYTES + ((length + 7ULL) / 8ULL);
        unsigned char *const bytes = (unsigned char *)platform_cell_cleared(
            (embed_word)count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (bytes == EMBED_NULL)
        {
            return 0;
        }
        for (unsigned long long byte = 0ULL; byte < TEST_LENGTH_BYTES; byte += 1ULL)
        {
            // one byte of the length, shifted down and masked, fits an unsigned char
            bytes[byte] = (unsigned char)((length >> (8ULL * byte)) & 0xFFULL);
        }
        for (unsigned long long bit = 0ULL; bit < length; bit += 1ULL)
        {
            const unsigned long long place = stream->offsets[message] + bit;
            const unsigned int value = (stream->limbs[place / 32ULL] >> (place % 32ULL)) & 1u;
            // a single bit shifted below 8 fits an unsigned char
            bytes[TEST_LENGTH_BYTES + (bit / 8ULL)] |= (unsigned char)(value << (bit % 8ULL));
        }
        const long hashed =
            test_signum(bytes, count, key, mode, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
        platform_cell_released(bytes, platform_place_g_program_owner);
        if (hashed != 0L)
        {
            return 0;
        }
    }
    return 1;
}

static long test_bits_device(const unsigned int *device_limbs, const unsigned long long *device_offsets,
                             const TestBitStream *stream, const unsigned char *key, unsigned int mode,
                             unsigned char *device_signa)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioBitsRequest request = {device_limbs, device_offsets, stream->messages, stream->bits,
                                           key,          mode,           device_signa,     &error};
    return obsignatio_bits(&request);
}

static int test_bit_device_place(const TestBitStream *stream, TestBitDevice *device)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
    return (platform_device_room_taken((embed_word)stream->limb_count * EMBED_SIZEOF(unsigned int),
                                       platform_place_g_program_owner, 1, (void **)&device->limbs)) &&
           (platform_device_room_taken((embed_word)stream->messages * EMBED_SIZEOF(unsigned long long),
                                       platform_place_g_program_owner, 1, (void **)&device->offsets)) &&
           (platform_device_room_taken((embed_word)stream->messages * OBSIGNATIO_SIGNUM_BYTES,
                                       platform_place_g_program_owner, 1, (void **)&device->signa)) &&
           (platform_device_crossed_into(device->limbs, stream->limbs,
                                         (embed_word)stream->limb_count * EMBED_SIZEOF(unsigned int))) &&
           (platform_device_crossed_into(device->offsets, stream->offsets,
                                         (embed_word)stream->messages * EMBED_SIZEOF(unsigned long long)));
}

static void test_bit_device_release(TestBitDevice *device)
{
    platform_device_given(device->signa, platform_place_g_program_owner);
    platform_device_given(device->offsets, platform_place_g_program_owner);
    platform_device_given(device->limbs, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
}

void test_bits_reference(const TestVectors *vectors, TestResults *results)
{
    TestBitStream stream;
    TestBitDevice device;
    int ready = test_bit_stream_make(&stream) && test_bit_device_place(&stream, &device);
    const embed_word signa_bytes = (embed_word)(stream.messages * OBSIGNATIO_SIGNUM_BYTES);
    unsigned char *const host =
        ready
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    unsigned char *const read =
        ready
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    ready = ready && (host != EMBED_NULL) && (read != EMBED_NULL);
    const unsigned int modes[2] = {OBSIGNATIO_MODE_HASH, OBSIGNATIO_MODE_KEYED};
    for (unsigned int mode = 0u; mode < 2u; mode += 1u)
    {
        const unsigned char *const key = (modes[mode] == OBSIGNATIO_MODE_KEYED) ? vectors->key : EMBED_NULL;
        const int ran =
            ready && test_bits_host(&stream, key, modes[mode], host) &&
            (test_bits_device(device.limbs, device.offsets, &stream, key, modes[mode], device.signa) == 0L) &&
            (platform_device_crossed_out(read, device.signa, signa_bytes));
        for (unsigned long long message = 0ULL; message < stream.messages; message += 1ULL)
        {
            test_count(results,
                       ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &host[message * OBSIGNATIO_SIGNUM_BYTES],
                                          .other = &read[message * OBSIGNATIO_SIGNUM_BYTES],
                                          .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0));
        }
    }
    platform_cell_released(read, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    test_bit_device_release(&device);
    test_bit_stream_release(&stream);
}

void test_bits_locality(TestResults *results)
{
    TestBitStream stream;
    TestBitDevice device;
    int ready = test_bit_stream_make(&stream) && test_bit_device_place(&stream, &device);
    const embed_word signa_bytes = (embed_word)(stream.messages * OBSIGNATIO_SIGNUM_BYTES);
    unsigned char *const base =
        ready
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    unsigned char *const flipped =
        ready
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    ready = ready && (base != EMBED_NULL) && (flipped != EMBED_NULL) &&
            (test_bits_device(device.limbs, device.offsets, &stream, EMBED_NULL, OBSIGNATIO_MODE_HASH, device.signa) ==
             0L) &&
            (platform_device_crossed_out(base, device.signa, signa_bytes));
    for (unsigned long long bit = 0ULL; bit < (stream.limb_count * 32ULL); bit += 1ULL)
    {
        const unsigned int changed = stream.limbs[bit / 32ULL] ^ (1u << (bit % 32ULL));
        const int ran =
            ready && (platform_device_crossed_into(&device.limbs[bit / 32ULL], &changed, EMBED_SIZEOF(changed))) &&
            (test_bits_device(device.limbs, device.offsets, &stream, EMBED_NULL, OBSIGNATIO_MODE_HASH, device.signa) ==
             0L) &&
            (platform_device_crossed_out(flipped, device.signa, signa_bytes)) &&
            (platform_device_crossed_into(&device.limbs[bit / 32ULL], &stream.limbs[bit / 32ULL],
                                          EMBED_SIZEOF(changed)));
        int local = ran;
        for (unsigned long long message = 0ULL; ran && (message < stream.messages); message += 1ULL)
        {
            const unsigned long long end =
                ((message + 1ULL) < stream.messages) ? stream.offsets[message + 1ULL] : stream.bits;
            const int inside = (bit >= stream.offsets[message]) && (bit < end);
            const int differs =
                EMBED_CALL(memor.cmp, MemoriaCfg, .src = &base[message * OBSIGNATIO_SIGNUM_BYTES],
                           .other = &flipped[message * OBSIGNATIO_SIGNUM_BYTES], .bytes = OBSIGNATIO_SIGNUM_BYTES) != 0;
            local = local && (inside == differs);
        }
        test_count(results, local);
    }
    platform_cell_released(flipped, platform_place_g_program_owner);
    platform_cell_released(base, platform_place_g_program_owner);
    test_bit_device_release(&device);
    test_bit_stream_release(&stream);
}

void test_bits_closed(const TestVectors *vectors, TestResults *results)
{
    TestBitStream stream;
    TestBitDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    const int placed = test_bit_stream_make(&stream) && test_bit_device_place(&stream, &device);
    if (placed == 0)
    {
        test_count(results, 0);
        test_bit_device_release(&device);
        test_bit_stream_release(&stream);
        return;
    }
    const embed_word signa_bytes = (embed_word)(stream.messages * OBSIGNATIO_SIGNUM_BYTES);
    unsigned char *const before =
        placed
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    unsigned char *const after =
        placed
            ? (unsigned char *)platform_cell_taken(signa_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    unsigned long long *device_backward = EMBED_NULL;
    unsigned long long *const backward =
        placed
            ? (unsigned long long *)platform_cell_taken((embed_word)stream.messages * EMBED_SIZEOF(unsigned long long),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    int ready = placed && (before != EMBED_NULL) && (after != EMBED_NULL) && (backward != EMBED_NULL);
    if (ready)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = before, .bytes = signa_bytes, .val = 0xA5);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = backward, .src = stream.offsets,
                   .bytes = (embed_word)stream.messages * EMBED_SIZEOF(unsigned long long));
        backward[2] = backward[3] + 1ULL;
        ready = (platform_device_crossed_into(device.signa, before, signa_bytes)) &&
                (platform_device_room_taken((embed_word)stream.messages * EMBED_SIZEOF(unsigned long long),
                                            platform_place_g_program_owner, 1, (void **)&device_backward)) &&
                (platform_device_crossed_into(device_backward, backward,
                                              (embed_word)stream.messages * EMBED_SIZEOF(unsigned long long)));
    }
    EngineError error;
    const ObsignatioBitsRequest cases[] = {
        {device.limbs, device_backward, stream.messages, stream.bits, EMBED_NULL, OBSIGNATIO_MODE_HASH, device.signa,
         &error},
        {device.limbs, device.offsets, stream.messages, stream.offsets[stream.messages - 1ULL] - 1ULL, EMBED_NULL,
         OBSIGNATIO_MODE_HASH, device.signa, &error},
        {device.limbs, EMBED_NULL, stream.messages, stream.bits, EMBED_NULL, OBSIGNATIO_MODE_HASH, device.signa,
         &error},
        {device.limbs, device.offsets, stream.messages, stream.bits, EMBED_NULL, OBSIGNATIO_MODE_HASH, EMBED_NULL,
         &error},
        {EMBED_NULL, device.offsets, stream.messages, stream.bits, EMBED_NULL, OBSIGNATIO_MODE_HASH, device.signa,
         &error},
        {device.limbs, device.offsets, stream.messages, stream.bits, EMBED_NULL, OBSIGNATIO_MODE_KEYED, device.signa,
         &error},
        {device.limbs, device.offsets, stream.messages, stream.bits, vectors->key, OBSIGNATIO_MODE_HASH, device.signa,
         &error},
        {device.limbs, device.offsets, stream.messages, stream.bits, EMBED_NULL, 1u, device.signa, &error}};
    for (unsigned int index = 0u; index < (unsigned int)(EMBED_SIZEOF(cases) / EMBED_SIZEOF(cases[0])); index += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const long status = obsignatio_bits(&cases[index]);
        const int read = ready && (platform_device_crossed_out(after, device.signa, signa_bytes));
        test_count(results,
                   read && (status == OBSIGNATIO_ERROR) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = after, .other = before, .bytes = signa_bytes) == 0) &&
                       (error.type == ENGINE_ERROR_REQUEST) && (error.module == ENGINE_MODULE_OBSIGNATIO));
    }
    const ObsignatioBitsRequest unfinished = {device.limbs, device.offsets,       stream.messages, stream.bits,
                                              EMBED_NULL,   OBSIGNATIO_MODE_HASH, device.signa,    EMBED_NULL};
    test_count(results, obsignatio_bits(&unfinished) == OBSIGNATIO_ERROR);
    test_count(results, obsignatio_bits(EMBED_NULL) == OBSIGNATIO_ERROR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioBitsRequest nothing = {EMBED_NULL, EMBED_NULL,           0ULL,       0ULL,
                                           EMBED_NULL, OBSIGNATIO_MODE_HASH, EMBED_NULL, &error};
    test_count(results, (obsignatio_bits(&nothing) == 0L) && (error.type == ENGINE_ERROR_NONE));
    platform_device_given(device_backward, platform_place_g_program_owner);
    platform_cell_released(backward, platform_place_g_program_owner);
    platform_cell_released(after, platform_place_g_program_owner);
    platform_cell_released(before, platform_place_g_program_owner);
    test_bit_device_release(&device);
    test_bit_stream_release(&stream);
}
#endif
