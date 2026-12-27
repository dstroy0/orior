// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ljpeg.c: lossless JPEG (ITU-T T.81 Annex H, process 14, Huffman coding). The decoder is here. The record and replay
// here give a stream back byte for byte from its samples
#include "ljpeg.h"
#include "endian/endian.h"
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
#define LJPEG_FAST_BITS 9u
#define LJPEG_FAST_WHOLE 0x80000000u
#define LJPEG_REFILL_BELOW 32u
#define LJPEG_STOPPED_MARKER 1u
#define LJPEG_STOPPED_END 2u

// one Huffman table in the decoder's form (F.2.2.3, Figure F.15): for each code length, the largest and smallest
// code and where its values start. A length with no codes has max_code -1, which no code exceeds. `fast` serves each
// 9-bit prefix. Where a code and its extra bits fit in 9 bits, the entry is LJPEG_FAST_WHOLE, their bit count at bit
// 16 and the difference modulo 2^16. Where only the code fits, it is the code's length at bit 8 and its value. Where
// the code is longer, it is 0
typedef struct
{
    unsigned int fast[1u << LJPEG_FAST_BITS];
    long max_code[LJPEG_CODE_LENGTHS + 1u];
    long min_code[LJPEG_CODE_LENGTHS + 1u];
    unsigned int first_value[LJPEG_CODE_LENGTHS + 1u];
    unsigned char values[LJPEG_VALUES];
    unsigned int defined;
    // the encoder's form (C.2, Figure C.3) for the recipe and its replay: each value's code and length. For each
    // category, `canonical` is the place of the first value that holds it plus 1, or 0 where no value holds it
    unsigned short code[LJPEG_VALUES];
    unsigned char length[LJPEG_VALUES];
    unsigned short canonical[LJPEG_CATEGORY_LAST + 1u];
    unsigned int count;
} LjpegTable;

typedef struct
{
    unsigned int id;
    unsigned int point_transform;
    unsigned int decoded;
} LjpegComponent;

// the entropy-coded bits ahead of a scan's decoder: the next at the top of `buffer`, `buffered` of them, and why the
// refill stopped. The scan holds its own copy, which no call outside the hot loop sees, and thus a sample store does
// not force its reload
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
    unsigned long long buffer;
    unsigned int buffered;
    unsigned int stopped;
} LjpegBits;

typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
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
    // the record and the replay: the decoder's samples, and the recipe that the record writes
    const unsigned char *samples;
    unsigned char *recipe;
    unsigned long long recipe_capacity;
    unsigned long long recipe_at;
    unsigned long long verbatim_from;
} LjpegWalk;

static int ljpeg_fail(LjpegWalk *walk, const char *reason)
{
    if (walk->reason == EMBED_NULL)
    {
        walk->reason = reason;
    }
    return 0;
}

// NEXTBIT (F.2.2.5, Figure F.18), a byte at a time: the bits ahead sit at the top of `buffer`. The decoder drops the
// stuffed zero after 0xFF. Any other byte after 0xFF is a marker, and the refill stops before it, as it does at the
// stream's end. Bits below `buffered` stay 0
static void ljpeg_fill(LjpegBits *bits)
{
    // eight bytes with no 0xFF among them hold no stuffed zero and no marker, and go in at once. A byte of `word` is
    // 0xFF where its byte of `flipped` is 0, and the test finds a 0 byte exactly
    if ((bits->stopped == 0u) && ((bits->in_bytes - bits->at) >= 8ULL))
    {
        const unsigned char *const next = &bits->in[bits->at];
        const unsigned long long word = ((unsigned long long)next[0u] << 56u) | ((unsigned long long)next[1u] << 48u) |
                                        ((unsigned long long)next[2u] << 40u) | ((unsigned long long)next[3u] << 32u) |
                                        ((unsigned long long)next[4u] << 24u) | ((unsigned long long)next[5u] << 16u) |
                                        ((unsigned long long)next[6u] << 8u) | (unsigned long long)next[7u];
        const unsigned long long flipped = ~word;
        if (((flipped - 0x0101010101010101ULL) & ~flipped & 0x8080808080808080ULL) == 0ULL)
        {
            const unsigned int bytes = (64u - bits->buffered) / 8u;
            bits->buffer |= (word >> (64u - (8u * bytes))) << (64u - bits->buffered - (8u * bytes));
            bits->at += bytes;
            bits->buffered += 8u * bytes;
            return;
        }
    }
    while ((bits->buffered <= 56u) && (bits->stopped == 0u))
    {
        if (bits->at >= bits->in_bytes)
        {
            bits->stopped = LJPEG_STOPPED_END;
            continue;
        }
        const unsigned int byte = bits->in[bits->at];
        if (byte == LJPEG_MARKER)
        {
            if (((bits->at + 1ULL) >= bits->in_bytes) || (bits->in[bits->at + 1ULL] != 0u))
            {
                bits->stopped = LJPEG_STOPPED_MARKER;
                continue;
            }
            bits->at += 2ULL;
        }
        else
        {
            bits->at += 1ULL;
        }
        bits->buffer |= (unsigned long long)byte << (56u - bits->buffered);
        bits->buffered += 8u;
    }
}

// a code or its bits need more than the segment holds before its marker or the stream's end
static int ljpeg_lacking(LjpegWalk *walk, unsigned int stopped)
{
    return ljpeg_fail(walk, (stopped == LJPEG_STOPPED_END) ? "the entropy-coded data runs past the end of the stream"
                                                           : "the entropy-coded data runs into a marker");
}

static void ljpeg_take(LjpegBits *bits, unsigned int count)
{
    bits->buffer <<= count;
    bits->buffered -= count;
}

// DECODE (F.2.2.3, Figure F.16), then RECEIVE and EXTEND (F.2.2.1, Table H.2). A code of 9 bits or fewer comes from
// the lookahead in one step. A longer one takes the first length whose largest code it does not exceed, as Figure F.16
// does a bit at a time. A refill below 32 bits gives every code and its extra bits at once. Under T.81 category 16
// holds only the difference 32768 and carries no extra bits. A stream under the older rule carries 16 bits there
static int ljpeg_difference(LjpegWalk *walk, LjpegBits *bits, const LjpegTable *table, long *difference)
{
    if (bits->buffered < LJPEG_REFILL_BELOW)
    {
        ljpeg_fill(bits);
    }
    const unsigned int fast = table->fast[bits->buffer >> (64u - LJPEG_FAST_BITS)];
    if ((fast & LJPEG_FAST_WHOLE) != 0u)
    {
        const unsigned int count = (fast >> 16u) & 0xFFu;
        if (count > bits->buffered)
        {
            return ljpeg_lacking(walk, bits->stopped);
        }
        ljpeg_take(bits, count);
        *difference = (long)(fast & 0xFFFFu);
        return 1;
    }
    unsigned int length = (fast >> 8u) & 0xFFu;
    unsigned int category = fast & 0xFFu;
    if (length == 0u)
    {
        length = LJPEG_FAST_BITS + 1u;
        long code = (long)(bits->buffer >> (64u - length));
        while ((length <= LJPEG_CODE_LENGTHS) && (code > table->max_code[length]))
        {
            length += 1u;
            code = (long)(bits->buffer >> (64u - length));
        }
        if (length > LJPEG_CODE_LENGTHS)
        {
            return (bits->buffered < LJPEG_CODE_LENGTHS)
                       ? ljpeg_lacking(walk, bits->stopped)
                       : ljpeg_fail(walk, "a Huffman code that the table does not hold");
        }
        category = table->values[table->first_value[length] + (unsigned int)(code - table->min_code[length])];
    }
    if (length > bits->buffered)
    {
        return ljpeg_lacking(walk, bits->stopped);
    }
    ljpeg_take(bits, length);
    if (category > LJPEG_CATEGORY_LAST)
    {
        return ljpeg_fail(walk, "a difference category above 16");
    }
    if ((category == 0u) || ((category == LJPEG_CATEGORY_LAST) && (walk->category_16_bits == 0u)))
    {
        *difference = (category == 0u) ? 0L : 32768L;
        return 1;
    }
    if (category > bits->buffered)
    {
        return ljpeg_lacking(walk, bits->stopped);
    }
    long value = (long)(bits->buffer >> (64u - category));
    ljpeg_take(bits, category);
    // EXTEND (Figure F.12): a value under half the category's range is a negative difference
    if (value < (1L << (category - 1u)))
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

static long ljpeg_sample_at(const unsigned char *out, unsigned int sample_bytes, unsigned long long index)
{
    const unsigned char *const bytes = &out[index * sample_bytes];
    return (sample_bytes == 1u) ? (long)bytes[0u] : ((long)bytes[0u] | ((long)bytes[1u] << 8u));
}

static void ljpeg_sample_put(unsigned char *out, unsigned int sample_bytes, unsigned long long index, long value)
{
    unsigned char *const bytes = &out[index * sample_bytes];
    bytes[0u] = (unsigned char)(value & 0xFFL);
    if (sample_bytes == 2u)
    {
        bytes[1u] = (unsigned char)((value >> 8u) & 0xFFL);
    }
}

// Table H.1, on the samples to the left (a), above (b) and above left (c)
static long ljpeg_predict(unsigned int predictor, long a, long b, long c)
{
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
    *length =
        (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &walk->in[walk->at], .width = MMGR_ENDIAN_16);
    if ((*length < 2ULL) || (*length > (walk->in_bytes - walk->at)))
    {
        return ljpeg_fail(walk, "a marker segment whose length runs past the end of the stream");
    }
    return 1;
}

// each code of 9 bits or fewer fills every 9-bit prefix that starts with it. Where its extra bits fit too, each value
// of them gets its own prefixes and the difference EXTEND (Figure F.12) makes of it. Category 0, and category 16 under
// T.81, carry no extra bits. The walk sets its rule before it reads any table, and so the entries follow it
static void ljpeg_lookahead(const LjpegWalk *walk, LjpegTable *table)
{
    for (unsigned int prefix = 0u; prefix < (1u << LJPEG_FAST_BITS); prefix += 1u)
    {
        table->fast[prefix] = 0u;
    }
    for (unsigned int code_length = 1u; code_length <= LJPEG_FAST_BITS; code_length += 1u)
    {
        for (long code_at = table->min_code[code_length]; code_at <= table->max_code[code_length]; code_at += 1L)
        {
            const unsigned int category =
                table->values[table->first_value[code_length] + (unsigned int)(code_at - table->min_code[code_length])];
            const unsigned int spread = LJPEG_FAST_BITS - code_length;
            const unsigned int first = (unsigned int)code_at << spread;
            const int bare = (category == 0u) || ((category == LJPEG_CATEGORY_LAST) && (walk->category_16_bits == 0u));
            if (bare)
            {
                const unsigned int whole = LJPEG_FAST_WHOLE | (code_length << 16u) | ((category == 0u) ? 0u : 32768u);
                for (unsigned int low = 0u; low < (1u << spread); low += 1u)
                {
                    table->fast[first | low] = whole;
                }
                continue;
            }
            if (category > spread)
            {
                for (unsigned int low = 0u; low < (1u << spread); low += 1u)
                {
                    table->fast[first | low] = (code_length << 8u) | category;
                }
                continue;
            }
            const unsigned int rest = spread - category;
            for (unsigned int extra = 0u; extra < (1u << category); extra += 1u)
            {
                long difference = (long)extra;
                if (difference < (1L << (category - 1u)))
                {
                    difference -= (1L << category) - 1L;
                }
                const unsigned int whole = LJPEG_FAST_WHOLE | ((code_length + category) << 16u) |
                                           ((unsigned int)difference & (unsigned int)LJPEG_WORD_MASK);
                for (unsigned int low = 0u; low < (1u << rest); low += 1u)
                {
                    table->fast[first | (extra << rest) | low] = whole;
                }
            }
        }
    }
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
                for (unsigned int each = 0u; each < count; each += 1u)
                {
                    table->code[value_at + each] = (unsigned short)(code - (long)count + (long)each);
                    table->length[value_at + each] = (unsigned char)code_length;
                }
                value_at += count;
            }
            code <<= 1u;
        }
        for (unsigned int value = 0u; value < total; value += 1u)
        {
            table->values[value] = walk->in[at + 1ULL + LJPEG_CODE_LENGTHS + value];
        }
        // the walk from the last value down leaves each category at its first value
        for (unsigned int category = 0u; category <= LJPEG_CATEGORY_LAST; category += 1u)
        {
            table->canonical[category] = 0u;
        }
        for (unsigned int value = total; value > 0u; value -= 1u)
        {
            if (table->values[value - 1u] <= LJPEG_CATEGORY_LAST)
            {
                table->canonical[table->values[value - 1u]] = (unsigned short)value;
            }
        }
        table->count = total;
        ljpeg_lookahead(walk, table);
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
    walk->height = (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &head[1u], .width = MMGR_ENDIAN_16);
    walk->width = (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &head[3u], .width = MMGR_ENDIAN_16);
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
// marker follows (E.2.4). A fill byte of eight 1-bits is 0xFF and thus carries its stuffed zero. Every bit the buffer
// holds lies past the last MCU. A 0 bit among them or in the bytes after is data that no MCU took
static int ljpeg_padding(LjpegWalk *walk, LjpegBits *bits)
{
    const unsigned long long ones = (bits->buffered == 0u)    ? 0ULL
                                    : (bits->buffered == 64u) ? ~0ULL
                                                              : (~0ULL << (64u - bits->buffered));
    bits->buffered = 0u;
    bits->stopped = 0u;
    if (bits->buffer != ones)
    {
        return ljpeg_fail(walk, "fill after the last MCU of an entropy-coded segment that is not all 1-bits");
    }
    bits->buffer = 0ULL;
    while (((bits->at + 1ULL) < bits->in_bytes) && (bits->in[bits->at] == LJPEG_MARKER) &&
           (bits->in[bits->at + 1ULL] == 0u))
    {
        bits->at += 2ULL;
    }
    if ((bits->at < bits->in_bytes) && (bits->in[bits->at] != LJPEG_MARKER))
    {
        return ljpeg_fail(walk, "fill after the last MCU of an entropy-coded segment that is not all 1-bits");
    }
    return 1;
}

// from the end of an interval's segment past the RST marker that must follow, fill bytes allowed (B.1.1.2)
static int ljpeg_restart_marker(LjpegWalk *walk, LjpegBits *bits, unsigned int expected)
{
    while (((bits->at + 1ULL) < bits->in_bytes) && (bits->in[bits->at] == LJPEG_MARKER) &&
           (bits->in[bits->at + 1ULL] == LJPEG_MARKER))
    {
        bits->at += 1ULL;
    }
    if (((bits->at + 1ULL) >= bits->in_bytes) || (bits->in[bits->at] != LJPEG_MARKER) ||
        (bits->in[bits->at + 1ULL] != (LJPEG_RST0 + expected)))
    {
        return ljpeg_fail(walk, "a restart interval not followed by the next RST marker");
    }
    bits->at += 2ULL;
    return 1;
}

static int ljpeg_restart(LjpegWalk *walk, LjpegBits *bits, unsigned int expected)
{
    return ljpeg_padding(walk, bits) && ljpeg_restart_marker(walk, bits, expected);
}

// the scan's MCUs (A.2): one sample of each scan component, left to right and top to bottom. The prediction follows
// H.1.2.1. The first line of the scan or of a restart interval predicts from the left alone, and its first sample
// from 2^(P - Pt - 1). A later line's first sample predicts from above, and every other sample by the scan's predictor
static int ljpeg_scan(LjpegWalk *walk, const LjpegScan *scan)
{
    const unsigned long long interval = walk->restart_interval;
    if ((interval != 0ULL) && ((interval % walk->width) != 0ULL))
    {
        return ljpeg_fail(walk, "a restart interval that is not a whole number of lines (H.1.1)");
    }
    const unsigned long long width = walk->width;
    const unsigned long long height = walk->height;
    const unsigned long long interval_lines = (interval == 0ULL) ? height : (interval / width);
    const long range = 1L << (walk->precision - scan->point_transform);
    const long first_prediction = 1L << (walk->precision - scan->point_transform - 1u);
    const unsigned long long left = walk->components;
    const unsigned long long up = width * walk->components;
    unsigned char *const out = walk->out;
    const unsigned int sample_bytes = walk->sample_bytes;
    const unsigned int predictor = scan->predictor;
    const unsigned int count = scan->count;
    unsigned int place[LJPEG_SCAN_COMPONENTS] = {0u};
    const LjpegTable *table[LJPEG_SCAN_COMPONENTS] = {EMBED_NULL};
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        place[index] = scan->index[index];
        table[index] = &walk->table[scan->table[index]];
    }
    // restart and padding work on a copy, and thus no call outside the hot loop sees `bits`
    LjpegBits bits = {walk->in, walk->in_bytes, walk->at, 0ULL, 0u, 0u};
    LjpegBits held = bits;
    unsigned int restarts = 0u;
    for (unsigned long long line = 0ULL; line < height; line += 1ULL)
    {
        const int first_line = (line % interval_lines) == 0ULL;
        if (first_line && (line != 0ULL))
        {
            held = bits;
            if (!ljpeg_restart(walk, &held, restarts & 7u))
            {
                return 0;
            }
            bits = held;
            restarts += 1u;
        }
        for (unsigned long long column = 0ULL; column < width; column += 1ULL)
        {
            const unsigned long long first_sample = ((line * width) + column) * left;
            for (unsigned int index = 0u; index < count; index += 1u)
            {
                const unsigned long long sample = first_sample + place[index];
                long difference = 0L;
                if (!ljpeg_difference(walk, &bits, table[index], &difference))
                {
                    return 0;
                }
                long predicted = 0L;
                if (column == 0ULL)
                {
                    predicted = first_line ? first_prediction : ljpeg_sample_at(out, sample_bytes, sample - up);
                }
                else if (first_line)
                {
                    predicted = ljpeg_sample_at(out, sample_bytes, sample - left);
                }
                else
                {
                    predicted = ljpeg_predict(predictor, ljpeg_sample_at(out, sample_bytes, sample - left),
                                              ljpeg_sample_at(out, sample_bytes, sample - up),
                                              ljpeg_sample_at(out, sample_bytes, sample - up - left));
                }
                const long value = (predicted + difference) & (long)LJPEG_WORD_MASK;
                // the differences of an encoder that follows T.81 rebuild samples of the precision the frame states
                if (value >= range)
                {
                    return ljpeg_fail(walk, "a sample outside the precision the frame states");
                }
                ljpeg_sample_put(out, sample_bytes, sample, value);
            }
        }
    }
    held = bits;
    if (!ljpeg_padding(walk, &held))
    {
        return 0;
    }
    walk->at = held.at;
    for (unsigned int index = 0u; index < scan->count; index += 1u)
    {
        walk->component[scan->index[index]].decoded = 1u;
        walk->component[scan->index[index]].point_transform = scan->point_transform;
    }
    return 1;
}

// The recipe of a stream holds what its samples do not fix. Its first byte is the rule of category 16. Then come the
// stream's bytes outside its entropy-coded segments, as they are, with each segment cut out. A cut holds the
// segment's exceptions, a 0 that closes them, and the segment's bytes. Every number is LEB128: seven bits to a byte,
// low first, the top bit set on each byte but the last.
//
// An exception is a code that differs from the code that a T.81 encoder writes. It holds the count of differences
// since the last exception plus 1, the value's place in its table and the extra bits

// what the record and the replay of a scan share: the decoder's samples after its point transform, and the scan's
// prediction (H.1.2.1) on them. The scan coded each sample shifted down by its point transform
typedef struct
{
    const unsigned char *samples;
    unsigned int sample_bytes;
    unsigned int shift;
    unsigned int predictor;
    long first_prediction;
    unsigned long long left;
    unsigned long long up;
} LjpegCoder;

static void ljpeg_coder(const LjpegWalk *walk, const LjpegScan *scan, LjpegCoder *coder)
{
    coder->samples = walk->samples;
    coder->sample_bytes = walk->sample_bytes;
    coder->shift = scan->point_transform;
    coder->predictor = scan->predictor;
    coder->first_prediction = 1L << (walk->precision - scan->point_transform - 1u);
    coder->left = walk->components;
    coder->up = walk->width * walk->components;
}

static long ljpeg_coder_at(const LjpegCoder *coder, unsigned long long index)
{
    return ljpeg_sample_at(coder->samples, coder->sample_bytes, index) >> coder->shift;
}

// the difference modulo 2^16 that the scan coded for `sample`, by the prediction of ljpeg_scan
static unsigned long ljpeg_residue(const LjpegCoder *coder, unsigned long long sample, unsigned long long column,
                                   int first_line)
{
    long predicted = 0L;
    if (column == 0ULL)
    {
        predicted = first_line ? coder->first_prediction : ljpeg_coder_at(coder, sample - coder->up);
    }
    else if (first_line)
    {
        predicted = ljpeg_coder_at(coder, sample - coder->left);
    }
    else
    {
        predicted = ljpeg_predict(coder->predictor, ljpeg_coder_at(coder, sample - coder->left),
                                  ljpeg_coder_at(coder, sample - coder->up),
                                  ljpeg_coder_at(coder, sample - coder->up - coder->left));
    }
    return (unsigned long)((ljpeg_coder_at(coder, sample) - predicted) & (long)LJPEG_WORD_MASK);
}

// the bits of a magnitude under 2^16
static unsigned int ljpeg_bit_length(unsigned long magnitude)
{
    unsigned int length = 0u;
    if ((magnitude >> 8u) != 0UL)
    {
        length += 8u;
        magnitude >>= 8u;
    }
    if ((magnitude >> 4u) != 0UL)
    {
        length += 4u;
        magnitude >>= 4u;
    }
    if ((magnitude >> 2u) != 0UL)
    {
        length += 2u;
        magnitude >>= 2u;
    }
    if ((magnitude >> 1u) != 0UL)
    {
        length += 1u;
        magnitude >>= 1u;
    }
    return length + (unsigned int)magnitude;
}

static unsigned int ljpeg_extra_bits(unsigned int category, unsigned int category_16_bits)
{
    return (category == LJPEG_CATEGORY_LAST) ? category_16_bits : category;
}

// the category and extra bits that a T.81 encoder writes for a difference modulo 2^16 (F.1.2.1, Table H.2). They are
// those of the one difference from -32767 to 32768 that the residue names. Under the older DNG rule, 32768 writes the
// 16 bits of -32768, as the YI 4K camera's DNG 1.0 writer does. A writer of the other bits leaves an exception in the
// recipe
static unsigned int ljpeg_category(unsigned long residue, unsigned int category_16_bits, unsigned long long *extra)
{
    if (residue == 32768UL)
    {
        *extra = (category_16_bits != 0u) ? 0x7FFFULL : 0ULL;
        return LJPEG_CATEGORY_LAST;
    }
    const long difference = (residue < 32768UL) ? (long)residue : ((long)residue - 65536L);
    const unsigned int category = ljpeg_bit_length((unsigned long)((difference < 0L) ? -difference : difference));
    *extra = (unsigned long long)((difference >= 0L) ? difference : (difference + ((1L << category) - 1L)));
    return category;
}

// EXTEND (Figure F.12) modulo 2^16, as ljpeg_difference takes a category and its bits
static unsigned long ljpeg_extended(unsigned int category, unsigned int extra_bits, unsigned long long extra)
{
    if (extra_bits == 0u)
    {
        return (category == 0u) ? 0UL : 32768UL;
    }
    long value = (long)extra;
    if (value < (1L << (category - 1u)))
    {
        value -= (1L << category) - 1L;
    }
    return (unsigned long)(value & (long)LJPEG_WORD_MASK);
}

static int ljpeg_recipe_byte(LjpegWalk *walk, unsigned int byte)
{
    if (walk->recipe_at >= walk->recipe_capacity)
    {
        return ljpeg_fail(walk, "a recipe larger than the space given for it");
    }
    walk->recipe[walk->recipe_at] = (unsigned char)byte;
    walk->recipe_at += 1ULL;
    return 1;
}

static int ljpeg_recipe_number(LjpegWalk *walk, unsigned long long value)
{
    while (value >= 0x80ULL)
    {
        if (!ljpeg_recipe_byte(walk, (unsigned int)(value & 0x7FULL) | 0x80u))
        {
            return 0;
        }
        value >>= 7u;
    }
    return ljpeg_recipe_byte(walk, (unsigned int)value);
}

// the stream's bytes from the end of the last cut to `end`, as they are
static int ljpeg_recipe_verbatim(LjpegWalk *walk, unsigned long long end)
{
    const unsigned long long length = end - walk->verbatim_from;
    if (!ljpeg_recipe_number(walk, length))
    {
        return 0;
    }
    if (length > (walk->recipe_capacity - walk->recipe_at))
    {
        return ljpeg_fail(walk, "a recipe larger than the space given for it");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->recipe + walk->recipe_at, .src = walk->in + walk->verbatim_from,
               .bytes = (embed_word)length);
    walk->recipe_at += length;
    walk->verbatim_from = end;
    return 1;
}

// the close of a cut: the 0 after its exceptions, then the bytes of its segment from `start` to `end`
static int ljpeg_recipe_cut(LjpegWalk *walk, unsigned long long start, unsigned long long end)
{
    walk->verbatim_from = end;
    return ljpeg_recipe_number(walk, 0ULL) && ljpeg_recipe_number(walk, end - start);
}

// DECODE (Figure F.16) a bit at a time, to the code's place in its table, then RECEIVE its extra bits whole
static int ljpeg_code_parse(LjpegWalk *walk, LjpegBits *bits, const LjpegTable *table, unsigned int *value_index,
                            unsigned int *category, unsigned long long *extra)
{
    if (bits->buffered < LJPEG_REFILL_BELOW)
    {
        ljpeg_fill(bits);
    }
    unsigned int length = 1u;
    long code = (long)(bits->buffer >> 63u);
    while ((length <= LJPEG_CODE_LENGTHS) && (code > table->max_code[length]))
    {
        length += 1u;
        code = (long)(bits->buffer >> (64u - length));
    }
    if (length > LJPEG_CODE_LENGTHS)
    {
        return (bits->buffered < LJPEG_CODE_LENGTHS) ? ljpeg_lacking(walk, bits->stopped)
                                                     : ljpeg_fail(walk, "a Huffman code that the table does not hold");
    }
    if (length > bits->buffered)
    {
        return ljpeg_lacking(walk, bits->stopped);
    }
    ljpeg_take(bits, length);
    *value_index = table->first_value[length] + (unsigned int)(code - table->min_code[length]);
    *category = table->values[*value_index];
    if (*category > LJPEG_CATEGORY_LAST)
    {
        return ljpeg_fail(walk, "a difference category above 16");
    }
    const unsigned int count = ljpeg_extra_bits(*category, walk->category_16_bits);
    if (count > bits->buffered)
    {
        return ljpeg_lacking(walk, bits->stopped);
    }
    *extra = (count == 0u) ? 0ULL : (unsigned long long)(bits->buffer >> (64u - count));
    ljpeg_take(bits, count);
    return 1;
}

// the scan's segments set against the samples that the decoder made of them. The record cuts each segment out of the
// recipe and keeps its bytes. It keeps as an exception each code that differs from the code of ljpeg_category. A code
// differs where a table holds one category twice. Under the older DNG rule, it also differs where category 16 names a
// difference that a smaller category holds
static int ljpeg_scan_record(LjpegWalk *walk, const LjpegScan *scan)
{
    const unsigned long long interval = walk->restart_interval;
    if ((interval != 0ULL) && ((interval % walk->width) != 0ULL))
    {
        return ljpeg_fail(walk, "a restart interval that is not a whole number of lines (H.1.1)");
    }
    const unsigned long long width = walk->width;
    const unsigned long long height = walk->height;
    const unsigned long long interval_lines = (interval == 0ULL) ? height : (interval / width);
    const unsigned int rule = walk->category_16_bits;
    LjpegCoder coder;
    ljpeg_coder(walk, scan, &coder);
    LjpegBits bits = {walk->in, walk->in_bytes, walk->at, 0ULL, 0u, 0u};
    unsigned long long start = walk->at;
    unsigned long long coded = 0ULL;
    unsigned long long free_from = 0ULL;
    unsigned int restarts = 0u;
    if (!ljpeg_recipe_verbatim(walk, start))
    {
        return 0;
    }
    for (unsigned long long line = 0ULL; line < height; line += 1ULL)
    {
        const int first_line = (line % interval_lines) == 0ULL;
        if (first_line && (line != 0ULL))
        {
            if (!ljpeg_padding(walk, &bits) || !ljpeg_recipe_cut(walk, start, bits.at) ||
                !ljpeg_restart_marker(walk, &bits, restarts & 7u) || !ljpeg_recipe_verbatim(walk, bits.at))
            {
                return 0;
            }
            start = bits.at;
            coded = 0ULL;
            free_from = 0ULL;
            restarts += 1u;
        }
        for (unsigned long long column = 0ULL; column < width; column += 1ULL)
        {
            for (unsigned int index = 0u; index < scan->count; index += 1u)
            {
                const LjpegTable *const table = &walk->table[scan->table[index]];
                const unsigned long long sample = (((line * width) + column) * coder.left) + scan->index[index];
                unsigned int value_index = 0u;
                unsigned int category = 0u;
                unsigned long long extra = 0ULL;
                if (!ljpeg_code_parse(walk, &bits, table, &value_index, &category, &extra))
                {
                    return 0;
                }
                const unsigned long residue = ljpeg_residue(&coder, sample, column, first_line);
                if (ljpeg_extended(category, ljpeg_extra_bits(category, rule), extra) != residue)
                {
                    return ljpeg_fail(walk, "samples that the stream does not hold");
                }
                unsigned long long canonical_extra = 0ULL;
                const unsigned int canonical = table->canonical[ljpeg_category(residue, rule, &canonical_extra)];
                if ((canonical != (value_index + 1u)) || (canonical_extra != extra))
                {
                    if (!ljpeg_recipe_number(walk, (coded - free_from) + 1ULL) ||
                        !ljpeg_recipe_number(walk, value_index) || !ljpeg_recipe_number(walk, extra))
                    {
                        return 0;
                    }
                    free_from = coded + 1ULL;
                }
                coded += 1ULL;
            }
        }
    }
    if (!ljpeg_padding(walk, &bits) || !ljpeg_recipe_cut(walk, start, bits.at))
    {
        return 0;
    }
    walk->at = bits.at;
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
            ljpeg_sample_put(walk->out, walk->sample_bytes, at,
                             (ljpeg_sample_at(walk->out, walk->sample_bytes, at) << shift) & (long)LJPEG_WORD_MASK);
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
            walk->restart_interval =
                done ? (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &walk->in[walk->at + 2ULL],
                                                .width = MMGR_ENDIAN_16)
                     : 0ULL;
        }
        else if (marker == LJPEG_SOS)
        {
            LjpegScan scan;
            done = ljpeg_scan_header(walk, length, &scan);
            walk->at += length;
            length = 0ULL;
            done = done && ((walk->recipe != EMBED_NULL) ? ljpeg_scan_record(walk, &scan) : ljpeg_scan(walk, &scan));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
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
    *reason = done ? EMBED_NULL : walk.reason;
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
    const char *reason = EMBED_NULL;
    return ljpeg_decode_rules(request, &rules, &reason);
}

long long ljpeg_record(const EngineBytesRequest *request, const unsigned char *samples,
                       unsigned long long samples_bytes, const LjpegRules *rules, const char **reason)
{
    LjpegWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    if ((rules->category_16_bits != 0u) && (rules->category_16_bits != LJPEG_CATEGORY_LAST))
    {
        *reason = "a rule of extra bits after category 16 other than 0 or 16";
        return ENGINE_BYTES_ERROR;
    }
    walk.category_16_bits = rules->category_16_bits;
    walk.in = request->in;
    walk.in_bytes = request->in_bytes;
    walk.out_capacity = samples_bytes;
    walk.samples = samples;
    walk.recipe = request->out;
    walk.recipe_capacity = request->out_capacity;
    // the bytes after EOI belong to the stream as its container holds it, and thus to the last verbatim run
    const int done = ljpeg_recipe_byte(&walk, walk.category_16_bits) && ljpeg_walk(&walk) &&
                     (((walk.width * walk.height * walk.components * walk.sample_bytes) == samples_bytes) ||
                      ljpeg_fail(&walk, "samples of another size than the frame's")) &&
                     ljpeg_recipe_verbatim(&walk, walk.in_bytes);
    *reason = done ? EMBED_NULL : walk.reason;
    return done ? (long long)walk.recipe_at : ENGINE_BYTES_ERROR;
}

typedef struct
{
    const unsigned char *in;
    unsigned long long bytes;
    unsigned long long at;
} LjpegRecipe;

// the bits of the rebuilt stream, the next at the bottom of `pending`
typedef struct
{
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long at;
    unsigned long long pending;
    unsigned int pending_bits;
    unsigned int overflow;
} LjpegPut;

typedef struct
{
    unsigned long long next;
    unsigned long long value_index;
    unsigned long long extra;
} LjpegException;

static int ljpeg_recipe_read(LjpegWalk *walk, LjpegRecipe *recipe, unsigned long long *value)
{
    *value = 0ULL;
    for (unsigned int shift = 0u; shift < 64u; shift += 7u)
    {
        if (recipe->at >= recipe->bytes)
        {
            return ljpeg_fail(walk, "a recipe cut short");
        }
        const unsigned int byte = recipe->in[recipe->at];
        recipe->at += 1ULL;
        *value |= (unsigned long long)(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0u)
        {
            return 1;
        }
    }
    return ljpeg_fail(walk, "a recipe number longer than 64 bits");
}

// the segment's next exception at or past the difference `free_from`; `next` is all 1-bits where the segment has no
// more
static int ljpeg_exception_next(LjpegWalk *walk, LjpegRecipe *recipe, unsigned long long free_from,
                                LjpegException *exception)
{
    unsigned long long gap = 0ULL;
    if (!ljpeg_recipe_read(walk, recipe, &gap))
    {
        return 0;
    }
    exception->next = (gap == 0ULL) ? ~0ULL : (free_from + gap - 1ULL);
    return (gap == 0ULL) || (ljpeg_recipe_read(walk, recipe, &exception->value_index) &&
                             ljpeg_recipe_read(walk, recipe, &exception->extra));
}

static void ljpeg_put_byte(LjpegPut *put, unsigned int byte)
{
    if (put->at >= put->capacity)
    {
        put->overflow = 1u;
        return;
    }
    put->out[put->at] = (unsigned char)byte;
    put->at += 1ULL;
}

// F.1.2.3: a 0xFF of entropy-coded data takes a stuffed zero after it. A call holds at most 32 bits
static void ljpeg_put_bits(LjpegPut *put, unsigned long long value, unsigned int count)
{
    put->pending = (put->pending << count) | (value & ((1ULL << count) - 1ULL));
    put->pending_bits += count;
    while (put->pending_bits >= 8u)
    {
        put->pending_bits -= 8u;
        const unsigned int byte = (unsigned int)(put->pending >> put->pending_bits) & 0xFFu;
        ljpeg_put_byte(put, byte);
        if (byte == LJPEG_MARKER)
        {
            ljpeg_put_byte(put, 0u);
        }
    }
}

// one interval of a scan coded again: each difference by ljpeg_category, or by its exception. Then 1-bits fill the
// last byte (B.1.1.5), and whole fill bytes bring the segment to the bytes the recipe gives it
static int ljpeg_replay_segment(LjpegWalk *walk, LjpegRecipe *recipe, const LjpegScan *scan, unsigned long long first,
                                unsigned long long lines, LjpegPut *put)
{
    LjpegCoder coder;
    ljpeg_coder(walk, scan, &coder);
    const unsigned int rule = walk->category_16_bits;
    const unsigned long long width = walk->width;
    const unsigned long long start = put->at;
    LjpegException exception;
    if (!ljpeg_exception_next(walk, recipe, 0ULL, &exception))
    {
        return 0;
    }
    unsigned long long coded = 0ULL;
    for (unsigned long long line = first; line < (first + lines); line += 1ULL)
    {
        const int first_line = (line == first);
        for (unsigned long long column = 0ULL; column < width; column += 1ULL)
        {
            for (unsigned int index = 0u; index < scan->count; index += 1u)
            {
                const LjpegTable *const table = &walk->table[scan->table[index]];
                unsigned int value_index = 0u;
                unsigned long long extra = 0ULL;
                if (coded == exception.next)
                {
                    if (exception.value_index >= table->count)
                    {
                        return ljpeg_fail(walk, "a recipe exception outside its table");
                    }
                    value_index = (unsigned int)exception.value_index;
                    extra = exception.extra;
                    if (!ljpeg_exception_next(walk, recipe, coded + 1ULL, &exception))
                    {
                        return 0;
                    }
                }
                else
                {
                    const unsigned long long sample = (((line * width) + column) * coder.left) + scan->index[index];
                    const unsigned int canonical = table->canonical[ljpeg_category(
                        ljpeg_residue(&coder, sample, column, first_line), rule, &extra)];
                    if (canonical == 0u)
                    {
                        return ljpeg_fail(walk, "a difference whose category the table does not hold");
                    }
                    value_index = canonical - 1u;
                }
                const unsigned int category = table->values[value_index];
                if (category > LJPEG_CATEGORY_LAST)
                {
                    return ljpeg_fail(walk, "a difference category above 16");
                }
                const unsigned int extra_bits = ljpeg_extra_bits(category, rule);
                ljpeg_put_bits(put, ((unsigned long long)table->code[value_index] << extra_bits) | extra,
                               table->length[value_index] + extra_bits);
                coded += 1ULL;
            }
        }
    }
    if (exception.next != ~0ULL)
    {
        return ljpeg_fail(walk, "a recipe exception past the end of its segment");
    }
    if (put->pending_bits != 0u)
    {
        ljpeg_put_bits(put, 0xFFULL, 8u - put->pending_bits);
    }
    unsigned long long length = 0ULL;
    if (!ljpeg_recipe_read(walk, recipe, &length))
    {
        return 0;
    }
    while (((put->at - start) < length) && (put->overflow == 0u))
    {
        ljpeg_put_byte(put, LJPEG_MARKER);
        ljpeg_put_byte(put, 0u);
    }
    if (put->overflow != 0u)
    {
        return ljpeg_fail(walk, "a stream larger than the space given for it");
    }
    return ((put->at - start) == length) ? 1 : ljpeg_fail(walk, "a recipe segment shorter than its codes");
}

// the marker segments of a verbatim run, read as ljpeg_walk reads them. They give the frame, the tables, the restart
// interval and the scan header of the next cut. The bytes after EOI are the stream's end as its container holds it
static int ljpeg_replay_markers(LjpegWalk *walk, LjpegScan *scan, int *scanning, unsigned long long *line, int *ended)
{
    while ((*ended == 0) && (walk->at < walk->in_bytes))
    {
        unsigned int marker = 0u;
        if (!ljpeg_marker(walk, &marker))
        {
            return 0;
        }
        if (marker == LJPEG_EOI)
        {
            *ended = 1;
            walk->at = walk->in_bytes;
            return 1;
        }
        if ((marker == LJPEG_SOI) || ((marker >= LJPEG_RST0) && (marker <= LJPEG_RST7)))
        {
            continue;
        }
        unsigned long long length = 0ULL;
        if (!ljpeg_segment(walk, &length))
        {
            return 0;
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
            walk->restart_interval =
                done ? (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &walk->in[walk->at + 2ULL],
                                                .width = MMGR_ENDIAN_16)
                     : 0ULL;
        }
        else if (marker == LJPEG_SOS)
        {
            done = ljpeg_scan_header(walk, length, scan) &&
                   ((walk->restart_interval == 0ULL) || ((walk->restart_interval % walk->width) == 0ULL) ||
                    ljpeg_fail(walk, "a restart interval that is not a whole number of lines (H.1.1)"));
            *scanning = done;
            *line = 0ULL;
        }
        if (!done)
        {
            return 0;
        }
        walk->at += length;
    }
    return 1;
}

// each verbatim run copied into the stream and its markers read, then the cut after it coded again from the samples
static int ljpeg_replay_walk(LjpegWalk *walk, LjpegRecipe *recipe, LjpegPut *put)
{
    if ((recipe->bytes == 0ULL) || ((recipe->in[0u] != 0u) && (recipe->in[0u] != LJPEG_CATEGORY_LAST)))
    {
        return ljpeg_fail(walk, "a recipe whose rule of category 16 is not 0 or 16");
    }
    walk->category_16_bits = recipe->in[0u];
    recipe->at = 1ULL;
    LjpegScan scan;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scan, .bytes = EMBED_SIZEOF(scan), .val = 0);
    unsigned long long line = 0ULL;
    int scanning = 0;
    int ended = 0;
    for (;;)
    {
        unsigned long long length = 0ULL;
        if (!ljpeg_recipe_read(walk, recipe, &length))
        {
            return 0;
        }
        if (length > (recipe->bytes - recipe->at))
        {
            return ljpeg_fail(walk, "a recipe cut short");
        }
        if (length > (put->capacity - put->at))
        {
            return ljpeg_fail(walk, "a stream larger than the space given for it");
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put->out + put->at, .src = recipe->in + recipe->at,
                   .bytes = (embed_word)length);
        put->at += length;
        recipe->at += length;
        walk->in_bytes = put->at;
        if (!ljpeg_replay_markers(walk, &scan, &scanning, &line, &ended))
        {
            return 0;
        }
        if (recipe->at == recipe->bytes)
        {
            break;
        }
        if (!scanning)
        {
            return ljpeg_fail(walk, "a recipe cut outside a scan");
        }
        const unsigned long long interval_lines =
            (walk->restart_interval == 0ULL) ? walk->height : (walk->restart_interval / walk->width);
        const unsigned long long lines =
            (interval_lines < (walk->height - line)) ? interval_lines : (walk->height - line);
        if (!ljpeg_replay_segment(walk, recipe, &scan, line, lines, put))
        {
            return 0;
        }
        line += lines;
        scanning = line < walk->height;
        walk->at = put->at;
    }
    if (!ended || !walk->framed ||
        ((walk->width * walk->height * walk->components * walk->sample_bytes) != walk->out_capacity))
    {
        return ljpeg_fail(walk, "a recipe whose stream does not reach EOI with a frame of the samples' size");
    }
    return 1;
}

long long ljpeg_replay(const EngineBytesRequest *request, const unsigned char *samples,
                       unsigned long long samples_bytes, const char **reason)
{
    LjpegWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    LjpegRecipe recipe = {request->in, request->in_bytes, 0ULL};
    LjpegPut put = {request->out, request->out_capacity, 0ULL, 0ULL, 0u, 0u};
    walk.in = request->out;
    walk.samples = samples;
    walk.out_capacity = samples_bytes;
    const int done = ljpeg_replay_walk(&walk, &recipe, &put);
    *reason = done ? EMBED_NULL : walk.reason;
    return done ? (long long)put.at : ENGINE_BYTES_ERROR;
}
