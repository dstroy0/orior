// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zarr_shard.c: a store's shard. It gives the construction set, and the writer of the store from its images
#include "../../codecs/blosc/blosc.h"
#include "../../codecs/zip/zip.h"
#include "../../codecs/zstd/zstd.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "zarr_internal.h"

// the most elements of one chunk, far past any chunk of a store and below the overflow of its bytes
#define ZARR_SHARD_CHUNK_ELEMENTS_MAX (1ULL << 40u)
// the most decimal digits of a chunk's place on an axis, which keeps the place below 2^64
#define ZARR_SHARD_DIGITS_MAX 19u

static unsigned long long zarr_shard_record_bytes(unsigned long long rank)
{
    return 8ULL * (ZARR_SHARD_HEAD_WORDS + (ZARR_SHARD_AXIS_WORDS * rank));
}

static unsigned long long zarr_shard_word(const unsigned char *record, unsigned long long word)
{
    return (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &record[8ULL * word],
                                          .width = MMGR_ENDIAN_64);
}

static void zarr_shard_word_put(unsigned char *record, unsigned long long word, unsigned long long value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &record[8ULL * word], .val = value,
                     .width = MMGR_ENDIAN_64);
}

// The path of the store's file `name` into `path`. 1, or 0 where it does not fit
static int zarr_shard_path(const char *root, const char *name, char *path)
{
    VerbaLinea line = mmgr_line_over(path, ZARR_PATH_CAPACITY);
    mmgr_line_put(&line, root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

// A walk of the store's folders. The first pass counts the files and the bytes of their names. The second puts each
// name, with its terminator, in `names`. `path` holds the folder of the walk, `length` bytes of it
typedef struct
{
    char path[ZARR_PATH_CAPACITY];
    size_t root_length;
    size_t length;
    char *names;
    unsigned long long name_bytes;
    unsigned long long files;
    int ok;
} ZarrShardWalk;

static void zarr_shard_entry(void *context, const char *name, int folder);

static void zarr_shard_walked(ZarrShardWalk *walk)
{
    walk->ok = walk->ok && platform_folder_listed(walk->path, zarr_shard_entry, walk);
}

static void zarr_shard_entry(void *context, const char *name, int folder)
{
    ZarrShardWalk *const walk = (ZarrShardWalk *)context;
    const size_t length = walk->length;
    VerbaLinea line = mmgr_line_over(&walk->path[length], ZARR_PATH_CAPACITY - length);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    const int formed = mmgr_line_ok(&line);
    const size_t added = mmgr_line_finish(&line);
    walk->ok = walk->ok && formed;
    if (walk->ok && (folder != 0))
    {
        walk->length = length + added;
        zarr_shard_walked(walk);
        walk->length = length;
    }
    else if (walk->ok)
    {
        // a name counts from the root, past the separator after it
        const char *const relative = &walk->path[walk->root_length + 1u];
        const size_t bytes = (length + added) - (walk->root_length + 1u);
        if (walk->names != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &walk->names[walk->name_bytes], .src = relative, .bytes = bytes);
            walk->names[walk->name_bytes + bytes] = '\0';
        }
        walk->name_bytes += (unsigned long long)bytes + 1ULL;
        walk->files += 1ULL;
    }
    walk->path[length] = '\0';
}

// the order of two names by their bytes, each as an unsigned value
static int zarr_shard_name_order(const void *left, const void *right)
{
    const unsigned char *one = *(const unsigned char *const *)left;
    const unsigned char *other = *(const unsigned char *const *)right;
    while ((*one != 0u) && (*one == *other))
    {
        one += 1;
        other += 1;
    }
    return (int)*one - (int)*other;
}

// The place on each axis of the chunk of `array` whose key is `name`. The answer is 1, or 0 where `name` is the key of
// no chunk of the array. The name's digits give the places. The key of those places must be the name
static int zarr_shard_places(const ZarrShardArray *array, const char *name, unsigned long long *places)
{
    const ZarrLayout *const layout = array->layout;
    const unsigned int rank = layout->extent.rank;
    size_t prefix = 0u;
    while (array->path[prefix] != '\0')
    {
        prefix += 1u;
    }
    int ok = 1;
    for (size_t letter = 0u; ok && (letter < prefix); letter += 1u)
    {
        ok = name[letter] == array->path[letter];
    }
    ok = ok && ((prefix == 0u) || (name[prefix] == '/'));
    const char *const key = (prefix == 0u) ? name : &name[prefix + 1u];
    unsigned int count = 0u;
    size_t at = 0u;
    while (ok && (key[at] != '\0'))
    {
        const int digit = (key[at] >= '0') && (key[at] <= '9');
        unsigned int digits = 0u;
        unsigned long long place = 0ULL;
        while (digit && (key[at] >= '0') && (key[at] <= '9') && (digits < ZARR_SHARD_DIGITS_MAX))
        {
            place = (place * 10ULL) + (unsigned long long)(key[at] - '0');
            digits += 1u;
            at += 1u;
        }
        ok = (digits == 0u) || (count < rank);
        if (ok && (digits != 0u))
        {
            places[count] = place;
            count += 1u;
        }
        at += (digits == 0u) ? 1u : 0u;
    }
    char formed[ZARR_PATH_CAPACITY];
    ok = ok && (count == rank) && (rank != 0u) && zarr_key(layout, "", places, rank, formed);
    // An empty root's key starts with its separator
    for (size_t place = 0u; ok && ((place == 0u) || (key[place - 1u] != '\0')); place += 1u)
    {
        ok = formed[place + 1u] == key[place];
    }
    for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
    {
        const unsigned long long chunk = layout->chunk[axis];
        ok = (chunk != 0ULL) && (places[axis] < ((layout->extent.sizes[axis] + chunk - 1ULL) / chunk));
    }
    return ok;
}

// The record of the chunk of `array` at `places` into `record`, and its count of elements. The answer is 1, or 0 where
// the writer does not code the chunk again. A chunk must take one channel alone
static int zarr_shard_recorded(const ZarrShardArray *array, const unsigned long long *places, unsigned char *record,
                               unsigned long long *elements)
{
    const ZarrLayout *const layout = array->layout;
    const unsigned int rank = layout->extent.rank;
    const int channel = array->channel_axis;
    unsigned long long fill = 0ULL;
    for (unsigned int place = 0u; place < layout->extent.element_bytes; place += 1u)
    {
        fill |= (unsigned long long)layout->fill[place] << (8u * place);
    }
    int ok = (channel < 0) || (((unsigned int)channel < rank) && (layout->chunk[channel] == 1ULL));
    const unsigned long long kind = (layout->chain.count == 0u)                      ? ZARR_SHARD_RAW
                                    : (layout->chain.codec[0] == ENGINE_CODEC_BLOSC) ? ZARR_SHARD_BLOSC
                                                                                     : ZARR_SHARD_ZSTD;
    zarr_shard_word_put(record, 0ULL, kind);
    zarr_shard_word_put(record, 1ULL, (unsigned long long)(long long)layout->chain.zstd_level);
    zarr_shard_word_put(record, 2ULL, layout->chain.zstd_checksum);
    zarr_shard_word_put(record, 3ULL, layout->big_endian);
    zarr_shard_word_put(record, 4ULL, array->image + ((ok && (channel >= 0)) ? places[channel] : 0ULL));
    zarr_shard_word_put(record, 5ULL, layout->extent.element_bytes);
    zarr_shard_word_put(record, 6ULL, fill);
    zarr_shard_word_put(record, 7ULL, rank);
    zarr_shard_word_put(record, 8ULL, (channel >= 0) ? (unsigned long long)channel : rank);
    unsigned long long count = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        const unsigned long long word = ZARR_SHARD_HEAD_WORDS + (ZARR_SHARD_AXIS_WORDS * axis);
        zarr_shard_word_put(record, word, layout->extent.sizes[axis]);
        zarr_shard_word_put(record, word + 1ULL, layout->chunk[axis]);
        zarr_shard_word_put(record, word + 2ULL, places[axis] * layout->chunk[axis]);
        zarr_shard_word_put(record, word + 3ULL, array->tile[axis]);
        ok = ok &&(layout->chunk[axis] <= (ZARR_SHARD_CHUNK_ELEMENTS_MAX / count));
        count *= ok ? layout->chunk[axis] : 1ULL;
    }
    *elements = count;
    return ok;
}

// The array whose chunk the member `name` is, or -1 where it is the chunk of none, and the chunk's record. An array's
// chunk thus never goes whole into the side bytes
static int zarr_shard_member(const ZarrShardRequest *request, const char *name, unsigned char *record,
                             unsigned long long *elements, int *recorded)
{
    unsigned long long places[ENGINE_ARRAY_RANK];
    for (unsigned int array = 0u; array < request->count; array += 1u)
    {
        if (zarr_shard_places(&request->arrays[array], name, places))
        {
            *recorded = zarr_shard_recorded(&request->arrays[array], places, record, elements);
            return (int)array;
        }
    }
    *recorded = 0;
    return -1;
}

static int zarr_shard_side_taken(EngineSideBytes *side, unsigned long long leaves, unsigned long long names,
                                 unsigned long long bytes)
{
    const size_t cells = (size_t)leaves + 1u;
    side->leaves = leaves;
    // the side is a local of the ingest, which gives it back before its call returns: cells of the temporary tier
    side->pixel_at = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                 platform_place_g_program_owner,
                                                                 PLATFORM_TIER_TEMPORARY);
    side->pixel_stored = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    side->byte_start = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->name_start = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->member_crc = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->member_bytes = (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    side->names =
        (char *)platform_cell_taken((size_t)names + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    side->bytes = (unsigned char *)platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    return (side->pixel_at != NULL) && (side->pixel_stored != NULL) && (side->byte_start != NULL) &&
           (side->name_start != NULL) && (side->member_crc != NULL) && (side->member_bytes != NULL) &&
           (side->names != NULL) && (side->bytes != NULL);
}

// The bytes of the parse that a chunk's record holds after its words. A blosc chunk has one (blosc.h), and a chunk of
// another kind has 0. The chunk's `size` bytes lie in `scratch`. The parse goes to `into` where it is not NULL, in
// its `room` bytes. The answer is the bytes, or -1 for a chunk that the writer cannot write again
static long long zarr_shard_parse(const ZarrLayout *layout, const unsigned char *record, const unsigned char *scratch,
                                  unsigned long long size, unsigned char *into, unsigned long long room)
{
    if (zarr_shard_word(record, 0ULL) != ZARR_SHARD_BLOSC)
    {
        return 0LL;
    }
    const BloscParseRequest parse = {scratch, size, layout->chain.blosc_acceleration, into, room};
    const long long bytes = blosc_parse(&parse);
    return (bytes > 0LL) ? bytes : -1LL;
}

// The members put in the side in the order of `sorted`: names, sizes, records and the whole files' bytes. The file of
// a chunk goes into `scratch` for its CRC-32 and its parse. The answer is 1, or 0 with the error set
static int zarr_shard_members(const ZarrShardRequest *request, const char *const *sorted, unsigned char *scratch,
                              unsigned long long scratch_bytes, unsigned long long side_bytes)
{
    EngineSideBytes *const side = request->side;
    EngineError *const error = request->error;
    char path[ZARR_PATH_CAPACITY];
    unsigned long long name_at = 0ULL;
    unsigned long long byte_at = 0ULL;
    int ok = 1;
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        const char *const name = sorted[member];
        unsigned long long length = 0ULL;
        while (name[length] != '\0')
        {
            length += 1ULL;
        }
        side->name_start[member] = name_at;
        side->byte_start[member] = byte_at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &side->names[name_at], .src = name, .bytes = (size_t)length);
        name_at += length;
        unsigned long long elements = 0ULL;
        int recorded = 0;
        const int array = zarr_shard_member(request, name, &side->bytes[byte_at], &elements, &recorded);
        unsigned long long size = 0ULL;
        ok = ZARR_CHECK((array < 0) || recorded, name, error, ENGINE_ERROR_REQUEST) &&
             ZARR_IO(zarr_shard_path(request->root, name, path) && platform_file_size(path, &size), name, error);
        const int chunk = array >= 0;
        unsigned char *const into = chunk ? scratch : &side->bytes[byte_at];
        const unsigned long long room = chunk ? scratch_bytes : size;
        unsigned long long got = 0ULL;
        ok = ok && ZARR_CHECK(size <= room, name, error, ENGINE_ERROR_LOGIC) &&
             ZARR_IO(platform_file_read(path, into, room, &got) && (got == size), path, error);
        side->member_bytes[member] = size;
        side->member_crc[member] = ok ? zip_crc32(into, size) : 0ULL;
        side->pixel_stored[member] = chunk ? elements : 0ULL;
        const unsigned long long words =
            chunk ? zarr_shard_record_bytes(request->arrays[array].layout->extent.rank) : 0ULL;
        const unsigned long long parse_at = byte_at + words;
        const long long parsed = (ok && chunk)
                                     ? zarr_shard_parse(request->arrays[array].layout, &side->bytes[byte_at], scratch,
                                                        size, &side->bytes[parse_at], side_bytes - parse_at)
                                     : 0LL;
        ok = ok && ZARR_CHECK(parsed >= 0LL, name, error, ENGINE_ERROR_REQUEST);
        byte_at += chunk ? (words + (ok ? (unsigned long long)parsed : 0ULL)) : size;
    }
    side->name_start[side->leaves] = name_at;
    side->byte_start[side->leaves] = byte_at;
    return ok;
}

long zarr_shard_side(const ZarrShardRequest *request)
{
    if ((request == NULL) || (request->error == NULL) || (request->side == NULL) || (request->root == NULL) ||
        ((request->arrays == NULL) && (request->count != 0u)))
    {
        return ZARR_ERROR;
    }
    EngineError *const error = request->error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request->side, .bytes = sizeof(*request->side), .val = 0);
    ZarrShardWalk *const walk = (ZarrShardWalk *)platform_cell_cleared(
        1u, sizeof(ZarrShardWalk), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ZARR_CHECK(walk != NULL, &walk, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        VerbaLinea line = mmgr_line_over(walk->path, ZARR_PATH_CAPACITY);
        mmgr_line_put(&line, request->root);
        const int rooted = mmgr_line_ok(&line);
        walk->root_length = mmgr_line_finish(&line);
        walk->length = walk->root_length;
        walk->ok = ZARR_CHECK(rooted, request->root, error, ENGINE_ERROR_REQUEST);
        zarr_shard_walked(walk);
        ok = ZARR_IO(walk->ok, request->root, error) &&
             ZARR_CHECK(walk->files != 0ULL, walk, error, ENGINE_ERROR_REQUEST);
    }
    // the second pass fills the names that the first one counted
    const unsigned long long files = ok ? walk->files : 0ULL;
    const unsigned long long name_bytes = ok ? walk->name_bytes : 0ULL;
    // the names, their order and the merge end with this call: cells of the temporary tier
    char *const names = ok ? (char *)platform_cell_taken((size_t)name_bytes + 1u, platform_place_g_program_owner,
                                                         PLATFORM_TIER_TEMPORARY)
                           : NULL;
    const char **const sorted = ok ? (const char **)platform_cell_cleared((size_t)files + 1u, sizeof(const char *),
                                                                          platform_place_g_program_owner,
                                                                          PLATFORM_TIER_TEMPORARY)
                                   : NULL;
    const char **const merged = ok ? (const char **)platform_cell_cleared((size_t)files + 1u, sizeof(const char *),
                                                                          platform_place_g_program_owner,
                                                                          PLATFORM_TIER_TEMPORARY)
                                   : NULL;
    ok =
        ok && ZARR_CHECK((names != NULL) && (sorted != NULL) && (merged != NULL), &names, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        walk->names = names;
        walk->name_bytes = 0ULL;
        walk->files = 0ULL;
        walk->length = walk->root_length;
        zarr_shard_walked(walk);
        // a store that changed between the passes names other files than the first pass counted
        ok = ZARR_IO(walk->ok, request->root, error) &&
             ZARR_CHECK((walk->files == files) && (walk->name_bytes == name_bytes), walk, error, ENGINE_ERROR_LOGIC);
    }
    unsigned long long at = 0ULL;
    for (unsigned long long file = 0ULL; ok && (file < files); file += 1ULL)
    {
        sorted[file] = &names[at];
        at += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = &names[at], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1ULL;
    }
    // The system lists a folder in an order of its own. The bytes of the names give one order on every system. Each
    // system then writes the same shard of a store
    ok = ok &&
         ZARR_CHECK(EMBED_CALL(memor.sort, MemoriaCfg, .dst = (void *)sorted, .scratch = (void *)merged,
                               .count = (size_t)files, .bytes = sizeof(const char *), .order = zarr_shard_name_order),
                    sorted, error, ENGINE_ERROR_LOGIC);
    // the first pass over the members sizes the side bytes and the largest chunk's file
    unsigned long long side_bytes = 0ULL;
    unsigned long long scratch_bytes = 0ULL;
    char path[ZARR_PATH_CAPACITY];
    unsigned char record[8u * (ZARR_SHARD_HEAD_WORDS + (ZARR_SHARD_AXIS_WORDS * ENGINE_ARRAY_RANK))];
    for (unsigned long long file = 0ULL; ok && (file < files); file += 1ULL)
    {
        unsigned long long elements = 0ULL;
        int recorded = 0;
        const int array = zarr_shard_member(request, sorted[file], record, &elements, &recorded);
        unsigned long long size = 0ULL;
        ok = ZARR_IO(zarr_shard_path(request->root, sorted[file], path) && platform_file_size(path, &size),
                     sorted[file], error);
        side_bytes += (array >= 0) ? zarr_shard_record_bytes(request->arrays[array].layout->extent.rank) : size;
        scratch_bytes = ((array >= 0) && (size > scratch_bytes)) ? size : scratch_bytes;
    }
    unsigned char *const scratch =
        ok ? (unsigned char *)platform_cell_taken((size_t)scratch_bytes + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
           : NULL;
    ok = ok && ZARR_CHECK(scratch != NULL, &scratch, error, ENGINE_ERROR_RESOURCE);
    // a blosc chunk's record holds its parse, whose bytes come from the chunk's file
    for (unsigned long long file = 0ULL; ok && (file < files); file += 1ULL)
    {
        unsigned long long elements = 0ULL;
        int recorded = 0;
        const int array = zarr_shard_member(request, sorted[file], record, &elements, &recorded);
        if ((array < 0) || !recorded || (zarr_shard_word(record, 0ULL) != ZARR_SHARD_BLOSC))
        {
            continue;
        }
        unsigned long long size = 0ULL;
        unsigned long long got = 0ULL;
        ok = ZARR_IO(zarr_shard_path(request->root, sorted[file], path) && platform_file_size(path, &size) &&
                         (size <= scratch_bytes) && platform_file_read(path, scratch, scratch_bytes, &got) &&
                         (got == size),
                     sorted[file], error);
        const long long parsed =
            ok ? zarr_shard_parse(request->arrays[array].layout, record, scratch, size, NULL, 0ULL) : -1LL;
        ok = ok && ZARR_CHECK(parsed >= 0LL, sorted[file], error, ENGINE_ERROR_REQUEST);
        side_bytes += ok ? (unsigned long long)parsed : 0ULL;
    }
    ok = ok &&
         ZARR_CHECK(zarr_shard_side_taken(request->side, files, name_bytes, side_bytes), &scratch, error,
                    ENGINE_ERROR_RESOURCE) &&
         zarr_shard_members(request, sorted, scratch, scratch_bytes, side_bytes);
    platform_cell_released(scratch, platform_place_g_program_owner);
    platform_cell_released(merged, platform_place_g_program_owner);
    platform_cell_released(sorted, platform_place_g_program_owner);
    platform_cell_released(names, platform_place_g_program_owner);
    platform_cell_released(walk, platform_place_g_program_owner);
    return ok ? 0L : (long)ZARR_ERROR;
}

// A chunk's record as the writer reads it
typedef struct
{
    unsigned long long kind;
    long long level;
    unsigned long long checksum;
    unsigned long long big_endian;
    unsigned long long image;
    unsigned long long element_bytes;
    unsigned long long fill;
    unsigned int rank;
    unsigned int channel_axis;
    unsigned long long size[ENGINE_ARRAY_RANK];
    unsigned long long chunk[ENGINE_ARRAY_RANK];
    unsigned long long start[ENGINE_ARRAY_RANK];
    unsigned long long tile[ENGINE_ARRAY_RANK];
    const unsigned char *parse;
    unsigned long long parse_bytes;
} ZarrShardChunk;

// The record of member `member` read into `chunk`. The answer is 1, or 0 where a shard writes no such record. Its
// words must place the chunk in its array. Its elements must be those that the member counts
static int zarr_shard_chunk_read(const EngineSideBytes *side, unsigned long long member, ZarrShardChunk *chunk)
{
    const unsigned char *const record = &side->bytes[side->byte_start[member]];
    const unsigned long long length = side->byte_start[member + 1ULL] - side->byte_start[member];
    const unsigned long long rank = (length >= zarr_shard_record_bytes(0ULL)) ? zarr_shard_word(record, 7ULL) : 0ULL;
    int ok = (rank != 0ULL) && (rank <= ENGINE_ARRAY_RANK) && (length >= zarr_shard_record_bytes(rank));
    if (!ok)
    {
        return 0;
    }
    chunk->kind = zarr_shard_word(record, 0ULL);
    chunk->parse = &record[zarr_shard_record_bytes(rank)];
    chunk->parse_bytes = length - zarr_shard_record_bytes(rank);
    chunk->level = (long long)zarr_shard_word(record, 1ULL);
    chunk->checksum = zarr_shard_word(record, 2ULL);
    chunk->big_endian = zarr_shard_word(record, 3ULL);
    chunk->image = zarr_shard_word(record, 4ULL);
    chunk->element_bytes = zarr_shard_word(record, 5ULL);
    chunk->fill = zarr_shard_word(record, 6ULL);
    chunk->rank = (unsigned int)rank;
    const unsigned long long channel = zarr_shard_word(record, 8ULL);
    chunk->channel_axis = (unsigned int)((channel <= rank) ? channel : rank);
    const unsigned long long bytes = chunk->element_bytes;
    // a blosc chunk's record alone holds a parse after its words
    ok = ((chunk->kind == ZARR_SHARD_RAW) || (chunk->kind == ZARR_SHARD_ZSTD) || (chunk->kind == ZARR_SHARD_BLOSC)) &&
         ((chunk->kind == ZARR_SHARD_BLOSC) == (chunk->parse_bytes != 0ULL)) && (chunk->checksum <= 1ULL) &&
         (chunk->big_endian <= 1ULL) && ((bytes == 1ULL) || (bytes == 2ULL) || (bytes == 4ULL) || (bytes == 8ULL)) &&
         (channel <= rank) && (chunk->level >= -(1LL << 17u)) && (chunk->level <= 22LL);
    unsigned long long elements = 1ULL;
    for (unsigned int axis = 0u; ok && (axis < chunk->rank); axis += 1u)
    {
        const unsigned long long word = ZARR_SHARD_HEAD_WORDS + (ZARR_SHARD_AXIS_WORDS * axis);
        chunk->size[axis] = zarr_shard_word(record, word);
        chunk->chunk[axis] = zarr_shard_word(record, word + 1ULL);
        chunk->start[axis] = zarr_shard_word(record, word + 2ULL);
        chunk->tile[axis] = zarr_shard_word(record, word + 3ULL);
        ok = (chunk->chunk[axis] != 0ULL) && (chunk->start[axis] < chunk->size[axis]) &&
             (chunk->tile[axis] <= chunk->size[axis]) &&
             (chunk->chunk[axis] <= (ZARR_SHARD_CHUNK_ELEMENTS_MAX / elements)) &&
             ((axis != chunk->channel_axis) || (chunk->chunk[axis] == 1ULL));
        elements *= ok ? chunk->chunk[axis] : 1ULL;
    }
    // the cell of the chunk's coded bytes takes one byte more, and so the largest word would wrap to a cell of none
    return ok && (elements == side->pixel_stored[member]) && ((side->member_bytes[member] + 1ULL) != 0ULL);
}

// The chunk's elements cut from its image's `elements` into `out`, in the chunk's own order. A place past the array's
// end takes the fill value, as zarr writes a chunk at the array's edge. The image's c axis is 1 long, and so the
// chunk's place on it moves no element. The answer is 1, or 0 for an image too small
static int zarr_shard_gathered(const ZarrShardChunk *chunk, const unsigned char *elements, unsigned long long count,
                               unsigned char *out)
{
    const unsigned int rank = chunk->rank;
    const unsigned int last = rank - 1u;
    const unsigned long long bytes = chunk->element_bytes;
    unsigned long long stride[ENGINE_ARRAY_RANK];
    unsigned long long image = 1ULL;
    int fits = 1;
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        const int channel = (axis - 1u) == chunk->channel_axis;
        const unsigned long long size = channel ? 1ULL : chunk->size[axis - 1u];
        stride[axis - 1u] = channel ? 0ULL : image;
        // the image's elements fit the `count` bytes given, and so no product of its sizes passes a word
        fits = fits && (size <= ((count / bytes) / image));
        image *= fits ? size : 1ULL;
    }
    if (!fits || ((image * bytes) != count))
    {
        return 0;
    }
    unsigned char fill[8];
    for (unsigned int place = 0u; place < 8u; place += 1u)
    {
        fill[place] = (unsigned char)((chunk->fill >> (8u * place)) & 0xFFULL);
    }
    unsigned long long rows = 1ULL;
    for (unsigned int axis = 0u; axis < last; axis += 1u)
    {
        rows *= chunk->chunk[axis];
    }
    const unsigned long long run = chunk->chunk[last];
    const unsigned long long begin = chunk->start[last];
    const unsigned long long inside = ((chunk->size[last] - begin) < run) ? (chunk->size[last] - begin) : run;
    unsigned long long counter[ENGINE_ARRAY_RANK] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long at = 0ULL;
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        int within = 1;
        unsigned long long from = begin * stride[last];
        for (unsigned int axis = 0u; axis < last; axis += 1u)
        {
            const unsigned long long place = chunk->start[axis] + counter[axis];
            within = within && (place < chunk->size[axis]);
            from += place * stride[axis];
        }
        const unsigned long long kept = within ? inside : 0ULL;
        if (kept != 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[at * bytes], .src = &elements[from * bytes],
                       .bytes = (size_t)(kept * bytes));
        }
        for (unsigned long long element = kept; element < run; element += 1ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[(at + element) * bytes], .src = fill, .bytes = (size_t)bytes);
        }
        at += run;
        // the places of the axes before the last count as an odometer, the last of them the fastest
        for (unsigned int axis = last; axis > 0u; axis -= 1u)
        {
            counter[axis - 1u] += 1ULL;
            if (counter[axis - 1u] < chunk->chunk[axis - 1u])
            {
                break;
            }
            counter[axis - 1u] = 0ULL;
        }
    }
    return 1;
}

// The `written` bytes at `bytes` that a coder wrote for the chunk of member `member`, checked against the member's
// CRC-32 and bytes, then given to the sink. A chunk that its coder did not write under the record's settings or parse
// differs here, and the file never comes back as other bytes. 1, or 0 with the error set
static int zarr_shard_frame_given(ZarrShardWriter *writer, unsigned long long member, const unsigned char *bytes,
                                  long long written, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long frame_bytes = side->member_bytes[member];
    const int ok = ZARR_CHECK((written >= 0LL) && ((unsigned long long)written == frame_bytes) &&
                                  (zip_crc32(bytes, frame_bytes) == side->member_crc[member]),
                              &side->member_crc[member], error, ENGINE_ERROR_LOGIC) &&
                   ((writer->sink == NULL) || writer->sink(writer->context, member, bytes, frame_bytes));
    writer->chunks += ok ? 1ULL : 0ULL;
    writer->bytes += ok ? frame_bytes : 0ULL;
    return ok;
}

// The chunk of member `member` coded again from its elements in `raw`, in the chunk's own order. Its bytes and its
// CRC-32 must equal the member's, and it then goes to the sink. 1, or 0 with the error set
static int zarr_shard_chunk_given(ZarrShardWriter *writer, unsigned long long member, const ZarrShardChunk *chunk,
                                  unsigned char *raw, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long raw_bytes = side->pixel_stored[member] * chunk->element_bytes;
    const unsigned long long frame_bytes = side->member_bytes[member];
    const int coded = chunk->kind != ZARR_SHARD_RAW;
    unsigned char *const frame =
        coded ? (unsigned char *)platform_cell_taken((size_t)frame_bytes + 1u, platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY)
              : NULL;
    int ok = ZARR_CHECK(!coded || (frame != NULL), &frame, error, ENGINE_ERROR_RESOURCE);
    if (ok && (chunk->big_endian != 0ULL))
    {
        zarr_swap(raw, side->pixel_stored[member], (unsigned int)chunk->element_bytes);
    }
    long long written = (long long)raw_bytes;
    if (ok && (chunk->kind == ZARR_SHARD_ZSTD))
    {
        const ZstdLibzstdRequest request = {
            raw, raw_bytes, frame, frame_bytes, NULL, 0ULL, {(int)chunk->level, (unsigned int)chunk->checksum}};
        written = zstd_libzstd_encode(&request);
    }
    else if (ok && (chunk->kind == ZARR_SHARD_BLOSC))
    {
        const BloscReplayRequest request = {raw, raw_bytes, chunk->parse, chunk->parse_bytes, frame, frame_bytes};
        written = blosc_replay(&request);
    }
    ok = ok && zarr_shard_frame_given(writer, member, coded ? frame : raw, written, error);
    platform_cell_released(frame, platform_place_g_program_owner);
    return ok;
}

// The chunk of member `member` cut from its image's elements and given as zarr_shard_chunk_given gives it. 1, or 0
// with the error set
static int zarr_shard_chunk_written(ZarrShardWriter *writer, unsigned long long member, const ZarrShardChunk *chunk,
                                    const unsigned char *elements, unsigned long long count, EngineError *error)
{
    const unsigned long long raw_bytes = writer->side->pixel_stored[member] * chunk->element_bytes;
    unsigned char *const raw = (unsigned char *)platform_cell_taken(
        (size_t)raw_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = ZARR_CHECK(raw != NULL, &raw, error, ENGINE_ERROR_RESOURCE) &&
                   ZARR_CHECK(zarr_shard_gathered(chunk, elements, count, raw), chunk, error, ENGINE_ERROR_LOGIC) &&
                   zarr_shard_chunk_given(writer, member, chunk, raw, error);
    platform_cell_released(raw, platform_place_g_program_owner);
    return ok;
}

long zarr_shard_image(ZarrShardWriter *writer, const unsigned char *elements, unsigned long long count,
                      EngineError *error)
{
    if ((writer == NULL) || (error == NULL) || (writer->side == NULL))
    {
        return (long)ZARR_ERROR;
    }
    const EngineSideBytes *const side = writer->side;
    int ok = ZARR_CHECK(elements != NULL, &elements, error, ENGINE_ERROR_REQUEST);
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        if (side->pixel_stored[member] == 0ULL)
        {
            continue;
        }
        ok = ZARR_CHECK(zarr_shard_chunk_read(side, member, &chunk), &side->byte_start[member], error,
                        ENGINE_ERROR_LOGIC);
        ok = ok && ((chunk.image != writer->image) ||
                    zarr_shard_chunk_written(writer, member, &chunk, elements, count, error));
    }
    writer->image += 1ULL;
    return ok ? 0L : (long)ZARR_ERROR;
}

long zarr_shard_tiled(EngineSideBytes *side, const ZarrShardArray *arrays, unsigned int count, EngineError *error)
{
    if ((side == NULL) || (arrays == NULL) || (error == NULL))
    {
        return (long)ZARR_ERROR;
    }
    int ok = 1;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        if (side->pixel_stored[member] == 0ULL)
        {
            continue;
        }
        ok = ZARR_CHECK(zarr_shard_chunk_read(side, member, &chunk), &side->byte_start[member], error,
                        ENGINE_ERROR_LOGIC);
        // the array of the chunk is the last whose first image is not past the chunk's image
        unsigned int owner = 0u;
        for (unsigned int array = 0u; ok && (array < count); array += 1u)
        {
            owner = (arrays[array].image <= chunk.image) ? array : owner;
        }
        unsigned char *const record = &side->bytes[side->byte_start[member]];
        for (unsigned int axis = 0u; ok && (axis < chunk.rank); axis += 1u)
        {
            zarr_shard_word_put(record, ZARR_SHARD_HEAD_WORDS + (ZARR_SHARD_AXIS_WORDS * axis) + 3ULL,
                                arrays[owner].tile[axis]);
        }
    }
    return ok ? 0L : (long)ZARR_ERROR;
}

// The bytes that a chunk holds while it streams: its frame, its coder's stream and the stream of its read
static unsigned long long zarr_shard_stream_bytes(const EngineSideBytes *side, unsigned long long member,
                                                  const ZarrShardChunk *chunk)
{
    const unsigned long long raw_bytes = side->pixel_stored[member] * chunk->element_bytes;
    const int level = (int)chunk->level;
    return side->member_bytes[member] + 1ULL + zstd_libzstd_stream_held(raw_bytes, level) +
           zstd_stream_held(zstd_libzstd_window(raw_bytes, level));
}

unsigned long long zarr_shard_working(const EngineSideBytes *side)
{
    unsigned long long most = 0ULL;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; (side != NULL) && (member < side->leaves); member += 1ULL)
    {
        if ((side->pixel_stored[member] == 0ULL) || !zarr_shard_chunk_read(side, member, &chunk) ||
            (chunk.kind != ZARR_SHARD_ZSTD) || (chunk.checksum != 0ULL) || (chunk.big_endian != 0ULL))
        {
            continue;
        }
        // the cut is the first axis whose tile is shorter than the chunk, and each axis after it adds its chunks
        int cut = -1;
        int inside = 1;
        unsigned long long open = 1ULL;
        for (unsigned int axis = 0u; axis < chunk.rank; axis += 1u)
        {
            if (axis == chunk.channel_axis)
            {
                continue;
            }
            inside = inside && ((chunk.start[axis] + chunk.chunk[axis]) <= chunk.size[axis]);
            open *= (cut >= 0) ? ((chunk.size[axis] + chunk.chunk[axis] - 1ULL) / chunk.chunk[axis]) : 1ULL;
            cut = ((cut < 0) && (chunk.tile[axis] != 0ULL) && (chunk.tile[axis] < chunk.chunk[axis])) ? (int)axis
                                                                                                     : cut;
        }
        if ((cut < 0) || !inside)
        {
            continue;
        }
        const unsigned long long one = zarr_shard_stream_bytes(side, member, &chunk);
        most = ((open * one) > most) ? (open * one) : most;
    }
    return most;
}

// The chunks of the grid of `chunk` that its tiles keep open at one time, `leaves` at most. 0 where the image goes
// whole. The tiles go in the array's order. Up to the first axis where a tile cuts a chunk, a tile meets whole chunks
// alone. A row of tiles on that axis meets the chunks across it, and every chunk on each axis after it. Those stay open
// from one tile to the next, and with no such axis a chunk ends in the tile that opens it
static unsigned long long zarr_shard_open_count(const ZarrShardChunk *chunk, unsigned long long leaves)
{
    unsigned long long open = 1ULL;
    int cut = 0;
    for (unsigned int axis = 0u; axis < chunk->rank; axis += 1u)
    {
        if (axis == chunk->channel_axis)
        {
            continue;
        }
        const unsigned long long tile = chunk->tile[axis];
        const unsigned long long width = chunk->chunk[axis];
        if (tile == 0ULL)
        {
            return 0ULL;
        }
        unsigned long long across = (chunk->size[axis] / width) + (((chunk->size[axis] % width) != 0ULL) ? 1ULL : 0ULL);
        if ((cut == 0) && (tile != chunk->size[axis]))
        {
            cut = (tile % width) != 0ULL;
            // a tile that divides the chunk meets one, and any other may start and end inside a chunk
            across = (cut == 0) ? (tile / width) : (((width % tile) == 0ULL) ? 1ULL : ((tile / width) + 2ULL));
        }
        // a count past the side's own chunks stops there, and so no product wraps
        open = (across > (leaves / open)) ? leaves : (open * across);
    }
    return (cut != 0) ? open : 1ULL;
}

ZarrShardHeld zarr_shard_open_held(const EngineSideBytes *side)
{
    ZarrShardHeld held = {0ULL, 0ULL, 0ULL, 0ULL};
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; (side != NULL) && (member < side->leaves); member += 1ULL)
    {
        const int read = (side->pixel_stored[member] != 0ULL) && zarr_shard_chunk_read(side, member, &chunk);
        const unsigned long long open = read ? zarr_shard_open_count(&chunk, side->leaves) : 0ULL;
        if (open == 0ULL)
        {
            continue;
        }
        // A chunk streams where a tile cuts it and it lies whole inside its array, as zarr_shard_working takes it
        int streamed = (chunk.kind == ZARR_SHARD_ZSTD) && (chunk.checksum == 0ULL) && (chunk.big_endian == 0ULL);
        int cut = 0;
        unsigned long long tile_elements = 1ULL;
        for (unsigned int axis = 0u; axis < chunk.rank; axis += 1u)
        {
            const int channel = axis == chunk.channel_axis;
            streamed = streamed && (channel || (chunk.chunk[axis] <= (chunk.size[axis] - chunk.start[axis])));
            cut = cut || (!channel && (chunk.tile[axis] < chunk.chunk[axis]));
            tile_elements *= channel ? 1ULL : chunk.tile[axis];
        }
        const unsigned long long one = (streamed && cut) ? zarr_shard_stream_bytes(side, member, &chunk)
                                                         : ((side->pixel_stored[member] * chunk.element_bytes) + 1ULL);
        const unsigned long long bytes = (one > (~0ULL / open)) ? ~0ULL : (open * one);
        if (bytes > held.bytes)
        {
            held = (ZarrShardHeld){open, bytes, tile_elements, chunk.element_bytes};
        }
    }
    return held;
}

// The table of the open chunks, with room for the most that a grid of the side keeps open. It lasts as long as its
// chunks do, and so it lies on their tier, under them. 1, or 0 with the error set
static int zarr_shard_open_tabled(ZarrShardWriter *writer, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; member < side->leaves; member += 1ULL)
    {
        const int read = (side->pixel_stored[member] != 0ULL) && zarr_shard_chunk_read(side, member, &chunk);
        const unsigned long long open = read ? zarr_shard_open_count(&chunk, side->leaves) : 0ULL;
        writer->open_most = (open > writer->open_most) ? open : writer->open_most;
    }
    if (writer->open_most != 0ULL)
    {
        writer->open = (ZarrShardOpen *)platform_cell_cleared(writer->open_most, sizeof(ZarrShardOpen),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    }
    return ZARR_CHECK((writer->open_most == 0ULL) || (writer->open != NULL), &writer->open, error,
                      ENGINE_ERROR_RESOURCE);
}

long zarr_shard_begun(ZarrShardWriter *writer, const EngineSideBytes *side, ZarrShardSink sink, void *context,
                      EngineError *error)
{
    if ((writer == NULL) || (error == NULL))
    {
        return (long)ZARR_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer, .bytes = sizeof(*writer), .val = 0);
    writer->side = side;
    writer->sink = sink;
    writer->context = context;
    if (!ZARR_CHECK((side != NULL) && (side->leaves != 0ULL), writer, error, ENGINE_ERROR_REQUEST))
    {
        return (long)ZARR_ERROR;
    }
    return zarr_shard_open_tabled(writer, error) ? 0L : (long)ZARR_ERROR;
}

// The grid of the image `image` from the record of its first chunk into `grid`. 1 where the side holds a chunk of the
// image. A tiled image has a tile on each axis but its c axis
static int zarr_shard_grid_read(const EngineSideBytes *side, unsigned long long image, ZarrShardGrid *grid)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = grid, .bytes = sizeof(*grid), .val = 0);
    grid->image = image;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; member < side->leaves; member += 1ULL)
    {
        if ((side->pixel_stored[member] == 0ULL) || !zarr_shard_chunk_read(side, member, &chunk) ||
            (chunk.image != image))
        {
            continue;
        }
        grid->found = 1u;
        grid->rank = chunk.rank;
        grid->channel_axis = chunk.channel_axis;
        grid->channel = (chunk.channel_axis < chunk.rank) ? chunk.start[chunk.channel_axis] : 0ULL;
        grid->element_bytes = chunk.element_bytes;
        unsigned long long tiles = 1ULL;
        unsigned int cut = 0u;
        unsigned int whole = 0u;
        for (unsigned int axis = 0u; axis < chunk.rank; axis += 1u)
        {
            grid->size[axis] = chunk.size[axis];
            grid->tile[axis] = chunk.tile[axis];
            if (axis == chunk.channel_axis)
            {
                continue;
            }
            cut |= (chunk.tile[axis] != 0ULL) ? 1u : 0u;
            whole |= (chunk.tile[axis] == 0ULL) ? 1u : 0u;
            tiles *= (chunk.tile[axis] != 0ULL) ? ((chunk.size[axis] + chunk.tile[axis] - 1ULL) / chunk.tile[axis])
                                                : 1ULL;
        }
        // a grid with an axis of no tile is no grid, and so its image goes whole
        grid->tiles = (cut != 0u) && (whole == 0u) ? tiles : 0ULL;
        return 1;
    }
    return 0;
}

// the grid of the writer's next image, read again where the writer is past the grid it holds
static const ZarrShardGrid *zarr_shard_grid_of(ZarrShardWriter *writer)
{
    if ((writer->grid.found == 0u) || (writer->grid.image != writer->image))
    {
        (void)zarr_shard_grid_read(writer->side, writer->image, &writer->grid);
    }
    return &writer->grid;
}

unsigned long long zarr_shard_tiles(ZarrShardWriter *writer)
{
    return ((writer == NULL) || (writer->side == NULL)) ? 0ULL : zarr_shard_grid_of(writer)->tiles;
}

unsigned long long zarr_shard_crystals(const EngineSideBytes *side, unsigned long long images)
{
    unsigned long long crystals = 0ULL;
    ZarrShardGrid grid;
    for (unsigned long long image = 0ULL; (side != NULL) && (image < images); image += 1ULL)
    {
        (void)zarr_shard_grid_read(side, image, &grid);
        crystals += (grid.tiles != 0ULL) ? grid.tiles : 1ULL;
    }
    return crystals;
}

void zarr_shard_tile_box(const ZarrShardWriter *writer, unsigned long long ahead, unsigned long long *low,
                         unsigned long long *high)
{
    const ZarrShardGrid *const grid = &writer->grid;
    unsigned long long index = writer->tile + ahead;
    // the tile's place on each axis counts as an odometer, the last axis the fastest
    for (unsigned int axis = grid->rank; axis > 0u; axis -= 1u)
    {
        const unsigned int at = axis - 1u;
        if (at == grid->channel_axis)
        {
            low[at] = grid->channel;
            high[at] = grid->channel + 1ULL;
            continue;
        }
        const unsigned long long tile = (grid->tile[at] != 0ULL) ? grid->tile[at] : grid->size[at];
        const unsigned long long count = (grid->size[at] + tile - 1ULL) / tile;
        low[at] = (index % count) * tile;
        high[at] = ((low[at] + tile) < grid->size[at]) ? (low[at] + tile) : grid->size[at];
        index /= count;
    }
}

// The part of a tile's elements in the box `low` to `high` copied into the chunk's `raw`. `tile_low` and `tile_high`
// give the tile's box. The tile and the chunk each lie in the array's order with the c axis 1 long
static void zarr_shard_box_copied(const ZarrShardChunk *chunk, const unsigned long long *tile_low,
                                  const unsigned long long *tile_high, const unsigned long long *low,
                                  const unsigned long long *high, const unsigned char *elements, unsigned char *raw)
{
    const unsigned int rank = chunk->rank;
    const unsigned int last = rank - 1u;
    const unsigned long long bytes = chunk->element_bytes;
    unsigned long long tile_stride[ENGINE_ARRAY_RANK];
    unsigned long long chunk_stride[ENGINE_ARRAY_RANK];
    unsigned long long tile_span = 1ULL;
    unsigned long long chunk_span = 1ULL;
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        const unsigned int at = axis - 1u;
        const int channel = at == chunk->channel_axis;
        tile_stride[at] = channel ? 0ULL : tile_span;
        chunk_stride[at] = channel ? 0ULL : chunk_span;
        tile_span *= channel ? 1ULL : (tile_high[at] - tile_low[at]);
        chunk_span *= channel ? 1ULL : chunk->chunk[at];
    }
    const unsigned long long run = (last == chunk->channel_axis) ? 1ULL : (high[last] - low[last]);
    unsigned long long place[ENGINE_ARRAY_RANK];
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        place[axis] = low[axis];
    }
    int more = 1;
    while (more)
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            from += (place[axis] - tile_low[axis]) * tile_stride[axis];
            to += (place[axis] - chunk->start[axis]) * chunk_stride[axis];
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &raw[to * bytes], .src = &elements[from * bytes],
                   .bytes = (size_t)(run * bytes));
        // the places of the axes before the last count as an odometer
        more = 0;
        for (unsigned int axis = last; (more == 0) && (axis > 0u); axis -= 1u)
        {
            place[axis - 1u] += 1ULL;
            more = place[axis - 1u] < high[axis - 1u];
            place[axis - 1u] = more ? place[axis - 1u] : low[axis - 1u];
        }
    }
}

// The open chunk of member `member`, taken where the writer holds none. A chunk `streamed` takes its coder's stream
// and the cell of its frame. Each other chunk's elements start as the fill value, as zarr writes a chunk at the
// array's edge. NULL where the pool has no room, with the error set
static ZarrShardOpen *zarr_shard_opened(ZarrShardWriter *writer, unsigned long long member,
                                        const ZarrShardChunk *chunk, int streamed, EngineError *error)
{
    for (unsigned long long at = 0ULL; at < writer->opened; at += 1ULL)
    {
        if (writer->open[at].member == member)
        {
            return &writer->open[at];
        }
    }
    const unsigned long long elements = writer->side->pixel_stored[member];
    const unsigned long long bytes = chunk->element_bytes;
    // the table has room for each chunk of a grid, and only a damaged side opens more than its grid has
    if (!ZARR_CHECK(writer->opened < writer->open_most, &writer->opened, error, ENGINE_ERROR_LOGIC))
    {
        return NULL;
    }
    ZarrShardOpen *const open = &writer->open[writer->opened];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = open, .bytes = sizeof(*open), .val = 0);
    open->member = member;
    // The chunk lasts across the calls of the tiles that fill it, and no caller holds it. Its cells thus go on the
    // persistent tier. A streamed chunk holds its frame and its coder's window, and no element
    if (streamed)
    {
        const unsigned long long frame_bytes = writer->side->member_bytes[member];
        const ZstdLibzstdRecipe recipe = {(int)chunk->level, (unsigned int)chunk->checksum};
        open->frame = (unsigned char *)platform_cell_taken((size_t)frame_bytes + 1u, platform_place_g_program_owner,
                                                           PLATFORM_TIER_PERSISTENT);
        const int begun = (open->frame != NULL) && (zstd_libzstd_stream_begun(&open->stream, elements * bytes, recipe,
                                                                              open->frame, frame_bytes) == 0L);
        if (!ZARR_CHECK(begun, &open->frame, error, ENGINE_ERROR_RESOURCE))
        {
            platform_cell_released(open->frame, platform_place_g_program_owner);
            return NULL;
        }
        writer->opened += 1ULL;
        return open;
    }
    unsigned char *const raw =
        (unsigned char *)platform_cell_taken((size_t)(elements * bytes) + 1u, platform_place_g_program_owner,
                                             PLATFORM_TIER_PERSISTENT);
    if (!ZARR_CHECK(raw != NULL, &writer->opened, error, ENGINE_ERROR_RESOURCE))
    {
        return NULL;
    }
    unsigned char fill[8];
    for (unsigned int place = 0u; place < 8u; place += 1u)
    {
        fill[place] = (unsigned char)((chunk->fill >> (8u * place)) & 0xFFULL);
    }
    if (chunk->fill == 0ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = raw, .bytes = (size_t)(elements * bytes), .val = 0);
    }
    for (unsigned long long element = 0ULL; (chunk->fill != 0ULL) && (element < elements); element += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &raw[element * bytes], .src = fill, .bytes = (size_t)bytes);
    }
    open->raw = raw;
    writer->opened += 1ULL;
    return open;
}

// Every cell of the open chunk back to its pool
static void zarr_shard_open_released(ZarrShardOpen *open)
{
    zstd_libzstd_stream_released(&open->stream);
    platform_cell_released(open->frame, platform_place_g_program_owner);
    platform_cell_released(open->raw, platform_place_g_program_owner);
    open->frame = NULL;
    open->raw = NULL;
}

// The place in the chunk's own order of the element at `place`, its c axis 1 long
static unsigned long long zarr_shard_chunk_place(const ZarrShardChunk *chunk, const unsigned long long *place)
{
    unsigned long long at = 0ULL;
    for (unsigned int axis = 0u; axis < chunk->rank; axis += 1u)
    {
        const int channel = axis == chunk->channel_axis;
        at = (at * (channel ? 1ULL : chunk->chunk[axis])) + (channel ? 0ULL : (place[axis] - chunk->start[axis]));
    }
    return at;
}

// 1 where the box `low` to `high` of `meets` elements is one run of the chunk's bytes that starts at `held`
static int zarr_shard_run_next(const ZarrShardChunk *chunk, const unsigned long long *low,
                               const unsigned long long *high, unsigned long long meets, unsigned long long held)
{
    unsigned long long last[ENGINE_ARRAY_RANK];
    for (unsigned int axis = 0u; axis < chunk->rank; axis += 1u)
    {
        last[axis] = high[axis] - 1ULL;
    }
    const unsigned long long first = zarr_shard_chunk_place(chunk, low);
    return (first == held) && ((zarr_shard_chunk_place(chunk, last) - first + 1ULL) == meets);
}

// 1 where the chunk goes to its coder as its tiles come. It must be a zstd chunk with no checksum, in the order of its
// element's bytes, and lie whole inside its array. Its first tile must lie inside it and start it as one run
static int zarr_shard_streams(const ZarrShardChunk *chunk, const unsigned long long *tile_low,
                              const unsigned long long *tile_high, const unsigned long long *low,
                              const unsigned long long *high, unsigned long long meets)
{
    int inside = (chunk->kind == ZARR_SHARD_ZSTD) && (chunk->checksum == 0ULL) && (chunk->big_endian == 0ULL);
    for (unsigned int axis = 0u; inside && (axis < chunk->rank); axis += 1u)
    {
        inside = (axis == chunk->channel_axis) ||
                 (((chunk->start[axis] + chunk->chunk[axis]) <= chunk->size[axis]) && (tile_low[axis] == low[axis]) &&
                  (tile_high[axis] == high[axis]));
    }
    return inside && zarr_shard_run_next(chunk, low, high, meets, 0ULL);
}

// The box where the tile `tile_low` to `tile_high` meets the chunk into `low` and `high`, and the chunk's elements
// inside the array into `inside`. The c axis holds the image's channel alone. The elements of the box
static unsigned long long zarr_shard_meets(const ZarrShardChunk *chunk, const unsigned long long *tile_low,
                                           const unsigned long long *tile_high, unsigned long long *low,
                                           unsigned long long *high, unsigned long long *inside)
{
    unsigned long long meets = 1ULL;
    *inside = 1ULL;
    for (unsigned int axis = 0u; axis < chunk->rank; axis += 1u)
    {
        const unsigned long long end = ((chunk->start[axis] + chunk->chunk[axis]) < chunk->size[axis])
                                           ? (chunk->start[axis] + chunk->chunk[axis])
                                           : chunk->size[axis];
        low[axis] = (tile_low[axis] > chunk->start[axis]) ? tile_low[axis] : chunk->start[axis];
        high[axis] = (tile_high[axis] < end) ? tile_high[axis] : end;
        meets *= (low[axis] < high[axis]) ? (high[axis] - low[axis]) : 0ULL;
        *inside *= end - chunk->start[axis];
    }
    return meets;
}

// 1 where the chunk is of the grid's array: its rank, its c axis, the bytes of its element and its sizes. Each record
// names these for itself, and a tile's box and elements are the grid's
static int zarr_shard_of_grid(const ZarrShardChunk *chunk, const ZarrShardGrid *grid)
{
    int same = (chunk->rank == grid->rank) && (chunk->channel_axis == grid->channel_axis) &&
               (chunk->element_bytes == grid->element_bytes);
    for (unsigned int axis = 0u; same && (axis < grid->rank); axis += 1u)
    {
        same = chunk->size[axis] == grid->size[axis];
    }
    return same;
}

// The chunk of member `member` into `chunk`, and the first tile that meets it into `first`. The boxes of the tiles part
// the array, and so the first is the tile that holds the chunk's first element. 1 where three things are true. The
// chunk is of the writer's image. It streams from that tile as zarr_shard_tile decides it. That tile lies at or past
// the writer's next tile
static int zarr_shard_streamed_at(const ZarrShardWriter *writer, unsigned long long member, ZarrShardChunk *chunk,
                                  unsigned long long *first)
{
    const EngineSideBytes *const side = writer->side;
    const ZarrShardGrid *const grid = &writer->grid;
    if ((side->pixel_stored[member] == 0ULL) || !zarr_shard_chunk_read(side, member, chunk) ||
        (chunk->image != writer->image) || !zarr_shard_of_grid(chunk, grid))
    {
        return 0;
    }
    unsigned long long index = 0ULL;
    for (unsigned int axis = 0u; axis < grid->rank; axis += 1u)
    {
        if (axis == grid->channel_axis)
        {
            continue;
        }
        const unsigned long long tile = (grid->tile[axis] != 0ULL) ? grid->tile[axis] : grid->size[axis];
        index = (index * ((grid->size[axis] + tile - 1ULL) / tile)) + (chunk->start[axis] / tile);
    }
    *first = index;
    if (index < writer->tile)
    {
        return 0;
    }
    unsigned long long tile_low[ENGINE_ARRAY_RANK];
    unsigned long long tile_high[ENGINE_ARRAY_RANK];
    unsigned long long low[ENGINE_ARRAY_RANK];
    unsigned long long high[ENGINE_ARRAY_RANK];
    unsigned long long inside = 0ULL;
    zarr_shard_tile_box(writer, index - writer->tile, tile_low, tile_high);
    const unsigned long long meets = zarr_shard_meets(chunk, tile_low, tile_high, low, high, &inside);
    return (meets != 0ULL) && zarr_shard_streams(chunk, tile_low, tile_high, low, high, meets);
}

long zarr_shard_ahead_opened(ZarrShardWriter *writer, EngineError *error)
{
    if ((writer == NULL) || (error == NULL) || (writer->side == NULL))
    {
        return (long)ZARR_ERROR;
    }
    const EngineSideBytes *const side = writer->side;
    const ZarrShardGrid *const grid = zarr_shard_grid_of(writer);
    int ok = 1;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; ok && (grid->tiles != 0ULL) && (member < side->leaves); member += 1ULL)
    {
        unsigned long long first = 0ULL;
        if (zarr_shard_streamed_at(writer, member, &chunk, &first) && (first == writer->tile))
        {
            ok = zarr_shard_opened(writer, member, &chunk, 1, error) != NULL;
        }
    }
    return ok ? 0L : (long)ZARR_ERROR;
}

unsigned long long zarr_shard_tiles_open(ZarrShardWriter *writer)
{
    const ZarrShardGrid *const grid = zarr_shard_grid_of(writer);
    unsigned long long most = (grid->tiles > writer->tile) ? (grid->tiles - writer->tile) : 0ULL;
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; (most != 0ULL) && (member < writer->side->leaves); member += 1ULL)
    {
        unsigned long long first = 0ULL;
        if (zarr_shard_streamed_at(writer, member, &chunk, &first) && (first > writer->tile) &&
            ((first - writer->tile) < most))
        {
            most = first - writer->tile;
        }
    }
    return most;
}

long zarr_shard_tile(ZarrShardWriter *writer, const unsigned char *elements, unsigned long long count,
                     EngineError *error)
{
    if ((writer == NULL) || (error == NULL) || (writer->side == NULL))
    {
        return (long)ZARR_ERROR;
    }
    const EngineSideBytes *const side = writer->side;
    const ZarrShardGrid *const grid = zarr_shard_grid_of(writer);
    unsigned long long tile_low[ENGINE_ARRAY_RANK];
    unsigned long long tile_high[ENGINE_ARRAY_RANK];
    zarr_shard_tile_box(writer, 0ULL, tile_low, tile_high);
    unsigned long long expected = grid->element_bytes;
    for (unsigned int axis = 0u; axis < grid->rank; axis += 1u)
    {
        expected *= tile_high[axis] - tile_low[axis];
    }
    int ok = ZARR_CHECK((elements != NULL) && (grid->tiles != 0ULL) && (writer->tile < grid->tiles) &&
                            (count == expected),
                        &writer->tile, error, ENGINE_ERROR_REQUEST);
    ZarrShardChunk chunk;
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        if (side->pixel_stored[member] == 0ULL)
        {
            continue;
        }
        ok = ZARR_CHECK(zarr_shard_chunk_read(side, member, &chunk), &side->byte_start[member], error,
                        ENGINE_ERROR_LOGIC);
        if (!ok || (chunk.image != writer->image))
        {
            continue;
        }
        ok = ZARR_CHECK(zarr_shard_of_grid(&chunk, grid), &side->byte_start[member], error, ENGINE_ERROR_LOGIC);
        if (!ok)
        {
            continue;
        }
        unsigned long long low[ENGINE_ARRAY_RANK];
        unsigned long long high[ENGINE_ARRAY_RANK];
        unsigned long long inside = 0ULL;
        const unsigned long long meets = zarr_shard_meets(&chunk, tile_low, tile_high, low, high, &inside);
        if (meets == 0ULL)
        {
            continue;
        }
        const int streamed = zarr_shard_streams(&chunk, tile_low, tile_high, low, high, meets);
        ZarrShardOpen *const open = zarr_shard_opened(writer, member, &chunk, streamed, error);
        ok = open != NULL;
        if (!ok)
        {
            continue;
        }
        // A streamed chunk takes the tile's elements as the next run of its bytes, in its own order. Each other chunk
        // takes them at their places
        if (open->frame != NULL)
        {
            ok = ZARR_CHECK(zarr_shard_run_next(&chunk, low, high, meets, open->held), &open->held, error,
                            ENGINE_ERROR_LOGIC) &&
                 ZARR_CHECK(zstd_libzstd_stream_put(&open->stream, elements, meets * chunk.element_bytes) == 0L,
                            &open->stream, error, ENGINE_ERROR_RESOURCE);
        }
        else
        {
            zarr_shard_box_copied(&chunk, tile_low, tile_high, low, high, elements, open->raw);
        }
        open->held += meets;
        if (!ok || (open->held != inside))
        {
            continue;
        }
        // the chunk is whole, and so it goes, and the last open chunk takes its place in the table
        ok = (open->frame != NULL)
                 ? zarr_shard_frame_given(writer, member, open->frame, zstd_libzstd_stream_ended(&open->stream), error)
                 : zarr_shard_chunk_given(writer, member, &chunk, open->raw, error);
        zarr_shard_open_released(open);
        writer->opened -= 1ULL;
        *open = writer->open[writer->opened];
    }
    writer->tile += 1ULL;
    // the image ends with its last tile, and each of its chunks is then whole
    if (ok && (writer->tile == grid->tiles))
    {
        ok = ZARR_CHECK(writer->opened == 0ULL, &writer->opened, error, ENGINE_ERROR_LOGIC);
        writer->image += 1ULL;
        writer->tile = 0ULL;
    }
    return ok ? 0L : (long)ZARR_ERROR;
}

void zarr_shard_released(ZarrShardWriter *writer)
{
    for (unsigned long long at = 0ULL; (writer != NULL) && (at < writer->opened); at += 1ULL)
    {
        zarr_shard_open_released(&writer->open[at]);
    }
    if (writer != NULL)
    {
        platform_cell_released(writer->open, platform_place_g_program_owner);
        writer->open = NULL;
        writer->open_most = 0ULL;
        writer->opened = 0ULL;
    }
}

long long zarr_shard_ended(ZarrShardWriter *writer, EngineError *error)
{
    if ((writer == NULL) || (error == NULL) || (writer->side == NULL))
    {
        return ZARR_ERROR;
    }
    const EngineSideBytes *const side = writer->side;
    unsigned long long chunks = 0ULL;
    int ok = 1;
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        const unsigned char *const bytes = &side->bytes[side->byte_start[member]];
        const unsigned long long count = side->byte_start[member + 1ULL] - side->byte_start[member];
        const int whole = side->pixel_stored[member] == 0ULL;
        chunks += whole ? 0ULL : 1ULL;
        ok = !whole ||
             (ZARR_CHECK((count == side->member_bytes[member]) && (zip_crc32(bytes, count) == side->member_crc[member]),
                         &side->member_crc[member], error, ENGINE_ERROR_LOGIC) &&
              ((writer->sink == NULL) || writer->sink(writer->context, member, bytes, count)));
        writer->bytes += (ok && whole) ? count : 0ULL;
    }
    // each chunk names an image, and an image the shard lacks leaves its chunks unwritten
    ok = ok && ZARR_CHECK(chunks == writer->chunks, &writer->chunks, error, ENGINE_ERROR_LOGIC);
    return ok ? (long long)writer->bytes : ZARR_ERROR;
}
