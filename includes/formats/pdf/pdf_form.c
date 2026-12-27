// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_form.c: a page copied as a form, for another PDF to hold. The form has the content of the page. Its matrix takes
// the box of the page to the unit square, as an image has it. Each object that the form reaches goes after it with a
// new number. The bytes of a stream go as they stand in the file, thus a font and an image stay exact
#include "pdf_internal.h"

// The copy of a page. It holds the document and the caller's request. `given` has the place of each object in the list
// `row`, counted from 1. It is 0 for an object that the form does not reach. The list grows as the copy goes along it
typedef struct
{
    PdfDocument *document;
    const PdfCfg *args;
    unsigned int *given;
    unsigned int *row;
    unsigned int rows;
} PdfCopy;

// `length` bytes of `bytes` put into the text of the copy
static void copy_bytes(const PdfCopy *copy, const unsigned char *bytes, unsigned long long length)
{
    if (copy->args->out != EMBED_NULL)
    {
        // the bytes of a file go in as they are, each a char of the text
        (void)mmgr_line_put_n(copy->args->out, (const char *)(const void *)bytes, length);
    }
}

static void copy_put(const PdfCopy *copy, const char *text)
{
    if (copy->args->out != EMBED_NULL)
    {
        mmgr_line_put(copy->args->out, text);
    }
}

static void copy_whole(const PdfCopy *copy, unsigned long long value)
{
    if (copy->args->out != EMBED_NULL)
    {
        mmgr_line_decimal(copy->args->out, value, 1u);
    }
}

// `value` with nine digits after its point
static void copy_number(const PdfCopy *copy, float value)
{
    // the box of a page and the sides of its matrix are far inside this count of parts
    const long long parts = (long long)((double)value * 1000000000.0);
    const unsigned long long size = (unsigned long long)((parts < 0LL) ? -parts : parts);
    copy_put(copy, (parts < 0LL) ? " -" : " ");
    copy_whole(copy, size / 1000000000ULL);
    copy_put(copy, ".");
    if (copy->args->out != EMBED_NULL)
    {
        mmgr_line_decimal(copy->args->out, size % 1000000000ULL, 9u);
    }
}

// The number that the object `number` of the document has in the copy, 0 where the document has none
static unsigned int copy_given(PdfCopy *copy, long long number)
{
    if ((number <= 0LL) || (number >= (long long)copy->document->places) ||
        (copy->document->place[number].kind == PDF_PLACE_FREE))
    {
        return 0u;
    }
    if (copy->given[number] == 0u)
    {
        // the bound keeps the number inside an unsigned int
        copy->row[copy->rows] = (unsigned int)number;
        copy->rows += 1u;
        copy->given[number] = copy->rows;
    }
    return copy->args->first + (copy->given[number] - 1u);
}

// the text of `value` with the new number in each of its references
static void copy_value(PdfCopy *copy, PdfValue value)
{
    PdfValue token;
    if (value.bytes == EMBED_NULL)
    {
        copy_put(copy, " null");
        return;
    }
    for (unsigned int kind = pdf_token(&value, 1, &token); kind != PDF_TOKEN_END; kind = pdf_token(&value, 1, &token))
    {
        copy_put(copy, " ");
        if (kind != PDF_TOKEN_REFERENCE)
        {
            copy_bytes(copy, token.bytes + token.at, token.end - token.at);
            continue;
        }
        const unsigned int number = copy_given(copy, pdf_whole(token, 0LL));
        if (number == 0u)
        {
            copy_put(copy, "null");
            continue;
        }
        copy_whole(copy, number);
        copy_put(copy, " 0 R");
    }
}

// the `size` bytes of `bytes` as the stream of the object that the copy puts now
static void copy_stream(const PdfCopy *copy, const unsigned char *bytes, unsigned long long size)
{
    copy_put(copy, "\nstream\n");
    copy_bytes(copy, bytes, size);
    copy_put(copy, "\nendstream");
}

// the object `number` begun in the text of the copy, which the caller notes
static void copy_begun(const PdfCopy *copy, unsigned int number)
{
    if (copy->args->out != EMBED_NULL)
    {
        copy->args->begun(copy->args->context, number);
    }
}

// one object of the document put, a value alone or a dictionary with its stream
static void copy_object(PdfCopy *copy, unsigned int number)
{
    PdfDocument *const document = copy->document;
    const PdfValue value = pdf_object(document, number);
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!pdf_stream_found(document, value, &bytes, &size))
    {
        copy_value(copy, value);
        return;
    }
    // the length goes in as a number, as that of the file can name one more object
    PdfValue cursor = pdf_walk(value);
    PdfValue key;
    PdfValue one;
    copy_put(copy, "<< /Length ");
    copy_whole(copy, size);
    while (pdf_pair_next(&cursor, &key, &one))
    {
        if (!pdf_named(key, "Length"))
        {
            copy_put(copy, " ");
            copy_bytes(copy, key.bytes + key.at, key.end - key.at);
            copy_value(copy, one);
        }
    }
    copy_put(copy, " >>");
    copy_stream(copy, bytes, size);
}

// the page `page` put as the form, with its resources. 1, or 0 where its content does not read
static int copy_page(PdfCopy *copy, const PdfPage *page)
{
    // the unit square turned as the page asks, with y up
    static const float s_turns[4][6] = {{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
                                        {0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f},
                                        {-1.0f, 0.0f, 0.0f, -1.0f, 1.0f, 1.0f},
                                        {0.0f, 1.0f, -1.0f, 0.0f, 1.0f, 0.0f}};
    const float wide = page->box[2] - page->box[0];
    const float tall = page->box[3] - page->box[1];
    const float unit[6] = {1.0f / wide, 0.0f, 0.0f, 1.0f / tall, -page->box[0] / wide, -page->box[1] / tall};
    float matrix[6];
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    PdfDocument *const document = copy->document;
    pdf_matrix_joined(unit, s_turns[page->turn], matrix);
    // a content of one stream goes as it stands, and that of more goes decoded
    const PdfValue contents = pdf_key(document, page->dictionary, "Contents");
    const int single = pdf_stream_found(document, contents, &bytes, &size);
    if (!single && !pdf_page_content(document, page, &bytes, &size))
    {
        return 0;
    }
    copy_begun(copy, copy->args->number);
    copy_put(copy, "<< /Type /XObject /Subtype /Form /BBox [");
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        copy_number(copy, page->box[side]);
    }
    copy_put(copy, " ] /Matrix [");
    for (unsigned int part = 0u; part < 6u; part += 1u)
    {
        copy_number(copy, matrix[part]);
    }
    copy_put(copy, " ] /Resources");
    copy_value(copy, page->resources);
    const PdfValue group = pdf_key_raw(document, page->dictionary, "Group");
    if (group.bytes != EMBED_NULL)
    {
        copy_put(copy, " /Group");
        copy_value(copy, group);
    }
    static const char *const s_keys[2] = {"Filter", "DecodeParms"};
    static const char *const s_puts[2] = {" /Filter", " /DecodeParms"};
    for (unsigned int key = 0u; single && (key < 2u); key += 1u)
    {
        const PdfValue value = pdf_key_raw(document, contents, s_keys[key]);
        if (value.bytes != EMBED_NULL)
        {
            copy_put(copy, s_puts[key]);
            copy_value(copy, value);
        }
    }
    copy_put(copy, " /Length ");
    copy_whole(copy, size);
    copy_put(copy, " >>");
    copy_stream(copy, bytes, size);
    copy_put(copy, "\nendobj\n");
    return 1;
}

unsigned int pdf_form(const PdfCfg *args)
{
    PdfDocument document;
    PdfPage page;
    unsigned int answer = pdf_opened(&document, args);
    if (document.cell == EMBED_NULL)
    {
        return answer;
    }
    answer = ((answer == PDF_READ) && !pdf_page_found(&document, args->page, &page)) ? PDF_NO_PAGE : answer;
    *args->objects = 0u;
    if (answer == PDF_READ)
    {
        const unsigned long long bytes = (unsigned long long)document.places * EMBED_SIZEOF(unsigned int);
        PdfCopy copy = {.document = &document, .args = args};
        copy.given = pdf_taken(&document, bytes);
        copy.row = pdf_taken(&document, bytes);
        pdf_stays(&document);
        if ((copy.given != EMBED_NULL) && (copy.row != EMBED_NULL))
        {
            memor.set(&(MemoriaCfg){.dst = copy.given, .val = 0, .bytes = bytes});
            answer = copy_page(&copy, &page) ? PDF_READ : PDF_UNREAD;
            for (unsigned int at = 0u; (answer == PDF_READ) && (at < copy.rows); at += 1u)
            {
                const unsigned int cells = document.cells;
                copy_begun(&copy, args->first + at);
                copy_object(&copy, copy.row[at]);
                copy_put(&copy, "\nendobj\n");
                pdf_let(&document, cells);
            }
            *args->objects = copy.rows;
        }
    }
    answer = ((answer == PDF_READ) && document.short_of_cells) ? PDF_NO_CELL : answer;
    pdf_closed(&document);
    return answer;
}
