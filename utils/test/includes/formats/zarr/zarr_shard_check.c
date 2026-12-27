// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zarr_shard_check.c: a zarr store's construction set and its writer (zarr_shard.c). The check writes a store of two
// arrays and a few other files. It fills the construction set from the store, and writes the store back from its
// images.
//
// Array "a" is uint16 on c y x, 2 x 5 x 7, in chunks of 1 x 3 x 4 under zstd at level 3. Its edge chunks hold the fill
// value 9 past the array. Array "b" is big-endian uint16 on y x, 4 x 6, in raw chunks of 2 x 6. The store also holds a
// name past a's grid, a name of the wrong rank, and files outside the arrays. Those go whole.
//
// A changed sample, a stop before the last image, a damaged record, a short image and a chunk over two channels each
// give an error.
//
//     utils/test/includes/formats/zarr/zarr_shard_check.sh
#include "../../../../../includes/codecs/zip/zip.h"
#include "../../../../../includes/codecs/zstd/zstd.h"
#include "../../../../../includes/formats/zarr/zarr.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_MEMBERS 32u
#define CHECK_MEMBER_BYTES 4096u
#define CHECK_PATH 1024u

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// each member the writer gives, and how many times it gave it
typedef struct
{
    unsigned char bytes[CHECK_MEMBERS][CHECK_MEMBER_BYTES];
    unsigned long long count[CHECK_MEMBERS];
    unsigned int given[CHECK_MEMBERS];
} CheckSink;

static CheckSink s_sink;

static int check_sunk(void *context, unsigned long long member, const unsigned char *bytes, unsigned long long count)
{
    (void)context;
    if ((member >= CHECK_MEMBERS) || (count > CHECK_MEMBER_BYTES))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sink.bytes[member], .src = bytes, .bytes = (embed_word)count);
    s_sink.count[member] = count;
    s_sink.given[member] += 1u;
    return 1;
}

static void check_path(char *path, const char *root, const char *name)
{
    VerbaLinea line = mmgr_line_over(path, CHECK_PATH);
    mmgr_line_put(&line, root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// the file `name` under `root`, its folders made
static int check_file(const char *root, const char *name, const unsigned char *bytes, unsigned long long count)
{
    char path[CHECK_PATH];
    check_path(path, root, name);
    char folder[CHECK_PATH];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = path, .bytes = CHECK_PATH);
    unsigned long long last = 0ULL;
    for (unsigned long long at = 0ULL; folder[at] != '\0'; at += 1ULL)
    {
        last = (folder[at] == '/') ? at : last;
    }
    folder[last] = '\0';
    return platform_folders_made(folder, 0755u) && platform_file_written(path, bytes, count);
}

static int check_text(const char *root, const char *name, const char *text)
{
    unsigned long long count = 0ULL;
    while (text[count] != '\0')
    {
        count += 1ULL;
    }
    return check_file(root, name, (const unsigned char *)text, count);
}

// array a's sample at c y x, and array b's at y x
static unsigned int check_a(unsigned int c, unsigned int y, unsigned int x)
{
    return ((c * 1000u) + (y * 37u) + (x * 11u) + ((y * x) % 5u)) & 0xFFFFu;
}

static unsigned int check_b(unsigned int y, unsigned int x)
{
    return (0x1200u + (y * 0x101u) + (x * 3u)) & 0xFFFFu;
}

static ZarrLayout s_layout_a;
static ZarrLayout s_layout_b;
static ZarrShardArray s_arrays[2];

static void check_layouts(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_layout_a, .bytes = EMBED_SIZEOF(s_layout_a), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_layout_b, .bytes = EMBED_SIZEOF(s_layout_b), .val = 0);
    ZarrLayout *const a = &s_layout_a;
    a->format = ZARR_FORMAT_V3;
    a->extent.rank = 3u;
    a->extent.sizes[0] = 2ULL;
    a->extent.sizes[1] = 5ULL;
    a->extent.sizes[2] = 7ULL;
    a->extent.element_bytes = 2u;
    a->extent.axes[0] = 'c';
    a->extent.axes[1] = 'y';
    a->extent.axes[2] = 'x';
    a->chunk[0] = 1ULL;
    a->chunk[1] = 3ULL;
    a->chunk[2] = 4ULL;
    a->separator = '/';
    a->prefixed = 1u;
    a->chain.count = 1u;
    a->chain.codec[0] = ENGINE_CODEC_ZSTD;
    a->chain.zstd_level = 3;
    a->fill[0] = 9u;
    ZarrLayout *const b = &s_layout_b;
    b->format = ZARR_FORMAT_V3;
    b->extent.rank = 2u;
    b->extent.sizes[0] = 4ULL;
    b->extent.sizes[1] = 6ULL;
    b->extent.element_bytes = 2u;
    b->extent.axes[0] = 'y';
    b->extent.axes[1] = 'x';
    b->chunk[0] = 2ULL;
    b->chunk[1] = 6ULL;
    b->separator = '/';
    b->prefixed = 1u;
    b->big_endian = 1u;
    for (unsigned int axis = 0u; axis < ENGINE_ARRAY_RANK; axis += 1u)
    {
        a->order[axis] = axis;
        b->order[axis] = axis;
    }
    s_arrays[0].path = "a";
    s_arrays[0].layout = a;
    s_arrays[0].image = 0ULL;
    s_arrays[0].channel_axis = 0;
    s_arrays[1].path = "b";
    s_arrays[1].layout = b;
    s_arrays[1].image = 2ULL;
    s_arrays[1].channel_axis = -1;
}

// The store under `root`: a's 8 chunks coded at level 3, b's 2 raw chunks, and the other files. 1 where every file is
// on the disk
static int check_store(const char *root)
{
    int ok =
        check_text(root, "zarr.json", "{\"zarr_format\": 3, \"node_type\": \"group\"}\n") &&
        check_text(root, "notes.txt", "not a chunk\n") && check_text(root, "a/zarr.json", "{\"array\": \"a\"}\n") &&
        check_text(root, "b/zarr.json", "{\"array\": \"b\"}\n") &&
        check_text(root, "a/c/9/9/9", "a name past the grid\n") && check_text(root, "a/c/7/0", "a name of rank 2\n");
    unsigned char raw[64];
    unsigned char frame[256];
    char name[64];
    for (unsigned int c = 0u; ok && (c < 2u); c += 1u)
    {
        for (unsigned int cy = 0u; ok && (cy < 2u); cy += 1u)
        {
            for (unsigned int cx = 0u; ok && (cx < 2u); cx += 1u)
            {
                unsigned int at = 0u;
                for (unsigned int y = cy * 3u; y < (cy * 3u) + 3u; y += 1u)
                {
                    for (unsigned int x = cx * 4u; x < (cx * 4u) + 4u; x += 1u)
                    {
                        const unsigned int value = ((y < 5u) && (x < 7u)) ? check_a(c, y, x) : 9u;
                        raw[at] = (unsigned char)(value & 0xFFu);
                        raw[at + 1u] = (unsigned char)(value >> 8u);
                        at += 2u;
                    }
                }
                const ZstdLibzstdRequest request = {raw, 24ULL, frame, EMBED_SIZEOF(frame), EMBED_NULL, 0ULL, {3, 0u}};
                const long long bytes = zstd_libzstd_encode(&request);
                VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
                mmgr_line_put(&line, "a/c/");
                mmgr_line_decimal(&line, c, 1u);
                mmgr_line_ch(&line, '/');
                mmgr_line_decimal(&line, cy, 1u);
                mmgr_line_ch(&line, '/');
                mmgr_line_decimal(&line, cx, 1u);
                (void)mmgr_line_finish(&line);
                ok = (bytes > 0LL) && check_file(root, name, frame, (unsigned long long)bytes);
            }
        }
    }
    for (unsigned int cy = 0u; ok && (cy < 2u); cy += 1u)
    {
        unsigned int at = 0u;
        for (unsigned int y = cy * 2u; y < (cy * 2u) + 2u; y += 1u)
        {
            for (unsigned int x = 0u; x < 6u; x += 1u)
            {
                raw[at] = (unsigned char)(check_b(y, x) >> 8u);
                raw[at + 1u] = (unsigned char)(check_b(y, x) & 0xFFu);
                at += 2u;
            }
        }
        ok = check_file(root, (cy == 0u) ? "b/c/0/0" : "b/c/1/0", raw, 24ULL);
    }
    return ok;
}

// image 0 and 1 are a's channels, and image 2 is b, each least byte first
static unsigned long long check_image(unsigned int image, unsigned char *out)
{
    unsigned long long at = 0ULL;
    const unsigned int rows = (image < 2u) ? 5u : 4u;
    const unsigned int columns = (image < 2u) ? 7u : 6u;
    for (unsigned int y = 0u; y < rows; y += 1u)
    {
        for (unsigned int x = 0u; x < columns; x += 1u)
        {
            const unsigned int value = (image < 2u) ? check_a(image, y, x) : check_b(y, x);
            out[at] = (unsigned char)(value & 0xFFu);
            out[at + 1ULL] = (unsigned char)(value >> 8u);
            at += 2ULL;
        }
    }
    return at;
}

static void check_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
}

// The writer over `side` given images 0 to `images` less 1, with image `changed` given one sample off, and
// `short_image` given a byte short. The answer of the end, or -1 where an image failed
static long long check_written(const EngineSideBytes *side, unsigned int images, unsigned int changed,
                               unsigned int short_image)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sink, .bytes = EMBED_SIZEOF(s_sink), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    ZarrShardWriter writer;
    if (zarr_shard_begun(&writer, side, check_sunk, EMBED_NULL, &error) != 0L)
    {
        return -1LL;
    }
    unsigned char image[256];
    for (unsigned int at = 0u; at < images; at += 1u)
    {
        unsigned long long bytes = check_image(at, image);
        image[6] ^= (at == changed) ? 1u : 0u;
        bytes -= (at == short_image) ? 1ULL : 0ULL;
        if (zarr_shard_image(&writer, image, bytes, &error) != 0L)
        {
            return -1LL;
        }
    }
    return zarr_shard_ended(&writer, &error);
}

// 1 where each member the writer gave once is its file's bytes, and each member came
static int check_given(const char *root, const EngineSideBytes *side)
{
    int ok = side->leaves <= CHECK_MEMBERS;
    static unsigned char file[CHECK_MEMBER_BYTES];
    for (unsigned long long member = 0ULL; ok && (member < side->leaves); member += 1ULL)
    {
        char name[CHECK_PATH];
        const unsigned long long length = side->name_start[member + 1ULL] - side->name_start[member];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = side->names + side->name_start[member],
                   .bytes = (embed_word)length);
        name[length] = '\0';
        char path[CHECK_PATH];
        check_path(path, root, name);
        unsigned long long bytes = 0ULL;
        ok = (s_sink.given[member] == 1u) && platform_file_read(path, file, EMBED_SIZEOF(file), &bytes) &&
             (bytes == s_sink.count[member]) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = file, .other = s_sink.bytes[member],
                         .bytes = (embed_word)bytes) == 0);
    }
    return ok;
}

// the member whose name is `name`, or the leaves where none is
static unsigned long long check_member(const EngineSideBytes *side, const char *name)
{
    for (unsigned long long member = 0ULL; member < side->leaves; member += 1ULL)
    {
        const unsigned long long length = side->name_start[member + 1ULL] - side->name_start[member];
        unsigned long long same = 0ULL;
        while ((same < length) && (name[same] == side->names[side->name_start[member] + same]))
        {
            same += 1ULL;
        }
        if ((same == length) && (name[length] == '\0'))
        {
            return member;
        }
    }
    return side->leaves;
}

static int check_sorted(const EngineSideBytes *side)
{
    int ok = 1;
    for (unsigned long long member = 1ULL; ok && (member < side->leaves); member += 1ULL)
    {
        const unsigned char *const one = (const unsigned char *)side->names + side->name_start[member - 1ULL];
        const unsigned char *const other = (const unsigned char *)side->names + side->name_start[member];
        const unsigned long long one_length = side->name_start[member] - side->name_start[member - 1ULL];
        const unsigned long long other_length = side->name_start[member + 1ULL] - side->name_start[member];
        unsigned long long at = 0ULL;
        while ((at < one_length) && (at < other_length) && (one[at] == other[at]))
        {
            at += 1ULL;
        }
        ok = (at < one_length) ? ((at < other_length) && (one[at] < other[at])) : (one_length < other_length);
    }
    return ok;
}

// The records of 65 raw chunks, each a column of the 2 rows and 65 columns of one array. A tile is one row, and so the
// first tile opens every chunk. The writer's table once had 64 entries, and it cleared the entry past them
#define CHECK_COLUMNS_OPEN 65u
#define CHECK_RECORD_WORDS 17u
static void check_open(void)
{
    static unsigned long long pixel_at[CHECK_COLUMNS_OPEN];
    static unsigned long long pixel_stored[CHECK_COLUMNS_OPEN];
    static unsigned long long byte_start[CHECK_COLUMNS_OPEN + 1u];
    static unsigned long long name_start[CHECK_COLUMNS_OPEN + 1u];
    static unsigned long long member_crc[CHECK_COLUMNS_OPEN];
    static unsigned long long member_bytes[CHECK_COLUMNS_OPEN];
    static unsigned char bytes[CHECK_COLUMNS_OPEN * CHECK_RECORD_WORDS * 8u];
    static char names[1];
    static const unsigned char row[CHECK_COLUMNS_OPEN * 2u];
    for (unsigned int column = 0u; column < CHECK_COLUMNS_OPEN; column += 1u)
    {
        // The kind, level, checksum, order, image, element, fill, rank and c axis come first. Each axis then gives its
        // size, its chunk, the chunk's first place and its tile
        const unsigned long long words[CHECK_RECORD_WORDS] = {ZARR_SHARD_RAW,
                                                              0ULL,
                                                              0ULL,
                                                              0ULL,
                                                              0ULL,
                                                              2ULL,
                                                              0ULL,
                                                              2ULL,
                                                              2ULL,
                                                              2ULL,
                                                              2ULL,
                                                              0ULL,
                                                              1ULL,
                                                              CHECK_COLUMNS_OPEN,
                                                              1ULL,
                                                              column,
                                                              CHECK_COLUMNS_OPEN};
        for (unsigned int at = 0u; at < (CHECK_RECORD_WORDS * 8u); at += 1u)
        {
            bytes[(column * CHECK_RECORD_WORDS * 8u) + at] =
                (unsigned char)((words[at / 8u] >> (8u * (at % 8u))) & 0xFFULL);
        }
        pixel_stored[column] = 2ULL;
        member_bytes[column] = 4ULL;
        member_crc[column] = zip_crc32(row, 4ULL);
        byte_start[column + 1u] = (column + 1ULL) * CHECK_RECORD_WORDS * 8ULL;
    }
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    side.leaves = CHECK_COLUMNS_OPEN;
    side.pixel_at = pixel_at;
    side.pixel_stored = pixel_stored;
    side.byte_start = byte_start;
    side.bytes = bytes;
    side.name_start = name_start;
    side.names = names;
    side.member_crc = member_crc;
    side.member_bytes = member_bytes;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    static struct
    {
        ZarrShardWriter writer;
        unsigned char after[256];
    } held;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &held, .bytes = EMBED_SIZEOF(held), .val = 0xCC);
    const int begun = zarr_shard_begun(&held.writer, &side, EMBED_NULL, EMBED_NULL, &error) == 0L;
    const int tiled = begun && (zarr_shard_tiles(&held.writer) == 2ULL);
    const int first = tiled && (zarr_shard_tile(&held.writer, row, EMBED_SIZEOF(row), &error) == 0L);
    const int all = first && (held.writer.opened == CHECK_COLUMNS_OPEN);
    const int ended = first && (zarr_shard_tile(&held.writer, row, EMBED_SIZEOF(row), &error) == 0L) &&
                      (zarr_shard_ended(&held.writer, &error) == (4LL * CHECK_COLUMNS_OPEN));
    unsigned int kept = 1u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(held.after); at += 1u)
    {
        kept &= (held.after[at] == 0xCCu) ? 1u : 0u;
    }
    check_line("open", "a tile over 65 chunks opens them all, and the next ends them", all && ended && (kept != 0u));
    zarr_shard_released(&held.writer);
    const ZarrShardHeld count = zarr_shard_open_held(&side);
    check_line("open", "the count for the budget gives the 65 chunks, their bytes and the tile",
               (count.chunks == CHECK_COLUMNS_OPEN) && (count.bytes == (5ULL * CHECK_COLUMNS_OPEN)) &&
                   (count.tile_elements == CHECK_COLUMNS_OPEN) && (count.element_bytes == 2ULL));

    // the last chunk's record then names an element of 4 bytes, where the grid of the image has 2. The other 64 fit
    // the table, and so the record alone gives the error
    pixel_stored[0] = 0ULL;
    member_bytes[0] = byte_start[1];
    bytes[((CHECK_COLUMNS_OPEN - 1u) * CHECK_RECORD_WORDS * 8u) + 40u] = 4u;
    const int again = zarr_shard_begun(&held.writer, &side, EMBED_NULL, EMBED_NULL, &error) == 0L;
    const long other = again && (zarr_shard_tiles(&held.writer) == 2ULL)
                           ? zarr_shard_tile(&held.writer, row, EMBED_SIZEOF(row), &error)
                           : 0L;
    check_line("open", "a chunk of another element than its image's gives an error", other != 0L);
    zarr_shard_released(&held.writer);
    bytes[((CHECK_COLUMNS_OPEN - 1u) * CHECK_RECORD_WORDS * 8u) + 40u] = 2u;
    member_bytes[CHECK_COLUMNS_OPEN - 1u] = ~0ULL;
    const int last = zarr_shard_begun(&held.writer, &side, EMBED_NULL, EMBED_NULL, &error) == 0L;
    check_line("open", "a chunk of the largest word of bytes gives an error",
               last && (zarr_shard_tiles(&held.writer) == 2ULL) &&
                   (zarr_shard_tile(&held.writer, row, EMBED_SIZEOF(row), &error) != 0L));
    zarr_shard_released(&held.writer);

    // every record then names the first chunk of a grid of 13, each of 5 columns: 65 chunks where the grid has 13
    for (unsigned int column = 0u; column < CHECK_COLUMNS_OPEN; column += 1u)
    {
        bytes[(column * CHECK_RECORD_WORDS * 8u) + 112u] = 5u;
        bytes[(column * CHECK_RECORD_WORDS * 8u) + 120u] = 0u;
        pixel_stored[column] = 10ULL;
        member_bytes[column] = 20ULL;
    }
    const int doubled = (zarr_shard_begun(&held.writer, &side, EMBED_NULL, EMBED_NULL, &error) == 0L) &&
                        (zarr_shard_tiles(&held.writer) == 2ULL);
    const long past = doubled ? zarr_shard_tile(&held.writer, row, EMBED_SIZEOF(row), &error) : 0L;
    check_line("open", "more chunks than the grid has give an error at the table's end",
               (past != 0L) && (held.writer.open_most == 13ULL) && (held.writer.opened == 13ULL));
    zarr_shard_released(&held.writer);
}

// Every grid of three axes with 1 to 4 places on each, every chunk size up to 4 and every tile up to the axis. The
// chunks are raw and of zeros, a byte an element. Each grid must go through its table to its end
#define CHECK_GRID_MOST 4u
#define CHECK_GRID_CHUNKS 64u
#define CHECK_GRID_WORDS 21u
static void check_grids(void)
{
    static unsigned long long pixel_at[CHECK_GRID_CHUNKS];
    static unsigned long long pixel_stored[CHECK_GRID_CHUNKS];
    static unsigned long long byte_start[CHECK_GRID_CHUNKS + 1u];
    static unsigned long long name_start[CHECK_GRID_CHUNKS + 1u];
    static unsigned long long member_crc[CHECK_GRID_CHUNKS];
    static unsigned long long member_bytes[CHECK_GRID_CHUNKS];
    static unsigned char bytes[CHECK_GRID_CHUNKS * CHECK_GRID_WORDS * 8u];
    static char names[1];
    static const unsigned char zeros[CHECK_GRID_CHUNKS];
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    side.pixel_at = pixel_at;
    side.pixel_stored = pixel_stored;
    side.byte_start = byte_start;
    side.bytes = bytes;
    side.name_start = name_start;
    side.names = names;
    side.member_crc = member_crc;
    side.member_bytes = member_bytes;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long grids = 0ULL;
    unsigned long long whole = 0ULL;
    // a case is a digit for each axis's size, chunk and tile, and the cases whose tile passes the size drop out
    for (unsigned long long at = 0ULL; at < (1ULL << 18u); at += 1ULL)
    {
        unsigned long long size[3];
        unsigned long long chunk[3];
        unsigned long long tile[3];
        unsigned long long across[3];
        int kept = 1;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const unsigned long long digits = at >> (6u * axis);
            size[axis] = (digits & 3ULL) + 1ULL;
            chunk[axis] = ((digits >> 2u) & 3ULL) + 1ULL;
            tile[axis] = ((digits >> 4u) & 3ULL) + 1ULL;
            across[axis] = (size[axis] + chunk[axis] - 1ULL) / chunk[axis];
            kept = kept && (tile[axis] <= size[axis]);
        }
        if (!kept)
        {
            continue;
        }
        const unsigned long long elements = chunk[0] * chunk[1] * chunk[2];
        side.leaves = across[0] * across[1] * across[2];
        for (unsigned long long member = 0ULL; member < side.leaves; member += 1ULL)
        {
            const unsigned long long place[3] = {member / (across[1] * across[2]), (member / across[2]) % across[1],
                                                 member % across[2]};
            unsigned long long words[CHECK_GRID_WORDS] = {ZARR_SHARD_RAW, 0ULL, 0ULL, 0ULL, 0ULL,
                                                          1ULL,           0ULL, 3ULL, 3ULL};
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                words[9u + (4u * axis)] = size[axis];
                words[10u + (4u * axis)] = chunk[axis];
                words[11u + (4u * axis)] = place[axis] * chunk[axis];
                words[12u + (4u * axis)] = tile[axis];
            }
            for (unsigned int byte = 0u; byte < (CHECK_GRID_WORDS * 8u); byte += 1u)
            {
                bytes[(member * CHECK_GRID_WORDS * 8u) + byte] =
                    (unsigned char)((words[byte / 8u] >> (8u * (byte % 8u))) & 0xFFULL);
            }
            pixel_stored[member] = elements;
            member_bytes[member] = elements;
            member_crc[member] = zip_crc32(zeros, elements);
            byte_start[member + 1ULL] = (member + 1ULL) * CHECK_GRID_WORDS * 8ULL;
        }
        ZarrShardWriter writer;
        int ok = zarr_shard_begun(&writer, &side, EMBED_NULL, EMBED_NULL, &error) == 0L;
        const unsigned long long tiles = ok ? zarr_shard_tiles(&writer) : 0ULL;
        for (unsigned long long next = 0ULL; ok && (next < tiles); next += 1ULL)
        {
            unsigned long long low[ENGINE_ARRAY_RANK];
            unsigned long long high[ENGINE_ARRAY_RANK];
            zarr_shard_tile_box(&writer, 0ULL, low, high);
            const unsigned long long count = (high[0] - low[0]) * (high[1] - low[1]) * (high[2] - low[2]);
            ok = zarr_shard_tile(&writer, zeros, count, &error) == 0L;
        }
        ok = ok && (tiles != 0ULL) && (zarr_shard_ended(&writer, &error) == (long long)(side.leaves * elements));
        zarr_shard_released(&writer);
        grids += 1ULL;
        whole += ok ? 1ULL : 0ULL;
    }
    check_line("grids", "each of 64,000 small grids goes through a table of its own size",
               (grids == 64000ULL) && (whole == grids));
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: zarr_shard_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    char root[CHECK_PATH];
    check_path(root, words[1], "store");
    check_layouts();
    check_line("store", "the store is written", check_store(root));
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSideBytes side;
    const ZarrShardRequest request = {root, s_arrays, 2u, &side, &error};
    const long filled = zarr_shard_side(&request);
    check_line("side", "the construction set fills", filled == 0L);
    check_line("side", "each of the 16 files is a member", side.leaves == 16ULL);
    check_line("side", "the members go in the order of their names' bytes", check_sorted(&side));
    unsigned long long chunks = 0ULL;
    unsigned long long total = 0ULL;
    for (unsigned long long member = 0ULL; member < side.leaves; member += 1ULL)
    {
        chunks += (side.pixel_stored[member] != 0ULL) ? 1ULL : 0ULL;
        total += side.member_bytes[member];
    }
    check_line("side", "the 10 chunks of a and b take records", chunks == 10ULL);
    const unsigned long long past = check_member(&side, "a/c/9/9/9");
    const unsigned long long rank = check_member(&side, "a/c/7/0");
    const unsigned long long notes = check_member(&side, "notes.txt");
    check_line("side", "a name past the grid, one of the wrong rank and a text go whole",
               (past < side.leaves) && (rank < side.leaves) && (notes < side.leaves) &&
                   (side.pixel_stored[past] == 0ULL) && (side.pixel_stored[rank] == 0ULL) &&
                   (side.pixel_stored[notes] == 0ULL) &&
                   ((side.byte_start[notes + 1ULL] - side.byte_start[notes]) == side.member_bytes[notes]));
    const unsigned long long edge = check_member(&side, "a/c/1/1/1");
    check_line("side", "a's edge chunk counts its whole chunk of 12 elements",
               (edge < side.leaves) && (side.pixel_stored[edge] == 12ULL));

    const long long written = check_written(&side, 3u, 99u, 99u);
    check_line("writer", "the three images write every member back, the bytes of all files",
               written == (long long)total);
    check_line("writer", "each member comes once, as its file holds it", check_given(root, &side));
    check_line("writer", "a changed sample gives an error", check_written(&side, 3u, 1u, 99u) < 0LL);
    check_line("writer", "a stop before the last image gives an error", check_written(&side, 2u, 99u, 99u) < 0LL);
    check_line("writer", "an image a byte short gives an error", check_written(&side, 3u, 99u, 0u) < 0LL);
    // a record whose rank names more axes than its bytes hold no longer reads
    const unsigned long long record = side.byte_start[edge];
    side.bytes[record + 56u] ^= 1u;
    check_line("writer", "a damaged record gives an error", check_written(&side, 3u, 99u, 99u) < 0LL);
    side.bytes[record + 56u] ^= 1u;
    check_line("writer", "the record mended writes the store again",
               check_written(&side, 3u, 99u, 99u) == (long long)total);
    check_side_release(&side);

    // a chunk over both channels is not the image of one crystal, and the side refuses the store
    s_layout_a.chunk[0] = 2ULL;
    EngineSideBytes wide;
    const ZarrShardRequest over = {root, s_arrays, 2u, &wide, &error};
    check_line("side", "a chunk over two channels gives an error", zarr_shard_side(&over) != 0L);
    check_side_release(&wide);
    check_open();
    check_grids();

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  zarr_shard_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
