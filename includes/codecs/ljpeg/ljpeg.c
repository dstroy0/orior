// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// ljpeg.c: lossless JPEG (ITU-T T.81 Annex H, process 14, Huffman coding), the decoder
#include "ljpeg.h"
#include "memoria_operor/memoria_operor.h"

#define LJPEG_TABLES 4u
#define LJPEG_CODE_LENGTHS 16u
#define LJPEG_VALUES 256u
#define LJPEG_COMPONENTS 256u
#define LJPEG_SCAN_COMPONENTS 4u
#define LJPEG_CATEGORY_LAST 16u
#define LJPEG_WORD_MASK 0xFFFFUL
#define LJPEG_MARKER 0xFFu
#define LJPEG_SOI 0xD8u
#define LJPEG_EOI 0xD9u
#define LJPEG_SOF3 0xC3u
#define LJPEG_DHT 0xC4u
#define LJPEG_DAC 0xCCu
#define LJPEG_SOS 0xDAu
#define LJPEG_DNL 0xDCu
#define LJPEG_DRI 0xDDu
#define LJPEG_RST0 0xD0u
#define LJPEG_RST7 0xD7u
#define LJPEG_DQT 0xDBu
#define LJPEG_COM 0xFEu

// one Huffman table in the decoder's form (F.2.2.3, Figure F.15): for each code length, the largest and smallest
// code and where its values start. A length with no codes has max_code -1, which no code exceeds
typedef struct
{
    long max_code[LJPEG_CODE_LENGTHS + 1u];
    long min_code[LJPEG_CODE_LENGTHS + 1u];
    unsigned int first_value[LJPEG_CODE_LENGTHS + 1u];
    unsigned char values[LJPEG_VALUES];
    unsigned int defined;
} LjpegTable;

typedef struct
{
    unsigned int id;
    unsigned int point_transform;
    unsigned int decoded;
} LjpegComponent;

typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
    unsigned int byte;
    unsigned int bits_left;
    unsigned char *out;
    unsigned long long out_capacity;
    unsigned long long width;
    unsigned long long height;
    unsigned int precision;
    unsigned int sample_bytes;
    unsigned int components;
    unsigned int framed;
    unsigned long long restart_interval;
    LjpegComponent component[LJPEG_COMPONENTS];
    LjpegTable table[LJPEG_TABLES];
    unsigned int category_16_bits;
    const char *reason;
} LjpegWalk;

static int ljpeg_fail(LjpegWalk *walk, const char *reason)
{
    if (walk->reason == NULL)
    {
        walk->reason = reason;
    }
    return 0;
}

static unsigned int ljpeg_big_16(const unsigned char *bytes)
{
    return ((unsigned int)bytes[0u] << 8u) | (unsigned int)bytes[1u];
}

// NEXTBIT (F.2.2.5, Figure F.18): the decoder drops the stuffed zero after 0xFF. Any other byte after 0xFF is a
// marker, and the entropy-coded data of a segment never runs into one
static int ljpeg_bit(LjpegWalk *walk, unsigned int *bit)
{
    if (walk->bits_left == 0u)
    {
        if (walk->at >= walk->in_bytes)
        {
            return ljpeg_fail(walk, "the entropy-coded data runs past the end of the stream");
        }
        const unsigned int byte = walk->in[walk->at];
        if (byte == LJPEG_MARKER)
        {
            if (((walk->at + 1ULL) >= walk->in_bytes) || (walk->in[walk->at + 1ULL] != 0u))
            {
                return ljpeg_fail(walk, "the entropy-coded data runs into a marker");
            }
            walk->at += 2ULL;
        }
        else
        {
            walk->at += 1ULL;
        }
        walk->byte = byte;
        walk->bits_left = 8u;
    }
    walk->bits_left -= 1u;
    *bit = (walk->byte >> walk->bits_left) & 1u;
    return 1;
}

// DECODE (F.2.2.3, Figure F.16): the code grows a bit at a time until it falls at or under the largest code of its
// length
static int ljpeg_category(LjpegWalk *walk, const LjpegTable *table, unsigned int *category)
{
    unsigned int bit = 0u;
    long code = 0L;
    for (unsigned int length = 1u; length <= LJPEG_CODE_LENGTHS; length += 1u)
    {
        if (!ljpeg_bit(walk, &bit))
        {
            return 0;
        }
        code = (code << 1u) | (long)bit;
        if (code <= table->max_code[length])
        {
            *category = table->values[table->first_value[length] + (unsigned int)(code - table->min_code[length])];
            return 1;
        }
    }
    return ljpeg_fail(walk, "a Huffman code that the table does not hold");
}

// the difference of one sample (F.2.2.1, Table H.2): RECEIVE then EXTEND. Under T.81 category 16 holds only the
// difference 32768 and carries no extra bits. A stream under the older rule carries 16 bits there like any category
static int ljpeg_difference(LjpegWalk *walk, const LjpegTable *table, long *difference)
{
    unsigned int category = 0u;
    if (!ljpeg_category(walk, table, &category))
    {
        return 0;
    }
    if (category > LJPEG_CATEGORY_LAST)
    {
        return ljpeg_fail(walk, "a difference category above 16");
    }
    if ((category == LJPEG_CATEGORY_LAST) && (walk->category_16_bits == 0u))
    {
        *difference = 32768L;
        return 1;
    }
    long value = 0L;
    unsigned int bit = 0u;
    for (unsigned int taken = 0u; taken < category; taken += 1u)
    {
        if (!ljpeg_bit(walk, &bit))
        {
            return 0;
        }
        value = (value << 1u) | (long)bit;
    }
    // EXTEND (Figure F.12): a value under half the category's range is a negative difference
    if ((category > 0u) && (value < (1L << (category - 1u))))
    {
        value -= (1L << category) - 1L;
    }
    *difference = value;
    return 1;
}

// floor(value / 2), the arithmetic right shift Table H.1 names, without a shift of a negative value
static long ljpeg_half(long value)
{
    return (value >= 0L) ? (value / 2L) : -((1L - value) / 2L);
}

static long ljpeg_sample_at(const LjpegWalk *walk, unsigned long long index)
{
    const unsigned char *const bytes = &walk->out[index * walk->sample_bytes];
    return (walk->sample_bytes == 1u) ? (long)bytes[0u] : ((long)bytes[0u] | ((long)bytes[1u] << 8u));
}

static void ljpeg_sample_put(LjpegWalk *walk, unsigned long long index, long value)
{
    unsigned char *const bytes = &walk->out[index * walk->sample_bytes];
    bytes[0u] = (unsigned char)(value & 0xFFL);
    if (walk->sample_bytes == 2u)
    {
        bytes[1u] = (unsigned char)((value >> 8u) & 0xFFL);
    }
}

// the prediction of H.1.2.1. The first line of the scan or of a restart interval predicts from the left alone. A
// later line's first sample predicts from above, and every other sample by the scan's predictor
static long ljpeg_prediction(const LjpegWalk *walk, unsigned long long index, unsigned long long column,
                             unsigned int first_line, unsigned int predictor, unsigned int point_transform)
{
    const unsigned long long left = walk->components;
    const unsigned long long up = walk->width * walk->components;
    if (first_line)
    {
        return (column == 0ULL) ? (1L << (walk->precision - point_transform - 1u))
                                : ljpeg_sample_at(walk, index - left);
    }
    if (column == 0ULL)
    {
        return ljpeg_sample_at(walk, index - up);
    }
    const long a = ljpeg_sample_at(walk, index - left);
    const long b = ljpeg_sample_at(walk, index - up);
    const long c = ljpeg_sample_at(walk, index - up - left);
    return (predictor == 1u)   ? a
           : (predictor == 2u) ? b
           : (predictor == 3u) ? c
           : (predictor == 4u) ? (a + b - c)
           : (predictor == 5u) ? (a + ljpeg_half(b - c))
           : (predictor == 6u) ? (b + ljpeg_half(a - c))
                               : ((a + b) / 2L);
}

static int ljpeg_segment(LjpegWalk *walk, unsigned long long *length)
{
    if ((walk->at + 2ULL) > walk->in_bytes)
    {
        return ljpeg_fail(walk, "a marker segment runs past the end of the stream");
    }
    *length = ljpeg_big_16(&walk->in[walk->at]);
    if ((*length < 2ULL) || (*length > (walk->in_bytes - walk->at)))
    {
        return ljpeg_fail(walk, "a marker segment whose length runs past the end of the stream");
    }
    return 1;
}

// DHT (B.2.4.2) into the decoder's form (C.2, Figures C.1 and C.2, then F.15). Codes count up within a length and
// double at the next one; a length whose codes overflow their bits is no prefix code
static int ljpeg_tables(LjpegWalk *walk, unsigned long long length)
{
    unsigned long long at = walk->at + 2ULL;
    const unsigned long long end = walk->at + length;
    while (at < end)
    {
        const unsigned int class_and_place = walk->in[at];
        if (((class_and_place >> 4u) != 0u) || ((class_and_place & 15u) >= LJPEG_TABLES))
        {
            return ljpeg_fail(walk, "a Huffman table of the AC class or at a place above 3");
        }
        if ((end - at) < (1ULL + LJPEG_CODE_LENGTHS))
        {
            return ljpeg_fail(walk, "a Huffman table cut short");
        }
        LjpegTable *const table = &walk->table[class_and_place & 15u];
        const unsigned char *const counts = &walk->in[at + 1ULL];
        unsigned int total = 0u;
        for (unsigned int length_at = 0u; length_at < LJPEG_CODE_LENGTHS; length_at += 1u)
        {
            total += counts[length_at];
        }
        if ((total > LJPEG_VALUES) || ((end - at - 1ULL - LJPEG_CODE_LENGTHS) < total))
        {
            return ljpeg_fail(walk, "a Huffman table with more values than it holds");
        }
        long code = 0L;
        unsigned int value_at = 0u;
        for (unsigned int code_length = 1u; code_length <= LJPEG_CODE_LENGTHS; code_length += 1u)
        {
            const unsigned int count = counts[code_length - 1u];
            table->max_code[code_length] = -1L;
            table->min_code[code_length] = code;
            table->first_value[code_length] = value_at;
            if (count != 0u)
            {
                code += (long)count;
                if (code > (1L << code_length))
                {
                    return ljpeg_fail(walk, "a Huffman table with more codes of a length than the length holds");
                }
                table->max_code[code_length] = code - 1L;
                value_at += count;
            }
            code <<= 1u;
        }
        for (unsigned int value = 0u; value < total; value += 1u)
        {
            table->values[value] = walk->in[at + 1ULL + LJPEG_CODE_LENGTHS + value];
        }
        table->defined = 1u;
        at += 1ULL + LJPEG_CODE_LENGTHS + total;
    }
    return 1;
}

// SOF3 (B.2.2). Each component takes the full frame, and thus every sampling factor must be 1 where there is more
// than one. A single component's factors mean nothing (A.2.2)
static int ljpeg_frame(LjpegWalk *walk, unsigned long long length)
{
    if (walk->framed)
    {
        return ljpeg_fail(walk, "a second frame header");
    }
    if (length < 8ULL)
    {
        return ljpeg_fail(walk, "a frame header cut short");
    }
    const unsigned char *const head = &walk->in[walk->at + 2ULL];
    walk->precision = head[0u];
    walk->height = ljpeg_big_16(&head[1u]);
    walk->width = ljpeg_big_16(&head[3u]);
    walk->components = head[5u];
    if ((walk->precision < 2u) || (walk->precision > 16u))
    {
        return ljpeg_fail(walk, "a sample precision outside 2 to 16 bits");
    }
    if (walk->height == 0ULL)
    {
        return ljpeg_fail(walk, "a frame whose line count waits on a DNL marker, which this decoder does not read");
    }
    if ((walk->width == 0ULL) || (walk->components == 0u) || (length != (8ULL + (3ULL * walk->components))))
    {
        return ljpeg_fail(walk, "a frame with no samples per line, no components, or a length that does not fit them");
    }
    for (unsigned int index = 0u; index < walk->components; index += 1u)
    {
        const unsigned char *const spec = &head[6u + (3u * index)];
        if ((walk->components > 1u) && (spec[1u] != 0x11u))
        {
            return ljpeg_fail(walk, "components of different sampling, which this decoder does not read");
        }
        for (unsigned int before = 0u; before < index; before += 1u)
        {
            if (walk->component[before].id == spec[0u])
            {
                return ljpeg_fail(walk, "two frame components with one identifier");
            }
        }
        walk->component[index].id = spec[0u];
        walk->component[index].decoded = 0u;
        walk->component[index].point_transform = 0u;
    }
    walk->sample_bytes = (walk->precision <= 8u) ? 1u : 2u;
    const unsigned long long samples = walk->width * walk->height * walk->components;
    if ((samples * walk->sample_bytes) > walk->out_capacity)
    {
        return ljpeg_fail(walk, "an image larger than the space given for it");
    }
    walk->framed = 1u;
    return 1;
}

typedef struct
{
    unsigned int count;
    unsigned int index[LJPEG_SCAN_COMPONENTS];
    unsigned int table[LJPEG_SCAN_COMPONENTS];
    unsigned int predictor;
    unsigned int point_transform;
} LjpegScan;

// SOS (B.2.3, Table B.3, lossless column): the components in frame order, each once in the image
static int ljpeg_scan_header(LjpegWalk *walk, unsigned long long length, LjpegScan *scan)
{
    if (!walk->framed)
    {
        return ljpeg_fail(walk, "a scan before the frame header");
    }
    const unsigned char *const head = &walk->in[walk->at + 2ULL];
    scan->count = (length >= 3ULL) ? head[0u] : 0u;
    if ((scan->count == 0u) || (scan->count > LJPEG_SCAN_COMPONENTS) || (length != (6ULL + (2ULL * scan->count))))
    {
        return ljpeg_fail(walk, "a scan header with no components, more than 4, or a length that does not fit them");
    }
    unsigned int next_frame_place = 0u;
    for (unsigned int index = 0u; index < scan->count; index += 1u)
    {
        const unsigned int id = head[1u + (2u * index)];
        const unsigned int tables = head[2u + (2u * index)];
        unsigned int place = next_frame_place;
        while ((place < walk->components) && (walk->component[place].id != id))
        {
            place += 1u;
        }
        if ((place == walk->components) || walk->component[place].decoded)
        {
            return ljpeg_fail(walk, "a scan component not in the frame, out of frame order, or scanned twice");
        }
        if (((tables >> 4u) >= LJPEG_TABLES) || !walk->table[tables >> 4u].defined)
        {
            return ljpeg_fail(walk, "a scan component whose Huffman table was never defined");
        }
        scan->index[index] = place;
        scan->table[index] = tables >> 4u;
        next_frame_place = place + 1u;
    }
    const unsigned char *const tail = &head[1u + (2u * scan->count)];
    scan->predictor = tail[0u];
    scan->point_transform = tail[2u] & 15u;
    if ((scan->predictor < 1u) || (scan->predictor > 7u) || (tail[1u] != 0u) || ((tail[2u] >> 4u) != 0u))
    {
        return ljpeg_fail(walk, "a scan predictor outside 1 to 7, or a nonzero Se or Ah");
    }
    if (scan->point_transform >= walk->precision)
    {
        return ljpeg_fail(walk, "a point transform as wide as the samples");
    }
    return 1;
}

// the end of an entropy-coded segment after its last MCU: the encoder fills it with 1-bits (B.1.1.5), and the next
// marker follows (E.2.4). A fill byte of eight 1-bits is 0xFF and so carries its stuffed zero. A 0 bit there is data
// that no MCU took
static int ljpeg_padding(LjpegWalk *walk)
{
    const unsigned int ones = (1u << walk->bits_left) - 1u;
    if ((walk->byte & ones) != ones)
    {
        return ljpeg_fail(walk, "a 0 bit after the last MCU of an entropy-coded segment");
    }
    walk->bits_left = 0u;
    while (((walk->at + 1ULL) < walk->in_bytes) && (walk->in[walk->at] == LJPEG_MARKER) &&
           (walk->in[walk->at + 1ULL] == 0u))
    {
        walk->at += 2ULL;
    }
    if ((walk->at < walk->in_bytes) && (walk->in[walk->at] != LJPEG_MARKER))
    {
        return ljpeg_fail(walk, "a byte other than 1-bit fill after the last MCU of an entropy-coded segment");
    }
    return 1;
}

// past the fill of an interval's end to the RST marker that must follow, fill bytes allowed (B.1.1.2)
static int ljpeg_restart(LjpegWalk *walk, unsigned int expected)
{
    if (!ljpeg_padding(walk))
    {
        return 0;
    }
    while (((walk->at + 1ULL) < walk->in_bytes) && (walk->in[walk->at] == LJPEG_MARKER) &&
           (walk->in[walk->at + 1ULL] == LJPEG_MARKER))
    {
        walk->at += 1ULL;
    }
    if (((walk->at + 1ULL) >= walk->in_bytes) || (walk->in[walk->at] != LJPEG_MARKER) ||
        (walk->in[walk->at + 1ULL] != (LJPEG_RST0 + expected)))
    {
        return ljpeg_fail(walk, "a restart interval not followed by the next RST marker");
    }
    walk->at += 2ULL;
    return 1;
}

// the scan's MCUs (A.2): one sample of each scan component, left to right and top to bottom
static int ljpeg_scan(LjpegWalk *walk, const LjpegScan *scan)
{
    const unsigned long long mcus = walk->width * walk->height;
    const unsigned long long interval = walk->restart_interval;
    if ((interval != 0ULL) && ((interval % walk->width) != 0ULL))
    {
        return ljpeg_fail(walk, "a restart interval that is not a whole number of lines (H.1.1)");
    }
    const long range = 1L << (walk->precision - scan->point_transform);
    unsigned int restarts = 0u;
    unsigned int first_line = 1u;
    walk->bits_left = 0u;
    for (unsigned long long mcu = 0ULL; mcu < mcus; mcu += 1ULL)
    {
        if ((interval != 0ULL) && (mcu != 0ULL) && ((mcu % interval) == 0ULL))
        {
            if (!ljpeg_restart(walk, restarts & 7u))
            {
                return 0;
            }
            restarts += 1u;
            first_line = 1u;
        }
        const unsigned long long column = mcu % walk->width;
        if ((column == 0ULL) && (mcu != 0ULL) && ((interval == 0ULL) || ((mcu % interval) != 0ULL)))
        {
            first_line = 0u;
        }
        for (unsigned int index = 0u; index < scan->count; index += 1u)
        {
            const unsigned long long sample = (mcu * walk->components) + scan->index[index];
            long difference = 0L;
            if (!ljpeg_difference(walk, &walk->table[scan->table[index]], &difference))
            {
                return 0;
            }
            const long predicted =
                ljpeg_prediction(walk, sample, column, first_line, scan->predictor, scan->point_transform);
            const long value = (predicted + difference) & (long)LJPEG_WORD_MASK;
            // the differences of an encoder that follows T.81 rebuild samples of the precision the frame states
            if (value >= range)
            {
                return ljpeg_fail(walk, "a sample outside the precision the frame states");
            }
            ljpeg_sample_put(walk, sample, value);
        }
    }
    if (!ljpeg_padding(walk))
    {
        return 0;
    }
    for (unsigned int index = 0u; index < scan->count; index += 1u)
    {
        walk->component[scan->index[index]].decoded = 1u;
        walk->component[scan->index[index]].point_transform = scan->point_transform;
    }
    return 1;
}

// H.2.2: a decoder multiplies its output by 2 to the point transform. Each component has its own scan, and thus its
// own point transform
static void ljpeg_point_transform(LjpegWalk *walk)
{
    const unsigned long long samples = walk->width * walk->height;
    for (unsigned int index = 0u; index < walk->components; index += 1u)
    {
        const unsigned int shift = walk->component[index].point_transform;
        for (unsigned long long sample = 0ULL; (shift != 0u) && (sample < samples); sample += 1ULL)
        {
            const unsigned long long at = (sample * walk->components) + index;
            ljpeg_sample_put(walk, at, (ljpeg_sample_at(walk, at) << shift) & (long)LJPEG_WORD_MASK);
        }
    }
}

static int ljpeg_marker(LjpegWalk *walk, unsigned int *marker)
{
    if (((walk->at + 1ULL) >= walk->in_bytes) || (walk->in[walk->at] != LJPEG_MARKER))
    {
        return ljpeg_fail(walk, "bytes where a marker belongs");
    }
    while (((walk->at + 1ULL) < walk->in_bytes) && (walk->in[walk->at + 1ULL] == LJPEG_MARKER))
    {
        walk->at += 1ULL;
    }
    if ((walk->at + 1ULL) >= walk->in_bytes)
    {
        return ljpeg_fail(walk, "the stream ends inside a marker");
    }
    *marker = walk->in[walk->at + 1ULL];
    walk->at += 2ULL;
    return 1;
}

// the marker segments of B.2 in order, to EOI. The walk reads a table segment and steps over a miscellaneous one.
// It refuses a frame of any process other than lossless with Huffman coding
static int ljpeg_walk(LjpegWalk *walk)
{
    unsigned int marker = 0u;
    if (!ljpeg_marker(walk, &marker) || (marker != LJPEG_SOI))
    {
        return ljpeg_fail(walk, "a stream that does not start with SOI");
    }
    while (ljpeg_marker(walk, &marker))
    {
        if (marker == LJPEG_EOI)
        {
            for (unsigned int index = 0u; index < walk->components; index += 1u)
            {
                if (!walk->component[index].decoded)
                {
                    return ljpeg_fail(walk, "a frame component that no scan holds");
                }
            }
            return walk->framed ? 1 : ljpeg_fail(walk, "a stream with no frame");
        }
        const int standalone =
            (marker == LJPEG_SOI) || ((marker >= LJPEG_RST0) && (marker <= LJPEG_RST7)) || (marker == 0x01u);
        unsigned long long length = 0ULL;
        if (standalone || !ljpeg_segment(walk, &length))
        {
            return ljpeg_fail(walk, "a SOI, RST or TEM marker outside the place the syntax gives it");
        }
        int done = 1;
        if (marker == LJPEG_SOF3)
        {
            done = ljpeg_frame(walk, length);
        }
        else if (marker == LJPEG_DHT)
        {
            done = ljpeg_tables(walk, length);
        }
        else if (marker == LJPEG_DRI)
        {
            done = (length == 4ULL) ? 1 : ljpeg_fail(walk, "a DRI segment whose length is not 4");
            walk->restart_interval = done ? ljpeg_big_16(&walk->in[walk->at + 2ULL]) : 0ULL;
        }
        else if (marker == LJPEG_SOS)
        {
            LjpegScan scan;
            done = ljpeg_scan_header(walk, length, &scan);
            walk->at += length;
            length = 0ULL;
            done = done && ljpeg_scan(walk, &scan);
        }
        else if (((marker & 0xF0u) == 0xC0u) && (marker != LJPEG_DAC))
        {
            done = ljpeg_fail(walk, "a frame of a JPEG process other than lossless with Huffman coding");
        }
        else if ((marker == LJPEG_DNL) || (marker == 0xDEu) || (marker == 0xDFu))
        {
            done = ljpeg_fail(walk, "a DNL, DHP or EXP marker, which this decoder does not read");
        }
        else if (!(((marker & 0xF0u) == 0xE0u) || (marker == LJPEG_COM) || (marker == LJPEG_DQT) ||
                   (marker == LJPEG_DAC) || ((marker >= 0xF0u) && (marker <= 0xFDu))))
        {
            done = ljpeg_fail(walk, "a reserved marker");
        }
        if (!done)
        {
            return 0;
        }
        walk->at += length;
    }
    return 0;
}

long long ljpeg_decode_rules(const EngineBytesRequest *request, const LjpegRules *rules, const char **reason)
{
    LjpegWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = sizeof(walk), .val = 0);
    if ((rules->category_16_bits != 0u) && (rules->category_16_bits != LJPEG_CATEGORY_LAST))
    {
        *reason = "a rule of extra bits after category 16 other than 0 or 16";
        return ENGINE_BYTES_ERROR;
    }
    walk.category_16_bits = rules->category_16_bits;
    walk.in = request->in;
    walk.in_bytes = request->in_bytes;
    walk.out = request->out;
    walk.out_capacity = request->out_capacity;
    const int done = ljpeg_walk(&walk);
    *reason = done ? NULL : walk.reason;
    if (!done)
    {
        return ENGINE_BYTES_ERROR;
    }
    ljpeg_point_transform(&walk);
    return (long long)(walk.width * walk.height * walk.components * walk.sample_bytes);
}

long long ljpeg_decode(const EngineBytesRequest *request)
{
    const LjpegRules rules = {0u};
    const char *reason = NULL;
    return ljpeg_decode_rules(request, &rules, &reason);
}
