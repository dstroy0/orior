// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_filters.c: the streams of a PDF file decoded, as section 7.4 of ISO 32000 gives the filters. Each filter reads
// the bytes that the one before it gives. A stream with damage gives the bytes before the damage. The filter of an
// image ends the walk, and pdf_images.c decodes its bytes
#include "pdf_internal.h"

#include "../../codecs/inflate/inflate.h"

// the most bytes of one stream decoded, and the codes of LZW
#define FILTER_MOST (1ULL << 31u)
#define FILTER_CODES 4096u

// ---- the filters ----

// The deflated data `bytes` decoded into a cell of the document. The cell starts at six times the data, and doubles
// where the data fills it
static const unsigned char *filter_flate(PdfDocument *document, const unsigned char *bytes, unsigned long long size,
                                         unsigned long long *out_size)
{
    const unsigned int cells = document->cells;
    for (unsigned long long room = (size * 6ULL) + 1024ULL; room <= FILTER_MOST; room *= 2ULL)
    {
        unsigned char *const out = pdf_taken(document, room);
        if (out == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        const long long count =
            inflate_zlib_part(&(EngineBytesRequest){.in = bytes, .in_bytes = size, .out = out, .out_capacity = room});
        // a count is not negative
        if ((unsigned long long)count < room)
        {
            *out_size = (unsigned long long)count;
            return out;
        }
        pdf_let(document, cells);
    }
    return EMBED_NULL;
}

// The LZW data `bytes` decoded into `out` of `room` bytes, counted alone where `out` is EMBED_NULL. `early` is 1 where
// a code grows one code before it has to. The result is the count of the bytes
static unsigned long long filter_lzw_run(const unsigned char *bytes, unsigned long long size, int early,
                                         unsigned char *out, unsigned long long room)
{
    // Each code past the clear and the end is the string of the code before it and one more byte. `from` is the place
    // of that string in the output, and `length` its bytes
    static unsigned long long s_from[FILTER_CODES];
    static unsigned long long s_length[FILTER_CODES];
    unsigned long long count = 0ULL;
    unsigned int width = 9u;
    unsigned int next = 258u;
    unsigned int before = FILTER_CODES;
    unsigned long long before_from = 0ULL;
    unsigned long long before_length = 0ULL;
    unsigned long long ahead = 0ULL;
    unsigned int bits = 0u;
    unsigned long long at = 0ULL;
    for (;;)
    {
        while ((bits < width) && (at < size))
        {
            ahead = (ahead << 8u) | bytes[at];
            bits += 8u;
            at += 1ULL;
        }
        if (bits < width)
        {
            return count;
        }
        bits -= width;
        // the mask keeps 12 bits at most
        const unsigned int code = (unsigned int)((ahead >> bits) & ((1ULL << width) - 1ULL));
        if (code == 257u)
        {
            return count;
        }
        if (code == 256u)
        {
            width = 9u;
            next = 258u;
            before = FILTER_CODES;
            continue;
        }
        const int fresh = code >= next;
        if ((fresh && (code != next)) || (fresh && (before == FILTER_CODES)))
        {
            return count;
        }
        const unsigned long long start = count;
        const unsigned long long length = (code < 256u) ? 1ULL : (fresh ? before_length + 1ULL : s_length[code]);
        if (out != EMBED_NULL)
        {
            if (length > (room - count))
            {
                return count;
            }
            const unsigned long long from = fresh ? before_from : ((code < 256u) ? 0ULL : s_from[code]);
            // each byte can be one that this copy put, thus the bytes go one by one
            for (unsigned long long one = 0ULL; one < length; one += 1ULL)
            {
                out[start + one] = (code < 256u) ? (unsigned char)code : out[from + one];
            }
        }
        count += length;
        if ((before != FILTER_CODES) && (next < FILTER_CODES))
        {
            // the string before and the first byte of this one stand one after the other in the output
            s_from[next] = before_from;
            s_length[next] = before_length + 1ULL;
            next += 1u;
        }
        before = code;
        before_from = start;
        before_length = length;
        const unsigned int full = next + (early ? 1u : 0u);
        width = (full >= 2048u) ? 12u : ((full >= 1024u) ? 11u : ((full >= 512u) ? 10u : 9u));
    }
}

static const unsigned char *filter_lzw(PdfDocument *document, const unsigned char *bytes, unsigned long long size,
                                       int early, unsigned long long *out_size)
{
    const unsigned long long room = filter_lzw_run(bytes, size, early, EMBED_NULL, 0ULL);
    unsigned char *const out = (room <= FILTER_MOST) ? pdf_taken(document, room) : EMBED_NULL;
    if (out != EMBED_NULL)
    {
        *out_size = filter_lzw_run(bytes, size, early, out, room);
    }
    return out;
}

// the data of ASCIIHex decoded: the bytes up to the mark >, as a hex string holds them
static const unsigned char *filter_hex(PdfDocument *document, const unsigned char *bytes, unsigned long long size,
                                       unsigned long long *out_size)
{
    const unsigned char *const mark = memor.chr(&(MemoriaCfg){.src = bytes, .val = '>', .bytes = size});
    // the mark is inside the data
    const unsigned long long end = (mark != EMBED_NULL) ? (unsigned long long)(mark - bytes) : size;
    unsigned char *const out = pdf_taken(document, (end / 2ULL) + 1ULL);
    unsigned long long count = 0ULL;
    unsigned int half = 0u;
    unsigned int digits = 0u;
    for (unsigned long long at = 0ULL; (out != EMBED_NULL) && (at < end); at += 1ULL)
    {
        const unsigned int byte = bytes[at];
        const unsigned int lower = byte | 0x20u;
        const int figure = (byte >= '0') && (byte <= '9');
        if (!figure && ((lower < 'a') || (lower > 'f')))
        {
            continue;
        }
        half = (half << 4u) | (figure ? (byte - '0') : ((lower - 'a') + 10u));
        digits += 1u;
        if ((digits % 2u) == 0u)
        {
            out[count] = (unsigned char)(half & 0xffu);
            count += 1ULL;
        }
    }
    if ((out != EMBED_NULL) && ((digits % 2u) != 0u))
    {
        out[count] = (unsigned char)((half << 4u) & 0xffu);
        count += 1ULL;
    }
    *out_size = count;
    return out;
}

// the data of ASCII85 decoded. Five digits give four bytes, z gives four zeros, and the mark ~ ends the data
static const unsigned char *filter_85(PdfDocument *document, const unsigned char *bytes, unsigned long long size,
                                      unsigned long long *out_size)
{
    // a z gives four bytes for one
    unsigned char *const out = pdf_taken(document, (size * 4ULL) + 4ULL);
    unsigned long long count = 0ULL;
    unsigned long long group = 0ULL;
    unsigned int digits = 0u;
    for (unsigned long long at = 0ULL; (out != EMBED_NULL) && (at < size) && (bytes[at] != '~'); at += 1ULL)
    {
        const unsigned int byte = bytes[at];
        if ((byte == 'z') && (digits == 0u))
        {
            memor.set(&(MemoriaCfg){.dst = out + count, .val = 0, .bytes = 4u});
            count += 4ULL;
            continue;
        }
        if ((byte < '!') || (byte > 'u'))
        {
            continue;
        }
        group = (group * 85ULL) + (byte - '!');
        digits += 1u;
        if (digits == 5u)
        {
            for (unsigned int one = 0u; one < 4u; one += 1u)
            {
                out[count + one] = (unsigned char)((group >> (24u - (8u * one))) & 0xffULL);
            }
            count += 4ULL;
            group = 0ULL;
            digits = 0u;
        }
    }
    if ((out != EMBED_NULL) && (digits > 1u))
    {
        // a last group of n digits gives n - 1 bytes, with the highest digit for each that is not there
        for (unsigned int one = digits; one < 5u; one += 1u)
        {
            group = (group * 85ULL) + 84ULL;
        }
        for (unsigned int one = 0u; one < (digits - 1u); one += 1u)
        {
            out[count + one] = (unsigned char)((group >> (24u - (8u * one))) & 0xffULL);
        }
        count += digits - 1u;
    }
    *out_size = count;
    return out;
}

// the runs of RunLength put into `out`, counted alone where it is EMBED_NULL
static unsigned long long filter_runs(const unsigned char *bytes, unsigned long long size, unsigned char *out)
{
    unsigned long long count = 0ULL;
    unsigned long long at = 0ULL;
    while ((at < size) && (bytes[at] != 128u))
    {
        const unsigned int length = bytes[at];
        at += 1ULL;
        if (length < 128u)
        {
            const unsigned long long plain =
                ((size - at) < (length + 1ULL)) ? (size - at) : (unsigned long long)length + 1ULL;
            if (out != EMBED_NULL)
            {
                memor.cpy(&(MemoriaCfg){.dst = out + count, .src = bytes + at, .bytes = plain});
            }
            at += plain;
            count += plain;
        }
        else if (at < size)
        {
            if (out != EMBED_NULL)
            {
                memor.set(&(MemoriaCfg){.dst = out + count, .val = bytes[at], .bytes = 257u - length});
            }
            at += 1ULL;
            count += 257u - length;
        }
    }
    return count;
}

// ---- the predictors ----

// the value that Paeth's filter predicts from the byte `left`, the byte `above` and the byte `corner` above the left
static unsigned int filter_paeth(unsigned int left, unsigned int above, unsigned int corner)
{
    // the bytes are far inside what an int represents
    const int estimate = ((int)left + (int)above) - (int)corner;
    const int to_left = (estimate > (int)left) ? (estimate - (int)left) : ((int)left - estimate);
    const int to_above = (estimate > (int)above) ? (estimate - (int)above) : ((int)above - estimate);
    const int to_corner = (estimate > (int)corner) ? (estimate - (int)corner) : ((int)corner - estimate);
    if ((to_left <= to_above) && (to_left <= to_corner))
    {
        return left;
    }
    return (to_above <= to_corner) ? above : corner;
}

// The predictor that `options` names taken off the `size` bytes of `bytes`. The filters of PNG start each row with
// their number. The filter of TIFF adds the sample before, at 8 bits a sample
static const unsigned char *filter_predicted(PdfDocument *document, PdfValue options, const unsigned char *bytes,
                                             unsigned long long size, unsigned long long *out_size)
{
    const long long predictor = pdf_whole(pdf_key(document, options, "Predictor"), 1LL);
    *out_size = size;
    if (predictor < 2LL)
    {
        return bytes;
    }
    const long long colors = pdf_whole(pdf_key(document, options, "Colors"), 1LL);
    const long long depth = pdf_whole(pdf_key(document, options, "BitsPerComponent"), 8LL);
    const long long columns = pdf_whole(pdf_key(document, options, "Columns"), 1LL);
    if ((colors < 1LL) || (colors > 32LL) || (depth < 1LL) || (depth > 16LL) || (columns < 1LL) ||
        (columns > (1LL << 26u)))
    {
        return EMBED_NULL;
    }
    // the bounds keep each count inside 63 bits
    const unsigned long long stride = (unsigned long long)(((colors * depth * columns) + 7LL) / 8LL);
    const unsigned long long step = (unsigned long long)(((colors * depth) + 7LL) / 8LL);
    const unsigned long long row_bytes = stride + ((predictor >= 10LL) ? 1ULL : 0ULL);
    const unsigned long long rows = (size + row_bytes - 1ULL) / row_bytes;
    unsigned char *const out = pdf_taken(document, rows * stride);
    if (out == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = rows * stride});
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        const unsigned char *from = bytes + (row * row_bytes);
        unsigned long long left = size - (row * row_bytes);
        const unsigned int filter = (predictor >= 10LL) ? from[0] : 1u;
        from += (predictor >= 10LL) ? 1 : 0;
        left -= (predictor >= 10LL) ? 1ULL : 0ULL;
        left = (left < stride) ? left : stride;
        unsigned char *const to = out + (row * stride);
        const unsigned char *const above = (row > 0ULL) ? to - stride : EMBED_NULL;
        // the filter of TIFF at another depth passes the row as it is
        const int plain = (predictor < 10LL) && (depth != 8LL);
        for (unsigned long long at = 0ULL; at < left; at += 1ULL)
        {
            const unsigned int before = (at >= step) ? to[at - step] : 0u;
            const unsigned int over = (above != EMBED_NULL) ? above[at] : 0u;
            const unsigned int corner = ((above != EMBED_NULL) && (at >= step)) ? above[at - step] : 0u;
            unsigned int predicted = 0u;
            predicted = (filter == 1u) ? before : predicted;
            predicted = (filter == 2u) ? over : predicted;
            predicted = (filter == 3u) ? (before + over) / 2u : predicted;
            predicted = (filter == 4u) ? filter_paeth(before, over, corner) : predicted;
            // the sum keeps its low byte
            to[at] = (unsigned char)((from[at] + (plain ? 0u : predicted)) & 0xffu);
        }
    }
    *out_size = rows * stride;
    return out;
}

// ---- the streams ----

// the value of the key `key` of `dictionary`, or of its short form `brief` in an image inside a content
static PdfValue filter_key(PdfDocument *document, PdfValue dictionary, const char *key, const char *brief)
{
    const PdfValue value = pdf_key(document, dictionary, key);
    return (value.bytes != EMBED_NULL) ? value : pdf_key(document, dictionary, brief);
}

unsigned int pdf_decoded(PdfDocument *document, PdfValue dictionary, const unsigned char *bytes,
                         unsigned long long size, const unsigned char **out, unsigned long long *out_size)
{
    const PdfValue filters = filter_key(document, dictionary, "Filter", "F");
    const PdfValue options = filter_key(document, dictionary, "DecodeParms", "DP");
    const int several = pdf_kind(filters) == PDF_TOKEN_ARRAY;
    const unsigned int count = several ? pdf_count(filters) : ((filters.bytes != EMBED_NULL) ? 1u : 0u);
    *out = bytes;
    *out_size = size;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const PdfValue filter = several ? pdf_item(document, filters, at) : filters;
        const PdfValue option = (pdf_kind(options) == PDF_TOKEN_ARRAY) ? pdf_item(document, options, at) : options;
        const int flate = pdf_named(filter, "FlateDecode") || pdf_named(filter, "Fl");
        const int lzw = pdf_named(filter, "LZWDecode") || pdf_named(filter, "LZW");
        unsigned long long made = 0ULL;
        if (flate || lzw)
        {
            const int early = pdf_whole(pdf_key(document, option, "EarlyChange"), 1LL) != 0LL;
            *out = flate ? filter_flate(document, *out, *out_size, &made)
                         : filter_lzw(document, *out, *out_size, early, &made);
            *out = (*out != EMBED_NULL) ? filter_predicted(document, option, *out, made, &made) : EMBED_NULL;
        }
        else if (pdf_named(filter, "ASCIIHexDecode") || pdf_named(filter, "AHx"))
        {
            *out = filter_hex(document, *out, *out_size, &made);
        }
        else if (pdf_named(filter, "ASCII85Decode") || pdf_named(filter, "A85"))
        {
            *out = filter_85(document, *out, *out_size, &made);
        }
        else if (pdf_named(filter, "RunLengthDecode") || pdf_named(filter, "RL"))
        {
            const unsigned long long room = filter_runs(*out, *out_size, EMBED_NULL);
            unsigned char *const run = (room <= FILTER_MOST) ? pdf_taken(document, room) : EMBED_NULL;
            made = (run != EMBED_NULL) ? filter_runs(*out, *out_size, run) : 0ULL;
            *out = run;
        }
        else if (pdf_named(filter, "CCITTFaxDecode") || pdf_named(filter, "CCF"))
        {
            *out = pdf_fax(document, option, *out, *out_size, &made);
        }
        else if (pdf_named(filter, "Crypt"))
        {
            made = *out_size;
        }
        else
        {
            return (pdf_named(filter, "DCTDecode") || pdf_named(filter, "DCT")) ? PDF_STREAM_JPEG : PDF_STREAM_OTHER;
        }
        if (*out == EMBED_NULL)
        {
            *out_size = 0ULL;
            return PDF_STREAM_NONE;
        }
        *out_size = made;
    }
    return PDF_STREAM_BYTES;
}

int pdf_stream_found(PdfDocument *document, PdfValue value, const unsigned char **out, unsigned long long *size)
{
    *out = EMBED_NULL;
    *size = 0ULL;
    // a stream stands in the file itself, after its dictionary
    if ((value.bytes != document->bytes) || (pdf_kind(value) != PDF_TOKEN_DICTIONARY))
    {
        return 0;
    }
    PdfValue cursor = {document->bytes, value.end, document->size};
    PdfValue word;
    if ((pdf_token(&cursor, 0, &word) != PDF_TOKEN_WORD) || !pdf_worded(word, "stream"))
    {
        return 0;
    }
    unsigned long long from = word.end;
    from += ((from < document->size) && (document->bytes[from] == '\r')) ? 1ULL : 0ULL;
    from += ((from < document->size) && (document->bytes[from] == '\n')) ? 1ULL : 0ULL;
    const long long length = pdf_whole(pdf_key(document, value, "Length"), -1LL);
    unsigned long long end = document->size;
    int whole = 0;
    if ((length >= 0LL) && ((unsigned long long)length <= (document->size - from)))
    {
        end = from + (unsigned long long)length;
        PdfValue after = {document->bytes, end, document->size};
        whole = (pdf_token(&after, 0, &word) == PDF_TOKEN_WORD) && pdf_worded(word, "endstream");
    }
    // a length that does not lead to the end of the stream gives way to the word that ends it
    end = whole ? end : pdf_found(document->bytes, from, document->size, "endstream");
    *out = document->bytes + from;
    *size = end - from;
    return 1;
}

unsigned int pdf_stream(PdfDocument *document, PdfValue value, const unsigned char **out, unsigned long long *size)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long stored = 0ULL;
    if (!pdf_stream_found(document, value, &bytes, &stored))
    {
        *out = EMBED_NULL;
        *size = 0ULL;
        return PDF_STREAM_NONE;
    }
    return pdf_decoded(document, value, bytes, stored, out, size);
}

int pdf_page_content(PdfDocument *document, const PdfPage *page, const unsigned char **bytes, unsigned long long *size)
{
    const PdfValue contents = pdf_key(document, page->dictionary, "Contents");
    if (pdf_kind(contents) != PDF_TOKEN_ARRAY)
    {
        return pdf_stream(document, contents, bytes, size) == PDF_STREAM_BYTES;
    }
    const unsigned int count = pdf_count(contents);
    unsigned long long whole = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int cells = document->cells;
        const unsigned char *part = EMBED_NULL;
        unsigned long long part_size = 0ULL;
        (void)pdf_stream(document, pdf_item(document, contents, at), &part, &part_size);
        whole += part_size + 1ULL;
        pdf_let(document, cells);
    }
    unsigned char *const joined = pdf_taken(document, whole);
    unsigned long long put = 0ULL;
    if (joined == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int cells = document->cells;
        const unsigned char *part = EMBED_NULL;
        unsigned long long part_size = 0ULL;
        (void)pdf_stream(document, pdf_item(document, contents, at), &part, &part_size);
        if ((part != EMBED_NULL) && ((put + part_size + 1ULL) <= whole))
        {
            memor.cpy(&(MemoriaCfg){.dst = joined + put, .src = part, .bytes = part_size});
            put += part_size;
            joined[put] = ' ';
            put += 1ULL;
        }
        pdf_let(document, cells);
    }
    *bytes = joined;
    *size = put;
    return 1;
}
