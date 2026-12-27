// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_places.c: where the objects of a PDF file are, and its pages. The cross references of the file give the place of
// each object, from the newest section back through each /Prev. A file whose cross references do not read takes a scan
// of its text, which gives the last object of each number. An object stream decodes at its first use, and its text
// stays to the end of the document
#include "pdf_internal.h"

// the most objects of a file, and the most sections of its cross references
#define PLACES_MOST (1u << 23u)
#define PLACES_SECTIONS 1024u
// the last bytes of a file that hold the place of its cross references
#define PLACES_TAIL 2048ULL

void *pdf_taken(PdfDocument *document, unsigned long long bytes)
{
    void *const cell = (document->cells < PDF_CELLS)
                           ? g_platform_guard->temporary_buf_alloc((bytes != 0ULL) ? bytes : 1ULL, document->owner)
                           : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        document->short_of_cells = 1;
        return EMBED_NULL;
    }
    document->cell[document->cells] = cell;
    document->cells += 1u;
    return cell;
}

void pdf_let(PdfDocument *document, unsigned int cells)
{
    const unsigned int least = (cells > document->kept) ? cells : document->kept;
    while (document->cells > least)
    {
        document->cells -= 1u;
        g_platform_guard->buf_release(document->cell[document->cells], document->owner);
    }
}

void pdf_stays(PdfDocument *document)
{
    document->kept = document->cells;
}

// ---- the dictionaries and the arrays ----

PdfValue pdf_walk(PdfValue list)
{
    const unsigned int kind = pdf_kind(list);
    PdfValue token;
    PdfValue cursor = list;
    if ((kind != PDF_TOKEN_DICTIONARY) && (kind != PDF_TOKEN_ARRAY))
    {
        return (PdfValue){0};
    }
    (void)pdf_token(&cursor, 0, &token);
    return cursor;
}

int pdf_pair_next(PdfValue *cursor, PdfValue *key, PdfValue *value)
{
    if ((cursor->bytes == EMBED_NULL) || (pdf_value_next(cursor, 1, key) != PDF_TOKEN_NAME))
    {
        return 0;
    }
    const unsigned int kind = pdf_value_next(cursor, 1, value);
    return (kind != PDF_TOKEN_END) && (kind != PDF_TOKEN_DICTIONARY_END);
}

PdfValue pdf_key_raw(PdfDocument *document, PdfValue dictionary, const char *key)
{
    PdfValue cursor = pdf_walk(pdf_resolved(document, dictionary));
    PdfValue name;
    PdfValue value;
    while (pdf_pair_next(&cursor, &name, &value))
    {
        if (pdf_named(name, key))
        {
            return value;
        }
    }
    return (PdfValue){0};
}

PdfValue pdf_key(PdfDocument *document, PdfValue dictionary, const char *key)
{
    return pdf_resolved(document, pdf_key_raw(document, dictionary, key));
}

PdfValue pdf_item(PdfDocument *document, PdfValue array, unsigned int at)
{
    PdfValue cursor = pdf_walk(array);
    PdfValue value;
    for (unsigned int passed = 0u; cursor.bytes != EMBED_NULL; passed += 1u)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            break;
        }
        if (passed == at)
        {
            return pdf_resolved(document, value);
        }
    }
    return (PdfValue){0};
}

unsigned int pdf_count(PdfValue array)
{
    PdfValue cursor = pdf_walk(array);
    PdfValue value;
    unsigned int count = 0u;
    while (cursor.bytes != EMBED_NULL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            break;
        }
        count += 1u;
    }
    return count;
}

unsigned int pdf_numbers(PdfDocument *document, PdfValue array, float *out, unsigned int capacity)
{
    PdfValue cursor = pdf_walk(pdf_resolved(document, array));
    PdfValue value;
    unsigned int count = 0u;
    while ((cursor.bytes != EMBED_NULL) && (count < capacity))
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            break;
        }
        out[count] = pdf_number((kind == PDF_TOKEN_REFERENCE) ? pdf_resolved(document, value) : value, 0.0f);
        count += 1u;
    }
    return count;
}

// ---- the objects ----

// The value of the object at `offset` of the file, past its two numbers and the word obj. Its number goes into
// `number_out`. No value where no object is there
static PdfValue place_object(const PdfDocument *document, unsigned long long offset, unsigned int *number_out)
{
    PdfValue cursor = {document->bytes, offset, document->size};
    PdfValue number;
    PdfValue token;
    PdfValue value = {0};
    if ((offset >= document->size) || (pdf_token(&cursor, 0, &number) != PDF_TOKEN_NUMBER) ||
        (pdf_token(&cursor, 0, &token) != PDF_TOKEN_NUMBER) || (pdf_token(&cursor, 0, &token) != PDF_TOKEN_WORD))
    {
        return (PdfValue){0};
    }
    // the word obj can stand right before the value's first letter
    if (((token.end - token.at) < 3ULL) ||
        (memor.cmp(&(MemoriaCfg){.src = token.bytes + token.at, .other = "obj", .bytes = 3u}) != 0))
    {
        return (PdfValue){0};
    }
    cursor.at = token.at + 3ULL;
    const long long read = pdf_whole(number, -1LL);
    // a number past the bound is no object of a file that reads
    *number_out = ((read >= 0LL) && (read < (long long)PLACES_MOST)) ? (unsigned int)read : PLACES_MOST;
    (void)pdf_value_next(&cursor, 1, &value);
    return value;
}

// the text of the object stream `stream`, decoded at its first use, into `place` of it. 1, or 0 where it does not read
static int place_unpacked(PdfDocument *document, PdfPlace *place, PdfValue stream)
{
    if (place->packed != EMBED_NULL)
    {
        return 1;
    }
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (pdf_stream(document, stream, &bytes, &size) != PDF_STREAM_BYTES)
    {
        return 0;
    }
    pdf_stays(document);
    place->packed = bytes;
    place->packed_size = size;
    return 1;
}

// The object `number`, or the entry `entry` of the object stream `stream` where a cross reference puts it there
static PdfValue place_value(PdfDocument *document, unsigned int number)
{
    if (number >= document->places)
    {
        return (PdfValue){0};
    }
    const PdfPlace *const place = &document->place[number];
    unsigned int found = 0u;
    if (place->kind == PDF_PLACE_FILE)
    {
        const PdfValue value = place_object(document, place->offset, &found);
        return (found == number) ? value : (PdfValue){0};
    }
    if ((place->kind != PDF_PLACE_PACKED) || (place->stream >= document->places) ||
        (document->place[place->stream].kind != PDF_PLACE_FILE))
    {
        return (PdfValue){0};
    }
    PdfPlace *const stream = &document->place[place->stream];
    const PdfValue dictionary = place_object(document, stream->offset, &found);
    if ((dictionary.bytes == EMBED_NULL) || !place_unpacked(document, stream, dictionary))
    {
        return (PdfValue){0};
    }
    // The text starts with a number and a place for each entry. The entry of the cross reference is only a hint in
    // files that are not exact, thus the number has to match
    const long long count = pdf_whole(pdf_key(document, dictionary, "N"), 0LL);
    const long long first = pdf_whole(pdf_key(document, dictionary, "First"), 0LL);
    PdfValue cursor = {stream->packed, 0ULL, stream->packed_size};
    for (long long at = 0LL; at < count; at += 1LL)
    {
        PdfValue one;
        PdfValue offset;
        if ((pdf_token(&cursor, 0, &one) != PDF_TOKEN_NUMBER) || (pdf_token(&cursor, 0, &offset) != PDF_TOKEN_NUMBER))
        {
            break;
        }
        const long long start = first + pdf_whole(offset, 0LL);
        if ((pdf_whole(one, -1LL) == (long long)number) && (start >= 0LL) &&
            ((unsigned long long)start < stream->packed_size))
        {
            PdfValue inside = {stream->packed, (unsigned long long)start, stream->packed_size};
            PdfValue value;
            (void)pdf_value_next(&inside, 1, &value);
            return value;
        }
    }
    return (PdfValue){0};
}

PdfValue pdf_object(PdfDocument *document, unsigned int number)
{
    return (number < document->places) ? place_value(document, number) : (PdfValue){0};
}

PdfValue pdf_resolved(PdfDocument *document, PdfValue value)
{
    unsigned int depth = 0u;
    while ((value.bytes != EMBED_NULL) && (value.at < value.end) && (value.bytes[value.end - 1ULL] == 'R') &&
           (pdf_kind(value) == PDF_TOKEN_REFERENCE))
    {
        const long long number = pdf_whole(value, -1LL);
        if ((depth >= PDF_DEPTH) || (document->resolving >= PDF_DEPTH) || (number < 0LL) ||
            (number >= (long long)document->places))
        {
            return (PdfValue){0};
        }
        document->resolving += 1u;
        // the bound keeps the number inside an unsigned int
        value = place_value(document, (unsigned int)number);
        document->resolving -= 1u;
        depth += 1u;
    }
    return value;
}

// ---- the cross references ----

// The table of the places taken for `count` objects, each free. 1, or 0 where the pool cannot meet it
static int places_taken(PdfDocument *document, unsigned long long count)
{
    if ((count == 0ULL) || (count > PLACES_MOST))
    {
        return 0;
    }
    document->place = pdf_taken(document, count * EMBED_SIZEOF(PdfPlace));
    if (document->place == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = document->place, .val = 0, .bytes = count * EMBED_SIZEOF(PdfPlace)});
    // the bound keeps the count inside an unsigned int
    document->places = (unsigned int)count;
    return 1;
}

// The object `number` at the place `made`, where no newer section gave it one. `known` marks those that have one
static void place_put(PdfDocument *document, unsigned char *known, unsigned long long number, PdfPlace made)
{
    if ((number < document->places) && (known[number] == 0u))
    {
        known[number] = 1u;
        document->place[number] = made;
    }
}

// the rows of a table of cross references from `cursor`, and its trailer into `trailer`. 1, or 0 where it does not read
static int places_table(PdfDocument *document, unsigned char *known, PdfValue cursor, PdfValue *trailer)
{
    PdfValue token;
    for (;;)
    {
        const unsigned int kind = pdf_token(&cursor, 0, &token);
        if ((kind == PDF_TOKEN_WORD) && pdf_worded(token, "trailer"))
        {
            return pdf_value_next(&cursor, 1, trailer) == PDF_TOKEN_DICTIONARY;
        }
        PdfValue count;
        if ((kind != PDF_TOKEN_NUMBER) || (pdf_token(&cursor, 0, &count) != PDF_TOKEN_NUMBER))
        {
            return 0;
        }
        const long long first = pdf_whole(token, -1LL);
        const long long rows = pdf_whole(count, -1LL);
        if ((first < 0LL) || (rows < 0LL))
        {
            return 0;
        }
        for (long long row = 0LL; row < rows; row += 1LL)
        {
            PdfValue offset;
            PdfValue age;
            PdfValue use;
            if ((pdf_token(&cursor, 0, &offset) != PDF_TOKEN_NUMBER) ||
                (pdf_token(&cursor, 0, &age) != PDF_TOKEN_NUMBER) || (pdf_token(&cursor, 0, &use) != PDF_TOKEN_WORD))
            {
                return 0;
            }
            // neither number is negative
            place_put(document, known, (unsigned long long)(first + row),
                      (PdfPlace){.offset = (unsigned long long)pdf_whole(offset, 0LL),
                                 .kind = pdf_worded(use, "n") ? PDF_PLACE_FILE : PDF_PLACE_FREE});
        }
    }
}

// the big-endian number of `width` bytes at `bytes`, `otherwise` where it has none
static unsigned long long place_field(const unsigned char *bytes, unsigned int width, unsigned long long otherwise)
{
    unsigned long long value = (width == 0u) ? otherwise : 0ULL;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        value = (value << 8u) | bytes[at];
    }
    return value;
}

// the rows of the stream of cross references `stream`. 1, or 0 where it does not read
static int places_stream(PdfDocument *document, unsigned char *known, PdfValue stream)
{
    float widths[3] = {0.0f};
    const unsigned int fields = pdf_numbers(document, pdf_key(document, stream, "W"), widths, 3u);
    unsigned int width[3];
    for (unsigned int field = 0u; field < 3u; field += 1u)
    {
        if ((fields != 3u) || (widths[field] < 0.0f) || (widths[field] > 8.0f))
        {
            return 0;
        }
        width[field] = (unsigned int)widths[field];
    }
    const unsigned int stride = width[0] + width[1] + width[2];
    const unsigned int cells = document->cells;
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if ((stride == 0u) || (pdf_stream(document, stream, &bytes, &size) != PDF_STREAM_BYTES))
    {
        return 0;
    }
    const PdfValue index = pdf_key(document, stream, "Index");
    const unsigned int pairs = (index.bytes != EMBED_NULL) ? pdf_count(index) / 2u : 1u;
    unsigned long long at = 0ULL;
    for (unsigned int pair = 0u; pair < pairs; pair += 1u)
    {
        const long long first =
            (index.bytes != EMBED_NULL) ? pdf_whole(pdf_item(document, index, 2u * pair), 0LL) : 0LL;
        const long long rows = (index.bytes != EMBED_NULL) ? pdf_whole(pdf_item(document, index, (2u * pair) + 1u), 0LL)
                                                           : pdf_whole(pdf_key(document, stream, "Size"), 0LL);
        for (long long row = 0LL; (row < rows) && ((at + stride) <= size); row += 1LL)
        {
            const unsigned char *const field = bytes + at;
            const unsigned long long kind = place_field(field, width[0], 1ULL);
            const unsigned long long second = place_field(field + width[0], width[1], 0ULL);
            const unsigned long long third = place_field(field + width[0] + width[1], width[2], 0ULL);
            PdfPlace made = {.kind = PDF_PLACE_FREE};
            if (kind == 1ULL)
            {
                made = (PdfPlace){.offset = second, .kind = PDF_PLACE_FILE};
            }
            else if ((kind == 2ULL) && (second < PLACES_MOST))
            {
                // the bound keeps the stream's number, and an entry is below the count of its stream
                made =
                    (PdfPlace){.stream = (unsigned int)second, .entry = (unsigned int)third, .kind = PDF_PLACE_PACKED};
            }
            // a first number is not negative in a file that reads, and one that is falls past the places
            place_put(document, known, (unsigned long long)(first + row), made);
            at += stride;
        }
    }
    pdf_let(document, cells);
    return 1;
}

// The section of cross references at `offset` read, and its trailer into `trailer`. 1, or 0 where it does not read
static int places_section(PdfDocument *document, unsigned char *known, unsigned long long offset, PdfValue *trailer)
{
    PdfValue cursor = {document->bytes, offset, document->size};
    PdfValue token;
    if (offset >= document->size)
    {
        return 0;
    }
    if ((pdf_token(&cursor, 0, &token) == PDF_TOKEN_WORD) && pdf_worded(token, "xref"))
    {
        if (!places_table(document, known, cursor, trailer))
        {
            return 0;
        }
        // a file for both kinds of reader puts its packed objects in a stream beside the table
        const long long beside = pdf_whole(pdf_key(document, *trailer, "XRefStm"), -1LL);
        unsigned int number = 0u;
        const PdfValue stream =
            (beside >= 0LL) ? place_object(document, (unsigned long long)beside, &number) : (PdfValue){0};
        return (stream.bytes == EMBED_NULL) || places_stream(document, known, stream);
    }
    unsigned int number = 0u;
    *trailer = place_object(document, offset, &number);
    return (pdf_kind(*trailer) == PDF_TOKEN_DICTIONARY) && places_stream(document, known, *trailer);
}

// The dictionary of the trailer at `offset`, read alone for the count of the objects
static PdfValue places_trailer(const PdfDocument *document, unsigned long long offset)
{
    PdfValue cursor = {document->bytes, offset, document->size};
    PdfValue token;
    PdfValue trailer = {0};
    if ((offset < document->size) && (pdf_token(&cursor, 0, &token) == PDF_TOKEN_WORD) && pdf_worded(token, "xref"))
    {
        cursor.at = pdf_found(document->bytes, offset, document->size, "trailer") + 7ULL;
        cursor.at = (cursor.at < document->size) ? cursor.at : document->size;
        return (pdf_value_next(&cursor, 1, &trailer) == PDF_TOKEN_DICTIONARY) ? trailer : (PdfValue){0};
    }
    unsigned int number = 0u;
    return place_object(document, offset, &number);
}

// the places from the cross references of the file. 1, or 0 where they do not read
static int places_referenced(PdfDocument *document)
{
    const unsigned long long from = (document->size > PLACES_TAIL) ? document->size - PLACES_TAIL : 0ULL;
    unsigned long long last = document->size;
    for (unsigned long long at = pdf_found(document->bytes, from, document->size, "startxref"); at < document->size;
         at = pdf_found(document->bytes, at + 9ULL, document->size, "startxref"))
    {
        last = at;
    }
    if (last == document->size)
    {
        return 0;
    }
    PdfValue cursor = {document->bytes, last + 9ULL, document->size};
    PdfValue token;
    (void)pdf_token(&cursor, 0, &token);
    long long offset = pdf_whole(token, -1LL);
    if (offset < 0LL)
    {
        return 0;
    }
    const PdfValue newest = places_trailer(document, (unsigned long long)offset);
    const long long count = pdf_whole(pdf_key_raw(document, newest, "Size"), 0LL);
    if ((count <= 0LL) || !places_taken(document, (unsigned long long)count))
    {
        return 0;
    }
    const unsigned int cells = document->cells;
    unsigned char *const known = pdf_taken(document, document->places);
    if (known == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = known, .val = 0, .bytes = document->places});
    int read = 1;
    for (unsigned int section = 0u; read && (offset >= 0LL) && (section < PLACES_SECTIONS); section += 1u)
    {
        PdfValue trailer = {0};
        read = places_section(document, known, (unsigned long long)offset, &trailer);
        document->trailer = (section == 0u) ? trailer : document->trailer;
        const long long before = read ? pdf_whole(pdf_key_raw(document, trailer, "Prev"), -1LL) : -1LL;
        offset = (before == offset) ? -1LL : before;
    }
    pdf_let(document, cells);
    return read;
}

// The objects of the text of the file from `from`. The place of the next one goes into `offset_out`, and the place to
// go on from into `past_out`. 1, or 0 where there are no more
static int places_next(const PdfDocument *document, unsigned long long from, unsigned long long *offset_out,
                       unsigned long long *past_out)
{
    for (unsigned long long at = pdf_found(document->bytes, from, document->size, " obj"); at < document->size;
         at = pdf_found(document->bytes, at + 4ULL, document->size, " obj"))
    {
        // the two numbers before the word, each byte of them a step back
        unsigned long long start = at;
        unsigned int parts = 0u;
        while ((start > 0ULL) && (parts < 2u))
        {
            const unsigned long long end = start;
            while ((start > 0ULL) && (document->bytes[start - 1ULL] >= '0') && (document->bytes[start - 1ULL] <= '9'))
            {
                start -= 1ULL;
            }
            if (start == end)
            {
                break;
            }
            parts += 1u;
            if ((parts == 1u) && (start > 0ULL) && (document->bytes[start - 1ULL] == ' '))
            {
                start -= 1ULL;
            }
        }
        if (parts == 2u)
        {
            *offset_out = start;
            *past_out = at + 4ULL;
            return 1;
        }
    }
    return 0;
}

// the places from a scan of the text of the file, for one whose cross references do not read. 1, or 0 where it has none
static int places_scanned(PdfDocument *document)
{
    unsigned long long offset = 0ULL;
    unsigned long long past = 0ULL;
    unsigned int most = 0u;
    while (places_next(document, past, &offset, &past))
    {
        const long long number = pdf_whole((PdfValue){document->bytes, offset, document->size}, -1LL);
        // the bound keeps the number inside an unsigned int
        most = ((number > (long long)most) && (number < (long long)PLACES_MOST)) ? (unsigned int)number : most;
    }
    document->places = 0u;
    if (!places_taken(document, (unsigned long long)most + 1ULL))
    {
        return 0;
    }
    document->trailer = (PdfValue){0};
    past = 0ULL;
    while (places_next(document, past, &offset, &past))
    {
        const long long number = pdf_whole((PdfValue){document->bytes, offset, document->size}, -1LL);
        if ((number >= 0LL) && (number < (long long)document->places))
        {
            document->place[number] = (PdfPlace){.offset = offset, .kind = PDF_PLACE_FILE};
        }
    }
    const unsigned int objects = document->places;
    for (unsigned int number = 0u; number < objects; number += 1u)
    {
        if (document->place[number].kind != PDF_PLACE_FILE)
        {
            continue;
        }
        unsigned int found = 0u;
        const PdfValue value = place_object(document, document->place[number].offset, &found);
        const PdfValue type = pdf_key(document, value, "Type");
        if (pdf_named(type, "Catalog"))
        {
            // the root stands for the trailer, which pdf_pages takes either way
            document->trailer = value;
        }
        if (!pdf_named(type, "ObjStm") || !place_unpacked(document, &document->place[number], value))
        {
            continue;
        }
        const long long count = pdf_whole(pdf_key(document, value, "N"), 0LL);
        PdfValue cursor = {document->place[number].packed, 0ULL, document->place[number].packed_size};
        for (long long at = 0LL; at < count; at += 1LL)
        {
            PdfValue one;
            PdfValue place;
            if ((pdf_token(&cursor, 0, &one) != PDF_TOKEN_NUMBER) ||
                (pdf_token(&cursor, 0, &place) != PDF_TOKEN_NUMBER))
            {
                break;
            }
            const long long inside = pdf_whole(one, -1LL);
            if ((inside >= 0LL) && (inside < (long long)document->places) &&
                (document->place[inside].kind == PDF_PLACE_FREE))
            {
                // an entry is below the count of its stream
                document->place[inside] =
                    (PdfPlace){.stream = number, .entry = (unsigned int)at, .kind = PDF_PLACE_PACKED};
            }
        }
    }
    for (unsigned int number = 0u; (document->trailer.bytes == EMBED_NULL) && (number < objects); number += 1u)
    {
        const PdfValue value = place_value(document, number);
        document->trailer = pdf_named(pdf_key(document, value, "Type"), "Catalog") ? value : document->trailer;
    }
    return document->trailer.bytes != EMBED_NULL;
}

// the root of the document: the /Root of the trailer, or the trailer where a scan put the root there
static PdfValue places_root(PdfDocument *document)
{
    const PdfValue root = pdf_key(document, document->trailer, "Root");
    return (root.bytes != EMBED_NULL) ? root : document->trailer;
}

unsigned int pdf_opened(PdfDocument *document, const PdfCfg *args)
{
    *document = (PdfDocument){.bytes = args->bytes, .size = args->size, .owner = args->owner, .face = args->face};
    document->cell = g_platform_guard->temporary_buf_alloc(PDF_CELLS * EMBED_SIZEOF(void *), args->owner);
    if (document->cell == EMBED_NULL)
    {
        return PDF_NO_CELL;
    }
    const unsigned long long head = (args->size < 1024ULL) ? args->size : 1024ULL;
    if (pdf_found(args->bytes, 0ULL, head, "%PDF-") == head)
    {
        return PDF_UNREAD;
    }
    int read = places_referenced(document);
    pdf_stays(document);
    read = (read && (pdf_pages(document) != 0u)) || (places_scanned(document) && (pdf_pages(document) != 0u));
    pdf_stays(document);
    if (!read)
    {
        return document->short_of_cells ? PDF_NO_CELL : PDF_UNREAD;
    }
    return (pdf_key_raw(document, document->trailer, "Encrypt").bytes != EMBED_NULL) ? PDF_LOCKED : PDF_READ;
}

void pdf_closed(PdfDocument *document)
{
    document->kept = 0u;
    pdf_let(document, 0u);
    g_platform_guard->buf_release(document->cell, document->owner);
    document->cell = EMBED_NULL;
}

// ---- the pages ----

unsigned int pdf_pages(PdfDocument *document)
{
    const PdfValue pages = pdf_key(document, places_root(document), "Pages");
    const long long count = pdf_whole(pdf_key(document, pages, "Count"), 0LL);
    // the count of the pages is no more than that of the objects
    return ((count > 0LL) && (count <= (long long)document->places)) ? (unsigned int)count : 0u;
}

int pdf_page_found(PdfDocument *document, unsigned int at, PdfPage *page)
{
    PdfValue node = pdf_key(document, places_root(document), "Pages");
    PdfValue whole = {0};
    PdfValue cut = {0};
    PdfValue turn = {0};
    unsigned int left = at;
    *page = (PdfPage){0};
    for (unsigned int depth = 0u; depth < PDF_DEPTH; depth += 1u)
    {
        // a page takes its resources, its boxes and its turn from the nodes above it where it has none
        const PdfValue resources = pdf_key(document, node, "Resources");
        const PdfValue media = pdf_key(document, node, "MediaBox");
        const PdfValue crop = pdf_key(document, node, "CropBox");
        const PdfValue turned = pdf_key(document, node, "Rotate");
        page->resources = (resources.bytes != EMBED_NULL) ? resources : page->resources;
        whole = (media.bytes != EMBED_NULL) ? media : whole;
        cut = (crop.bytes != EMBED_NULL) ? crop : cut;
        turn = (turned.bytes != EMBED_NULL) ? turned : turn;
        const PdfValue kids = pdf_key(document, node, "Kids");
        if (kids.bytes == EMBED_NULL)
        {
            float side[4] = {0.0f, 0.0f, 612.0f, 792.0f};
            (void)pdf_numbers(document, (cut.bytes != EMBED_NULL) ? cut : whole, side, 4u);
            page->dictionary = node;
            page->box[0] = (side[0] < side[2]) ? side[0] : side[2];
            page->box[1] = (side[1] < side[3]) ? side[1] : side[3];
            page->box[2] = (side[0] < side[2]) ? side[2] : side[0];
            page->box[3] = (side[1] < side[3]) ? side[3] : side[1];
            const long long quarters = pdf_whole(turn, 0LL) / 90LL;
            // a turn is 0 to 3 quarters
            page->turn = (unsigned int)(((quarters % 4LL) + 4LL) % 4LL);
            return (node.bytes != EMBED_NULL) && (page->box[2] > page->box[0]) && (page->box[3] > page->box[1]);
        }
        PdfValue cursor = pdf_walk(kids);
        PdfValue kid;
        int found = 0;
        while (!found && (cursor.bytes != EMBED_NULL))
        {
            const unsigned int kind = pdf_value_next(&cursor, 1, &kid);
            if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
            {
                return 0;
            }
            const PdfValue below = pdf_resolved(document, kid);
            const int leaf = pdf_key_raw(document, below, "Kids").bytes == EMBED_NULL;
            const long long count = leaf ? 1LL : pdf_whole(pdf_key(document, below, "Count"), 0LL);
            if ((count > 0LL) && ((long long)left < count))
            {
                node = below;
                found = 1;
            }
            else
            {
                // the count is no more than the pages after this one
                left -= (count > 0LL) ? (unsigned int)count : 0u;
            }
        }
        if (!found)
        {
            return 0;
        }
    }
    return 0;
}
