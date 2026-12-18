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
        ok = ok && (layout->chunk[axis] <= (ZARR_SHARD_CHUNK_ELEMENTS_MAX / count));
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
    return ZARR_CHECK((side != NULL) && (side->leaves != 0ULL), writer, error, ENGINE_ERROR_REQUEST) ? 0L
                                                                                                     : (long)ZARR_ERROR;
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
        ok = (chunk->chunk[axis] != 0ULL) && (chunk->start[axis] < chunk->size[axis]) &&
             (chunk->chunk[axis] <= (ZARR_SHARD_CHUNK_ELEMENTS_MAX / elements)) &&
             ((axis != chunk->channel_axis) || (chunk->chunk[axis] == 1ULL));
        elements *= ok ? chunk->chunk[axis] : 1ULL;
    }
    return ok && (elements == side->pixel_stored[member]);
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

// The chunk of member `member` coded again from its image's elements and checked against the member's CRC-32 and
// bytes, then given to the sink. 1, or 0 with the error set
static int zarr_shard_chunk_written(ZarrShardWriter *writer, unsigned long long member, const ZarrShardChunk *chunk,
                                    const unsigned char *elements, unsigned long long count, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long raw_bytes = side->pixel_stored[member] * chunk->element_bytes;
    const unsigned long long frame_bytes = side->member_bytes[member];
    const int coded = chunk->kind != ZARR_SHARD_RAW;
    unsigned char *const raw = (unsigned char *)platform_cell_taken(
        (size_t)raw_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const frame =
        (coded && (raw != NULL))
            ? (unsigned char *)platform_cell_taken((size_t)frame_bytes + 1u, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
            : NULL;
    int ok = ZARR_CHECK((raw != NULL) && (!coded || (frame != NULL)), &raw, error, ENGINE_ERROR_RESOURCE) &&
             ZARR_CHECK(zarr_shard_gathered(chunk, elements, count, raw), chunk, error, ENGINE_ERROR_LOGIC);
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
    const unsigned char *const bytes = coded ? frame : raw;
    // a chunk that its coder did not write under the record's settings or parse differs here, and the file never
    // comes back as other bytes
    ok = ok &&
         ZARR_CHECK((written >= 0LL) && ((unsigned long long)written == frame_bytes) &&
                        (zip_crc32(bytes, frame_bytes) == side->member_crc[member]),
                    &side->member_crc[member], error, ENGINE_ERROR_LOGIC) &&
         ((writer->sink == NULL) || writer->sink(writer->context, member, bytes, frame_bytes));
    platform_cell_released(frame, platform_place_g_program_owner);
    platform_cell_released(raw, platform_place_g_program_owner);
    writer->chunks += ok ? 1ULL : 0ULL;
    writer->bytes += ok ? frame_bytes : 0ULL;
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
