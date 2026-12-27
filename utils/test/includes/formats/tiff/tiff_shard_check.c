// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_shard_check.c: a TIFF cut into a grid of tiles comes back byte for byte, one tile at a time
// (tiff_shard.c). Each case takes a file that tiff_bridge_check wrote and fills the grid's construction set. It
// cuts the grid and writes the file again from its tiles through a sink.
//
// The cases cover strips and tiles, edge tiles, both byte orders, Predictor 2, packed samples and lossless JPEG. They
// cover a DNG raw image in a SubIFD, an EXIF IFD after the raw image, and a stack of two pages. A file whose first tile
// holds one value gives a constant tile, which the writer takes from the record. A changed sample, a stop before the
// last tile, cut side bytes and a damaged record each give an error. A file whose chunks share bytes has no grid.
// Deflate files that zlib wrote take a grid, and one of stored blocks that zlib did not write goes whole.
//
// A file with overviews that rules derive from the array holds their levels in its bridge, and the end writes them
// after the tiles. Without derived overviews it holds none, and the file still comes back.
//
//     utils/test/includes/formats/tiff/tiff_shard_check.sh
#include "../../../../../includes/codecs/inflate/inflate.h"
#include "../../../../../includes/formats/tiff/tiff.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_FILE_BYTES 65536u

typedef struct
{
    const char *name;
    // the square tile's side that the budget gives
    unsigned long long side;
    // 1 where the file takes a grid at that side. 2 where it asks for one but its chunks share bytes, and 3 where it
    // asks for one but a chunk has no bridge
    unsigned int gridded;
    // 1 where this check writes the file, and 0 where tiff_bridge_check did
    unsigned int made;
    // 1 where the grid derives overviews from the array, and its bridge holds their levels
    unsigned int derives;
    // The samples of a group of pages, where a stack's tiles hold groups of pages. 0 for a grid whose tiles hold
    // every page
    unsigned long long page_room;
} CheckCase;

// A stack of two pages of 21 by 13 in chunks of 8 by 8 holds no row of chunks of both pages at side 4. Its tiles then
// hold groups of pages. One whole page fits in 273 samples. A page cut into squares of 8 fits in 64.
static const CheckCase s_cases[] = {{"strips16", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"strips16_be", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"tiles16_edge", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"tiles16_edge_be", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"predictor2", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"predictor2_be", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"strips8_tail", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"packed12", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"packed12_spare", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"packed12_tiles", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"ljpeg_tiles", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"ljpeg_two_components", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"ljpeg_strips12", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"dng_subifd", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"dng_10", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"exif_after", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"stack", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"stack", 4ULL, 1u, 0u, 0u, 273ULL},
                                    {"stack", 4ULL, 1u, 0u, 0u, 64ULL},
                                    {"tiles16_constant", 8ULL, 1u, 1u, 0u, 0ULL},
                                    {"packbits", 6ULL, 0u, 0u, 0u, 0ULL},
                                    {"shared", 6ULL, 2u, 0u, 0u, 0ULL},
                                    {"stack_mixed", 6ULL, 0u, 0u, 0u, 0ULL},
                                    {"deflate_tiles", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"deflate_strips_32946", 6ULL, 1u, 0u, 0u, 0ULL},
                                    {"deflate_stack", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"deflate_stack", 4ULL, 1u, 0u, 0u, 64ULL},
                                    {"deflate_stored", 6ULL, 3u, 0u, 0u, 0ULL},
                                    {"tiles16_pad_zero", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"tiles16_pad_edge_be", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"packed12_tiles_pad_edge", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"ljpeg_tiles_pad_zero", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"deflate_tiles_pad_zero", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"cog_deflate_nodata", 8ULL, 1u, 0u, 1u, 0ULL},
                                    {"cog_tiles_be", 8ULL, 1u, 0u, 1u, 0ULL},
                                    {"cog_tiles8", 8ULL, 1u, 0u, 1u, 0ULL},
                                    {"cog_second_off", 8ULL, 1u, 0u, 1u, 0ULL},
                                    {"cog_first_off", 8ULL, 1u, 0u, 0u, 0ULL},
                                    {"cog_strips_odd", 6ULL, 1u, 0u, 0u, 0ULL}};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_file_bytes;
static unsigned char s_tile[CHECK_FILE_BYTES];
static unsigned int s_passed;
static unsigned int s_failed;

// The file a writer gives, each piece at its place, and the end of the furthest
typedef struct
{
    unsigned char bytes[CHECK_FILE_BYTES];
    unsigned long long end;
} CheckSink;

static CheckSink s_sink;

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

static int check_sunk(void *context, unsigned long long at, const unsigned char *bytes, unsigned long long count)
{
    CheckSink *const sink = (CheckSink *)context;
    if ((at > EMBED_SIZEOF(sink->bytes)) || (count > (EMBED_SIZEOF(sink->bytes) - at)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &sink->bytes[at], .src = bytes, .bytes = (embed_word)count);
    sink->end = ((at + count) > sink->end) ? (at + count) : sink->end;
    return 1;
}

// The items of a run in order, on the thread that calls. The writer and the reads then take their batch paths, as
// they do on the workers
static int check_each(unsigned long long items, EngineEachWork work, void *context)
{
    int ok = 1;
    for (unsigned long long item = 0ULL; ok && (item < items); item += 1ULL)
    {
        ok = work(context, item);
    }
    return ok;
}

static long long check_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    return platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got) ? (long long)got : -1LL;
}

static long long check_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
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

static void check_path(char *path, unsigned long long capacity, const char *folder, const char *name)
{
    VerbaLinea line = mmgr_line_over(path, capacity);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".tif");
    (void)mmgr_line_finish(&line);
}

static unsigned long long check_word(const unsigned char *at, unsigned int bytes)
{
    unsigned long long value = 0ULL;
    for (unsigned int place = 0u; place < bytes; place += 1u)
    {
        value |= (unsigned long long)at[place] << (8u * place);
    }
    return value;
}

// tiles16_constant: tiles16_edge with its first tile's bytes all 0. The file is little-endian and classic, its tile
// offsets and byte counts LONG arrays the IFD points to
static int check_constant_written(const char *files, const char *out)
{
    char path[512];
    check_path(path, EMBED_SIZEOF(path), files, "tiles16_edge");
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(path, 0ULL, s_file, EMBED_SIZEOF(s_file), &got) || (got < 8ULL))
    {
        return 0;
    }
    const unsigned long long ifd = check_word(&s_file[4], 4u);
    const unsigned long long entries = check_word(&s_file[ifd], 2u);
    unsigned long long offsets_at = 0ULL;
    unsigned long long counts_at = 0ULL;
    for (unsigned long long entry = 0ULL; entry < entries; entry += 1ULL)
    {
        const unsigned char *const at = &s_file[ifd + 2ULL + (12ULL * entry)];
        const unsigned long long tag = check_word(at, 2u);
        offsets_at = (tag == 324ULL) ? check_word(at + 8u, 4u) : offsets_at;
        counts_at = (tag == 325ULL) ? check_word(at + 8u, 4u) : counts_at;
    }
    const unsigned long long first = check_word(&s_file[offsets_at], 4u);
    const unsigned long long bytes = check_word(&s_file[counts_at], 4u);
    if ((offsets_at == 0ULL) || (counts_at == 0ULL) || (first > got) || (bytes > (got - first)))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_file[first], .bytes = (embed_word)bytes, .val = 0);
    check_path(path, EMBED_SIZEOF(path), out, "tiles16_constant");
    return platform_file_written(path, s_file, got);
}

// The writer over `side` fed every tile from the file at `path`. `flip` changes one sample of the first crystal tile,
// and `stop` ends before the last tile. The file's bytes, or -1. `*crystals` takes the tiles that read their elements
static long long check_written(const char *path, const EngineIngestTools *tools, const EngineSideBytes *side,
                               unsigned int flip, unsigned int stop, unsigned long long *crystals)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sink, .bytes = EMBED_SIZEOF(s_sink), .val = 0xCC);
    s_sink.end = 0ULL;
    *crystals = 0ULL;
    TiffShardWriter writer;
    if (tiff_shard_begun(&writer, side, check_sunk, &s_sink, tools->each, &error) != 0L)
    {
        return -1LL;
    }
    const unsigned long long tiles = tiff_grid_tiles(&writer.grid);
    unsigned int flipped = 0u;
    for (unsigned long long tile = 0ULL; tile < (stop ? (tiles - 1ULL) : tiles); tile += 1ULL)
    {
        const unsigned int constant = writer.grid.kinds[tile] == TIFF_GRID_CONSTANT;
        EngineArrayExtent extent;
        unsigned long long bytes = 0ULL;
        tiff_grid_tile_extent(&writer.grid, tile, &extent, &bytes);
        if (!constant && ((bytes > EMBED_SIZEOF(s_tile)) ||
                          (tiff_grid_tile_read(&writer.grid, path, tools, tile, s_tile, &error) != 0L)))
        {
            tiff_shard_released(&writer);
            return -1LL;
        }
        if (!constant && flip && !flipped)
        {
            s_tile[0] ^= 1u;
            flipped = 1u;
        }
        *crystals += constant ? 0ULL : 1ULL;
        if (tiff_shard_tile(&writer, constant ? EMBED_NULL : s_tile, constant ? 0ULL : bytes, &error) != 0L)
        {
            tiff_shard_released(&writer);
            return -1LL;
        }
    }
    return tiff_shard_ended(&writer, &error);
}

// a writer fed the wrong kind for the first tile: elements for a constant one, or none for a crystal
static int check_kind_refused(const EngineSideBytes *side)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    TiffShardWriter writer;
    if (tiff_shard_begun(&writer, side, check_sunk, &s_sink, EMBED_NULL, &error) != 0L)
    {
        return 0;
    }
    const unsigned int constant = writer.grid.kinds[0] == TIFF_GRID_CONSTANT;
    EngineArrayExtent extent;
    unsigned long long bytes = 0ULL;
    tiff_grid_tile_extent(&writer.grid, 0ULL, &extent, &bytes);
    const long refused = tiff_shard_tile(&writer, constant ? s_tile : EMBED_NULL, bytes, &error);
    tiff_shard_released(&writer);
    return refused != 0L;
}

static void check_grid(const CheckCase *one, const char *path, const EngineIngestTools *tools, EngineSideBytes *side)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    check_line(one->name, "the record names the grid leaf, and an uncut grid holds no crystal",
               (side->leaves == 1ULL) && ((side->pixel_stored[0] & TIFF_STORED_GRID) != 0ULL) &&
                   (tiff_leaf_crystals(side, 0ULL) == 0ULL) && (tiff_leaf_crystals(side, 1ULL) == 0ULL));
    check_line(one->name,
               (one->page_room != 0ULL) ? "the record's stored word names a grid of groups of pages"
                                        : "the record's stored word names a grid of every page",
               ((side->pixel_stored[0] & TIFF_STORED_PAGED) != 0ULL) == (one->page_room != 0ULL));
    check_line(one->name, "a budget with no room for a row of chunks cuts no grid",
               tiff_grid_cut(side, 0ULL, 0ULL, &error) != 0L);
    check_line(one->name, "the grid cuts at the budget's side",
               tiff_grid_cut(side, one->side, one->page_room, &error) == 0L);
    unsigned long long crystals = 0ULL;
    const long long written = check_written(path, tools, side, 0u, 0u, &crystals);
    check_line(one->name, "the tiles write the file back byte for byte",
               (written == (long long)s_file_bytes) && (s_sink.end == s_file_bytes) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_sink.bytes, .other = s_file,
                               .bytes = (embed_word)s_file_bytes) == 0));
    check_line(one->name, "the crystals the record counts are the tiles that read their elements",
               (crystals != 0ULL) && (tiff_leaf_crystals(side, 0ULL) == crystals));
    if (one->made != 0u)
    {
        // 21 by 13 in tiles of 8 is 3 by 2 tiles, and the first holds one value
        check_line(one->name, "the tile of one value is constant, and the record gives it back", crystals == 5ULL);
    }
    if (one->page_room != 0ULL)
    {
        // a whole page is a tile, and a page cut into squares of 8 is 3 by 2 tiles
        check_line(one->name, "each group of pages holds one page, whole or cut",
                   crystals == ((one->page_room >= 273ULL) ? 2ULL : 12ULL));
    }
    unsigned long long ignored = 0ULL;
    check_line(one->name, "a changed sample fails the file's CRC-32",
               check_written(path, tools, side, 1u, 0u, &ignored) < 0LL);
    check_line(one->name, "a stop before the last tile gives an error",
               check_written(path, tools, side, 0u, 1u, &ignored) < 0LL);
    check_line(one->name, "the wrong kind of tile gives an error", check_kind_refused(side));
    side->byte_start[1] -= 1ULL;
    check_line(one->name, "side bytes cut short give an error",
               check_written(path, tools, side, 0u, 0u, &ignored) < 0LL);
    side->byte_start[1] += 1ULL;
    // a tile's rows one past whole chunks
    unsigned char *const record = side->bytes + side->byte_start[0];
    record[0] ^= 1u;
    check_line(one->name, "a damaged record gives an error", check_written(path, tools, side, 0u, 0u, &ignored) < 0LL);
    record[0] ^= 1u;
}

static void check_case(const CheckCase *one, const char *files, const char *out)
{
    char path[512];
    check_path(path, EMBED_SIZEOF(path), (one->made != 0u) ? out : files, one->name);
    if (!platform_file_read_at(path, 0ULL, s_file, EMBED_SIZEOF(s_file), &s_file_bytes))
    {
        check_line(one->name, "the file was not read", 0);
        return;
    }
    EngineIngestTools tools;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tools, .bytes = EMBED_SIZEOF(tools), .val = 0);
    tools.read = check_read;
    tools.size = check_size;
    tools.decode[ENGINE_CODEC_ZLIB] = inflate_zlib_decode;
    tools.each = check_each;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int gridded = -1;
    const TiffShardRequest whole = {path, &tools, 64ULL, EMBED_NULL, &gridded, &error, 1u};
    check_line(one->name, "a budget that holds the whole file asks no grid",
               (tiff_shard_side(&whole) == 0L) && (gridded == 0));
    const TiffShardRequest ask = {path, &tools, one->side, EMBED_NULL, &gridded, &error, 1u};
    check_line(one->name, (one->gridded != 0u) ? "the budget asks a grid" : "the file takes no grid",
               (tiff_shard_side(&ask) == 0L) && (gridded == (one->gridded != 0u)));
    if (one->gridded == 0u)
    {
        return;
    }
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const TiffShardRequest fill = {path, &tools, one->side, &side, &gridded, &error, 1u};
    const long filled = tiff_shard_side(&fill);
    if (one->gridded == 2u)
    {
        check_line(one->name, "chunks that share bytes give an error and no grid", (filled != 0L) && (gridded == 0));
        check_side_release(&side);
        return;
    }
    if (one->gridded == 3u)
    {
        check_line(one->name, "a Deflate chunk zlib did not write gives no grid, no side bytes and no error",
                   (filled == 0L) && (gridded == 0) && (side.leaves == 0ULL));
        check_side_release(&side);
        return;
    }
    check_line(one->name, "the construction set fills", (filled == 0L) && (gridded == 1));
    check_line(one->name,
               (one->derives != 0u) ? "the bridge holds the levels of the derived overviews"
                                    : "the bridge holds no derived level",
               (filled == 0L) && ((tiff_grid_working(&side, 0ULL) != 0ULL) == (one->derives != 0u)) &&
                   (tiff_grid_working(&side, 1ULL) == 0ULL));
    if (filled == 0L)
    {
        check_grid(one, path, &tools, &side);
    }
    check_side_release(&side);
    if (one->derives == 0u)
    {
        return;
    }
    // a budget that cannot hold the levels asks again without them, and the overviews keep their own bytes
    EngineSideBytes kept;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &kept, .bytes = EMBED_SIZEOF(kept), .val = 0);
    const TiffShardRequest underived = {path, &tools, one->side, &kept, &gridded, &error, 0u};
    const long kept_filled = tiff_shard_side(&underived);
    unsigned long long crystals = 0ULL;
    const long long written = ((kept_filled == 0L) && (tiff_grid_cut(&kept, one->side, one->page_room, &error) == 0L))
                                  ? check_written(path, &tools, &kept, 0u, 0u, &crystals)
                                  : -1LL;
    check_line(one->name, "without derived overviews the bridge holds no level, and the tiles write the file back",
               (kept_filled == 0L) && (tiff_grid_working(&kept, 0ULL) == 0ULL) &&
                   (written == (long long)s_file_bytes) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_sink.bytes, .other = s_file,
                               .bytes = (embed_word)s_file_bytes) == 0));
    check_side_release(&kept);
}

int program_main(int count, char **words)
{
    if (count != 3)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: tiff_shard_check <tiff_bridge_check's folder> <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    check_line("tiles16_constant", "the file is written", check_constant_written(words[1], words[2]));
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_cases) / EMBED_SIZEOF(s_cases[0])); at += 1u)
    {
        check_case(&s_cases[at], words[1], words[2]);
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  tiff_shard_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
