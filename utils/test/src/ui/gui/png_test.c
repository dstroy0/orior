// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// png_test.c: the PNG read. The check writes each file itself, with its chunks, CRCs and two IDAT chunks of rows
// under the five filters. Each color type and bit depth reads pixel for pixel, and so do Adam7's passes. A larger
// image fits the bound with its shape, and a pixel is the mean of its box by alpha. A bad signature, CRC, end, filter
// or critical chunk refuses with the file's name. An image past the max side and a raster too small refuse too, and a
// refusal leaves the raster as it was
#include "../../../../../ui/cli/src/editor/archive.h"
#include "../../../../../ui/gui/src/png.h"
#include "../cli/cli_check.h"

// the file that the check writes, and its bytes so far
static unsigned char s_file[1u << 16u];
static unsigned long long s_size;

// the rows of an image with their filters, and the rows deflated
static unsigned char s_rows[1u << 14u];
static unsigned char s_packed[1u << 15u];

// the raster that the read fills, and the reason of a refusal
static GuiColor s_pixels[64u * 64u];
static GuiRaster s_raster;
static char s_why[CLI_ERR_MSG_MAX_LEN];

// `value` put at the end of the file as a big-endian word
static void word_put(unsigned int value)
{
    s_file[s_size] = (unsigned char)(value >> 24u);
    s_file[s_size + 1u] = (unsigned char)((value >> 16u) & 0xffu);
    s_file[s_size + 2u] = (unsigned char)((value >> 8u) & 0xffu);
    s_file[s_size + 3u] = (unsigned char)(value & 0xffu);
    s_size += 4ULL;
}

// the chunk `type` of `data` with its CRC at the file's end
static void chunk_put(const char *type, const unsigned char *data, unsigned long long length)
{
    // a chunk of the check is far shorter than a word counts
    word_put((unsigned int)length);
    const unsigned long long start = s_size;
    memor.cpy(&(MemoriaCfg){.dst = s_file + s_size, .src = type, .bytes = 4u});
    memor.cpy(&(MemoriaCfg){.dst = s_file + s_size + 4u, .src = data, .bytes = length});
    s_size += 4ULL + length;
    word_put(EMBED_CALL(cli_archive_bytes_size.crc32, CliArchiveBytesSizeCfg, .bytes = s_file + start,
                        .size = length + 4ULL));
}

// The signature and the head of an image `width` by `height` at `depth` bits of the color type `type`. Its pixels
// take Adam7's order where `adam7` is 1
static void head_put(unsigned int width, unsigned int height, unsigned int depth, unsigned int type,
                     unsigned int adam7)
{
    static const unsigned char s_signature[8] = {0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au};
    s_size = 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_file, .src = s_signature, .bytes = sizeof(s_signature)});
    s_size = sizeof(s_signature);
    unsigned char head[13];
    head[0] = (unsigned char)(width >> 24u);
    head[1] = (unsigned char)((width >> 16u) & 0xffu);
    head[2] = (unsigned char)((width >> 8u) & 0xffu);
    head[3] = (unsigned char)(width & 0xffu);
    head[4] = (unsigned char)(height >> 24u);
    head[5] = (unsigned char)((height >> 16u) & 0xffu);
    head[6] = (unsigned char)((height >> 8u) & 0xffu);
    head[7] = (unsigned char)(height & 0xffu);
    head[8] = (unsigned char)depth;
    head[9] = (unsigned char)type;
    head[10] = 0u;
    head[11] = 0u;
    head[12] = (unsigned char)adam7;
    chunk_put("IHDR", head, sizeof(head));
}

// the Adler-32 of `size` bytes, each byte a step of the sum
static unsigned int adler_of(const unsigned char *bytes, unsigned long long size)
{
    unsigned int low = 1u;
    unsigned int high = 0u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        low = (low + bytes[at]) % 65521u;
        high = (high + low) % 65521u;
    }
    return (high << 16u) | low;
}

// the `size` bytes of the rows put as the zlib stream of two IDAT chunks, then IEND
static void data_put(unsigned long long size)
{
    s_packed[0] = 0x78u;
    s_packed[1] = 0x01u;
    const unsigned long long packed =
        EMBED_CALL(cli_archive_size.deflate, CliArchiveSizeCfg, .data = s_rows, .size = size, .out = s_packed + 2u,
                   .capacity = sizeof(s_packed) - 6u);
    const unsigned int adler = adler_of(s_rows, size);
    s_packed[packed + 2u] = (unsigned char)(adler >> 24u);
    s_packed[packed + 3u] = (unsigned char)((adler >> 16u) & 0xffu);
    s_packed[packed + 4u] = (unsigned char)((adler >> 8u) & 0xffu);
    s_packed[packed + 5u] = (unsigned char)(adler & 0xffu);
    const unsigned long long stream = packed + 6ULL;
    chunk_put("IDAT", s_packed, stream / 2ULL);
    chunk_put("IDAT", s_packed + (stream / 2ULL), stream - (stream / 2ULL));
    chunk_put("IEND", s_packed, 0ULL);
}

// The `height` rows of `pixels`, `stride` bytes each and `step` bytes a pixel, put into the rows with filters from
// `rows_at`. Row `y` takes the filter `y` plus `first` among the five. The answer is the bytes past the rows
static unsigned long long rows_filtered(const unsigned char *pixels, unsigned long long stride, unsigned int height,
                                        unsigned int step, unsigned int first, unsigned long long rows_at)
{
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const unsigned int filter = (y + first) % 5u;
        const unsigned char *const row = pixels + ((unsigned long long)y * stride);
        const unsigned char *const prior = (y != 0u) ? (row - stride) : NULL;
        unsigned char *const out = s_rows + rows_at + ((unsigned long long)y * (stride + 1ULL));
        out[0] = (unsigned char)filter;
        for (unsigned long long at = 0ULL; at < stride; at += 1ULL)
        {
            const int left = (at >= step) ? row[at - step] : 0;
            const int above = (prior != NULL) ? prior[at] : 0;
            const int corner = ((prior != NULL) && (at >= step)) ? prior[at - step] : 0;
            const int estimate = (left + above) - corner;
            const int to_left = (estimate > left) ? (estimate - left) : (left - estimate);
            const int to_above = (estimate > above) ? (estimate - above) : (above - estimate);
            const int to_corner = (estimate > corner) ? (estimate - corner) : (corner - estimate);
            const int paeth =
                ((to_left <= to_above) && (to_left <= to_corner)) ? left : ((to_above <= to_corner) ? above : corner);
            // the predictions of the five filters, in their order
            const int predicted[5] = {0, left, above, (left + above) / 2, paeth};
            out[1u + at] = (unsigned char)((row[at] - predicted[filter]) & 0xff);
        }
    }
    return rows_at + ((unsigned long long)height * (stride + 1ULL));
}

// The file read into the raster at most `width_max` by `height_max`, of `capacity` pixels. 1, or 0 with why in s_why
static int read_into(unsigned int width_max, unsigned int height_max, unsigned long long capacity)
{
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    const int read = EMBED_CALL(gui_png.read, GuiPngCfg, .bytes = s_file, .size = s_size, .name = "pic.png",
                                .raster = &s_raster, .capacity = capacity, .width_max = width_max,
                                .height_max = height_max, .owner = g_cli_view_owner, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return read;
}

// whether the read refuses the file, with the file's name in why, and leaves the raster as it was
static int refused(void)
{
    s_raster.width = 7u;
    s_raster.height = 7u;
    s_pixels[0] = 0x12345678u;
    return !read_into(64u, 64u, 64u * 64u) && (s_raster.width == 7u) && (s_raster.height == 7u) &&
           (s_pixels[0] == 0x12345678u) &&
           cellul.has(&(CatenaFinitaCfg){.src = s_why, .other = "pic.png", .cap = sizeof(s_why), .other_cap = 8u});
}

// the pixel at `x` and `y` of the raster
static GuiColor pixel_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * s_raster.width) + x];
}

// an RGB image 4 by 5 at 8 bits: each row takes one filter, and each pixel its own color
static void rgb_made(unsigned char *pixels)
{
    for (unsigned int y = 0u; y < 5u; y += 1u)
    {
        for (unsigned int x = 0u; x < 4u; x += 1u)
        {
            unsigned char *const pixel = pixels + (((y * 4u) + x) * 3u);
            pixel[0] = (unsigned char)((x * 60u) + (y * 7u));
            pixel[1] = (unsigned char)(255u - (y * 40u));
            pixel[2] = (unsigned char)((x * y * 11u) + 3u);
        }
    }
}

// whether the raster holds the RGB image of rgb_made, opaque
static int rgb_same(const unsigned char *pixels)
{
    int same = (s_raster.width == 4u) && (s_raster.height == 5u);
    for (unsigned int at = 0u; same && (at < 20u); at += 1u)
    {
        const unsigned char *const pixel = pixels + (at * 3u);
        same = s_pixels[at] == GUI_RGB(pixel[0], pixel[1], pixel[2]);
    }
    return same;
}

// the RGB image of rgb_made 9 by 9 with Adam7, each pass's rows with the filters in turn
static void adam7_rgb_put(const unsigned char *pixels)
{
    static const unsigned int s_column[7] = {0u, 4u, 0u, 2u, 0u, 1u, 0u};
    static const unsigned int s_row[7] = {0u, 0u, 4u, 0u, 2u, 0u, 1u};
    static const unsigned int s_across[7] = {8u, 8u, 4u, 4u, 2u, 2u, 1u};
    static const unsigned int s_down[7] = {8u, 8u, 8u, 4u, 4u, 2u, 2u};
    static unsigned char s_pass[9u * 9u * 3u];
    head_put(9u, 9u, 8u, 2u, 1u);
    unsigned long long rows_at = 0ULL;
    for (unsigned int pass = 0u; pass < 7u; pass += 1u)
    {
        const unsigned int width = (9u - s_column[pass] + s_across[pass] - 1u) / s_across[pass];
        const unsigned int height = (9u - s_row[pass] + s_down[pass] - 1u) / s_down[pass];
        for (unsigned int y = 0u; y < height; y += 1u)
        {
            for (unsigned int x = 0u; x < width; x += 1u)
            {
                const unsigned int from = (((s_row[pass] + (y * s_down[pass])) * 9u) + s_column[pass] +
                                           (x * s_across[pass])) * 3u;
                memor.cpy(&(MemoriaCfg){.dst = s_pass + (((y * width) + x) * 3u), .src = pixels + from, .bytes = 3u});
            }
        }
        rows_at = rows_filtered(s_pass, (unsigned long long)width * 3u, height, 3u, pass, rows_at);
    }
    data_put(rows_at);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    s_raster.pixels = s_pixels;

    // RGBA at 8 bits, 2 by 2, with no filter
    static const unsigned char s_rgba[2u * 9u] = {0u, 10u, 20u, 30u, 255u, 40u, 50u, 60u, 128u,
                                                  0u, 70u, 80u, 90u, 0u,   1u,  2u,  3u,  4u};
    head_put(2u, 2u, 8u, 6u, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_rows, .src = s_rgba, .bytes = sizeof(s_rgba)});
    data_put(sizeof(s_rgba));
    cli_check(read_into(64u, 64u, 64u * 64u) && (s_raster.width == 2u) && (s_raster.height == 2u) &&
                  (pixel_at(0u, 0u) == GUI_RGBA(10u, 20u, 30u, 255u)) &&
                  (pixel_at(1u, 0u) == GUI_RGBA(40u, 50u, 60u, 128u)) &&
                  (pixel_at(0u, 1u) == 0u) && (pixel_at(1u, 1u) == GUI_RGBA(1u, 2u, 3u, 4u)),
              "RGBA reads pixel for pixel with its alpha, and a clear pixel is 0");

    // RGB at 8 bits, 4 by 5, a filter a row
    static unsigned char s_rgb[4u * 5u * 3u];
    rgb_made(s_rgb);
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    cli_check(read_into(64u, 64u, 64u * 64u) && rgb_same(s_rgb), "RGB reads through each of the five filters");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 3u, 0ULL));
    cli_check(read_into(64u, 64u, 64u * 64u) && rgb_same(s_rgb), "and with the filters in another order");

    // gray at 1 bit, 10 by 1: two bytes, the last with bits past the row
    static const unsigned char s_bits[2] = {0xb4u, 0x40u};
    head_put(10u, 1u, 1u, 0u, 0u);
    s_rows[0] = 0u;
    memor.cpy(&(MemoriaCfg){.dst = s_rows + 1u, .src = s_bits, .bytes = 2u});
    data_put(3ULL);
    static const unsigned int s_white[10] = {1u, 0u, 1u, 1u, 0u, 1u, 0u, 0u, 0u, 1u};
    int bits_same = read_into(64u, 64u, 64u * 64u) && (s_raster.width == 10u);
    for (unsigned int x = 0u; bits_same && (x < 10u); x += 1u)
    {
        bits_same = pixel_at(x, 0u) == (s_white[x] ? GUI_RGB(255u, 255u, 255u) : GUI_RGB(0u, 0u, 0u));
    }
    cli_check(bits_same, "gray at 1 bit reads each bit as black or white");

    // gray at 16 bits with a clear value, 3 by 1
    static const unsigned char s_gray16[7] = {0u, 0x12u, 0x34u, 0xabu, 0xcdu, 0x12u, 0x35u};
    static const unsigned char s_key16[2] = {0x12u, 0x34u};
    head_put(3u, 1u, 16u, 0u, 0u);
    chunk_put("tRNS", s_key16, 2ULL);
    memor.cpy(&(MemoriaCfg){.dst = s_rows, .src = s_gray16, .bytes = sizeof(s_gray16)});
    data_put(sizeof(s_gray16));
    cli_check(read_into(64u, 64u, 64u * 64u) && (pixel_at(0u, 0u) == 0u) &&
                  (pixel_at(1u, 0u) == GUI_RGB(0xabu, 0xabu, 0xabu)) &&
                  (pixel_at(2u, 0u) == GUI_RGB(0x12u, 0x12u, 0x12u)),
              "gray at 16 bits takes the high byte, and the clear value alone is clear");

    // gray with alpha at 8 bits, 2 by 1
    static const unsigned char s_gray_alpha[5] = {0u, 200u, 100u, 50u, 255u};
    head_put(2u, 1u, 8u, 4u, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_rows, .src = s_gray_alpha, .bytes = sizeof(s_gray_alpha)});
    data_put(sizeof(s_gray_alpha));
    cli_check(read_into(64u, 64u, 64u * 64u) && (pixel_at(0u, 0u) == GUI_RGBA(200u, 200u, 200u, 100u)) &&
                  (pixel_at(1u, 0u) == GUI_RGBA(50u, 50u, 50u, 255u)),
              "gray with alpha reads both");

    // a palette at 2 bits with alpha for its first two entries, 4 by 1
    static const unsigned char s_palette[9] = {255u, 0u, 0u, 0u, 255u, 0u, 0u, 0u, 255u};
    static const unsigned char s_palette_alpha[2] = {0u, 128u};
    head_put(4u, 1u, 2u, 3u, 0u);
    chunk_put("PLTE", s_palette, sizeof(s_palette));
    chunk_put("tRNS", s_palette_alpha, sizeof(s_palette_alpha));
    s_rows[0] = 0u;
    s_rows[1] = 0x1bu;
    data_put(2ULL);
    cli_check(read_into(64u, 64u, 64u * 64u) && (pixel_at(0u, 0u) == 0u) &&
                  (pixel_at(1u, 0u) == GUI_RGBA(0u, 255u, 0u, 128u)) &&
                  (pixel_at(2u, 0u) == GUI_RGBA(0u, 0u, 255u, 255u)) && (pixel_at(3u, 0u) == 0u),
              "a palette gives each entry's color and alpha, and an entry past the palette is clear");

    // RGBA at 16 bits, 1 by 1
    static const unsigned char s_rgba16[9] = {0u, 0x10u, 0xffu, 0x20u, 0xffu, 0x30u, 0xffu, 0x80u, 0x01u};
    head_put(1u, 1u, 16u, 6u, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_rows, .src = s_rgba16, .bytes = sizeof(s_rgba16)});
    data_put(sizeof(s_rgba16));
    cli_check(read_into(64u, 64u, 64u * 64u) && (pixel_at(0u, 0u) == GUI_RGBA(0x10u, 0x20u, 0x30u, 0x80u)),
              "RGBA at 16 bits takes the high byte of each sample");

    // Adam7: RGB 9 by 9, and gray at 1 bit 9 by 3
    static unsigned char s_large[9u * 9u * 3u];
    for (unsigned int at = 0u; at < sizeof(s_large); at += 1u)
    {
        s_large[at] = (unsigned char)((at * 37u) & 0xffu);
    }
    adam7_rgb_put(s_large);
    int adam7_same = read_into(64u, 64u, 64u * 64u) && (s_raster.width == 9u) && (s_raster.height == 9u);
    for (unsigned int at = 0u; adam7_same && (at < 81u); at += 1u)
    {
        adam7_same = s_pixels[at] == GUI_RGB(s_large[at * 3u], s_large[(at * 3u) + 1u], s_large[(at * 3u) + 2u]);
    }
    cli_check(adam7_same, "Adam7 puts each pass's pixels of RGB back in their places");
    // The 1-bit passes of a 9 by 3 image, white where the sum of the column and the row is even. Pass 1 holds the
    // columns 0 and 8 of row 0, and pass 2 holds column 4 of row 0, all white. Pass 3 has no row in this image. Pass 4
    // holds the columns 2 and 6 of row 0, and pass 5 the even columns of row 2, all white. Pass 6 holds the odd
    // columns of the rows 0 and 2, all dark. Pass 7 holds row 1, white at the odd columns
    static const unsigned char s_bit_rows[15] = {0u, 0xc0u, 0u, 0x80u, 0u, 0xc0u, 0u, 0xf8u,
                                                 0u, 0x00u, 0u, 0x00u, 0u, 0x55u, 0x00u};
    head_put(9u, 3u, 1u, 0u, 1u);
    memor.cpy(&(MemoriaCfg){.dst = s_rows, .src = s_bit_rows, .bytes = sizeof(s_bit_rows)});
    data_put(sizeof(s_bit_rows));
    int bit_same = read_into(64u, 64u, 64u * 64u) && (s_raster.width == 9u) && (s_raster.height == 3u);
    for (unsigned int y = 0u; bit_same && (y < 3u); y += 1u)
    {
        for (unsigned int x = 0u; bit_same && (x < 9u); x += 1u)
        {
            bit_same = pixel_at(x, y) == ((((x + y) % 2u) == 0u) ? GUI_RGB(255u, 255u, 255u) : GUI_RGB(0u, 0u, 0u));
        }
    }
    cli_check(bit_same, "Adam7 puts each pass's bits of 1-bit gray back in their places");

    // A larger image: RGBA 4 by 4 into a bound of 2 by 2. Each box of four takes the mean by alpha. The first box
    // holds one red pixel and three clear blue ones, and the last box four grays
    static unsigned char s_boxes[4u * 4u * 4u];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        unsigned char *const pixel = s_boxes + (at * 4u);
        pixel[0] = 0u;
        pixel[1] = 0u;
        pixel[2] = 255u;
        pixel[3] = 0u;
    }
    s_boxes[0] = 255u;
    s_boxes[2] = 0u;
    s_boxes[3] = 200u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        static const unsigned int s_last[4] = {10u, 11u, 14u, 15u};
        static const unsigned char s_grays[4] = {10u, 20u, 30u, 40u};
        unsigned char *const pixel = s_boxes + (s_last[at] * 4u);
        pixel[0] = s_grays[at];
        pixel[1] = s_grays[at];
        pixel[2] = s_grays[at];
        pixel[3] = 255u;
    }
    head_put(4u, 4u, 8u, 6u, 0u);
    data_put(rows_filtered(s_boxes, 16ULL, 4u, 4u, 0u, 0ULL));
    cli_check(read_into(2u, 2u, 4u) && (s_raster.width == 2u) && (s_raster.height == 2u) &&
                  (pixel_at(0u, 0u) == GUI_RGBA(255u, 0u, 0u, 50u)) && (pixel_at(1u, 0u) == 0u) &&
                  (pixel_at(1u, 1u) == GUI_RGB(25u, 25u, 25u)),
              "a larger image fits the bound, each pixel the mean of its box by alpha");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    cli_check(read_into(4u, 2u, 8u) && (s_raster.width == 1u) && (s_raster.height == 2u),
              "the image keeps its shape inside the bound");

    // the refusals
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    s_file[1] = 'Q';
    cli_check(refused(), "a file that is no PNG refuses with its name");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    s_file[40] ^= 0x01u;
    cli_check(refused(), "a chunk whose CRC does not match refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    s_size -= 12ULL;
    cli_check(refused(), "a file without its end refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    const unsigned long long filtered = rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL);
    s_rows[13] = 5u;
    data_put(filtered);
    cli_check(refused(), "a filter past the five refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    chunk_put("QUUX", s_rgb, 4ULL);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    cli_check(refused(), "a critical chunk that the read does not know refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    chunk_put("quux", s_rgb, 4ULL);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    cli_check(read_into(64u, 64u, 64u * 64u) && rgb_same(s_rgb), "an ancillary chunk that it does not know passes");
    head_put(GUI_PNG_SIDE_MAX + 1u, 1u, 8u, 0u, 0u);
    data_put(0ULL);
    cli_check(refused(), "an image past the max side refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL));
    s_raster.width = 7u;
    cli_check(!read_into(64u, 64u, 8u) && (s_raster.width == 7u), "a raster too small for the image refuses");
    head_put(4u, 5u, 8u, 2u, 0u);
    data_put(rows_filtered(s_rgb, 12ULL, 5u, 3u, 0u, 0ULL) - 1ULL);
    cli_check(refused(), "data short of the rows refuses");
    return cli_on_check();
}
