// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zarr_read.c: the shard index, fill and the read
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "zarr_internal.h"

static int zarr_shard_index(ZarrWalk *walk, const char *path, long long file_bytes)
{
    const ZarrLayout *const layout = walk->request->layout;
    unsigned long long entries = 1ULL;
    for (unsigned int axis = 0u; axis < walk->rank; axis += 1u)
    {
        entries *= layout->chunk[axis] / layout->inner[axis];
    }
    const unsigned long long index_bytes = (entries * 16ULL) + ((layout->index_chain.crc32c != 0u) ? 4ULL : 0ULL);
    if ((layout->index_chain.count != 0u) || ((unsigned long long)file_bytes < index_bytes))
    {
        return 0;
    }
    // the raw index ends with this call, and the read gives the index back before its call returns
    unsigned char *const raw = (unsigned char *)platform_cell_taken(
        (embed_word)index_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const index =
        (unsigned long long *)platform_cell_taken((embed_word)(entries * 2ULL * EMBED_SIZEOF(unsigned long long)),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned long long at =
        (layout->index_at_start != 0u) ? 0ULL : ((unsigned long long)file_bytes - index_bytes);
    int ok = (raw != EMBED_NULL) && (index != EMBED_NULL) &&
             (zarr_file_read(walk, path, at, index_bytes, raw) == (long long)index_bytes);
    if (ok && (layout->index_chain.crc32c != 0u))
    {
        ok = (zarr_crc32c(raw, index_bytes - 4ULL) == (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                                               .src = &raw[index_bytes - 4ULL],
                                                                               .width = MMGR_ENDIAN_32));
    }
    for (unsigned long long word = 0ULL; ok && (word < (entries * 2ULL)); word += 1ULL)
    {
        index[word] =
            (layout->index_big_endian != 0u)
                ? EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &raw[word * 8ULL], .width = MMGR_ENDIAN_64)
                : EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &raw[word * 8ULL], .width = MMGR_ENDIAN_64);
    }
    platform_cell_released(raw, platform_place_g_program_owner);
    if (ok == 0)
    {
        platform_cell_released(index, platform_place_g_program_owner);
        return 0;
    }
    platform_cell_released(walk->shard_index, platform_place_g_program_owner);
    walk->shard_index = index;
    walk->shard_entries = entries;
    return 1;
}

static int zarr_leaf(ZarrWalk *walk, const unsigned long long *position)
{
    const ZarrLayout *const layout = walk->request->layout;
    const unsigned int rank = walk->rank;
    char path[ZARR_PATH_CAPACITY];
    unsigned long long actual[ENGINE_ARRAY_RANK];
    unsigned long long expected = walk->element_bytes;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        actual[axis] = walk->leaf[axis];
        expected *= walk->leaf[axis];
    }
    long long taken = 0LL;
    unsigned long long payload_at = 0ULL;
    const ZarrChain *chain = &layout->chain;
    if (layout->sharded != 0u)
    {
        unsigned long long shard[ENGINE_ARRAY_RANK];
        unsigned long long inner[ENGINE_ARRAY_RANK];
        unsigned long long entry = 0ULL;
        unsigned int same = walk->shard_valid;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            const unsigned long long per = layout->chunk[axis] / layout->inner[axis];
            shard[axis] = position[axis] / per;
            inner[axis] = position[axis] % per;
            entry = (entry * per) + inner[axis];
            same &= (unsigned int)(shard[axis] == walk->cached_shard[axis]);
        }
        if (zarr_key(layout, walk->request->root, shard, rank, path) == 0)
        {
            return 0;
        }
        const long long file_bytes = walk->request->tools->size(path);
        if (file_bytes < 0LL)
        {
            return 1;
        }
        if (same == 0u)
        {
            if (zarr_shard_index(walk, path, file_bytes) == 0)
            {
                return 0;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->cached_shard, .src = shard, .bytes = EMBED_SIZEOF(shard));
            walk->shard_valid = 1u;
        }
        const unsigned long long offset = walk->shard_index[entry * 2ULL];
        const unsigned long long bytes = walk->shard_index[(entry * 2ULL) + 1ULL];
        if ((offset == ZARR_EMPTY_ENTRY) && (bytes == ZARR_EMPTY_ENTRY))
        {
            return 1;
        }
        if ((offset > (unsigned long long)file_bytes) || (bytes > ((unsigned long long)file_bytes - offset)) ||
            (zarr_reserve(&walk->raw, &walk->raw_capacity, bytes + 1ULL) == 0))
        {
            return 0;
        }
        taken = zarr_file_read(walk, path, offset, bytes, walk->raw);
        if (taken != (long long)bytes)
        {
            return 0;
        }
        chain = &layout->inner_chain;
    }
    else
    {
        if (zarr_key(layout, walk->request->root, position, rank, path) == 0)
        {
            return 0;
        }
        const long long file_bytes = walk->request->tools->size(path);
        if (file_bytes < 0LL)
        {
            return 1;
        }
        if (zarr_reserve(&walk->raw, &walk->raw_capacity, (unsigned long long)file_bytes + 1ULL) == 0)
        {
            return 0;
        }
        taken = zarr_file_read(walk, path, 0ULL, (unsigned long long)file_bytes, walk->raw);
        if (taken != file_bytes)
        {
            return 0;
        }
        if (layout->format == ZARR_FORMAT_N5)
        {
            const unsigned int head = 4u + (4u * rank);
            if (((unsigned long long)taken < head) ||
                (EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = walk->raw, .width = MMGR_ENDIAN_16) != 0ULL) ||
                (EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &walk->raw[2], .width = MMGR_ENDIAN_16) !=
                 (unsigned long long)rank))
            {
                return 0;
            }
            expected = walk->element_bytes;
            for (unsigned int axis = 0u; axis < rank; axis += 1u)
            {
                actual[rank - 1u - axis] = EMBED_CALL(magna_extremitas.rd, EndianCfg,
                                                      .src = &walk->raw[4u + (4u * axis)], .width = MMGR_ENDIAN_32);
                if ((actual[rank - 1u - axis] == 0ULL) || (actual[rank - 1u - axis] > walk->leaf[rank - 1u - axis]))
                {
                    return 0;
                }
            }
            for (unsigned int axis = 0u; axis < rank; axis += 1u)
            {
                expected *= actual[axis];
            }
            payload_at = head;
        }
    }
    const long long made = zarr_unchain(walk, chain, &walk->raw[payload_at], (unsigned long long)taken - payload_at,
                                        walk->chunk, expected);
    if (made < 0LL)
    {
        return 0;
    }
    if (layout->big_endian != 0u)
    {
        zarr_swap(walk->chunk, expected / walk->element_bytes, walk->element_bytes);
    }
    zarr_place(walk, position, actual, expected / walk->element_bytes);
    return 1;
}

static void zarr_fill(const ZarrReadRequest *request, unsigned long long bytes, unsigned int element_bytes)
{
    unsigned int zero = 1u;
    for (unsigned int place = 0u; place < element_bytes; place += 1u)
    {
        zero &= (unsigned int)(request->layout->fill[place] == 0u);
    }
    if (zero != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)bytes, .val = 0);
        return;
    }
    for (unsigned long long at = 0ULL; at < bytes; at += element_bytes)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &request->out[at], .src = request->layout->fill,
                   .bytes = element_bytes);
    }
}

long long zarr_read(const ZarrReadRequest *request)
{
    if ((request == EMBED_NULL) || (request->layout == EMBED_NULL) || (request->tools == EMBED_NULL) ||
        (request->tools->read == EMBED_NULL) || (request->tools->size == EMBED_NULL) || (request->root == EMBED_NULL) ||
        (request->out == EMBED_NULL))
    {
        return ZARR_ERROR;
    }
    const ZarrLayout *const layout = request->layout;
    const unsigned int rank = layout->extent.rank;
    const unsigned int element_bytes = layout->extent.element_bytes;
    if ((rank == 0u) || (rank > ENGINE_ARRAY_RANK) || (element_bytes == 0u) || (element_bytes > 8u) ||
        ((element_bytes & (element_bytes - 1u)) != 0u) ||
        ((request->low == EMBED_NULL) != (request->high == EMBED_NULL)) || (layout->chain.count > 1u) ||
        (layout->inner_chain.count > 1u))
    {
        return ZARR_ERROR;
    }
    ZarrWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    walk.request = request;
    walk.rank = rank;
    walk.element_bytes = element_bytes;
    walk.leaf = (layout->sharded != 0u) ? layout->inner : layout->chunk;
    unsigned long long total = element_bytes;
    unsigned long long leaf_bytes = element_bytes;
    unsigned int seen[ENGINE_ARRAY_RANK];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seen, .bytes = EMBED_SIZEOF(seen), .val = 0);
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        // without a box, the read takes `first` to `end` on the first axis and each other axis whole
        const int boxed = request->low != EMBED_NULL;
        walk.low[axis] = boxed ? request->low[axis] : ((axis == 0u) ? request->first : 0ULL);
        walk.high[axis] = boxed ? request->high[axis] : ((axis == 0u) ? request->end : layout->extent.sizes[axis]);
        const unsigned int placed = layout->order[axis];
        if ((walk.leaf[axis] == 0ULL) || (layout->extent.sizes[axis] == 0ULL) || (placed >= rank) ||
            (seen[placed] != 0u) ||
            ((layout->sharded != 0u) && ((layout->chunk[axis] % layout->inner[axis]) != 0ULL)) ||
            (walk.leaf[axis] > (1ULL << 32u)) || (walk.low[axis] >= walk.high[axis]) ||
            (walk.high[axis] > layout->extent.sizes[axis]))
        {
            return ZARR_ERROR;
        }
        seen[placed] = 1u;
        walk.grid[axis] = (layout->extent.sizes[axis] + walk.leaf[axis] - 1ULL) / walk.leaf[axis];
        total *= walk.high[axis] - walk.low[axis];
        leaf_bytes *= walk.leaf[axis];
    }
    if (total > request->out_capacity)
    {
        return ZARR_ERROR;
    }
    walk.chunk = (unsigned char *)platform_cell_taken((embed_word)leaf_bytes, platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY);
    walk.chunk_capacity = leaf_bytes;
    if (walk.chunk == EMBED_NULL)
    {
        return ZARR_ERROR;
    }
    zarr_fill(request, total, element_bytes);
    // the walk visits the chunks that meet the box alone, from its first chunk to its last on each axis
    unsigned long long first_chunk[ENGINE_ARRAY_RANK];
    unsigned long long end_chunk[ENGINE_ARRAY_RANK];
    unsigned long long position[ENGINE_ARRAY_RANK];
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        first_chunk[axis] = walk.low[axis] / walk.leaf[axis];
        end_chunk[axis] = (walk.high[axis] + walk.leaf[axis] - 1ULL) / walk.leaf[axis];
        position[axis] = first_chunk[axis];
    }
    int ok = 1;
    while (ok && (position[0] < end_chunk[0]))
    {
        ok = zarr_leaf(&walk, position);
        for (unsigned int axis = rank; axis > 0u; axis -= 1u)
        {
            position[axis - 1u] += 1ULL;
            if ((position[axis - 1u] < end_chunk[axis - 1u]) || (axis == 1u))
            {
                break;
            }
            position[axis - 1u] = first_chunk[axis - 1u];
        }
    }
    platform_cell_released(walk.chunk, platform_place_g_program_owner);
    platform_cell_released(walk.raw, platform_place_g_program_owner);
    platform_cell_released(walk.shard_index, platform_place_g_program_owner);
    return ok ? (long long)total : ZARR_ERROR;
}

// The bytes of the cursor's chunk file from `at` into `into`, `count` of them at most, and none past its end
static long long zarr_cursor_fetched(void *context, unsigned long long at, unsigned char *into,
                                     unsigned long long count)
{
    const ZarrCursor *const cursor = (const ZarrCursor *)context;
    if (at >= cursor->file_bytes)
    {
        return 0LL;
    }
    const unsigned long long reach = ((cursor->file_bytes - at) < count) ? (cursor->file_bytes - at) : count;
    unsigned long long got = 0ULL;
    return (platform_file_read_at(cursor->path, at, into, reach, &got) != 0) ? (long long)got : -1LL;
}

void zarr_cursor_released(ZarrCursor *cursor)
{
    if ((cursor != EMBED_NULL) && (cursor->open != 0))
    {
        zstd_stream_released(&cursor->stream);
        cursor->open = 0;
    }
}

// The place of the box's first element in its chunk's own order into `first`, and the chunk's place on each axis into
// `position`. 1 where the box lies inside one chunk that lies whole in the array, and is one run of its bytes
static int zarr_cursor_run(const ZarrLayout *layout, const unsigned long long *low, const unsigned long long *high,
                           unsigned long long *position, unsigned long long *first)
{
    const unsigned int rank = layout->extent.rank;
    unsigned long long start = 0ULL;
    unsigned long long end = 0ULL;
    unsigned long long elements = 1ULL;
    int inside = 1;
    for (unsigned int axis = 0u; inside && (axis < rank); axis += 1u)
    {
        const unsigned long long chunk = layout->chunk[axis];
        position[axis] = low[axis] / chunk;
        const unsigned long long origin = position[axis] * chunk;
        inside = (high[axis] <= (origin + chunk)) && ((origin + chunk) <= layout->extent.sizes[axis]) &&
                 (layout->order[axis] == axis);
        start = (start * chunk) + (low[axis] - origin);
        end = (end * chunk) + ((high[axis] - 1ULL) - origin);
        elements *= high[axis] - low[axis];
    }
    *first = start;
    return inside && ((end - start + 1ULL) == elements);
}

// The cursor open on the chunk of the box of `request`, at or before the box's first byte. `skip` takes the place of
// that byte in the chunk's content, and `total` the bytes of the box. 1, or 0 where the box reads through zarr_read
static int zarr_cursor_at(ZarrCursor *cursor, const ZarrReadRequest *request, unsigned long long *skip,
                          unsigned long long *total)
{
    const ZarrLayout *const layout = request->layout;
    const unsigned int rank = layout->extent.rank;
    const unsigned long long element_bytes = layout->extent.element_bytes;
    unsigned long long position[ENGINE_ARRAY_RANK];
    unsigned long long first = 0ULL;
    *total = element_bytes;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        *total *= request->high[axis] - request->low[axis];
    }
    // a chunk of plain zstd, little-endian and alone in its file, decodes as one stream
    const int streams = (rank != 0u) && (rank <= ENGINE_ARRAY_RANK) && (layout->format != ZARR_FORMAT_N5) &&
                        (layout->sharded == 0u) && (layout->big_endian == 0u) && (layout->chain.count == 1u) &&
                        (layout->chain.codec[0] == ENGINE_CODEC_ZSTD) && (layout->chain.crc32c == 0u) &&
                        zarr_cursor_run(layout, request->low, request->high, position, &first);
    char path[ZARR_PATH_CAPACITY];
    if (!streams || (zarr_key(layout, request->root, position, rank, path) == 0))
    {
        return 0;
    }
    *skip = first * element_bytes;
    const int same = (cursor->open != 0) && (cursor->at <= *skip) &&
                     (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = cursor->path, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = path, .ci = EMBED_FALSE) != 0);
    if (same)
    {
        return 1;
    }
    zarr_cursor_released(cursor);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cursor->path, .src = path, .bytes = EMBED_SIZEOF(path));
    cursor->at = 0ULL;
    // a chunk whose frame has no stream, such as one with a checksum, reads whole
    cursor->open = (platform_file_size(path, &cursor->file_bytes) != 0) &&
                   (zstd_stream_begun(&cursor->stream, zarr_cursor_fetched, cursor) == 0L);
    return cursor->open;
}

void zarr_cursor_opened(ZarrCursor *cursor, const ZarrReadRequest *request)
{
    unsigned long long skip = 0ULL;
    unsigned long long total = 0ULL;
    if ((cursor != EMBED_NULL) && (request != EMBED_NULL) && (request->layout != EMBED_NULL) &&
        (request->low != EMBED_NULL) && (request->high != EMBED_NULL))
    {
        (void)zarr_cursor_at(cursor, request, &skip, &total);
    }
}

long long zarr_cursor_read(ZarrCursor *cursor, const ZarrReadRequest *request)
{
    if ((cursor == EMBED_NULL) || (request == EMBED_NULL) || (request->layout == EMBED_NULL) ||
        (request->low == EMBED_NULL) || (request->high == EMBED_NULL) || (request->out == EMBED_NULL))
    {
        return ZARR_ERROR;
    }
    unsigned long long skip = 0ULL;
    unsigned long long total = 0ULL;
    if (!zarr_cursor_at(cursor, request, &skip, &total) || (total > request->out_capacity))
    {
        return zarr_read(request);
    }
    const long long skipped = zstd_stream_read(&cursor->stream, EMBED_NULL, skip - cursor->at);
    const long long read = (skipped >= 0LL) ? zstd_stream_read(&cursor->stream, request->out, total) : -1LL;
    if (read != (long long)total)
    {
        zarr_cursor_released(cursor);
        return ZARR_ERROR;
    }
    cursor->at = skip + total;
    return (long long)total;
}
