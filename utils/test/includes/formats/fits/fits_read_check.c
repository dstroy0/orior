// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
// A shard holds a file of many images as a lattice each. One file holds a tiled image, a plain one, a binary table
// and another plain image. Its side bytes take every image out, and the writer gives the file back from the three
// slices, whole or a span at a time. An element one off and a leaf left out must not pass.
//
// A grid shard cuts one image into square tiles of 8, its last row and column of tiles short. The image runs flat in
// long runs, and so some tiles hold one value and come back from the record alone. The record's side, bytes and count
// of tiles read back as written. The writer takes each other tile as the reader gives it, then a plain image after.
// It gives the file back a piece at a time in the grid's own order. A tile one off must not pass.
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
#define CHECK_FILE_BYTES (CHECK_BLOCK * 12u)
#define CHECK_ELEMENTS_MAX 4800u

// one image unit: its element, its axes as the file counts them (NAXIS1 first) and the BZERO card it carries
typedef struct
{
    const char *name;
    // the element's bits, and 1 where BITPIX is their negative, a float
    unsigned int bits;
    unsigned int real;
    unsigned int naxis;
    unsigned long long sizes[3];
    // the BZERO value text, or EMBED_NULL for no card
    const char *zero;
    // the BSCALE value text, or EMBED_NULL for no card
    const char *scale;
    // 1 where the top bit of each element flips between the stored word and the element
    unsigned int flip;
    EngineElementType type;
    // 1 where the elements run flat in long runs, which a tile coder packs into far fewer bytes than the image holds
    unsigned int flat;
} CheckImage;

static const CheckImage s_images[] = {
    {"unsigned16", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "32768", EMBED_NULL, 1u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"signed16", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 0u},
    {"unsigned8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, EMBED_NULL, "1.0", 0u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"signed8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, "-128", EMBED_NULL, 1u, ENGINE_ELEMENT_SIGNED, 0u},
    {"realzero", 16u, 0u, 3u, {5ULL, 3ULL, 4ULL}, "3.276800000000000E+04", "1.0E0", 1u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"signed32", 32u, 0u, 2u, {5ULL, 3ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 0u},
    {"unsigned32", 32u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "2147483648", "1", 1u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"signed64", 64u, 0u, 2u, {4ULL, 3ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 0u},
    {"real32", 32u, 1u, 3u, {5ULL, 3ULL, 2ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_FLOAT, 0u},
    {"real64", 64u, 1u, 2u, {4ULL, 3ULL, 0ULL}, "1.5", "0.25", 0u, ENGINE_ELEMENT_FLOAT, 0u},
    // BSCALE 2 scales the physical values. The stored integers are what the file keeps, and they go in as they are
    {"scaled", 16u, 0u, 2u, {5ULL, 3ULL, 0ULL}, "0", "2.0", 0u, ENGINE_ELEMENT_SIGNED, 0u},
    // a BZERO that is not the half range leaves the sign as stored
    {"offset8", 8u, 0u, 2u, {4ULL, 3ULL, 0ULL}, "100", EMBED_NULL, 0u, ENGINE_ELEMENT_UNSIGNED, 0u}};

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
    const embed_word name_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = card, .src = name, .bytes = name_length);
    if (value != EMBED_NULL)
    {
        card[8] = '=';
        const embed_word value_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 70u);
        const embed_word start = (value_length < 20u) ? (30u - value_length) : 10u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = card + start, .src = value, .bytes = value_length);
    }
    s_at += 80ULL;
}

static void put_number(const char *name, unsigned long long number)
{
    char text[24];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    put_card("END", EMBED_NULL);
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

// The element words: the four ends of the range first, then a draw that crosses the top bit and fills every byte
static void check_draw(const CheckImage *image)
{
    const unsigned long long mask = check_mask(image);
    const unsigned long long top = 1ULL << (image->bits - 1u);
    const unsigned long long ends[4] = {0ULL, top - 1ULL, top, mask};
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        s_words[at] = (image->flat != 0u) ? ((at / 400ULL) & 7ULL)
                      : (at < 4ULL)       ? ends[at]
                                          : (((at * 0x9E3779B97F4A7C15ULL) + 7919ULL) & mask);
    }
}

// The image's header, the extension's when `extension` is 1, then its data, each word stored as the file keeps it
static void put_image(const CheckImage *image, unsigned int extension)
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
    if (image->scale != EMBED_NULL)
    {
        put_card("BSCALE", image->scale);
    }
    if (image->zero != EMBED_NULL)
    {
        put_card("BZERO", image->zero);
    }
    put_card("OBJECT", "'check'");
    put_end();
    check_draw(image);
    const unsigned long long flip = (image->flip != 0u) ? (1ULL << (image->bits - 1u)) : 0ULL;
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        const unsigned long long stored = s_words[at] ^ flip;
        for (unsigned int byte = image->bits / 8u; byte > 0u; byte -= 1u)
        {
            s_file[s_at] = (unsigned char)((stored >> (8u * (byte - 1u))) & 0xFFULL);
            s_at += 1ULL;
        }
    }
    put_fill(0u);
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
                                  embed_word capacity)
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const EngineArrayRead read = {path,  member, &s_tools, extent, 0ULL, extent->sizes[0], s_out, EMBED_SIZEOF(s_out),
                                  &side, &error};
    const long long got = fits_read(&read);
    const unsigned long long expected =
        (s_side_expected != 0ULL) ? s_side_expected : (s_at - (unsigned long long)((got > 0LL) ? got : 0LL));
    check_line(name, "the read with side bytes gives one leaf, the file less its image",
               (got > 0LL) && (side.leaves == 1ULL) && (side.member_bytes != EMBED_NULL) &&
                   (side.member_bytes[0] == s_at) && (side.byte_start[1] == expected));
    if ((got <= 0LL) || (side.leaves != 1ULL))
    {
        return;
    }
    const long long written =
        fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    check_line(
        name, "the file comes back byte for byte with its CRC-32",
        (written == (long long)s_at) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_file, .bytes = (embed_word)s_at) == 0) &&
            (zip_crc32(s_rebuilt, s_at) == side.member_crc[0]) && (zip_crc32(s_file, s_at) == side.member_crc[0]));
    // the last element, since in a tile-compressed file it lies in a tile the coder gives back. A tile the file keeps
    // whole would come back whatever its elements
    s_out[got - 1LL] ^= 0x01u;
    const long long changed =
        fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    s_out[got - 1LL] ^= 0x01u;
    check_line(name, "an element one off does not pass as the file",
               (changed < 0LL) || (zip_crc32(s_rebuilt, (unsigned long long)changed) != side.member_crc[0]));
    // a set that names a file shorter than its header. The writer once laid the header before it looked
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rebuilt, .bytes = EMBED_SIZEOF(s_rebuilt), .val = 0xCC);
    side.member_bytes[0] = 1ULL;
    const long long shorter = fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, 1ULL, &error);
    unsigned int kept = 1u;
    for (unsigned long long at = 1ULL; at < EMBED_SIZEOF(s_rebuilt); at += 1ULL)
    {
        kept &= (s_rebuilt[at] == 0xCCu) ? 1u : 0u;
    }
    check_line(name, "a set of a shorter file gives an error, and no byte past the file",
               (shorter < 0LL) && (kept != 0u));
    platform_cell_released(side.pixel_at, platform_place_g_program_owner);
    platform_cell_released(side.pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side.byte_start, platform_place_g_program_owner);
    platform_cell_released(side.bytes, platform_place_g_program_owner);
    platform_cell_released(side.name_start, platform_place_g_program_owner);
    platform_cell_released(side.names, platform_place_g_program_owner);
    platform_cell_released(side.member_crc, platform_place_g_program_owner);
    platform_cell_released(side.member_bytes, platform_place_g_program_owner);
}

// The describe, the whole read and the bridge of the unit at `member` (EMBED_NULL for the reader's own choice)
static void check_image(const CheckImage *image, const char *name, const char *path, const char *member)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    check_line(name, "the describe gives the image's axes, sizes and element",
               described && check_extent(image, &extent));
    if (!described)
    {
        return;
    }
    const unsigned long long count = check_count(image);
    const EngineArrayRead read = {
        path, member, &s_tools, &extent, 0ULL, extent.sizes[0], s_out, EMBED_SIZEOF(s_out), EMBED_NULL, &error};
    const long long got = fits_read(&read);
    check_line(name, "the read gives every element, little-endian, as drawn",
               (got == (long long)(count * (image->bits / 8u))) && check_elements(image, 0ULL, count));
    check_bridge(name, path, member, &extent);
}

static void check_refused(const char *name, const char *what, const char *path, const char *member)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
    check_line(name, what, fits_describe(&describe) != 0L);
}

// A unit that is rows of bytes: a header, or a table's rows. The describe gives rows by columns of unsigned bytes,
// the read gives the file's bytes from `at`, and the bridge writes the file again
static void check_bytes_form(const char *name, const char *what, const char *path, const char *member,
                             unsigned long long rows, unsigned long long columns, unsigned long long at)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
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
    const EngineArrayRead read = {path,       member, &s_tools, &extent, 0ULL, rows, s_out, EMBED_SIZEOF(s_out),
                                  EMBED_NULL, &error};
    const long long got = fits_read(&read);
    check_line(
        name, "the read gives the unit's bytes as the file holds them",
        (got == (long long)(rows * columns)) && ((rows * columns) <= EMBED_SIZEOF(s_out)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_file + at, .bytes = (embed_word)got) == 0));
    check_bridge(name, path, member, &extent);
}

static void check_singles(const char *folder)
{
    char path[512];
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_images) / EMBED_SIZEOF(s_images[0])); at += 1u)
    {
        const CheckImage *const image = &s_images[at];
        s_at = 0ULL;
        put_image(image, 0u);
        if (!check_written(folder, image->name, s_at, path, EMBED_SIZEOF(path)))
        {
            check_line(image->name, "the file was not written", 0);
            continue;
        }
        check_image(image, image->name, path, EMBED_NULL);
        check_image(image, image->name, path, "0");
        check_refused(image->name, "a member past the last unit is refused", path, "1");
    }
    // the 3-axis image again, cut one block short of its data
    const CheckImage *const planes = &s_images[4];
    s_at = 0ULL;
    put_image(planes, 0u);
    check_line("truncated", "the file was written",
               check_written(folder, "truncated", s_at - CHECK_BLOCK, path, EMBED_SIZEOF(path)));
    check_refused("truncated", "a file short of its data is refused", path, EMBED_NULL);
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
    if (!check_written(folder, "units", s_at, path, EMBED_SIZEOF(path)))
    {
        check_line("units", "the file was not written", 0);
        return;
    }
    check_image(image, "units", path, EMBED_NULL);
    check_image(image, "units", path, "2");
    // the primary of no data is its header, 36 cards of 80 bytes; the table is its 3 rows of 8 bytes, its heap
    // left in the side bytes
    check_bytes_form("units", "the primary of no data reads as its header, rows of 80 bytes", path, "0", 36ULL, 80ULL,
                     0ULL);
    check_bytes_form("units", "the binary table reads as its rows of bytes, the heap aside", path, "1", 3ULL, 8ULL,
                     2ULL * CHECK_BLOCK);
    check_refused("units", "a member that is not a number is refused", path, "SCI");
    // planes 1 and 2 of 4, each 3 rows of 5 elements
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, EMBED_NULL, &s_tools, &extent, &error};
    const EngineArrayRead read = {path,  EMBED_NULL,          &s_tools,   &extent, 1ULL, 3ULL,
                                  s_out, EMBED_SIZEOF(s_out), EMBED_NULL, &error};
    const long long got = (fits_describe(&describe) == 0L) ? fits_read(&read) : -1LL;
    check_line("units", "planes 1 and 2 read alone", (got == 60LL) && check_elements(image, 15ULL, 30ULL));
    const EngineArrayRead past = {path,  EMBED_NULL,          &s_tools,   &extent, 3ULL, 5ULL,
                                  s_out, EMBED_SIZEOF(s_out), EMBED_NULL, &error};
    check_line("units", "planes past the last are refused", fits_read(&past) < 0LL);
}

// The first tile of a case may carry what the bridge cannot code from the elements. That is a byte after its stream, or
// an integer past the image's element
#define CHECK_FOREIGN_BYTE 1u
#define CHECK_FOREIGN_VALUE 2u

// one tile-compressed case: the image, the algorithm, what its first tile carries, and the BYTEPIX of a Rice stream
typedef struct
{
    const char *name;
    const CheckImage *image;
    const char *algorithm;
    unsigned int foreign;
    unsigned int bytepix;
} CheckTiled;

static const CheckImage s_tiled_images[] = {
    {"rice16", 16u, 0u, 2u, {7ULL, 5ULL, 0ULL}, "32768", EMBED_NULL, 1u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"plio8", 8u, 0u, 2u, {7ULL, 5ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_UNSIGNED, 0u},
    {"hcomp16", 16u, 0u, 2u, {7ULL, 5ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 0u},
    // 4,800 bytes of image from a table and heap of one block: the image outgrows the file after its data
    {"plio_wide", 8u, 0u, 2u, {800ULL, 6ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_UNSIGNED, 1u},
    {"rice8", 8u, 0u, 2u, {7ULL, 5ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_UNSIGNED, 0u}};

static const CheckTiled s_tiled[] = {
    {"tiled_rice", &s_tiled_images[0], "'RICE_1  '", 0u, 2u},
    {"tiled_plio", &s_tiled_images[1], "'PLIO_1  '", 0u, 0u},
    {"tiled_hcomp", &s_tiled_images[2], "'HCOMPRESS_1'", 0u, 0u},
    {"tiled_foreign", &s_tiled_images[0], "'RICE_1  '", CHECK_FOREIGN_BYTE, 2u},
    {"tiled_raw", &s_tiled_images[2], "'NOCOMPRESS'", 0u, 0u},
    {"tiled_wide", &s_tiled_images[3], "'PLIO_1  '", 0u, 0u},
    // the coder's integers are wider than the elements: they fit, and then one does not
    {"tiled_four", &s_tiled_images[2], "'RICE_1  '", 0u, 4u},
    {"tiled_past", &s_tiled_images[2], "'RICE_1  '", CHECK_FOREIGN_VALUE, 4u},
    // the coder gives a byte with its top bit set as an integer below zero, and the stream is the same
    {"tiled_byte", &s_tiled_images[4], "'RICE_1  '", 0u, 1u}};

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
        // the element keeps the low 16 bits alone, and the image is thus the same
        if ((tiled->foreign == CHECK_FOREIGN_VALUE) && (first_row == 0ULL))
        {
            s_values[count / 2ULL] += 0x10000;
        }
        const long long bytes = rice_encode(s_values, count, tiled->bytepix, CHECK_RICE_BLOCK, out, capacity);
        return (bytes < 0LL) ? 0ULL : (unsigned long long)bytes;
    }
    if (tiled->algorithm[1] == 'P')
    {
        const long long words = plio_encode(s_values, count, s_list, EMBED_SIZEOF(s_list) / EMBED_SIZEOF(s_list[0]));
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
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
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
        tile_bytes[tile] = check_tile_coded(tiled, first_row, rows, tiles[tile], EMBED_SIZEOF(tiles[tile]));
        // a byte after the stream, which the coder reads past but would not write
        if ((tile == 0u) && (tiled->foreign == CHECK_FOREIGN_BYTE))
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
        put_number("ZVAL2", tiled->bytepix);
    }
    if (tiled->algorithm[1] == 'H')
    {
        put_card("ZNAME1", "'SCALE   '");
        put_number("ZVAL1", 0ULL);
        put_card("ZNAME2", "'SMOOTH  '");
        put_number("ZVAL2", 0ULL);
    }
    if (image->zero != EMBED_NULL)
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
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_at, .src = tiles[tile],
                   .bytes = (embed_word)tile_bytes[tile]);
        s_at += tile_bytes[tile];
    }
    put_fill(0u);
}

static void check_tiled(const char *folder)
{
    char path[512];
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_tiled) / EMBED_SIZEOF(s_tiled[0])); at += 1u)
    {
        const CheckTiled *const tiled = &s_tiled[at];
        unsigned long long tile_bytes[CHECK_TILES];
        put_tiled(tiled, tile_bytes);
        check_line(tiled->name, "every tile coded",
                   (tile_bytes[0] != 0ULL) && (tile_bytes[1] != 0ULL) && (tile_bytes[2] != 0ULL));
        if (!check_written(folder, tiled->name, s_at, path, EMBED_SIZEOF(path)))
        {
            check_line(tiled->name, "the file was not written", 0);
            continue;
        }
        // the side bytes: one kind byte a tile, then the file less the tiles the coder gives back
        s_side_expected =
            CHECK_TILES + s_at - tile_bytes[1] - tile_bytes[2] - ((tiled->foreign != 0u) ? 0ULL : tile_bytes[0]);
        check_image(tiled->image, tiled->name, path, EMBED_NULL);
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
    static const CheckImage groups = {
        "groups", 16u, 0u, 2u, {17ULL, 3ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 0u};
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
    if (!check_written(folder, "groups", s_at, path, EMBED_SIZEOF(path)))
    {
        check_line("groups", "the file was not written", 0);
        return;
    }
    check_image(&groups, "groups", path, EMBED_NULL);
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
    if (!check_written(folder, "headers", s_at, path, EMBED_SIZEOF(path)))
    {
        check_line("headers", "the file was not written", 0);
        return;
    }
    check_bytes_form("headers", "the reader's own choice is the primary's header", path, EMBED_NULL, 36ULL, 80ULL,
                     0ULL);
    check_bytes_form("headers", "the extension of no data reads as its header", path, "1", 36ULL, 80ULL, CHECK_BLOCK);
    check_refused("headers", "a member past the last unit is refused", path, "2");
}

// the slices of the shard case's three images, and the file that a writer of spans hands its sink
static unsigned char s_slices[3][CHECK_FILE_BYTES];
static unsigned long long s_slice_bytes[3];
static unsigned char s_streamed[CHECK_FILE_BYTES];
static unsigned long long s_streamed_at;

// a writer of whole leaves gives its spans in the file's order, and so each must start where the last ended
static int check_sink(void *context, unsigned long long at, const unsigned char *bytes, unsigned long long count)
{
    (void)context;
    if ((at != s_streamed_at) || ((s_streamed_at + count) > EMBED_SIZEOF(s_streamed)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_streamed + s_streamed_at, .src = bytes, .bytes = (embed_word)count);
    s_streamed_at += count;
    return 1;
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
}

// The writer over the shard's side bytes and its slices: whole into s_rebuilt where `out` is not 0, else a span at a
// time to the sink. `leaves` of the three slices go in. The file's bytes, or -1
static long long check_shard_written(const EngineSideBytes *side, unsigned int out, unsigned long long leaves)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    FitsShardWriter writer;
    s_streamed_at = 0ULL;
    long ok = fits_shard_begun(&writer, side, (out != 0u) ? s_rebuilt : EMBED_NULL, EMBED_SIZEOF(s_rebuilt), check_sink,
                               EMBED_NULL, &error);
    for (unsigned long long leaf = 0ULL; (ok == 0L) && (leaf < leaves); leaf += 1ULL)
    {
        ok = fits_shard_leaf(&writer, s_slices[leaf], s_slice_bytes[leaf], &error);
    }
    return (ok == 0L) ? fits_shard_ended(&writer, &error) : -1LL;
}

// A file of a tiled image, a plain image, a binary table and another plain image, a lattice each in a shard
static void check_shard(const char *folder)
{
    char path[512];
    unsigned long long tile_bytes[CHECK_TILES];
    put_tiled(&s_tiled[0], tile_bytes);
    put_image(&s_images[0], 1u);
    put_card("XTENSION", "'BINTABLE'");
    put_number("BITPIX", 8ULL);
    put_number("NAXIS", 2ULL);
    put_number("NAXIS1", 8ULL);
    put_number("NAXIS2", 3ULL);
    put_number("PCOUNT", 0ULL);
    put_number("GCOUNT", 1ULL);
    put_number("TFIELDS", 1ULL);
    put_card("TFORM1", "'8B      '");
    put_end();
    for (unsigned int at = 0u; at < 24u; at += 1u)
    {
        s_file[s_at] = (unsigned char)(at * 7u);
        s_at += 1ULL;
    }
    put_fill(0u);
    put_image(&s_images[5], 1u);
    if (!check_written(folder, "shard", s_at, path, EMBED_SIZEOF(path)))
    {
        check_line("shard", "the file was not written", 0);
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long places[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long count = 0ULL;
    const FitsImagesRequest images = {path, &s_tools, places, 4ULL, &count, &error};
    check_line("shard", "the images are the tiled unit and the two plain ones, the table not",
               (fits_images(&images) == 0L) && (count == 3ULL) && (places[0] == 1ULL) && (places[1] == 2ULL) &&
                   (places[2] == 4ULL));
    if (count != 3ULL)
    {
        return;
    }
    unsigned int read = 1u;
    for (unsigned int leaf = 0u; leaf < 3u; leaf += 1u)
    {
        char member[2] = {(char)('0' + places[leaf]), '\0'};
        EngineArrayExtent extent;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
        const EngineDescribeRequest describe = {path, member, &s_tools, &extent, &error};
        const int described = (fits_describe(&describe) == 0L);
        // the read asks for every plane, which the describe gives
        const EngineArrayRead slice = {path,       member,          &s_tools,       &extent,
                                       0ULL,       extent.sizes[0], s_slices[leaf], EMBED_SIZEOF(s_slices[leaf]),
                                       EMBED_NULL, &error};
        const long long got = described ? fits_read(&slice) : -1LL;
        s_slice_bytes[leaf] = (got > 0LL) ? (unsigned long long)got : 0ULL;
        read &= (got > 0LL) ? 1u : 0u;
    }
    check_line("shard", "each image reads alone", read);
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const FitsShardRequest shard = {path, &s_tools, places, 3ULL, &side, &error, EMBED_NULL};
    // the side bytes: the tiles' kinds, then the file less the tiles the coder gives back and the two plain images
    const unsigned long long holes =
        tile_bytes[0] + tile_bytes[1] + tile_bytes[2] + s_slice_bytes[1] + s_slice_bytes[2];
    const int sided = (read != 0u) && (fits_shard_side(&shard) == 0L);
    check_line("shard", "the side bytes take every image out, a leaf each, the record on the tiled one",
               sided && (side.leaves == 3ULL) && (side.member_bytes[0] == s_at) &&
                   (side.byte_start[3] == (CHECK_TILES + s_at - holes)) &&
                   (side.pixel_stored[0] == (CHECK_TILES + 1ULL)) && (side.pixel_stored[1] == 0ULL) &&
                   (side.pixel_stored[2] == 0ULL) && (side.member_crc[0] == zip_crc32(s_file, s_at)));
    if (!sided)
    {
        return;
    }
    check_line(
        "shard", "the whole writer gives the file back byte for byte",
        (check_shard_written(&side, 1u, 3ULL) == (long long)s_at) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_file, .bytes = (embed_word)s_at) == 0));
    check_line(
        "shard", "the streaming writer hands the sink the file byte for byte, its CRC-32 checked",
        (check_shard_written(&side, 0u, 3ULL) == (long long)s_at) && (s_streamed_at == s_at) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_streamed, .other = s_file, .bytes = (embed_word)s_at) == 0));
    // the last element of each plain image, and of the tiled one, which lies in a tile the coder gives back
    unsigned int caught = 1u;
    for (unsigned int leaf = 0u; leaf < 3u; leaf += 1u)
    {
        s_slices[leaf][s_slice_bytes[leaf] - 1ULL] ^= 0x01u;
        caught &= (check_shard_written(&side, 0u, 3ULL) < 0LL) ? 1u : 0u;
        s_slices[leaf][s_slice_bytes[leaf] - 1ULL] ^= 0x01u;
    }
    check_line("shard", "an element one off in any image fails the streaming writer's CRC-32", caught);
    check_line("shard", "a leaf left out fails the writer", check_shard_written(&side, 0u, 2ULL) < 0LL);
    check_line("shard", "the one-leaf bridge refuses a side of three leaves",
               fits_member_write(&side, 0ULL, s_slices[0], s_slice_bytes[0], s_rebuilt, EMBED_SIZEOF(s_rebuilt),
                                 &error) < 0LL);
    check_side_release(&side);
}

// A grid's tiles come in the grid's order, not the file's, and so each piece goes to its own place in the file
static int check_placed_sink(void *context, unsigned long long at, const unsigned char *bytes, unsigned long long count)
{
    (void)context;
    if ((at + count) > EMBED_SIZEOF(s_streamed))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_streamed + at, .src = bytes, .bytes = (embed_word)count);
    s_streamed_at = ((at + count) > s_streamed_at) ? (at + count) : s_streamed_at;
    return 1;
}

// The grid writer over the side bytes. It takes the grid leaf a tile at a time, each read from the file at `path`. A
// constant tile comes from the record. The plain leaf follows from its slice. Where `spoiled` names a tile, its last
// element goes in one off. The file's bytes, or -1
static long long check_grid_written(const EngineSideBytes *side, const char *path, unsigned long long spoiled)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_streamed, .bytes = EMBED_SIZEOF(s_streamed), .val = 0);
    FitsShardWriter writer;
    s_streamed_at = 0ULL;
    long ok = fits_shard_begun(&writer, side, EMBED_NULL, 0ULL, check_placed_sink, EMBED_NULL, &error);
    ok = (ok == 0L) ? fits_shard_grid(&writer, &error) : -1L;
    const unsigned long long tiles = writer.grid.tiles_y * writer.grid.tiles_x;
    for (unsigned long long tile = 0ULL; (ok == 0L) && (tile < tiles); tile += 1ULL)
    {
        if (writer.grid.kinds[tile] == FITS_GRID_CONSTANT)
        {
            ok = fits_shard_tile(&writer, EMBED_NULL, 0ULL, &error);
            continue;
        }
        EngineArrayExtent extent;
        unsigned long long bytes = 0ULL;
        fits_grid_tile_extent(&writer.grid, tile, &extent, &bytes);
        ok = ((bytes <= EMBED_SIZEOF(s_rebuilt)) &&
              (fits_grid_tile_read(&writer.grid, path, &s_tools, tile, s_rebuilt, &error) == 0L))
                 ? 0L
                 : -1L;
        if ((ok == 0L) && (tile == spoiled))
        {
            s_rebuilt[bytes - 1ULL] ^= 0x01u;
        }
        ok = (ok == 0L) ? fits_shard_tile(&writer, s_rebuilt, bytes, &error) : -1L;
    }
    ok = (ok == 0L) ? fits_shard_leaf(&writer, s_slices[1], s_slice_bytes[1], &error) : -1L;
    fits_shard_released(&writer);
    return (ok == 0L) ? fits_shard_ended(&writer, &error) : -1LL;
}

// A file of a flat image of 37 by 30, in tiles of 8, then a plain image
static void check_grid(const char *folder)
{
    static const CheckImage s_flat = {
        "flat16", 16u, 0u, 2u, {37ULL, 30ULL, 0ULL}, EMBED_NULL, EMBED_NULL, 0u, ENGINE_ELEMENT_SIGNED, 1u};
    char path[512];
    s_at = 0ULL;
    put_image(&s_flat, 0u);
    put_image(&s_images[5], 1u);
    if (!check_written(folder, "grid", s_at, path, EMBED_SIZEOF(path)))
    {
        check_line("grid", "the file was not written", 0);
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // the plain image's elements, as its crystal gives them
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, "1", &s_tools, &extent, &error};
    const int described = (fits_describe(&describe) == 0L);
    const EngineArrayRead slice = {
        path,       "1",   &s_tools, &extent, 0ULL, extent.sizes[0], s_slices[1], EMBED_SIZEOF(s_slices[1]),
        EMBED_NULL, &error};
    const long long got = described ? fits_read(&slice) : -1LL;
    s_slice_bytes[1] = (got > 0LL) ? (unsigned long long)got : 0ULL;
    check_line("grid", "the plain image reads alone", got > 0LL);
    const unsigned long long places[2] = {0ULL, 1ULL};
    const unsigned long long sides[2] = {8ULL, 0ULL};
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const FitsShardRequest shard = {path, &s_tools, places, 2ULL, &side, &error, sides};
    const int sided = (got > 0LL) && (fits_shard_side(&shard) == 0L) && (side.leaves == 2ULL);
    check_line("grid", "the side bytes take the image as a grid and the plain one whole", sided);
    if (!sided)
    {
        return;
    }
    // 5 tiles along x and 4 along y: 37 and 30 in sides of 8, the last of each short
    const unsigned long long constant_free = fits_leaf_crystals(&side, 0ULL);
    check_line("grid", "the record holds the tile side, and the plain leaf none",
               (fits_leaf_grid(&side, 0ULL) == 8ULL) && (fits_leaf_grid(&side, 1ULL) == 0ULL));
    check_line("grid", "some tiles hold one value and some do not, of the 20",
               (constant_free != 0ULL) && (constant_free < 20ULL) && (fits_leaf_crystals(&side, 1ULL) == 1ULL));
    check_line(
        "grid", "the writer gives the file back byte for byte, in the grid's order",
        (check_grid_written(&side, path, ~0ULL) == (long long)s_at) && (s_streamed_at == s_at) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_streamed, .other = s_file, .bytes = (embed_word)s_at) == 0));
    // the first tile that the coder gives back, its last element one off
    unsigned long long spoiled = 0ULL;
    while ((spoiled < 20ULL) && (side.pixel_stored != EMBED_NULL) &&
           (check_grid_written(&side, path, spoiled) == (long long)s_at) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_streamed, .other = s_file, .bytes = (embed_word)s_at) == 0))
    {
        spoiled += 1ULL;
    }
    check_line("grid", "a tile one off fails the writer's CRC-32", spoiled < 20ULL);
    check_side_release(&side);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_tools, .bytes = EMBED_SIZEOF(s_tools), .val = 0);
    s_tools.read = check_read;
    s_tools.size = check_size;
    check_singles(words[1]);
    check_units(words[1]);
    check_tiled(words[1]);
    check_groups(words[1]);
    check_headers(words[1]);
    check_shard(words[1]);
    check_grid(words[1]);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  fits_read_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
