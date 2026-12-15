// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_context.c: the crystal's code. The context coder of kcr_context.c codes the coefficients of the
// engine's tower, lifted over every floor, on the host with its model mixed. The coder adapts one model over the
// whole lattice, and thus it codes on one thread. The bytes go out as the limbs of the stream, least byte first, into
// host cells that this file keeps until its next encode. A chunk is a span of the stream that the seal hashes.
//
// The file is C and reads no device. A program codes and decodes a crystal's stream with this file, the coder and the
// host's tower, and with no other part of the engine
#include "../../../../../includes/platform/platform.h"
#include "compression_internal.h"
#include "kcr_codec.h"
#include "../tower/tower_lifting.h"

#define COMPRESSION_CONTEXT_PLACE platform_place_g_program_owner

// The host cells of the last encode's answer, which the caller reads until the next encode, and their rooms
typedef struct
{
    unsigned long long *offsets;
    unsigned int *stream;
    unsigned long long offsets_room;
    unsigned long long stream_room;
} CompressionContextCtx;

static CompressionContextCtx s_compression_context;

// Room for `chunks` offsets and `limbs` + 1 words of the stream: the cells grow and never shrink until the release. 1,
// or 0 with the error set
static int compression_context_room(unsigned long long chunks, unsigned long long limbs, EngineError *error)
{
    CompressionContextCtx *const ctx = &s_compression_context;
    if ((chunks + 1ULL) > ctx->offsets_room)
    {
        platform_cell_released(ctx->offsets, COMPRESSION_CONTEXT_PLACE);
        ctx->offsets = (unsigned long long *)platform_cell_taken((size_t)(chunks + 1ULL) * sizeof(unsigned long long),
                                                                 COMPRESSION_CONTEXT_PLACE, 0);
        ctx->offsets_room = (ctx->offsets != 0) ? (chunks + 1ULL) : 0ULL;
    }
    if ((limbs + 1ULL) > ctx->stream_room)
    {
        platform_cell_released(ctx->stream, COMPRESSION_CONTEXT_PLACE);
        ctx->stream = (unsigned int *)platform_cell_taken((size_t)(limbs + 1ULL) * sizeof(unsigned int),
                                                          COMPRESSION_CONTEXT_PLACE, 0);
        ctx->stream_room = (ctx->stream != 0) ? (limbs + 1ULL) : 0ULL;
    }
    return COMPRESSION_CHECK((ctx->offsets != 0) && (ctx->stream != 0), ctx, error, ENGINE_ERROR_RESOURCE);
}

void compression_context_release(void)
{
    CompressionContextCtx *const ctx = &s_compression_context;
    platform_cell_released(ctx->offsets, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(ctx->stream, COMPRESSION_CONTEXT_PLACE);
    ctx->offsets = 0;
    ctx->stream = 0;
    ctx->offsets_room = 0ULL;
    ctx->stream_room = 0ULL;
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

// Each plane's tower coded in turn in one range, with a model of its own. A word's high plane and its low plane hold
// values of other kinds. A model that one taught would mislead the other
static void compression_context_planes_coded(const unsigned long long plane[4], unsigned int planes, int *coefficients,
                                             KcrModel *model, KcrRange *range)
{
    const unsigned long long plane_lanes = compression_context_lanes(plane);
    const KcrContextSource source = {0};
    for (unsigned int at = 0u; at < planes; at += 1u)
    {
        kcr_model_reset(model, 1u);
        kcr_context_code(plane, TOWER_FLOORS_MAX, coefficients + (at * plane_lanes), &source, model, range);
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
    unsigned long long plane[4];
    if (!COMPRESSION_CHECK((request->coefficients != 0) && (request->chunks != 0) && (request->bits != 0) &&
                               (request->offsets != 0) && (request->stream != 0) && (lanes != 0ULL) &&
                               compression_plane_extent(request->extent, request->planes, plane),
                           request, error, ENGINE_ERROR_REQUEST))
    {
        return COMPRESSION_ERROR;
    }
    KcrModel *const model =
        (KcrModel *)platform_cell_taken(sizeof(KcrModel), COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *bytes = 0;
    unsigned long long length = 0ULL;
    int ok = COMPRESSION_CHECK(model != 0, &model, error, ENGINE_ERROR_RESOURCE);
    int coded = 0;
    for (unsigned long long room = COMPRESSION_CONTEXT_ROOM_BYTES; ok && !coded && (room <= COMPRESSION_CONTEXT_ROOM_MAX);
         room *= 2ULL)
    {
        const unsigned long long capacity = (lanes * room) + 4096ULL;
        platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
        bytes = (unsigned char *)platform_cell_taken((size_t)capacity, COMPRESSION_CONTEXT_PLACE,
                                                     PLATFORM_TIER_TEMPORARY);
        ok = COMPRESSION_CHECK(bytes != 0, &bytes, error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            KcrRange range;
            kcr_range_start(&range, KCR_ROLE_ENCODE, bytes, capacity);
            compression_context_planes_coded(plane, request->planes, request->coefficients, model, &range);
            length = kcr_range_finish(&range);
            coded = (range.overflow == 0);
        }
    }
    ok = ok && COMPRESSION_CHECK(coded != 0, &length, error, ENGINE_ERROR_RESOURCE);
    const unsigned long long bits = 8ULL * length;
    const unsigned long long chunks = (bits + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS;
    const unsigned long long limbs = (bits + 31ULL) / 32ULL;
    ok = ok && compression_context_room(chunks, limbs, error);
    unsigned long long *const offsets = s_compression_context.offsets;
    unsigned int *const stream = s_compression_context.stream;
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
    platform_cell_released(model, COMPRESSION_CONTEXT_PLACE);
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
    KcrModel *const model =
        (KcrModel *)platform_cell_taken(sizeof(KcrModel), COMPRESSION_CONTEXT_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *const bytes = (unsigned char *)platform_cell_taken((size_t)length + 1u, COMPRESSION_CONTEXT_PLACE,
                                                                      PLATFORM_TIER_TEMPORARY);
    const int ok = COMPRESSION_CHECK((model != 0) && (bytes != 0), &model, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        // the limbs, least byte first, back to the bytes that the coder wrote
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            bytes[at] = (unsigned char)((request->stream[at / 4ULL] >> (8u * (unsigned int)(at % 4ULL))) & 0xFFu);
        }
        for (unsigned long long at = 0ULL; at < lanes; at += 1ULL)
        {
            request->coefficients[at] = 0;
        }
        KcrRange range;
        kcr_range_start(&range, KCR_ROLE_DECODE, bytes, length);
        compression_context_planes_coded(plane, request->planes, request->coefficients, model, &range);
    }
    platform_cell_released(bytes, COMPRESSION_CONTEXT_PLACE);
    platform_cell_released(model, COMPRESSION_CONTEXT_PLACE);
    return (ok != 0) ? 0L : COMPRESSION_ERROR;
}
