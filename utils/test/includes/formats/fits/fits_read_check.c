// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fits_read_check.c: the FITS reader against files of known elements. Each case writes a file of its own, with cards
// in fixed format, its data big-endian and every structure filled to whole blocks of 2880 bytes. The describe and the
// read then give the extent and the elements, little-endian, which must equal the words drawn.
//
// The cases hold images of every BITPIX: 8, 16, 32 and 64-bit integers, signed and unsigned (BZERO), 32 and 64-bit
// floats, and a BZERO in real form. A scaled image gives its stored integers. In one file the image is the third
// unit, behind a binary table with a heap. One read takes some planes only, and one file stops short of its data.
// Each image the reader takes also goes through the bridge, which writes its file again.
//
// The tile-compressed cases (Sect. 10.1) hold the same image as a binary table of Rice, PLIO or H-compress tiles,
// the last tile short. The read must give the elements, and the side bytes must leave out every tile the coder
// gives back. The bridge must write the file again. One Rice tile carries a byte the coder would not write, and so
// stays in the side bytes whole. A unit of no data reads as its header, a table as its rows of bytes, and random
// groups as a row per group.
//
// Image units of one shape stack along t, a leaf each, and the bridge writes the file from every leaf. One file
// stacks two plain units around one of another shape, and one stacks a tile-compressed unit with a plain one.
//
//     utils/test/includes/formats/fits/fits_read_check.sh
#include "../../../../../includes/codecs/hcompress/hcompress.h"
#include "../../../../../includes/codecs/plio/plio.h"
#include "../../../../../includes/codecs/rice/rice.h"
#include "../../../../../includes/codecs/zip/zip.h"
#include "../../../../../includes/formats/fits/fits.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_BLOCK 2880u
#define CHECK_FILE_BYTES (CHECK_BLOCK * 8u)
#define CHECK_ELEMENTS_MAX 120u

// one image unit: its element, its axes as the file counts them (NAXIS1 first) and the BZERO card it carries
typedef struct
{
    const char *name;
    // the element's bits, and 1 where BITPIX is their negative, a float
    unsigned int bits;
    unsigned int real;
    unsigned int naxis;
    unsigned long long sizes[3];
    // the BZERO value text, or NULL for no card
    const char *zero;
    // the BSCALE value text, or NULL for no card
    const char *scale;
    // 1 where the top bit of each element flips between the stored word and the element
    unsigned int flip;
    EngineElementType type;
} CheckImage;

static const CheckImage s_images[] = {
    {"unsigned16", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "32768", NULL, 1u, ENGINE_ELEMENT_UNSIGNED},
    {"signed16", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED},
    {"unsigned8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, NULL, "1.0", 0u, ENGINE_ELEMENT_UNSIGNED},
    {"signed8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, "-128", NULL, 1u, ENGINE_ELEMENT_SIGNED},
    {"realzero", 16u, 0u, 3u, {5ULL, 3ULL, 4ULL}, "3.276800000000000E+04", "1.0E0", 1u, ENGINE_ELEMENT_UNSIGNED},
    {"signed32", 32u, 0u, 2u, {5ULL, 3ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED},
    {"unsigned32", 32u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "2147483648", "1", 1u, ENGINE_ELEMENT_UNSIGNED},
    {"signed64", 64u, 0u, 2u, {4ULL, 3ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED},
    {"real32", 32u, 1u, 3u, {5ULL, 3ULL, 2ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_FLOAT},
    {"real64", 64u, 1u, 2u, {4ULL, 3ULL, 0ULL}, "1.5", "0.25", 0u, ENGINE_ELEMENT_FLOAT},
    // BSCALE 2 scales the physical values. The stored integers are what the file keeps, and they go in as they are
    {"scaled", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "0", "2.0", 0u, ENGINE_ELEMENT_SIGNED},
    // a BZERO that is not the half range leaves the sign as stored
    {"offset8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, "100", NULL, 0u, ENGINE_ELEMENT_UNSIGNED}};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_at;
// room for the widest lattice: a header of 2880 bytes
static unsigned char s_out[CHECK_FILE_BYTES];
static unsigned char s_rebuilt[CHECK_FILE_BYTES];
static unsigned long long s_words[CHECK_ELEMENTS_MAX];
static unsigned int s_passed;
static unsigned int s_failed;
// the side bytes a tile-compressed file must leave, 0 for a plain image: the file less its image
static unsigned long long s_side_expected;
// the leaves the side bytes must hold: one, or one a unit where units stack
static unsigned long long s_leaves_expected = 1ULL;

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

// one card: the name left-justified in 8 bytes, "= " and the value right-justified to byte 30 (fixed format)
static void put_card(const char *name, const char *value)
{
    unsigned char *const card = s_file + s_at;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = card, .bytes = 80u, .val = ' ');
    const size_t name_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = card, .src = name, .bytes = name_length);
    if (value != NULL)
    {
        card[8] = '=';
        const size_t value_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 70u);
        const size_t start = (value_length < 20u) ? (30u - value_length) : 10u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = card + start, .src = value, .bytes = value_length);
    }
    s_at += 80ULL;
}

static void put_number(const char *name, unsigned long long number)
{
    char text[24];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_decimal(&line, number, 1u);
    (void)mmgr_line_finish(&line);
    put_card(name, text);
}

static void put_fill(unsigned char byte)
{
    while ((s_at % CHECK_BLOCK) != 0ULL)
    {
        s_file[s_at] = byte;
        s_at += 1ULL;
    }
}

static void put_end(void)
{
    put_card("END", NULL);
    put_fill(' ');
}

static unsigned long long check_count(const CheckImage *image)
{
    unsigned long long count = 1ULL;
    for (unsigned int axis = 0u; axis < image->naxis; axis += 1u)
    {
        count *= image->sizes[axis];
    }
    return count;
}

static unsigned long long check_mask(const CheckImage *image)
{
    return (image->bits == 64u) ? 0xFFFFFFFFFFFFFFFFULL : ((1ULL << image->bits) - 1ULL);
}

// The element words from `first`: the four ends of the range first, then a draw from `seed` that crosses the top bit
// and fills every byte
static void check_draw_into(const CheckImage *image, unsigned long long first, unsigned long long seed)
{
    const unsigned long long mask = check_mask(image);
    const unsigned long long top = 1ULL << (image->bits - 1u);
    const unsigned long long ends[4] = {0ULL, top - 1ULL, top, mask};
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        s_words[first + at] = (at < 4ULL) ? ends[at] : (((at * 0x9E3779B97F4A7C15ULL) + seed) & mask);
    }
}

static void check_draw(const CheckImage *image)
{
    check_draw_into(image, 0ULL, 7919ULL);
}

// the image's data from the words at `first`, each stored as the file keeps it, then the fill to the block
static void put_data(const CheckImage *image, unsigned long long first)
{
    const unsigned long long flip = (image->flip != 0u) ? (1ULL << (image->bits - 1u)) : 0ULL;
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        const unsigned long long stored = s_words[first + at] ^ flip;
        for (unsigned int byte = image->bits / 8u; byte > 0u; byte -= 1u)
        {
            s_file[s_at] = (unsigned char)((stored >> (8u * (byte - 1u))) & 0xFFULL);
            s_at += 1ULL;
        }
    }
    put_fill(0u);
}

// The image's header, the extension's when `extension` is 1
static void put_header(const CheckImage *image, unsigned int extension)
{
    if (extension != 0u)
    {
        put_card("XTENSION", "'IMAGE   '");
    }
    else
    {
        put_card("SIMPLE", "T");
    }
    if (image->real != 0u)
    {
        put_card("BITPIX", (image->bits == 32u) ? "-32" : "-64");
    }
    else
    {
        put_number("BITPIX", image->bits);
    }
    put_number("NAXIS", image->naxis);
    const char *const axis_names[3] = {"NAXIS1", "NAXIS2", "NAXIS3"};
    for (unsigned int axis = 0u; axis < image->naxis; axis += 1u)
    {
        put_number(axis_names[axis], image->sizes[axis]);
    }
    if (extension != 0u)
    {
        put_number("PCOUNT", 0ULL);
        put_number("GCOUNT", 1ULL);
    }
    if (image->scale != NULL)
    {
        put_card("BSCALE", image->scale);
    }
    if (image->zero != NULL)
    {
        put_card("BZERO", image->zero);
    }
    put_card("OBJECT", "'check'");
    put_end();
}

// the image's header and its data, drawn afresh
static void put_image(const CheckImage *image, unsigned int extension)
{
    put_header(image, extension);
    check_draw(image);
    put_data(image, 0ULL);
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

static EngineIngestTools s_tools;

static unsigned int check_written(const char *folder, const char *name, unsigned long long bytes, char *path,
                                  size_t capacity)
{
    VerbaLinea line = mmgr_line_over(path, capacity);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".fits");
    (void)mmgr_line_finish(&line);
    return platform_file_written(path, s_file, bytes) ? 1u : 0u;
}

// 1 where the extent is the image's, its last FITS axis first
static unsigned int check_extent(const CheckImage *image, const EngineArrayExtent *extent)
{
    const char letters[4] = {'\0', 'x', 'y', 'z'};
    unsigned int same = (extent->rank == image->naxis) && (extent->element_bytes == (image->bits / 8u)) &&
                        (extent->element_type == image->type);
    for (unsigned int axis = 0u; (same != 0u) && (axis < image->naxis); axis += 1u)
    {
        same = (extent->sizes[axis] == image->sizes[image->naxis - 1u - axis]) &&
               (extent->axes[axis] == letters[image->naxis - axis]);
    }
    return same;
}

// 1 where `count` elements from `first` came out as their words, the least significant byte first
static unsigned int check_elements(const CheckImage *image, unsigned long long first, unsigned long long count)
{
    const unsigned int bytes = image->bits / 8u;
    unsigned int same = 1u;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned long long word = s_words[first + at];
        for (unsigned int byte = 0u; byte < bytes; byte += 1u)
        {
            same &= (s_out[(at * bytes) + byte] == (unsigned char)((word >> (8u * byte)) & 0xFFULL)) ? 1u : 0u;
        }
    }
    return same;
}

// The bridge: the read with its side bytes, then the file written again from them and the elements. It must be the
// file that went in, byte for byte and by the CRC-32 the side bytes keep. An element one off must not pass as it
static void check_bridge(const char *name, const char *path, const char *member, const EngineArrayExtent *extent)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    const EngineArrayRead read = {path,  member,        &s_tools, extent, 0ULL, extent->sizes[0],
                                  s_out, sizeof(s_out), &side,    &error};
    const long long got = fits_read(&read);
    const unsigned long long expected =
        (s_side_expected != 0ULL) ? s_side_expected : (s_at - (unsigned long long)((got > 0LL) ? got : 0LL));
    check_line(name, "the read with side bytes gives a leaf a unit, the file less its images",
               (got > 0LL) && (side.leaves == s_leaves_expected) && (side.member_bytes != NULL) &&
                   (side.member_bytes[0] == s_at) && (side.byte_start[side.leaves] == expected));
    if ((got <= 0LL) || (side.leaves != s_leaves_expected))
    {
        return;
    }
    const long long written =
        fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, sizeof(s_rebuilt), &error);
    check_line(name, "the file comes back byte for byte with its CRC-32",
               (written == (long long)s_at) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_file, .bytes = (size_t)s_at) == 0) &&
                   (zip_crc32(s_rebuilt, s_at) == side.member_crc[0]) &&
                   (zip_crc32(s_file, s_at) == side.member_crc[0]));
    // the last element, since in a tile-compressed file it lies in a tile the coder gives back. A tile the file keeps
    // whole would come back whatever its elements
    s_out[got - 1LL] ^= 0x01u;
    const long long changed =
        fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, sizeof(s_rebuilt), &error);
    s_out[got - 1LL] ^= 0x01u;
    check_line(name, "an element one off does not pass as the file",
               (changed < 0LL) || (zip_crc32(s_rebuilt, (unsigned long long)changed) != side.member_crc[0]));
    platform_cell_released(side.pixel_at, platform_place_g_program_owner);
    platform_cell_released(side.pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side.byte_start, platform_place_g_program_owner);
    platform_cell_released(side.bytes, platform_place_g_program_owner);
    platform_cell_released(side.name_start, platform_place_g_program_owner);
    platform_cell_released(side.names, platform_place_g_program_owner);
    platform_cell_released(side.member_crc, platform_place_g_program_owner);
    platform_cell_released(side.member_bytes, platform_place_g_program_owner);
}

// The describe, the whole read and the bridge of the unit at `member` (NULL for the reader's own choice)
static void check_image(const CheckImage *image, const char *name, const char *path, const char *member)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    check_line(name, "the describe gives the image's axes, sizes and element",
               described && check_extent(image, &extent));
    if (!described)
    {
        return;
    }
    const unsigned long long count = check_count(image);
    const EngineArrayRead read = {path,  member,        &s_tools, &extent, 0ULL, extent.sizes[0],
                                  s_out, sizeof(s_out), NULL,     &error};
    const long long got = fits_read(&read);
    check_line(name, "the read gives every element, little-endian, as drawn",
               (got == (long long)(count * (image->bits / 8u))) && check_elements(image, 0ULL, count));
    check_bridge(name, path, member, &extent);
}

static void check_refused(const char *name, const char *what, const char *path, const char *member)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
    check_line(name, what, fits_describe(&describe) != 0L);
}

// A unit that is rows of bytes: a header, or a table's rows. The describe gives rows by columns of unsigned bytes,
// the read gives the file's bytes from `at`, and the bridge writes the file again
static void check_bytes_form(const char *name, const char *what, const char *path, const char *member,
                             unsigned long long rows, unsigned long long columns, unsigned long long at)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    check_line(name, what,
               described && (extent.rank == 2u) && (extent.sizes[0] == rows) && (extent.sizes[1] == columns) &&
                   (extent.axes[0] == 'y') && (extent.axes[1] == 'x') && (extent.element_bytes == 1u) &&
                   (extent.element_type == ENGINE_ELEMENT_UNSIGNED));
    if (!described)
    {
        return;
    }
    const EngineArrayRead read = {path, member, &s_tools, &extent, 0ULL, rows, s_out, sizeof(s_out), NULL, &error};
    const long long got = fits_read(&read);
    check_line(name, "the read gives the unit's bytes as the file holds them",
               (got == (long long)(rows * columns)) && ((rows * columns) <= sizeof(s_out)) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_file + at, .bytes = (size_t)got) == 0));
    check_bridge(name, path, member, &extent);
}

static void check_singles(const char *folder)
{
    char path[512];
    for (unsigned int at = 0u; at < (sizeof(s_images) / sizeof(s_images[0])); at += 1u)
    {
        const CheckImage *const image = &s_images[at];
        s_at = 0ULL;
        put_image(image, 0u);
        if (!check_written(folder, image->name, s_at, path, sizeof(path)))
        {
            check_line(image->name, "the file was not written", 0);
            continue;
        }
        check_image(image, image->name, path, NULL);
        check_image(image, image->name, path, "0");
        check_refused(image->name, "a member past the last unit is refused", path, "1");
    }
    // the 3-axis image again, cut one block short of its data
    const CheckImage *const planes = &s_images[4];
    s_at = 0ULL;
    put_image(planes, 0u);
    check_line("truncated", "the file was written",
               check_written(folder, "truncated", s_at - CHECK_BLOCK, path, sizeof(path)));
    check_refused("truncated", "a file short of its data is refused", path, NULL);
}

// A primary of no data, a binary table with a heap and then the 3-axis image. The walk must step over the table by its
// size with PCOUNT (Eq. 2). The reader's own choice is the image, the third unit
static void check_units(const char *folder)
{
    char path[512];
    const CheckImage *const image = &s_images[4];
    s_at = 0ULL;
    put_card("SIMPLE", "T");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 0ULL);
    put_card("EXTEND", "T");
    put_end();
    put_card("XTENSION", "'BINTABLE'");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 2ULL);
    put_number("NAXIS1", 8ULL);
    put_number("NAXIS2", 3ULL);
    put_number("PCOUNT", 3000ULL);
    put_number("GCOUNT", 1ULL);
    put_number("TFIELDS", 1ULL);
    put_card("TFORM1", "'1PB(1)  '");
    put_end();
    // the table's rows and heap: 3 rows of 8 bytes and 3000 bytes of heap, 3024 bytes, two blocks
    for (unsigned int at = 0u; at < 3024u; at += 1u)
    {
        s_file[s_at] = (unsigned char)(at * 13u);
        s_at += 1ULL;
    }
    put_fill(0u);
    put_image(image, 1u);
    if (!check_written(folder, "units", s_at, path, sizeof(path)))
    {
        check_line("units", "the file was not written", 0);
        return;
    }
    check_image(image, "units", path, NULL);
    check_image(image, "units", path, "2");
    // the primary of no data is its header, 36 cards of 80 bytes; the table is its 3 rows of 8 bytes, its heap
    // left in the side bytes
    check_bytes_form("units", "the primary of no data reads as its header, rows of 80 bytes", path, "0", 36ULL,
                     80ULL, 0ULL);
    check_bytes_form("units", "the binary table reads as its rows of bytes, the heap aside", path, "1", 3ULL, 8ULL,
                     2ULL * CHECK_BLOCK);
    check_refused("units", "a member that is not a number is refused", path, "SCI");
    // planes 1 and 2 of 4, each 3 rows of 5 elements
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, NULL, &s_tools, &extent, &error};
    const EngineArrayRead read = {path, NULL, &s_tools, &extent, 1ULL, 3ULL, s_out, sizeof(s_out), NULL, &error};
    const long long got = (fits_describe(&describe) == 0L) ? fits_read(&read) : -1LL;
    check_line("units", "planes 1 and 2 read alone", (got == 60LL) && check_elements(image, 15ULL, 30ULL));
    const EngineArrayRead past = {path, NULL, &s_tools, &extent, 3ULL, 5ULL, s_out, sizeof(s_out), NULL, &error};
    check_line("units", "planes past the last are refused", fits_read(&past) < 0LL);
}

// one tile-compressed case: the image, the algorithm, and whether the first tile carries a byte the coder would not
typedef struct
{
    const char *name;
    const CheckImage *image;
    const char *algorithm;
    unsigned int foreign;
} CheckTiled;

static const CheckImage s_tiled_images[] = {
    {"rice16", 16u, 0u, 2u, {7ULL, 5ULL, 0ULL}, "32768", NULL, 1u, ENGINE_ELEMENT_UNSIGNED},
    {"plio8", 8u, 0u, 2u, {7ULL, 5ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_UNSIGNED},
    {"hcomp16", 16u, 0u, 2u, {7ULL, 5ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED}};

static const CheckTiled s_tiled[] = {{"tiled_rice", &s_tiled_images[0], "'RICE_1  '", 0u},
                                     {"tiled_plio", &s_tiled_images[1], "'PLIO_1  '", 0u},
                                     {"tiled_hcomp", &s_tiled_images[2], "'HCOMPRESS_1'", 0u},
                                     {"tiled_foreign", &s_tiled_images[0], "'RICE_1  '", 1u},
                                     {"tiled_raw", &s_tiled_images[2], "'NOCOMPRESS'", 0u}};

#define CHECK_TILE_ROWS 2u
#define CHECK_TILES 3u
#define CHECK_RICE_BLOCK 16u

static long long s_work_cell[256];
static int s_values[CHECK_ELEMENTS_MAX];
static short s_list[CHECK_ELEMENTS_MAX * 2u];

// One tile's elements coded with the case's algorithm into `out`, and the bytes it took. The coder takes the
// stored words: the element with its flip put back, as cfitsio reads a file with the scaling off
static unsigned long long check_tile_coded(const CheckTiled *tiled, unsigned long long first_row,
                                           unsigned long long rows, unsigned char *out, unsigned long long capacity)
{
    const CheckImage *const image = tiled->image;
    const unsigned long long columns = image->sizes[0];
    const unsigned long long count = rows * columns;
    const unsigned long long flip = (image->flip != 0u) ? (1ULL << (image->bits - 1u)) : 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned long long stored = s_words[(first_row * columns) + at] ^ flip;
        s_values[at] = (image->bits == 16u) ? (int)(short)(unsigned short)stored : (int)stored;
    }
    // NOCOMPRESS: the stored words themselves, big-endian
    if (tiled->algorithm[1] == 'N')
    {
        const unsigned long long width = image->bits / 8u;
        if ((count * width) > capacity)
        {
            return 0ULL;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            for (unsigned long long byte = 0ULL; byte < width; byte += 1ULL)
            {
                out[(at * width) + byte] =
                    (unsigned char)(((unsigned int)s_values[at] >> (8u * (unsigned int)(width - 1ULL - byte))) & 0xFFu);
            }
        }
        return count * width;
    }
    if (tiled->algorithm[1] == 'R')
    {
        const long long bytes = rice_encode(s_values, count, image->bits / 8u, CHECK_RICE_BLOCK, out, capacity);
        return (bytes < 0LL) ? 0ULL : (unsigned long long)bytes;
    }
    if (tiled->algorithm[1] == 'P')
    {
        const long long words = plio_encode(s_values, count, s_list, sizeof(s_list) / sizeof(s_list[0]));
        if ((words < 0LL) || ((unsigned long long)words * 2ULL > capacity))
        {
            return 0ULL;
        }
        for (long long word = 0LL; word < words; word += 1LL)
        {
            out[2LL * word] = (unsigned char)(((unsigned int)s_list[word] >> 8u) & 0xFFu);
            out[(2LL * word) + 1LL] = (unsigned char)((unsigned int)s_list[word] & 0xFFu);
        }
        return (unsigned long long)words * 2ULL;
    }
    HcompressWork work;
    hcompress_work_placed(&work, (unsigned char *)s_work_cell, count);
    const long long bytes =
        hcompress_encode(s_values, (unsigned int)rows, (unsigned int)columns, 0, &work, out, capacity);
    return (bytes < 0LL) ? 0ULL : (unsigned long long)bytes;
}

static void put_text_number(const char *name, const char *before, unsigned long long number, const char *after)
{
    char text[40];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, before);
    mmgr_line_decimal(&line, number, 1u);
    mmgr_line_put(&line, after);
    (void)mmgr_line_finish(&line);
    put_card(name, text);
}

static void put_big_endian_32(unsigned long long value)
{
    for (unsigned int byte = 4u; byte > 0u; byte -= 1u)
    {
        s_file[s_at] = (unsigned char)((value >> (8u * (byte - 1u))) & 0xFFULL);
        s_at += 1ULL;
    }
}

// The file of one tile-compressed case: a primary of no data, then the binary table of tiles, each row a
// descriptor into the heap. The tiles are two rows of the image each, the last one row
static void put_tiled(const CheckTiled *tiled, unsigned long long *tile_bytes)
{
    const CheckImage *const image = tiled->image;
    const unsigned long long columns = image->sizes[0];
    unsigned char tiles[CHECK_TILES][512];
    unsigned long long heap = 0ULL;
    check_draw(image);
    for (unsigned int tile = 0u; tile < CHECK_TILES; tile += 1u)
    {
        const unsigned long long first_row = (unsigned long long)tile * CHECK_TILE_ROWS;
        const unsigned long long rows =
            ((image->sizes[1] - first_row) < CHECK_TILE_ROWS) ? (image->sizes[1] - first_row) : CHECK_TILE_ROWS;
        tile_bytes[tile] = check_tile_coded(tiled, first_row, rows, tiles[tile], sizeof(tiles[tile]));
        // a byte after the stream, which the coder reads past but would not write
        if ((tile == 0u) && (tiled->foreign != 0u))
        {
            tiles[tile][tile_bytes[tile]] = 0u;
            tile_bytes[tile] += 1ULL;
        }
        heap += tile_bytes[tile];
    }
    const unsigned int plio = (tiled->algorithm[1] == 'P') ? 1u : 0u;
    s_at = 0ULL;
    put_card("SIMPLE", "T");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 0ULL);
    put_card("EXTEND", "T");
    put_end();
    put_card("XTENSION", "'BINTABLE'");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 2ULL);
    put_number("NAXIS1", 8ULL);
    put_number("NAXIS2", CHECK_TILES);
    put_number("PCOUNT", heap);
    put_number("GCOUNT", 1ULL);
    put_number("TFIELDS", 1ULL);
    put_card("TTYPE1", "'COMPRESSED_DATA'");
    put_text_number("TFORM1", plio ? "'1PI(" : "'1PB(", plio ? (heap / 2ULL) : heap, ")'");
    put_card("ZIMAGE", "T");
    put_card("ZCMPTYPE", tiled->algorithm);
    put_number("ZBITPIX", image->bits);
    put_number("ZNAXIS", 2ULL);
    put_number("ZNAXIS1", columns);
    put_number("ZNAXIS2", image->sizes[1]);
    put_number("ZTILE1", columns);
    put_number("ZTILE2", CHECK_TILE_ROWS);
    if (tiled->algorithm[1] == 'R')
    {
        put_card("ZNAME1", "'BLOCKSIZE'");
        put_number("ZVAL1", CHECK_RICE_BLOCK);
        put_card("ZNAME2", "'BYTEPIX '");
        put_number("ZVAL2", image->bits / 8u);
    }
    if (tiled->algorithm[1] == 'H')
    {
        put_card("ZNAME1", "'SCALE   '");
        put_number("ZVAL1", 0ULL);
        put_card("ZNAME2", "'SMOOTH  '");
        put_number("ZVAL2", 0ULL);
    }
    if (image->zero != NULL)
    {
        put_card("BZERO", image->zero);
    }
    put_end();
    unsigned long long offset = 0ULL;
    for (unsigned int tile = 0u; tile < CHECK_TILES; tile += 1u)
    {
        put_big_endian_32(plio ? (tile_bytes[tile] / 2ULL) : tile_bytes[tile]);
        put_big_endian_32(offset);
        offset += tile_bytes[tile];
    }
    for (unsigned int tile = 0u; tile < CHECK_TILES; tile += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_at, .src = tiles[tile], .bytes = (size_t)tile_bytes[tile]);
        s_at += tile_bytes[tile];
    }
    put_fill(0u);
}

static void check_tiled(const char *folder)
{
    char path[512];
    for (unsigned int at = 0u; at < (sizeof(s_tiled) / sizeof(s_tiled[0])); at += 1u)
    {
        const CheckTiled *const tiled = &s_tiled[at];
        unsigned long long tile_bytes[CHECK_TILES];
        put_tiled(tiled, tile_bytes);
        check_line(tiled->name, "every tile coded", (tile_bytes[0] != 0ULL) && (tile_bytes[1] != 0ULL) &&
                                                        (tile_bytes[2] != 0ULL));
        if (!check_written(folder, tiled->name, s_at, path, sizeof(path)))
        {
            check_line(tiled->name, "the file was not written", 0);
            continue;
        }
        // the side bytes: one kind byte a tile, then the file less the tiles the coder gives back
        s_side_expected = CHECK_TILES + s_at - tile_bytes[1] - tile_bytes[2] -
                          ((tiled->foreign != 0u) ? 0ULL : tile_bytes[0]);
        check_image(tiled->image, tiled->name, path, NULL);
        check_image(tiled->image, tiled->name, path, "1");
        s_side_expected = 0ULL;
        check_bytes_form(tiled->name, "the primary of no data reads as its header", path, "0", 36ULL, 80ULL, 0ULL);
    }
}

// Random groups (Sect. 6): a primary of GROUPS, NAXIS1 0, PCOUNT parameters before each group's elements. The unit
// reads as a row per group of PCOUNT + elements words, and the bridge writes it back. The file holds no other unit,
// and the reader's own choice is the groups
static void check_groups(const char *folder)
{
    char path[512];
    // 3 groups of 2 parameters and 5 by 3 elements: 17 words a row
    static const CheckImage groups = {"groups", 16u, 0u, 2u, {17ULL, 3ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED};
    s_at = 0ULL;
    put_card("SIMPLE", "T");
    put_number("BITPIX", 16ULL);
    put_number("NAXIS", 3ULL);
    put_number("NAXIS1", 0ULL);
    put_number("NAXIS2", 5ULL);
    put_number("NAXIS3", 3ULL);
    put_card("GROUPS", "T");
    put_number("PCOUNT", 2ULL);
    put_number("GCOUNT", 3ULL);
    put_end();
    check_draw(&groups);
    for (unsigned long long at = 0ULL; at < check_count(&groups); at += 1ULL)
    {
        s_file[s_at] = (unsigned char)((s_words[at] >> 8u) & 0xFFULL);
        s_file[s_at + 1ULL] = (unsigned char)(s_words[at] & 0xFFULL);
        s_at += 2ULL;
    }
    put_fill(0u);
    if (!check_written(folder, "groups", s_at, path, sizeof(path)))
    {
        check_line("groups", "the file was not written", 0);
        return;
    }
    check_image(&groups, "groups", path, NULL);
    check_image(&groups, "groups", path, "0");
}

// A file of headers only: a primary of no data and an image extension of no data. Each reads as its header, and
// the reader's own choice is the first
static void check_headers(const char *folder)
{
    char path[512];
    s_at = 0ULL;
    put_card("SIMPLE", "T");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 0ULL);
    put_card("EXTEND", "T");
    put_card("OBJECT", "'headers only'");
    put_end();
    put_card("XTENSION", "'IMAGE   '");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 0ULL);
    put_number("PCOUNT", 0ULL);
    put_number("GCOUNT", 1ULL);
    put_end();
    if (!check_written(folder, "headers", s_at, path, sizeof(path)))
    {
        check_line("headers", "the file was not written", 0);
        return;
    }
    check_bytes_form("headers", "the reader's own choice is the primary's header", path, NULL, 36ULL, 80ULL, 0ULL);
    check_bytes_form("headers", "the extension of no data reads as its header", path, "1", 36ULL, 80ULL, CHECK_BLOCK);
    check_refused("headers", "a member past the last unit is refused", path, "2");
}

// 1 where the extent stacks `units` of the image along t before its axes
static unsigned int check_stacked_extent(const CheckImage *image, unsigned long long units,
                                         const EngineArrayExtent *extent)
{
    EngineArrayExtent inner = *extent;
    for (unsigned int axis = 1u; axis < extent->rank; axis += 1u)
    {
        inner.sizes[axis - 1u] = extent->sizes[axis];
        inner.axes[axis - 1u] = extent->axes[axis];
    }
    inner.rank = extent->rank - 1u;
    return ((extent->rank == (image->naxis + 1u)) && (extent->sizes[0] == units) && (extent->axes[0] == 't') &&
            check_extent(image, &inner))
               ? 1u
               : 0u;
}

// A primary of no data, then three image extensions: two of one shape around one of another. The two stack along t
// in the reader's own choice, the other stays a unit alone, and the bridge writes the file from both leaves
static void check_stacked(const char *folder)
{
    char path[512];
    const CheckImage *const image = &s_images[0];
    const CheckImage *const other = &s_images[3];
    const unsigned long long count = check_count(image);
    s_at = 0ULL;
    put_card("SIMPLE", "T");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 0ULL);
    put_card("EXTEND", "T");
    put_end();
    check_draw_into(image, 0ULL, 7919ULL);
    check_draw_into(image, count, 104729ULL);
    check_draw_into(other, 2ULL * count, 1299709ULL);
    put_header(image, 1u);
    put_data(image, 0ULL);
    put_header(other, 1u);
    put_data(other, 2ULL * count);
    put_header(image, 1u);
    put_data(image, count);
    if (!check_written(folder, "stacked", s_at, path, sizeof(path)))
    {
        check_line("stacked", "the file was not written", 0);
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, NULL, &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    check_line("stacked", "the describe stacks the two units of one shape along t",
               described && check_stacked_extent(image, 2ULL, &extent));
    if (!described)
    {
        return;
    }
    const unsigned int width = image->bits / 8u;
    const EngineArrayRead read = {path, NULL, &s_tools, &extent, 0ULL, 2ULL, s_out, sizeof(s_out), NULL, &error};
    check_line("stacked", "the read gives the first unit's elements, then the second's",
               (fits_read(&read) == (long long)(2ULL * count * width)) && check_elements(image, 0ULL, 2ULL * count));
    const EngineArrayRead second = {path, NULL, &s_tools, &extent, 1ULL, 2ULL, s_out, sizeof(s_out), NULL, &error};
    check_line("stacked", "the second unit reads alone as t 1",
               (fits_read(&second) == (long long)(count * width)) && check_elements(image, count, count));
    s_leaves_expected = 2ULL;
    check_bridge("stacked", path, NULL, &extent);
    s_leaves_expected = 1ULL;
    // a member named stands alone, whatever stacks with it
    check_image(image, "stacked", path, "1");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe_other = {path, "2", &s_tools, &extent, &error};
    const EngineArrayRead read_other = {path, "2",  &s_tools,      &extent, 0ULL, other->sizes[1],
                                        s_out, sizeof(s_out), NULL, &error};
    check_line("stacked", "the unit of another shape reads alone by its member",
               (fits_describe(&describe_other) == 0L) && check_extent(other, &extent) &&
                   (fits_read(&read_other) == (long long)check_count(other)) &&
                   check_elements(other, 2ULL * count, check_count(other)));
}

// The Rice tile-compressed file with a plain image extension of the same shape after it. The two stack, the tiles'
// record leads the first leaf, and the bridge writes the tiles again and the plain run again
static void check_stacked_tiled(const char *folder)
{
    char path[512];
    const CheckTiled *const tiled = &s_tiled[0];
    const CheckImage *const image = tiled->image;
    const unsigned long long count = check_count(image);
    unsigned long long tile_bytes[CHECK_TILES];
    put_tiled(tiled, tile_bytes);
    check_draw_into(image, count, 104729ULL);
    put_header(image, 1u);
    put_data(image, count);
    if (!check_written(folder, "stacked_tiled", s_at, path, sizeof(path)))
    {
        check_line("stacked_tiled", "the file was not written", 0);
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = sizeof(extent), .val = 0);
    const EngineDescribeRequest describe = {path, NULL, &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    check_line("stacked_tiled", "the describe stacks the tiled unit and the plain one along t",
               described && check_stacked_extent(image, 2ULL, &extent));
    if (!described)
    {
        return;
    }
    const unsigned int width = image->bits / 8u;
    const EngineArrayRead read = {path, NULL, &s_tools, &extent, 0ULL, 2ULL, s_out, sizeof(s_out), NULL, &error};
    check_line("stacked_tiled", "the read gives the tiles' elements, then the plain unit's",
               (fits_read(&read) == (long long)(2ULL * count * width)) && check_elements(image, 0ULL, 2ULL * count));
    // the side bytes: a kind byte a tile, then the file less the tiles and less the plain run
    s_side_expected = CHECK_TILES + s_at - tile_bytes[0] - tile_bytes[1] - tile_bytes[2] - (count * width);
    s_leaves_expected = 2ULL;
    check_bridge("stacked_tiled", path, NULL, &extent);
    s_leaves_expected = 1ULL;
    s_side_expected = 0ULL;
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: fits_read_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_tools, .bytes = sizeof(s_tools), .val = 0);
    s_tools.read = check_read;
    s_tools.size = check_size;
    check_singles(words[1]);
    check_units(words[1]);
    check_tiled(words[1]);
    check_groups(words[1]);
    check_headers(words[1]);
    check_stacked(words[1]);
    check_stacked_tiled(words[1]);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  fits_read_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
