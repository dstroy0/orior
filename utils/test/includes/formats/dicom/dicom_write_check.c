// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_write_check.c: the bridge from a crystal to its DICOM parent, byte for byte. Each case writes a series as a
// zip of its own, its slices stored and in an order that their positions sort differently. The DICOM read gives the
// pixels and the side bytes, as an ingest takes them. dicom_member_write then writes every member again from them.
// Each must equal the member that went in, its bytes and its CRC-32. A pixel changed by one must not pass as the member.
//
// One case is an unsigned 16-bit series. Two hold signed fields, at bit 0 and at the top of the word. In one more, the
// read keeps each member whole for its high bits. Two are 8-bit series with a padded pixel value.
//
//     utils/test/includes/formats/dicom/dicom_write_check.sh
#include "../../../../../includes/codecs/zip/zip.h"
#include "../../../../../includes/formats/dicom/dicom.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_SLICES 3u
#define CHECK_ROWS 3u
#define CHECK_COLUMNS 5u
#define CHECK_MEMBER_BYTES 1024u
#define CHECK_ZIP_BYTES 8192u

// one series: its image's words and the draw of its pixels
typedef struct
{
    const char *name;
    unsigned int bits_allocated;
    unsigned int bits_stored;
    unsigned int high_bit;
    unsigned int representation;
    // 1 where the high bits above a signed field are not its sign: the read keeps such a member whole
    unsigned int foreign_high;
} CheckSeries;

static const CheckSeries s_series[] = {
    {"unsigned16", 16u, 16u, 15u, 0u, 0u}, {"signed16low", 16u, 12u, 11u, 1u, 0u},
    {"signed16raised", 16u, 12u, 15u, 1u, 0u}, {"signed16whole", 16u, 12u, 11u, 1u, 1u},
    {"unsigned8", 8u, 8u, 7u, 0u, 0u}, {"signed8", 8u, 6u, 6u, 1u, 0u}};

static unsigned char s_members[CHECK_SLICES][CHECK_MEMBER_BYTES];
static unsigned long long s_member_bytes[CHECK_SLICES];
static char s_names[CHECK_SLICES][64];
static unsigned char s_zip[CHECK_ZIP_BYTES];
static unsigned char s_pixels[CHECK_SLICES * CHECK_ROWS * CHECK_COLUMNS * 2u];
static unsigned char s_rebuilt[CHECK_MEMBER_BYTES];
static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *series, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, series);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static void put_word(unsigned char *at, unsigned long long value, unsigned int bytes)
{
    for (unsigned int place = 0u; place < bytes; place += 1u)
    {
        at[place] = (unsigned char)((value >> (8u * place)) & 0xFFULL);
    }
}

// one explicit little element: its tag, its VR and its value, padded to even with `pad`
static unsigned long long put_element(unsigned char *at, unsigned int group, unsigned int element, const char *vr,
                                      const unsigned char *value, unsigned long long length, unsigned char pad)
{
    const unsigned long long even = length + (length & 1ULL);
    const int long_form = (vr[0] == 'O') || ((vr[0] == 'U') && (vr[1] == 'N'));
    put_word(at, group, 2u);
    put_word(at + 2u, element, 2u);
    at[4] = (unsigned char)vr[0];
    at[5] = (unsigned char)vr[1];
    unsigned long long head = 8ULL;
    if (long_form)
    {
        put_word(at + 6u, 0ULL, 2u);
        put_word(at + 8u, even, 4u);
        head = 12ULL;
    }
    else
    {
        put_word(at + 6u, even, 2u);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + head, .src = value, .bytes = (size_t)length);
    if (even != length)
    {
        at[head + length] = pad;
    }
    return head + even;
}

static unsigned long long put_text(unsigned char *at, unsigned int group, unsigned int element, const char *vr,
                                   const char *text, unsigned char pad)
{
    return put_element(at, group, element, vr, (const unsigned char *)text,
                       EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), pad);
}

static unsigned long long put_us(unsigned char *at, unsigned int element, unsigned int value)
{
    unsigned char word[2];
    put_word(word, value, 2u);
    return put_element(at, 0x0028u, element, "US", word, 2ULL, 0u);
}

// The element `index` of slice `slice` as the file stores it. The field's value comes from both, signed where the
// series is, and then placed at its high bit. A foreign series sets the high bits of a positive field
static unsigned long long check_stored(const CheckSeries *series, unsigned int slice, unsigned int index)
{
    const unsigned int width = series->bits_allocated;
    const unsigned long long width_mask = (1ULL << width) - 1ULL;
    const unsigned long long field = (1ULL << series->bits_stored) - 1ULL;
    const unsigned int low = (series->high_bit + 1u) - series->bits_stored;
    const unsigned long long drawn = ((slice * 7919ULL) + (index * 104729ULL) + (index * index * 31ULL)) & field;
    if (series->representation == 0u)
    {
        return (drawn << low) & width_mask;
    }
    if (series->foreign_high != 0u)
    {
        return ((drawn & (field >> 1u)) | (~field & width_mask)) & width_mask;
    }
    const unsigned long long sign = 1ULL << (series->bits_stored - 1u);
    const unsigned long long extended = ((drawn & sign) != 0ULL) ? ((drawn | ~field) & width_mask) : drawn;
    return (extended << low) & width_mask;
}

// slice `slice` of the series written as one DICOM file into s_members, its position 6 units a slice from the last
static void check_member(const CheckSeries *series, unsigned int slice)
{
    unsigned char *const bytes = s_members[slice];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .bytes = CHECK_MEMBER_BYTES, .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + 128u, .src = "DICM", .bytes = 4u);
    unsigned long long at = 132ULL;
    at += put_text(bytes + at, 0x0002u, 0x0010u, "UI", "1.2.840.10008.1.2.1", 0u);
    char text[64];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "1.2.3.");
    mmgr_line_decimal(&line, slice, 1u);
    (void)mmgr_line_finish(&line);
    at += put_text(bytes + at, 0x0008u, 0x0018u, "UI", text, 0u);
    line = mmgr_line_over(text, sizeof(text));
    mmgr_line_decimal(&line, slice + 1u, 1u);
    (void)mmgr_line_finish(&line);
    at += put_text(bytes + at, 0x0020u, 0x0013u, "IS", text, ' ');
    line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "0\\0\\");
    mmgr_line_decimal(&line, 6u * (CHECK_SLICES - slice), 1u);
    (void)mmgr_line_finish(&line);
    at += put_text(bytes + at, 0x0020u, 0x0032u, "DS", text, ' ');
    at += put_text(bytes + at, 0x0020u, 0x0037u, "DS", "1\\0\\0\\0\\1\\0", ' ');
    at += put_us(bytes + at, 0x0002u, 1u);
    at += put_us(bytes + at, 0x0010u, CHECK_ROWS);
    at += put_us(bytes + at, 0x0011u, CHECK_COLUMNS);
    at += put_us(bytes + at, 0x0100u, series->bits_allocated);
    at += put_us(bytes + at, 0x0101u, series->bits_stored);
    at += put_us(bytes + at, 0x0102u, series->high_bit);
    at += put_us(bytes + at, 0x0103u, series->representation);
    const unsigned int element_bytes = series->bits_allocated / 8u;
    unsigned char pixels[CHECK_ROWS * CHECK_COLUMNS * 2u];
    for (unsigned int index = 0u; index < (CHECK_ROWS * CHECK_COLUMNS); index += 1u)
    {
        put_word(pixels + (index * element_bytes), check_stored(series, slice, index), element_bytes);
    }
    at += put_element(bytes + at, 0x7FE0u, 0x0010u, "OW", pixels, CHECK_ROWS * CHECK_COLUMNS * element_bytes, 0u);
    // the data set's trailing padding: bytes after the pixels, which the side bytes must keep
    const unsigned char trailing[4] = {0x5Au, 0xA5u, 0x00u, 0xFFu};
    at += put_element(bytes + at, 0xFFFCu, 0xFFFCu, "OB", trailing, 4ULL, 0u);
    s_member_bytes[slice] = at;
}

// the series' members as a zip that stores its entries, into s_zip: its bytes
static unsigned long long check_zip(const char *series_name)
{
    unsigned long long at = 0ULL;
    unsigned long long local[CHECK_SLICES];
    for (unsigned int slice = 0u; slice < CHECK_SLICES; slice += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_names[slice], sizeof(s_names[slice]));
        mmgr_line_put(&line, series_name);
        mmgr_line_put(&line, "/slice");
        mmgr_line_decimal(&line, slice, 1u);
        mmgr_line_put(&line, ".dcm");
        (void)mmgr_line_finish(&line);
        const unsigned long long name_length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[slice], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        local[slice] = at;
        put_word(s_zip + at, 0x04034B50ULL, 4u);
        put_word(s_zip + at + 4u, 20ULL, 2u);
        put_word(s_zip + at + 6u, 0ULL, 8u);
        put_word(s_zip + at + 14u, zip_crc32(s_members[slice], s_member_bytes[slice]), 4u);
        put_word(s_zip + at + 18u, s_member_bytes[slice], 4u);
        put_word(s_zip + at + 22u, s_member_bytes[slice], 4u);
        put_word(s_zip + at + 26u, name_length, 2u);
        put_word(s_zip + at + 28u, 0ULL, 2u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_zip + at + 30u, .src = s_names[slice], .bytes = (size_t)name_length);
        at += 30ULL + name_length;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_zip + at, .src = s_members[slice],
                   .bytes = (size_t)s_member_bytes[slice]);
        at += s_member_bytes[slice];
    }
    const unsigned long long directory = at;
    for (unsigned int slice = 0u; slice < CHECK_SLICES; slice += 1u)
    {
        const unsigned long long name_length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[slice], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        put_word(s_zip + at, 0x02014B50ULL, 4u);
        put_word(s_zip + at + 4u, 20ULL, 2u);
        put_word(s_zip + at + 6u, 20ULL, 2u);
        put_word(s_zip + at + 8u, 0ULL, 8u);
        put_word(s_zip + at + 16u, zip_crc32(s_members[slice], s_member_bytes[slice]), 4u);
        put_word(s_zip + at + 20u, s_member_bytes[slice], 4u);
        put_word(s_zip + at + 24u, s_member_bytes[slice], 4u);
        put_word(s_zip + at + 28u, name_length, 2u);
        put_word(s_zip + at + 30u, 0ULL, 8u);
        put_word(s_zip + at + 38u, 0ULL, 4u);
        put_word(s_zip + at + 42u, local[slice], 4u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_zip + at + 46u, .src = s_names[slice], .bytes = (size_t)name_length);
        at += 46ULL + name_length;
    }
    put_word(s_zip + at, 0x06054B50ULL, 4u);
    put_word(s_zip + at + 4u, 0ULL, 4u);
    put_word(s_zip + at + 8u, CHECK_SLICES, 2u);
    put_word(s_zip + at + 10u, CHECK_SLICES, 2u);
    put_word(s_zip + at + 12u, at - directory, 4u);
    put_word(s_zip + at + 16u, directory, 4u);
    put_word(s_zip + at + 20u, 0ULL, 2u);
    return at + 22ULL;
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

// the slice of s_members whose name is `name`, CHECK_SLICES where none is
static unsigned int check_named(const char *name, unsigned long long length)
{
    for (unsigned int slice = 0u; slice < CHECK_SLICES; slice += 1u)
    {
        const unsigned long long own =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[slice], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((own == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_names[slice], .other = name, .bytes = (size_t)length) == 0))
        {
            return slice;
        }
    }
    return CHECK_SLICES;
}

// the cells of the side bytes that the read took, given back
static void check_side_released(EngineSideBytes *side)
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

static void check_series(const CheckSeries *series, const char *folder)
{
    for (unsigned int slice = 0u; slice < CHECK_SLICES; slice += 1u)
    {
        check_member(series, slice);
    }
    char path[512];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, series->name);
    mmgr_line_put(&line, ".zip");
    (void)mmgr_line_finish(&line);
    const unsigned long long zip_bytes = check_zip(series->name);
    if (!platform_file_written(path, s_zip, zip_bytes))
    {
        check_line(series->name, "the zip was not written", 0);
        return;
    }
    EngineIngestTools tools;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tools, .bytes = sizeof(tools), .val = 0);
    tools.read = check_read;
    tools.size = check_size;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    EngineArrayExtent extent;
    const EngineDescribeRequest describe = {path, series->name, &tools, &extent, &error};
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    const EngineArrayRead read = {path,          series->name, &tools, &extent, 0ULL, 1ULL,
                                  s_pixels,      sizeof(s_pixels), &side, &error};
    const long long pixel_total = (dicom_describe(&describe) == 0L) ? dicom_read(&read) : -1LL;
    check_line(series->name, "the series reads with its side bytes",
               (pixel_total > 0LL) && (side.leaves == CHECK_SLICES));
    if ((pixel_total <= 0LL) || (side.leaves != CHECK_SLICES))
    {
        return;
    }
    const unsigned long long slice_bytes = (unsigned long long)pixel_total / CHECK_SLICES;
    unsigned int same = 0u;
    unsigned int kept_whole = 0u;
    for (unsigned long long leaf = 0ULL; leaf < side.leaves; leaf += 1ULL)
    {
        const char *const name = side.names + side.name_start[leaf];
        const unsigned int slice = check_named(name, side.name_start[leaf + 1ULL] - side.name_start[leaf]);
        const long long written = dicom_member_write(&side, leaf, s_pixels + (leaf * slice_bytes), slice_bytes,
                                                     s_rebuilt, sizeof(s_rebuilt), &error);
        same += ((slice < CHECK_SLICES) && (written == (long long)s_member_bytes[slice]) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_members[slice],
                             .bytes = (size_t)written) == 0) &&
                 (zip_crc32(s_rebuilt, (unsigned long long)written) == side.member_crc[leaf]))
                    ? 1u
                    : 0u;
        kept_whole += (side.pixel_stored[leaf] != 0ULL) ? 1u : 0u;
    }
    check_line(series->name, "every member comes back byte for byte with its CRC-32", same == CHECK_SLICES);
    check_line(series->name,
               (series->foreign_high != 0u) ? "the read keeps every member whole" : "the read keeps no member whole",
               kept_whole == ((series->foreign_high != 0u) ? CHECK_SLICES : 0u));
    // a pixel one off must not come back as its member, unless the member is kept whole and takes no pixels
    s_pixels[0] ^= 0x01u;
    const long long changed = dicom_member_write(&side, 0ULL, s_pixels, slice_bytes, s_rebuilt, sizeof(s_rebuilt),
                                                 &error);
    s_pixels[0] ^= 0x01u;
    const int caught = (changed < 0LL) ||
                       (zip_crc32(s_rebuilt, (unsigned long long)changed) != side.member_crc[0]);
    check_line(series->name, (series->foreign_high != 0u) ? "a changed pixel leaves a whole member as it was"
                                                          : "a changed pixel does not pass as the member",
               (series->foreign_high != 0u) ? !caught : caught);
    check_side_released(&side);
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: dicom_write_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    for (unsigned int at = 0u; at < (sizeof(s_series) / sizeof(s_series[0])); at += 1u)
    {
        check_series(&s_series[at], words[1]);
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  dicom_write_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
