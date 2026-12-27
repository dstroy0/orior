// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_test.c: the check of the PSD encoder. The channels of a layer read back to the pixels of its raster in each
// encoding, with runs at each edge of PackBits. The records and the head have the bytes that the format asks for
#include "../../../../../../includes/codecs/inflate/inflate.h"
#include "../../../../../../includes/formats/psd/psd.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../ui/cli/cli_check.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_WIDTH 600u
#define CHECK_HEIGHT 12u
#define CHECK_PLANE (CHECK_WIDTH * CHECK_HEIGHT)
#define CHECK_ROOM (1u << 17u)

static Color s_pixels[CHECK_PLANE];
static const Raster s_raster = {.width = CHECK_WIDTH, .height = CHECK_HEIGHT, .pixels = s_pixels};
static unsigned char s_out[CHECK_ROOM];
static unsigned char s_plane[CHECK_PLANE];
static unsigned int s_sizes[PSD_CHANNELS];
static unsigned long long s_size;

static unsigned int half_at(const unsigned char *from)
{
    return ((unsigned int)from[0] << 8u) | from[1];
}

static unsigned int word_at(const unsigned char *from)
{
    return (half_at(from) << 16u) | half_at(from + 2u);
}

// The raster of the check. The runs of a row grow by one from the count of the row, and thus pass each count that
// PackBits splits at. Two rows have one color, and one row has no run
static void raster_made(void)
{
    static const unsigned int s_first[CHECK_HEIGHT] = {1u, 2u, 3u, 4u, 63u, 126u, 127u, 128u, 129u, 257u, 600u, 600u};
    for (unsigned int row = 0u; row < CHECK_HEIGHT; row += 1u)
    {
        unsigned int run = s_first[row];
        unsigned int left = run;
        Color color = 0x80402010u;
        for (unsigned int at = 0u; at < CHECK_WIDTH; at += 1u)
        {
            s_pixels[(row * CHECK_WIDTH) + at] = color;
            left -= 1u;
            if (left == 0u)
            {
                run += (row == 0u) ? 0u : 1u;
                left = run;
                color += 0x05070b0du;
            }
        }
    }
}

// The rows of PackBits at `from`, whose counts are at `counts`, read into the plane of the check. The answer is the
// bytes that they take, 0 for a row that does not fill its width
static unsigned long long rows_read(const unsigned char *counts, const unsigned char *from)
{
    unsigned long long at = 0ULL;
    for (unsigned int row = 0u; row < CHECK_HEIGHT; row += 1u)
    {
        const unsigned long long end = at + half_at(counts + (2u * row));
        unsigned int put = 0u;
        while (at < end)
        {
            const unsigned int code = from[at];
            const unsigned int count = (code < 128u) ? (code + 1u) : (257u - code);
            unsigned char *const to = s_plane + (row * CHECK_WIDTH) + put;
            if ((code == 128u) || ((put + count) > CHECK_WIDTH))
            {
                return 0ULL;
            }
            if (code < 128u)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from + at + 1u, .bytes = count);
            }
            else
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = to, .val = from[at + 1u], .bytes = count);
            }
            put += count;
            at += (code < 128u) ? (1ULL + count) : 2ULL;
        }
        if (put != CHECK_WIDTH)
        {
            return 0ULL;
        }
    }
    return at;
}

// 1 where the plane of the check is the channel at `shift` of the raster
static int plane_is(unsigned int shift)
{
    unsigned int differ = 0u;
    for (unsigned int at = 0u; at < CHECK_PLANE; at += 1u)
    {
        differ |= ((s_pixels[at] >> shift) & 0xffu) ^ s_plane[at];
    }
    return differ == 0u;
}

// the call of the check for the encoding `encoding`
static PsdCfg call_made(unsigned int encoding)
{
    return (PsdCfg){.width = CHECK_WIDTH,
                    .height = CHECK_HEIGHT,
                    .layers = 2u,
                    .names = 12u,
                    .encoding = encoding,
                    .sizes = s_sizes,
                    .raster = &s_raster,
                    .out = s_out,
                    .room = EMBED_SIZEOF(s_out),
                    .size_out = &s_size};
}

static void layers_checked(void)
{
    static const unsigned int s_shifts[PSD_CHANNELS] = {24u, 16u, 8u, 0u};
    for (unsigned int encoding = PSD_RAW; encoding <= PSD_ZLIB; encoding += 1u)
    {
        const PsdCfg call = call_made(encoding);
        int whole = (formats_psd.layer(&call) == PSD_WRITTEN) && (s_size <= formats_psd.layer_bound(&call));
        const unsigned char *from = s_out;
        for (unsigned int channel = 0u; whole && (channel < PSD_CHANNELS); channel += 1u)
        {
            const unsigned char *const data = from + 2u;
            const unsigned int bytes = s_sizes[channel] - 2u;
            whole = half_at(from) == encoding;
            if (encoding == PSD_RLE)
            {
                const unsigned long long rows = rows_read(data, data + (2u * CHECK_HEIGHT));
                whole = whole && ((rows + (2u * CHECK_HEIGHT)) == bytes);
            }
            else if (encoding == PSD_ZLIB)
            {
                const EngineBytesRequest request = {
                    .in = data, .in_bytes = bytes, .out = s_plane, .out_capacity = EMBED_SIZEOF(s_plane)};
                whole = whole && (inflate_zlib_decode(&request) == (long long)CHECK_PLANE);
            }
            else
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_plane, .src = data, .bytes = CHECK_PLANE);
            }
            whole = whole && plane_is(s_shifts[channel]);
            from += s_sizes[channel];
        }
        cli_check(whole && (s_size == (unsigned long long)(from - s_out)),
                  "the channels of a layer read back to the pixels, alpha first");
    }
}

static void merged_checked(void)
{
    static const unsigned int s_shifts[PSD_CHANNELS] = {16u, 8u, 0u, 24u};
    const PsdCfg call = call_made(PSD_ZLIB);
    int whole = (formats_psd.merged(&call) == PSD_WRITTEN) && (half_at(s_out) == PSD_RLE);
    const unsigned char *const counts = s_out + 2u;
    const unsigned char *from = counts + (2u * CHECK_HEIGHT * PSD_CHANNELS);
    for (unsigned int channel = 0u; whole && (channel < PSD_CHANNELS); channel += 1u)
    {
        const unsigned long long rows = rows_read(counts + (2u * CHECK_HEIGHT * channel), from);
        whole = (rows != 0ULL) && plane_is(s_shifts[channel]);
        from += rows;
    }
    cli_check(whole && (s_size == (unsigned long long)(from - s_out)),
              "the merged image has PackBits for a ZLIB file, with alpha last");
}

static void records_checked(void)
{
    PsdCfg call = call_made(PSD_RLE);
    s_sizes[0] = 11u;
    s_sizes[3] = 44u;
    call.name = "a\xc3\xa9\xf0\x9f\x98\x80\xff";
    call.blend = PSD_MULTIPLY;
    const unsigned long long one = formats_psd.place(&(PsdCfg){.names = 12u, .layer = 1u}) - PSD_HEAD_BYTES;
    cli_check((formats_psd.record(&call) == PSD_WRITTEN) && (s_size == one) &&
                  (formats_psd.start(&call) == (PSD_HEAD_BYTES + (2ULL * one))),
              "each record has the same bytes, and the channels start after them");
    cli_check((word_at(s_out + 8u) == CHECK_HEIGHT) && (word_at(s_out + 12u) == CHECK_WIDTH) &&
                  (half_at(s_out + 18u) == 0xffffu) && (word_at(s_out + 20u) == 11u) && (word_at(s_out + 38u) == 44u),
              "a record has the size of its layer and the bytes of its channels");
    cli_check((EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out + 42u, .other = "8BIMmul ", .bytes = 8u) == 0) &&
                  (word_at(s_out + 50u) == 0xff000a00u) && (word_at(s_out + 54u) == (one - 58u)),
              "a hidden layer has its blend, its opacity and its flags");
    // the name has 8 bytes, and thus 12 bytes with its length
    const unsigned char *const unicode = s_out + 58u + 8u + 12u;
    cli_check((s_out[66] == 8u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = unicode, .other = "8BIMluni", .bytes = 8u) == 0) &&
                  (word_at(unicode + 8u) == (one - 58u - 8u - 12u - 12u)) && (word_at(unicode + 12u) == 5u) &&
                  (word_at(unicode + 16u) == 0x006100e9u) && (word_at(unicode + 20u) == 0xd83dde00u) &&
                  (half_at(unicode + 24u) == 0xfffdu),
              "the name goes out as UTF-16 too, with U+FFFD for a byte that is not UTF-8");
    call.name = "thirteen byte";
    cli_check(formats_psd.record(&call) == PSD_RANGE, "a name past the bytes of the file refuses");
}

static void ends_checked(void)
{
    PsdCfg call = call_made(PSD_RLE);
    call.bytes = 101ULL;
    const unsigned long long layers = (formats_psd.start(&call) - 42ULL) + 102ULL;
    cli_check((formats_psd.head(&call) == PSD_WRITTEN) && (s_size == PSD_HEAD_BYTES) &&
                  (word_at(s_out + 14u) == CHECK_HEIGHT) && (word_at(s_out + 18u) == CHECK_WIDTH) &&
                  (word_at(s_out + 34u) == (layers + 8ULL)) && (word_at(s_out + 38u) == layers) &&
                  (half_at(s_out + 42u) == 0xfffeu),
              "the head has the size, the bytes of the layers and their negative count");
    cli_check((formats_psd.end(&call) == PSD_WRITTEN) && (s_size == 5ULL), "an odd count of bytes takes a zero byte");
    call.bytes = 0xffffffffULL;
    cli_check(formats_psd.head(&call) == PSD_LARGE, "a file past 4 GiB refuses");
    call.layers = PSD_LAYERS_MAX + 1u;
    cli_check(formats_psd.start(&call) == 0ULL, "a count past the layers of the format refuses");
    call = call_made(PSD_RLE);
    call.width = PSD_SIDE_MAX + 1u;
    cli_check(formats_psd.layer(&call) == PSD_RANGE, "a side past the format refuses");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    raster_made();
    layers_checked();
    merged_checked();
    records_checked();
    ends_checked();
    return cli_on_check();
}
