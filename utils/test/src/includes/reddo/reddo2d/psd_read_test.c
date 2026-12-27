// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_read_test.c: the check of the read of a PSD file. A file of the writer of psd.h reads back in each encoding. A
// file that the check makes has guides, a group, a mask and each encoding of a plane. One of its layers starts outside
// of the image. It goes out as a PSD and as a PSB. A file that ends early, or with a changed byte, gives an answer
#include "../../../../../../includes/formats/psd/psd.h"
#include "../../../../../../includes/formats/psd/psd_read.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_WIDTH 300u
#define CHECK_HEIGHT 7u
#define CHECK_PLANE (CHECK_WIDTH * CHECK_HEIGHT)
#define CHECK_ROOM (1u << 16u)
#define CHECK_LAYERS 8u

static Color s_pixels[CHECK_PLANE];
static Color s_back[CHECK_PLANE];
static unsigned char s_plane[CHECK_PLANE];
static unsigned char s_file[CHECK_ROOM];
static unsigned char s_broken[CHECK_ROOM];
static PsdReadFile s_open;
static PsdReadLayer s_layers[CHECK_LAYERS];

// the file that the check makes, and 1 while it is a PSB
static unsigned long long s_size;
static unsigned int s_large;

static void word_put(unsigned int value)
{
    s_size += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value, .width = MMGR_ENDIAN_32);
}

static void half_put(unsigned int value)
{
    s_size += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value, .width = MMGR_ENDIAN_16);
}

static void bytes_put(const void *bytes, embed_word count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_size, .src = bytes, .bytes = count);
    s_size += count;
}

// a length whose value comes later: its place
static unsigned long long length_begun(unsigned int large)
{
    const unsigned long long at = s_size;
    word_put(0u);
    if (large != 0u)
    {
        word_put(0u);
    }
    return at;
}

// the bytes from after the length at `at` up to now put into that length
static void length_ended(unsigned long long at, unsigned int large)
{
    const unsigned int width = (large != 0u) ? 8u : 4u;
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + at, .val = s_size - at - width,
                     .width = (large != 0u) ? MMGR_ENDIAN_64 : MMGR_ENDIAN_32);
}

// the record of a layer: its place, its channels with their bytes, its blend, its flags, and the rest from `extra`
typedef struct
{
    int place[4];
    unsigned int channels;
    unsigned int numbers[5];
    unsigned int bytes[5];
    const char *blend;
    unsigned int opacity;
    unsigned int flags;
    int masked;
    const char *name;
    unsigned int divider;
} CheckRecord;

static void record_put(const CheckRecord *record)
{
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        // Explicit cast keeps the bits of a side below 0
        word_put((unsigned int)record->place[side]);
    }
    half_put(record->channels);
    for (unsigned int channel = 0u; channel < record->channels; channel += 1u)
    {
        half_put(record->numbers[channel]);
        if (s_large != 0u)
        {
            word_put(0u);
        }
        word_put(record->bytes[channel]);
    }
    bytes_put("8BIM", 4u);
    bytes_put(record->blend, 4u);
    word_put((record->opacity * 0x01000000u) | (record->flags * 0x100u));
    const unsigned long long extra = length_begun(0u);
    if (record->masked)
    {
        // the mask: rows 1 to 2 and columns 1 to 3 of the image, 0 outside of it, and on
        word_put(20u);
        word_put(1u);
        word_put(1u);
        word_put(2u);
        word_put(3u);
        word_put(0u);
    }
    else
    {
        word_put(0u);
    }
    word_put(0u);
    // a short name of one byte, and two zero bytes
    bytes_put("\1?\0\0", 4u);
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = record->name, .cap = PSD_READ_NAME);
    bytes_put("8BIMluni", 8u);
    word_put(4u + (2u * (length + 2u)));
    word_put(length + 2u);
    // a character past 16 bits begins each name, as two units
    half_put(0xd83du);
    half_put(0xde00u);
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        // Explicit cast reads a byte with no sign
        half_put((unsigned char)record->name[at]);
    }
    if (record->divider != 0u)
    {
        bytes_put("8BIMlsct", 8u);
        word_put(12u);
        word_put(record->divider);
        bytes_put("8BIMmul ", 8u);
    }
    length_ended(extra, 0u);
}

// a zlib stream with no code of the `count` bytes at `bytes`, below 256 of them
static void zlib_put(const unsigned char *bytes, unsigned int count)
{
    // Explicit casts keep the low byte of the count
    const unsigned char head[7] = {0x78u, 0x01u, 0x01u, (unsigned char)count, 0u, (unsigned char)~count, 0xffu};
    bytes_put(head, EMBED_SIZEOF(head));
    bytes_put(bytes, count);
    word_put(0u);
}

#define CHECK_ZLIB(count_) (2u + 7u + (count_) + 4u)

// The file of the check: a head, the guides, and five records. They are a layer with a mask, the lower record of a
// group, two layers in it, and the upper record of the group
static void file_made(unsigned int large, unsigned int gray)
{
    s_size = 0ULL;
    s_large = large;
    bytes_put("8BPS", 4u);
    half_put(1u + large);
    bytes_put("\0\0\0\0\0\0", 6u);
    half_put(3u);
    word_put(20u);
    word_put(30u);
    half_put(8u);
    half_put(gray ? 1u : 3u);
    word_put(0u);
    const unsigned long long resources = length_begun(0u);
    // a resource with a name of one byte and an odd count of bytes, then the guides
    bytes_put("8BIM\3\355\1aX", 9u);
    s_size -= 1ULL;
    word_put(3u);
    bytes_put("abc\0", 4u);
    bytes_put("8BIM\4\10\0\0", 8u);
    word_put(16u + 15u);
    word_put(1u);
    word_put(0u);
    word_put(0u);
    word_put(3u);
    word_put(18u * 32u);
    bytes_put("\1", 1u);
    word_put((10u * 32u) + 16u);
    bytes_put("\0", 1u);
    word_put(1u);
    bytes_put("\0", 1u);
    bytes_put("\0", 1u);
    length_ended(resources, 0u);
    const unsigned long long section = length_begun(large);
    const unsigned long long layers = length_begun(large);
    half_put(0xfffbu);
    const unsigned int counts = (large != 0u) ? 8u : 4u;
    record_put(&(CheckRecord){.place = {0, 0, 2, 3},
                              .channels = 5u,
                              .numbers = {0xffffu, 0u, 1u, 2u, 0xfffeu},
                              .bytes = {8u, 8u, CHECK_ZLIB(6u), 2u + counts + 4u, 4u},
                              .blend = "norm",
                              .opacity = 128u,
                              .masked = 1,
                              .name = "head"});
    record_put(&(CheckRecord){.blend = "norm", .opacity = 255u, .name = "", .divider = 3u});
    record_put(&(CheckRecord){.place = {-1, -2, 1, 1},
                              .channels = 3u,
                              .numbers = {0u, 1u, 2u},
                              .bytes = {CHECK_ZLIB(6u), 8u, 8u},
                              .blend = "scrn",
                              .opacity = 255u,
                              .flags = 0x02u,
                              .name = "arm"});
    record_put(&(CheckRecord){.blend = "lddg", .opacity = 255u, .name = "none"});
    record_put(&(CheckRecord){.blend = "pass", .opacity = 255u, .name = "limbs", .divider = 1u});
    // the first layer: alpha and red with no code, green by its changes, blue by PackBits, and the mask
    bytes_put("\0\0\377\200\377\377\377\377", 8u);
    bytes_put("\0\0\1\2\3\4\5\6", 8u);
    half_put(3u);
    zlib_put((const unsigned char *)"\12\1\1\200\200\1", 6u);
    half_put(1u);
    for (unsigned int row = 0u; row < 2u; row += 1u)
    {
        if (large != 0u)
        {
            half_put(0u);
        }
        half_put(2u);
    }
    bytes_put("\376\7\376\11", 4u);
    bytes_put("\0\0\377\200", 4u);
    // the layer in the group, with no alpha: red as a stream, and green and blue with no code
    half_put(2u);
    zlib_put((const unsigned char *)"\1\1\1\2\2\2", 6u);
    bytes_put("\0\0\3\3\3\4\4\4", 8u);
    bytes_put("\0\0\5\5\5\6\6\6", 8u);
    length_ended(layers, large);
    length_ended(section, large);
}

// the file at `bytes` read into the records of the check. The answer of the read
static unsigned int file_read(const unsigned char *bytes, unsigned long long size)
{
    const unsigned int opened = EMBED_CALL(psd_read.opened, PsdReadCfg, .bytes = bytes, .size = size, .file = &s_open);
    if ((opened != PSD_READ_WHOLE) || (s_open.layers > CHECK_LAYERS))
    {
        return (opened != PSD_READ_WHOLE) ? opened : PSD_READ_DAMAGED;
    }
    return EMBED_CALL(psd_read.layers, PsdReadCfg, .file_read = &s_open, .layers = s_layers);
}

// the pixels of the layer `at` read into the pixels of the check. The answer of the read
static unsigned int pixels_read(unsigned int at)
{
    const PsdReadLayer *const layer = &s_layers[at];
    Raster raster = {.width = layer->place.width, .height = layer->place.height, .pixels = s_back};
    const unsigned long long room = EMBED_CALL(psd_read.room, PsdReadCfg, .layer_read = layer);
    if ((room > EMBED_SIZEOF(s_plane)) || (((unsigned long long)raster.width * raster.height) > CHECK_PLANE))
    {
        return PSD_READ_DAMAGED;
    }
    return EMBED_CALL(psd_read.pixels, PsdReadCfg, .file_read = &s_open, .layer_read = layer, .raster = &raster,
                      .room = s_plane, .room_bytes = EMBED_SIZEOF(s_plane));
}

static int back_is(const Color *pixels, embed_word count)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_back, .other = pixels, .bytes = count * EMBED_SIZEOF(Color)) == 0;
}

static int name_is(unsigned int at, const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_layers[at].name, .other = name, .cap = PSD_READ_NAME);
}

// a file of the writer in each encoding, with two layers of the size of the file
static void writer_checked(void)
{
    const Raster raster = {.width = CHECK_WIDTH, .height = CHECK_HEIGHT, .pixels = s_pixels};
    unsigned int state = 7u;
    for (unsigned int at = 0u; at < CHECK_PLANE; at += 1u)
    {
        // runs of equal pixels between pixels that change
        state = ((at % 50u) < 30u) ? state : ((state * 1103515245u) + 12345u);
        s_pixels[at] = state;
    }
    for (unsigned int encoding = PSD_RAW; encoding <= PSD_ZLIB; encoding += 1u)
    {
        unsigned int sizes[2][PSD_CHANNELS];
        unsigned long long size = 0ULL;
        unsigned long long channels = 0ULL;
        PsdCfg call = {.width = CHECK_WIDTH,
                       .height = CHECK_HEIGHT,
                       .layers = 2u,
                       .names = 12u,
                       .encoding = encoding,
                       .raster = &raster,
                       .shown = 1u,
                       .size_out = &size};
        const unsigned long long start = formats_psd.start(&call);
        int whole = 1;
        for (unsigned int layer = 0u; layer < 2u; layer += 1u)
        {
            call.sizes = sizes[layer];
            call.layer = layer;
            call.name = (layer == 0u) ? "body" : "h\xc3\xa9 [slot]";
            call.blend = (layer == 0u) ? PSD_NORMAL : PSD_ADDITIVE;
            call.out = s_file + start + channels;
            call.room = EMBED_SIZEOF(s_file) - start - channels;
            whole = whole && (formats_psd.layer(&call) == PSD_WRITTEN);
            channels += size;
            call.out = s_file + formats_psd.place(&call);
            call.room = start;
            whole = whole && (formats_psd.record(&call) == PSD_WRITTEN);
        }
        call.bytes = channels;
        call.out = s_file + start + channels;
        whole = whole && (formats_psd.end(&call) == PSD_WRITTEN);
        const unsigned long long bytes = start + channels + size;
        call.out = s_file;
        whole = whole && (formats_psd.head(&call) == PSD_WRITTEN);
        cli_check(whole && (file_read(s_file, bytes) == PSD_READ_WHOLE) && (s_open.width == CHECK_WIDTH) &&
                      (s_open.height == CHECK_HEIGHT) && (s_open.layers == 2u) && !s_open.guided[0],
                  "a file of the writer opens with its size and its layers");
        cli_check(name_is(0u, "body") && name_is(1u, "h\xc3\xa9 [slot]") && (s_layers[1].blend == PSD_ADDITIVE) &&
                      (s_layers[1].opacity == 255u) && s_layers[1].shown && (s_layers[1].kind == PSD_READ_LAYER),
                  "each record has its name, its blend and its opacity");
        cli_check((pixels_read(0u) == PSD_READ_WHOLE) && back_is(s_pixels, CHECK_PLANE) &&
                      (pixels_read(1u) == PSD_READ_WHOLE) && back_is(s_pixels, CHECK_PLANE),
                  "the pixels of each layer come back");
    }
}

static void made_checked(unsigned int large)
{
    // the green of the head grows by its changes, and goes round at 256
    static const Color s_head[6] = {0x00010a07u, 0x00020b07u, 0x00030c07u, 0x00048009u, 0xff050009u, 0x80060109u};
    static const Color s_arm[6] = {0xff010305u, 0xff010305u, 0xff010305u, 0xff020406u, 0xff020406u, 0xff020406u};
    file_made(large, 0u);
    cli_check((file_read(s_file, s_size) == PSD_READ_WHOLE) && (s_open.width == 30u) && (s_open.height == 20u) &&
                  (s_open.large == large) && (s_open.layers == 5u),
              "a file of another program opens");
    cli_check(s_open.guided[0] && s_open.guided[1] && (s_open.guides[0] == ((10 * PSD_READ_GUIDE_PARTS) + 16)) &&
                  (s_open.guides[1] == (18 * PSD_READ_GUIDE_PARTS)),
              "the first guide of each direction has its place, in parts of a pixel");
    cli_check((s_layers[0].kind == PSD_READ_LAYER) && (s_layers[1].kind == PSD_READ_GROUP_END) &&
                  (s_layers[2].kind == PSD_READ_LAYER) && (s_layers[4].kind == PSD_READ_GROUP) &&
                  (s_layers[4].blend == PSD_MULTIPLY) && name_is(4u, "\xf0\x9f\x98\x80limbs"),
              "a group has two records round its layers, with its name and its blend in the upper one");
    cli_check((s_layers[0].opacity == 128u) && s_layers[0].shown && s_layers[0].masked && !s_layers[2].shown &&
                  (s_layers[2].blend == PSD_SCREEN) && (s_layers[2].place.left == -2) &&
                  (s_layers[2].place.top == -1) && (s_layers[2].place.width == 3u) && (s_layers[2].place.height == 2u),
              "a layer can be hidden, and it can start outside of the image");
    cli_check((pixels_read(0u) == PSD_READ_WHOLE) && back_is(s_head, 6u),
              "the planes read in each encoding, and the mask takes the alpha outside of its place");
    cli_check((pixels_read(2u) == PSD_READ_WHOLE) && back_is(s_arm, 6u), "a layer with no alpha is whole");
    cli_check(pixels_read(3u) == PSD_READ_WHOLE, "a layer with no pixels reads");
    // the mask of the head on two pixels of the image, at 1, 1 and 2, 1
    static const Color s_masked[2] = {0xff102030u, 0x80102030u};
    Raster raster = {.width = 2u, .height = 1u, .pixels = s_back};
    s_back[0] = 0xff102030u;
    s_back[1] = 0xff102030u;
    cli_check((EMBED_CALL(psd_read.masked, PsdReadCfg, .file_read = &s_open, .layer_read = &s_layers[0],
                          .place_read = &(PsdReadRect){1, 1, 2u, 1u}, .raster = &raster, .room = s_plane,
                          .room_bytes = EMBED_SIZEOF(s_plane)) == PSD_READ_WHOLE) &&
                  back_is(s_masked, 2u),
              "the mask of one record goes onto the pixels of another");
}

static void grays_checked(void)
{
    static const Color s_arm[6] = {0xff010101u, 0xff010101u, 0xff010101u, 0xff020202u, 0xff020202u, 0xff020202u};
    file_made(0u, 1u);
    cli_check((file_read(s_file, s_size) == PSD_READ_WHOLE) && (pixels_read(2u) == PSD_READ_WHOLE) &&
                  back_is(s_arm, 6u),
              "a plane of gray is each color of a pixel");
}

// each file that ends early or has a byte that changed gives an answer, and no read goes past the bytes
static void damage_checked(void)
{
    unsigned int refused = 0u;
    file_made(1u, 0u);
    const unsigned long long size = s_size;
    for (unsigned long long end = 0ULL; end < size; end += 1ULL)
    {
        // the bytes end at the end of the room, and thus a read past them leaves it
        unsigned char *const from = s_broken + (EMBED_SIZEOF(s_broken) - end);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = from, .src = s_file, .bytes = (embed_word)end);
        refused += (file_read(from, end) != PSD_READ_WHOLE) ? 1u : 0u;
    }
    cli_check(refused == size, "a file that ends early is a refusal at each place");
    static const unsigned char s_changes[3] = {0xffu, 0x80u, 0x01u};
    unsigned int read = 0u;
    for (unsigned long long at = 0ULL; at < (3ULL * size); at += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_broken, .src = s_file, .bytes = (embed_word)size);
        s_broken[at / 3ULL] ^= s_changes[at % 3ULL];
        const int whole = file_read(s_broken, size) == PSD_READ_WHOLE;
        for (unsigned int layer = 0u; whole && (layer < s_open.layers); layer += 1u)
        {
            read += (pixels_read(layer) <= PSD_READ_DAMAGED) ? 1u : 0u;
        }
    }
    cli_check(read != 0u, "a file with a changed byte gives an answer for each layer");
}

static void refusals_checked(void)
{
    file_made(0u, 0u);
    s_file[23] = 16u;
    cli_check(file_read(s_file, s_size) == PSD_READ_DEPTH, "a depth of 16 bits is a refusal");
    s_file[23] = 8u;
    s_file[25] = 4u;
    cli_check(file_read(s_file, s_size) == PSD_READ_COLORS, "the colors of a print are a refusal");
    s_file[0] = 'G';
    cli_check(file_read(s_file, s_size) == PSD_READ_OTHER, "another file is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    writer_checked();
    made_checked(0u);
    made_checked(1u);
    grays_checked();
    refusals_checked();
    damage_checked();
    return cli_on_check();
}
