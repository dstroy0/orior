// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ljpeg_check.c: the lossless JPEG decoder against streams of known samples. A small encoder here writes each stream
// from T.81 (Annex H, B.2, C.2, F.1.2.1). Its one Huffman table gives every difference category 0 to 16 a code of 5
// bits. It predicts by Table H.1 and takes the differences modulo 2^16. Each case decodes the stream and compares every
// sample. Other cases break one thing in a good stream and check the refusal names it.
//
//     utils/test/includes/codecs/ljpeg/ljpeg_check.sh
#include "../../../../../includes/codecs/ljpeg/ljpeg.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_SAMPLES_MAX 4096u
#define CHECK_STREAM_MAX 65536u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned short s_samples[CHECK_SAMPLES_MAX];
static unsigned char s_stream[CHECK_STREAM_MAX];
static unsigned char s_out[CHECK_SAMPLES_MAX * 2u];
static unsigned char s_recipe[CHECK_STREAM_MAX * 2u];
static unsigned char s_again[CHECK_STREAM_MAX];
static unsigned int s_second_code;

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

typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int components;
    unsigned int precision;
    unsigned int predictor;
    unsigned int point_transform;
    unsigned int restart_rows;
    // 16 writes 16 bits after category 16, as DNG writers before 1.1.0.0 did
    unsigned int category_16_bits;
    // a byte of eight 1-bits after the last MCU, which a writer may leave
    unsigned int extra_fill;
    // codes that differ from a T.81 encoder's. Every other category 0 takes a second code that the table holds for it.
    // Under the DNG rule, the difference 1 takes category 16 with 16 0-bits
    unsigned int unusual;
    // a fill byte 0xFF before each marker after a segment (B.1.1.2), and bytes after EOI
    unsigned int marker_fill;
} CheckImage;

typedef struct
{
    unsigned long long at;
    unsigned int pending;
    unsigned int pending_bits;
} CheckBits;

static void put_byte(CheckBits *bits, unsigned int byte)
{
    s_stream[bits->at] = (unsigned char)byte;
    bits->at += 1ULL;
}

// F.1.2.3: a 0xFF of entropy-coded data takes a stuffed zero after it
static void put_bits(CheckBits *bits, unsigned int value, unsigned int count)
{
    for (unsigned int taken = count; taken > 0u; taken -= 1u)
    {
        bits->pending = (bits->pending << 1u) | ((value >> (taken - 1u)) & 1u);
        bits->pending_bits += 1u;
        if (bits->pending_bits == 8u)
        {
            put_byte(bits, bits->pending);
            if (bits->pending == 0xFFu)
            {
                put_byte(bits, 0u);
            }
            bits->pending = 0u;
            bits->pending_bits = 0u;
        }
    }
}

// B.1.1.5: 1-bits fill the last byte of a segment
static void put_fill(CheckBits *bits)
{
    while (bits->pending_bits != 0u)
    {
        put_bits(bits, 1u, 1u);
    }
}

static void put_segment(CheckBits *bits, unsigned int marker, const unsigned char *body, unsigned int length)
{
    put_byte(bits, 0xFFu);
    put_byte(bits, marker);
    put_byte(bits, (length + 2u) >> 8u);
    put_byte(bits, (length + 2u) & 0xFFu);
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        put_byte(bits, body[at]);
    }
}

static long sample_at(const CheckImage *image, unsigned int index)
{
    return (long)(s_samples[index] >> image->point_transform);
}

static long floor_half(long value)
{
    return (value >= 0L) ? (value / 2L) : -((1L - value) / 2L);
}

// Table H.1. The first line of the scan or of a restart interval predicts from the left. A later line's first sample
// predicts from above, and the first sample from 2^(P - Pt - 1)
static long predict(const CheckImage *image, unsigned int index, unsigned int row, unsigned int column, int first_line)
{
    const unsigned int left = image->components;
    const unsigned int up = image->width * image->components;
    if (first_line)
    {
        return (column == 0u) ? (1L << (image->precision - image->point_transform - 1u))
                              : sample_at(image, index - left);
    }
    if (column == 0u)
    {
        return sample_at(image, index - up);
    }
    (void)row;
    const long a = sample_at(image, index - left);
    const long b = sample_at(image, index - up);
    const long c = sample_at(image, index - up - left);
    switch (image->predictor)
    {
    case 1u:
        return a;
    case 2u:
        return b;
    case 3u:
        return c;
    case 4u:
        return a + b - c;
    case 5u:
        return a + floor_half(b - c);
    case 6u:
        return b + floor_half(a - c);
    default:
        return (a + b) / 2L;
    }
}

// F.1.2.1 and Table H.2: the category is the bit count of |difference|, and a negative difference writes its value
// minus 1 in that many bits. Category 16 is the difference 32768 and writes no bits under T.81
static void put_difference(CheckBits *bits, const CheckImage *image, long difference)
{
    difference &= 0xFFFFL;
    if (difference >= 32768L)
    {
        difference -= 65536L;
    }
    if (image->unusual && (image->category_16_bits == 16u) && (difference == 1L))
    {
        put_bits(bits, 16u, 5u);
        put_bits(bits, 0u, 16u);
        return;
    }
    if (difference == -32768L)
    {
        put_bits(bits, 16u, 5u);
        if (image->category_16_bits == 16u)
        {
            put_bits(bits, 32767u, 16u);
        }
        return;
    }
    const unsigned long magnitude = (unsigned long)((difference < 0L) ? -difference : difference);
    unsigned int category = 0u;
    while ((magnitude >> category) != 0UL)
    {
        category += 1u;
    }
    s_second_code ^= (category == 0u) ? 1u : 0u;
    put_bits(bits, (image->unusual && (category == 0u) && s_second_code) ? 17u : category, 5u);
    if (category != 0u)
    {
        const long written = (difference < 0L) ? (difference + (1L << category) - 1L) : difference;
        put_bits(bits, (unsigned int)written, category);
    }
}

// the stream of s_samples: SOI, DHT, DRI where there are restarts, SOF3, SOS, the scan, EOI. Returns its bytes
static unsigned long long encode(const CheckImage *image)
{
    CheckBits bits = {0ULL, 0u, 0u};
    put_byte(&bits, 0xFFu);
    put_byte(&bits, 0xD8u);
    unsigned char table[1u + 16u + 18u] = {0u};
    table[5u] = image->unusual ? 18u : 17u;
    for (unsigned int category = 0u; category <= 16u; category += 1u)
    {
        table[17u + category] = (unsigned char)category;
    }
    table[17u + 17u] = 0u;
    s_second_code = 0u;
    put_segment(&bits, 0xC4u, table, image->unusual ? EMBED_SIZEOF(table) : (EMBED_SIZEOF(table) - 1u));
    const unsigned int interval = image->restart_rows * image->width;
    if (interval != 0u)
    {
        const unsigned char restart[2u] = {(unsigned char)(interval >> 8u), (unsigned char)(interval & 0xFFu)};
        put_segment(&bits, 0xDDu, restart, 2u);
    }
    unsigned char frame[6u + (3u * 4u)] = {0u};
    frame[0u] = (unsigned char)image->precision;
    frame[1u] = (unsigned char)(image->height >> 8u);
    frame[2u] = (unsigned char)(image->height & 0xFFu);
    frame[3u] = (unsigned char)(image->width >> 8u);
    frame[4u] = (unsigned char)(image->width & 0xFFu);
    frame[5u] = (unsigned char)image->components;
    unsigned char scan[1u + (2u * 4u) + 3u] = {0u};
    scan[0u] = (unsigned char)image->components;
    for (unsigned int component = 0u; component < image->components; component += 1u)
    {
        frame[6u + (3u * component)] = (unsigned char)(component + 1u);
        frame[7u + (3u * component)] = 0x11u;
        scan[1u + (2u * component)] = (unsigned char)(component + 1u);
    }
    scan[1u + (2u * image->components)] = (unsigned char)image->predictor;
    scan[3u + (2u * image->components)] = (unsigned char)image->point_transform;
    put_segment(&bits, 0xC3u, frame, 6u + (3u * image->components));
    put_segment(&bits, 0xDAu, scan, 4u + (2u * image->components));
    unsigned int restarts = 0u;
    for (unsigned int row = 0u; row < image->height; row += 1u)
    {
        const int interval_start = (image->restart_rows != 0u) && ((row % image->restart_rows) == 0u);
        if (interval_start && (row != 0u))
        {
            put_fill(&bits);
            if (image->marker_fill)
            {
                put_byte(&bits, 0xFFu);
            }
            put_byte(&bits, 0xFFu);
            put_byte(&bits, 0xD0u + (restarts & 7u));
            restarts += 1u;
        }
        const int first_line = (row == 0u) || interval_start;
        for (unsigned int column = 0u; column < image->width; column += 1u)
        {
            for (unsigned int component = 0u; component < image->components; component += 1u)
            {
                const unsigned int index = (((row * image->width) + column) * image->components) + component;
                put_difference(&bits, image, sample_at(image, index) - predict(image, index, row, column, first_line));
            }
        }
    }
    put_fill(&bits);
    if (image->extra_fill)
    {
        put_byte(&bits, 0xFFu);
        put_byte(&bits, 0u);
    }
    if (image->marker_fill)
    {
        put_byte(&bits, 0xFFu);
    }
    put_byte(&bits, 0xFFu);
    put_byte(&bits, 0xD9u);
    if (image->marker_fill)
    {
        put_byte(&bits, 0u);
        put_byte(&bits, 0x2Au);
        put_byte(&bits, 0xFFu);
    }
    return bits.at;
}

// samples of every size within the precision, with long runs and sharp edges, from a fixed generator
static void fill_samples(const CheckImage *image, unsigned int seed)
{
    const unsigned int count = image->width * image->height * image->components;
    unsigned int state = seed;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        const unsigned int pick = (state >> 16u) & 7u;
        const unsigned int top = (1u << image->precision) - 1u;
        const unsigned int previous = (index == 0u) ? 0u : s_samples[index - 1u];
        s_samples[index] = (unsigned short)((pick < 3u)    ? previous
                                            : (pick == 3u) ? 0u
                                            : (pick == 4u) ? top
                                                           : ((state >> 8u) & top));
    }
}

static int same_samples(const CheckImage *image, long long produced)
{
    const unsigned int count = image->width * image->height * image->components;
    const unsigned int sample_bytes = (image->precision <= 8u) ? 1u : 2u;
    if (produced != (long long)(count * sample_bytes))
    {
        return 0;
    }
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const unsigned int expected =
            (unsigned int)((s_samples[index] >> image->point_transform) << image->point_transform);
        const unsigned int got =
            (sample_bytes == 1u) ? s_out[index]
                                 : ((unsigned int)s_out[2u * index] | ((unsigned int)s_out[(2u * index) + 1u] << 8u));
        if (got != expected)
        {
            return 0;
        }
    }
    return 1;
}

static long long decode(unsigned long long bytes, unsigned int category_16_bits, const char **reason)
{
    const EngineBytesRequest request = {s_stream, bytes, s_out, EMBED_SIZEOF(s_out)};
    const LjpegRules rules = {category_16_bits};
    return ljpeg_decode_rules(&request, &rules, reason);
}

// the recipe of the stream, and the replay of it from the decoded samples, give the stream again byte for byte
static int replayed(unsigned long long bytes, unsigned int category_16_bits, long long produced, const char **reason)
{
    const EngineBytesRequest record = {s_stream, bytes, s_recipe, EMBED_SIZEOF(s_recipe)};
    const LjpegRules rules = {category_16_bits};
    const long long recipe = ljpeg_record(&record, s_out, (unsigned long long)produced, &rules, reason);
    if (recipe == ENGINE_BYTES_ERROR)
    {
        return 0;
    }
    const EngineBytesRequest replay = {s_recipe, (unsigned long long)recipe, s_again, EMBED_SIZEOF(s_again)};
    const long long again = ljpeg_replay(&replay, s_out, (unsigned long long)produced, reason);
    return (again == (long long)bytes) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_again, .other = s_stream, .bytes = (embed_word)bytes) == 0);
}

// the decode against the samples written, then the stream replayed from its recipe
static void check_stream(const char *name, const CheckImage *image, unsigned long long bytes)
{
    const char *reason = EMBED_NULL;
    const long long produced = decode(bytes, image->category_16_bits, &reason);
    check_line(name, (reason != EMBED_NULL) ? reason : "every sample as written", same_samples(image, produced));
    reason = EMBED_NULL;
    const int again = (produced > 0LL) && replayed(bytes, image->category_16_bits, produced, &reason);
    check_line(name, (reason != EMBED_NULL) ? reason : "the stream again from its recipe, byte for byte", again);
}

static void check_image(const char *name, const CheckImage *image, unsigned int seed)
{
    fill_samples(image, seed);
    check_stream(name, image, encode(image));
}

static void check_predictors(void)
{
    static const char *const names[8u] = {"",
                                          "predictor 1, 8 bits",
                                          "predictor 2, 8 bits",
                                          "predictor 3, 8 bits",
                                          "predictor 4, 8 bits",
                                          "predictor 5, 8 bits",
                                          "predictor 6, 8 bits",
                                          "predictor 7, 8 bits"};
    static const char *const wide[8u] = {"",
                                         "predictor 1, 12 bits, 2 components",
                                         "predictor 2, 12 bits, 2 components",
                                         "predictor 3, 12 bits, 2 components",
                                         "predictor 4, 12 bits, 2 components",
                                         "predictor 5, 12 bits, 2 components",
                                         "predictor 6, 12 bits, 2 components",
                                         "predictor 7, 12 bits, 2 components"};
    for (unsigned int predictor = 1u; predictor <= 7u; predictor += 1u)
    {
        const CheckImage narrow = {7u, 5u, 1u, 8u, predictor, 0u, 0u, 0u, 0u, 0u, 0u};
        check_image(names[predictor], &narrow, predictor);
        const CheckImage two = {6u, 4u, 2u, 12u, predictor, 0u, 0u, 0u, 0u, 0u, 0u};
        check_image(wide[predictor], &two, 100u + predictor);
    }
    const CheckImage sixteen = {9u, 6u, 1u, 16u, 4u, 0u, 0u, 0u, 0u, 0u, 0u};
    check_image("predictor 4, 16 bits", &sixteen, 7u);
    const CheckImage two_bits = {5u, 5u, 1u, 2u, 7u, 0u, 0u, 0u, 0u, 0u, 0u};
    check_image("predictor 7, 2 bits", &two_bits, 9u);
    const CheckImage shifted = {8u, 5u, 1u, 12u, 5u, 3u, 0u, 0u, 0u, 0u, 0u};
    check_image("predictor 5, 12 bits, point transform 3", &shifted, 11u);
    const CheckImage restart = {5u, 6u, 3u, 8u, 6u, 0u, 1u, 0u, 0u, 0u, 0u};
    check_image("predictor 6, 3 components, a restart every line", &restart, 13u);
    const CheckImage restart_two = {4u, 9u, 1u, 16u, 2u, 2u, 2u, 0u, 0u, 0u, 0u};
    check_image("predictor 2, 16 bits, point transform 2, a restart every 2 lines", &restart_two, 17u);
    const CheckImage nine = {4u, 18u, 1u, 10u, 1u, 0u, 1u, 0u, 0u, 0u, 0u};
    check_image("a restart every line past RST7, back to RST0", &nine, 19u);
    const CheckImage fill = {6u, 3u, 1u, 12u, 1u, 0u, 0u, 0u, 1u, 0u, 0u};
    check_image("a whole fill byte after the last MCU", &fill, 23u);
    const CheckImage unusual = {6u, 5u, 1u, 12u, 4u, 0u, 1u, 0u, 1u, 1u, 1u};
    check_image("a second code for category 0, fill bytes before each marker, bytes after EOI", &unusual, 37u);
    // a ramp: each difference after the first in a line is 1
    const CheckImage ramp = {5u, 4u, 1u, 16u, 1u, 0u, 0u, 16u, 0u, 1u, 0u};
    for (unsigned int index = 0u; index < (ramp.width * ramp.height); index += 1u)
    {
        s_samples[index] = (unsigned short)index;
    }
    check_stream("under the DNG rule, the difference 1 written as category 16", &ramp, encode(&ramp));
}

// a 16-bit image whose differences reach 32768: category 16 under T.81, and under the older DNG rule
static void check_category_16(void)
{
    CheckImage image = {4u, 3u, 1u, 16u, 1u, 0u, 0u, 0u, 0u, 0u, 0u};
    for (unsigned int index = 0u; index < 12u; index += 1u)
    {
        s_samples[index] = (unsigned short)(((index & 1u) != 0u) ? 0u : 32768u);
    }
    check_stream("category 16 with no bits after it (T.81)", &image, encode(&image));
    image.category_16_bits = 16u;
    const unsigned long long bytes = encode(&image);
    check_stream("category 16 with 16 bits after it, read under the DNG before 1.1.0.0 rule", &image, bytes);
    // under T.81 the decoder takes those 16 bits as the next codes, and thus the samples cannot come out as written
    const char *reason = EMBED_NULL;
    long long produced = decode(bytes, 0u, &reason);
    check_line("category 16 with 16 bits after it, read under T.81, does not give the samples written",
               (reason != EMBED_NULL) ? reason : "other samples", !same_samples(&image, produced));
    reason = EMBED_NULL;
    produced = decode(bytes, 8u, &reason);
    check_line("a rule of 8 bits after category 16 is refused", (reason != EMBED_NULL) ? reason : "decoded",
               produced == ENGINE_BYTES_ERROR);
}

static unsigned long long find(unsigned long long bytes, unsigned int marker)
{
    for (unsigned long long at = 0ULL; (at + 1ULL) < bytes; at += 1ULL)
    {
        if ((s_stream[at] == 0xFFu) && (s_stream[at + 1ULL] == marker))
        {
            return at;
        }
    }
    return bytes;
}

static void check_refused(const char *name, unsigned long long bytes, const char *expected)
{
    const char *reason = EMBED_NULL;
    const long long produced = decode(bytes, 0u, &reason);
    int same = (produced == ENGINE_BYTES_ERROR) && (reason != EMBED_NULL);
    for (unsigned int at = 0u; same && (expected[at] != '\0'); at += 1u)
    {
        same = reason[at] == expected[at];
    }
    check_line(name, (reason != EMBED_NULL) ? reason : "decoded", same);
}

// each case starts from a good stream and breaks one thing in it
static void check_refusals(void)
{
    const CheckImage image = {6u, 4u, 1u, 12u, 1u, 0u, 0u, 0u, 0u, 0u, 0u};
    fill_samples(&image, 29u);
    unsigned long long bytes = encode(&image);
    const unsigned long long frame = find(bytes, 0xC3u);
    const unsigned long long scan = find(bytes, 0xDAu);
    const unsigned long long table = find(bytes, 0xC4u);
    const unsigned long long end = find(bytes, 0xD9u);

    s_stream[frame + 1ULL] = 0xCBu;
    check_refused("an arithmetic-coded frame (SOF11)", bytes, "a frame of a JPEG process other than lossless");
    s_stream[frame + 1ULL] = 0xC1u;
    check_refused("a DCT frame (SOF1)", bytes, "a frame of a JPEG process other than lossless");
    s_stream[frame + 1ULL] = 0xC3u;

    s_stream[frame + 5ULL] = 0u;
    s_stream[frame + 6ULL] = 0u;
    check_refused("a frame whose lines wait on DNL", bytes, "a frame whose line count waits on a DNL marker");
    bytes = encode(&image);

    s_stream[frame + 4ULL] = 1u;
    check_refused("a sample precision of 1", bytes, "a sample precision outside 2 to 16 bits");
    bytes = encode(&image);

    s_stream[scan + 7ULL] = 0u;
    check_refused("predictor 0 outside the hierarchical mode", bytes, "a scan predictor outside 1 to 7");
    bytes = encode(&image);

    s_stream[scan + 9ULL] = 12u;
    check_refused("a point transform as wide as the samples", bytes, "a point transform as wide as the samples");
    bytes = encode(&image);

    s_stream[table + 4ULL] = 0x10u;
    check_refused("a Huffman table of the AC class", bytes, "a Huffman table of the AC class");
    bytes = encode(&image);

    s_stream[table + 9ULL] = 40u;
    check_refused("a Huffman table of 40 codes of 5 bits and 17 values", bytes,
                  "a Huffman table with more values than it holds");
    bytes = encode(&image);

    s_stream[scan + 6ULL] = 0x10u;
    check_refused("a scan that names a table never defined", bytes, "a scan component whose Huffman table was never");
    bytes = encode(&image);

    // the data of the first sample made a code of 5 bits that the table gives no value: 11111 is code 31
    s_stream[scan + 10ULL] = 0xFFu;
    s_stream[scan + 11ULL] = 0u;
    check_refused("a code the table does not hold", bytes, "a Huffman code that the table does not hold");
    bytes = encode(&image);

    s_stream[end - 2ULL] = 0xFFu;
    s_stream[end - 1ULL] = 0xD9u;
    check_refused("entropy-coded data cut short by EOI", end, "the entropy-coded data runs into a marker");
    bytes = encode(&image);

    s_stream[end] = 0x7Fu;
    s_stream[end + 1ULL] = 0xFFu;
    s_stream[end + 2ULL] = 0xD9u;
    check_refused("a 0 bit in a fill byte after the last MCU", bytes + 1ULL,
                  "fill after the last MCU of an entropy-coded segment that is not");
    bytes = encode(&image);

    const CheckImage restart = {6u, 4u, 1u, 12u, 1u, 0u, 1u, 0u, 0u, 0u, 0u};
    fill_samples(&restart, 31u);
    bytes = encode(&restart);
    const unsigned long long interval = find(bytes, 0xDDu);
    s_stream[interval + 5ULL] = 7u;
    check_refused("a restart interval of 7 on lines of 6", bytes, "a restart interval that is not a whole number");
    bytes = encode(&restart);
    const unsigned long long first_restart = find(bytes, 0xD0u);
    s_stream[first_restart + 1ULL] = 0xD1u;
    check_refused("RST1 where RST0 belongs", bytes, "a restart interval not followed by the next RST marker");
    bytes = encode(&restart);

    const EngineBytesRequest small = {s_stream, bytes, s_out, 6ULL * 4ULL * 2ULL - 1ULL};
    const LjpegRules rules = {0u};
    const char *reason = EMBED_NULL;
    check_line("an image one byte larger than the space given for it",
               (ljpeg_decode_rules(&small, &rules, &reason) == ENGINE_BYTES_ERROR) ? reason : "decoded",
               reason != EMBED_NULL);
}

int program_main(int count, char **words)
{
    (void)words;
    if (count != 1)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: ljpeg_check\n");
        platform_line_out_ended();
        return 2;
    }
    check_predictors();
    check_category_16();
    check_refusals();
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  ljpeg_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
