// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fits_read_check.c: the FITS reader against files of known elements. Each case writes a file of its own, with cards
// in fixed format, its data big-endian and every structure filled to whole blocks of 2880 bytes. The describe and the
// read then give the extent and the elements, little-endian, which must equal the words drawn.
//
// The cases hold 16-bit and 8-bit images, signed and unsigned (BZERO), and a BZERO in real form. A scaled image is one
// the reader refuses. In one file the image is the third unit, behind a binary table with a heap. One read takes some
// planes only, and one file stops short of its data. Each image the reader takes also goes through the bridge, which
// writes its file again.
//
//     utils/test/includes/formats/fits/fits_read_check.sh
#include "../../../../../includes/codecs/zip/zip.h"
#include "../../../../../includes/formats/fits/fits.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_BLOCK 2880u
#define CHECK_FILE_BYTES (CHECK_BLOCK * 8u)
#define CHECK_ELEMENTS_MAX 60u

// one image unit: its element, its axes as the file counts them (NAXIS1 first) and the BZERO card it carries
typedef struct
{
    const char *name;
    unsigned int bits;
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
    {"unsigned16", 16u, 2u, {5ULL, 3ULL, 0ULL}, "32768", NULL, 1u, ENGINE_ELEMENT_UNSIGNED},
    {"signed16", 16u, 2u, {5ULL, 3ULL, 0ULL}, NULL, NULL, 0u, ENGINE_ELEMENT_SIGNED},
    {"unsigned8", 8u, 2u, {4ULL, 3ULL, 0ULL}, NULL, "1.0", 0u, ENGINE_ELEMENT_UNSIGNED},
    {"signed8", 8u, 2u, {4ULL, 3ULL, 0ULL}, "-128", NULL, 1u, ENGINE_ELEMENT_SIGNED},
    {"realzero", 16u, 3u, {5ULL, 3ULL, 4ULL}, "3.276800000000000E+04", "1.0E0", 1u, ENGINE_ELEMENT_UNSIGNED}};

static const CheckImage s_scaled = {"scaled", 16u, 2u, {5ULL, 3ULL, 0ULL}, "0", "2.0", 0u, ENGINE_ELEMENT_SIGNED};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_at;
static unsigned char s_out[CHECK_ELEMENTS_MAX * 2u];
static unsigned char s_rebuilt[CHECK_FILE_BYTES];
static unsigned int s_words[CHECK_ELEMENTS_MAX];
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

// The element words: the four ends of the range first, then a draw that crosses the top bit
static void check_draw(const CheckImage *image)
{
    const unsigned int mask = (image->bits == 16u) ? 0xFFFFu : 0xFFu;
    const unsigned int top = (image->bits == 16u) ? 0x8000u : 0x80u;
    const unsigned int ends[4] = {0u, top - 1u, top, mask};
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        s_words[at] = (at < 4ULL) ? ends[at] : ((unsigned int)((at * 40503ULL) + 7919ULL) & mask);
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
    put_number("BITPIX", image->bits);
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
    check_draw(image);
    const unsigned int flip = (image->flip != 0u) ? ((image->bits == 16u) ? 0x8000u : 0x80u) : 0u;
    for (unsigned long long at = 0ULL; at < check_count(image); at += 1ULL)
    {
        const unsigned int stored = s_words[at] ^ flip;
        if (image->bits == 16u)
        {
            s_file[s_at] = (unsigned char)(stored >> 8u);
            s_at += 1ULL;
        }
        s_file[s_at] = (unsigned char)(stored & 0xFFu);
        s_at += 1ULL;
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
        const unsigned int word = s_words[first + at];
        same &= (s_out[at * bytes] == (word & 0xFFu)) ? 1u : 0u;
        same &= ((bytes == 1u) || (s_out[(at * bytes) + 1ULL] == (word >> 8u))) ? 1u : 0u;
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
    check_line(name, "the read with side bytes gives one leaf, the file less its image",
               (got > 0LL) && (side.leaves == 1ULL) && (side.member_bytes != NULL) && (side.member_bytes[0] == s_at) &&
                   (side.byte_start[1] == (s_at - (unsigned long long)got)));
    if ((got <= 0LL) || (side.leaves != 1ULL))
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
    s_out[0] ^= 0x01u;
    const long long changed =
        fits_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, sizeof(s_rebuilt), &error);
    s_out[0] ^= 0x01u;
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
    s_at = 0ULL;
    put_image(&s_scaled, 0u);
    check_line(s_scaled.name, "the file was written", check_written(folder, s_scaled.name, s_at, path, sizeof(path)));
    check_refused(s_scaled.name, "BSCALE 2 is refused", path, NULL);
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
    check_refused("units", "the primary of no data is refused", path, "0");
    check_refused("units", "the binary table is refused", path, "1");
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
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  fits_read_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
