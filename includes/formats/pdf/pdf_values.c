// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_values.c: the values of a PDF file read from its text, as section 7.2 and 7.3 of ISO 32000 give them. A value is
// a range of the text. Each question about it reads that range, and nothing of it goes into a cell
#include "pdf_internal.h"

#include "../../text/text.h"

// the bytes that end a name, a number or a word, with the zero byte apart, as no set of the text calls holds it
static const char s_ends[] = "()<>[]{}/% \t\r\n\f";

// the byte at `at` of `value`, 0 past its end
static unsigned int value_byte(const PdfValue *value, unsigned long long at)
{
    return (at < value->end) ? value->bytes[at] : 0u;
}

// the place past the blanks and the comments from the start of `cursor`
static unsigned long long value_blanks_end(const PdfValue *cursor)
{
    // the text calls take bytes as chars
    const char *const text = (const char *)(const void *)cursor->bytes;
    unsigned long long at = cursor->at;
    for (;;)
    {
        at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at, .size = cursor->end,
                        .set = " \t\r\n\f");
        if (at >= cursor->end)
        {
            return cursor->end;
        }
        if (cursor->bytes[at] == '%')
        {
            at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                            .size = cursor->end, .set = "\r\n");
        }
        else if (cursor->bytes[at] == 0u)
        {
            at += 1ULL;
        }
        else
        {
            return at;
        }
    }
}

// the place past the plain bytes of `value` from `at`: those of a name, a number or a word
static unsigned long long value_plain_end(const PdfValue *value, unsigned long long at)
{
    const unsigned long long end =
        EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)(const void *)value->bytes,
                   .at = at, .size = value->end, .set = s_ends);
    const unsigned char *const zero =
        (end > at) ? memor.chr(&(MemoriaCfg){.src = value->bytes + at, .val = 0, .bytes = end - at}) : EMBED_NULL;
    // the zero byte is inside the text
    return (zero != EMBED_NULL) ? (unsigned long long)(zero - value->bytes) : end;
}

// the place past the string whose bracket is at `at`. Brackets inside it nest, and a backslash takes the next byte
static unsigned long long value_string_end(const PdfValue *value, unsigned long long at)
{
    unsigned int depth = 0u;
    while (at < value->end)
    {
        at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                        .text = (const char *)(const void *)value->bytes, .at = at, .size = value->end, .set = "()\\");
        const unsigned int byte = value_byte(value, at);
        at += (byte == '\\') ? 2ULL : 1ULL;
        depth += (byte == '(') ? 1u : 0u;
        if (byte == ')')
        {
            depth -= 1u;
            if (depth == 0u)
            {
                return at;
            }
        }
    }
    return value->end;
}

// whether the bytes of `value` from `at` start a whole number of digits, whose end goes into `end_out`
static int value_digits(const PdfValue *value, unsigned long long at, unsigned long long *end_out)
{
    const unsigned long long end =
        EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)(const void *)value->bytes,
                   .at = at, .size = value->end, .set = "0123456789");
    *end_out = end;
    return (end > at) && (value_plain_end(value, at) == end);
}

unsigned int pdf_token(PdfValue *cursor, int references, PdfValue *token)
{
    unsigned long long at = (cursor->bytes != EMBED_NULL) ? value_blanks_end(cursor) : cursor->end;
    *token = (PdfValue){cursor->bytes, at, at};
    if (at >= cursor->end)
    {
        cursor->at = cursor->end;
        return PDF_TOKEN_END;
    }
    const unsigned int byte = cursor->bytes[at];
    const unsigned int next = value_byte(cursor, at + 1ULL);
    unsigned int kind = PDF_TOKEN_WORD;
    unsigned long long end = at + 1ULL;
    if (byte == '/')
    {
        kind = PDF_TOKEN_NAME;
        end = value_plain_end(cursor, at + 1ULL);
    }
    else if (byte == '(')
    {
        kind = PDF_TOKEN_STRING;
        end = value_string_end(cursor, at);
    }
    else if ((byte == '<') || (byte == '>'))
    {
        const int open = byte == '<';
        kind = open ? PDF_TOKEN_HEX : PDF_TOKEN_DICTIONARY_END;
        if (next == byte)
        {
            kind = open ? PDF_TOKEN_DICTIONARY : PDF_TOKEN_DICTIONARY_END;
            end = at + 2ULL;
        }
        else if (open)
        {
            end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                             .text = (const char *)(const void *)cursor->bytes, .at = at, .size = cursor->end,
                             .set = ">");
            end += (end < cursor->end) ? 1ULL : 0ULL;
        }
    }
    else if ((byte == '[') || (byte == ']'))
    {
        kind = (byte == '[') ? PDF_TOKEN_ARRAY : PDF_TOKEN_ARRAY_END;
    }
    else if ((byte != '{') && (byte != '}') && (byte != ')'))
    {
        end = value_plain_end(cursor, at);
        end = (end == at) ? at + 1ULL : end;
        const int digit = (byte >= '0') && (byte <= '9');
        kind = (digit || (byte == '-') || (byte == '+') || (byte == '.')) ? PDF_TOKEN_NUMBER : PDF_TOKEN_WORD;
        // a reference is two whole numbers and the word R
        unsigned long long number_end = 0ULL;
        if (references && digit && value_digits(cursor, at, &number_end))
        {
            PdfValue rest = {cursor->bytes, end, cursor->end};
            rest.at = value_blanks_end(&rest);
            if (value_digits(&rest, rest.at, &number_end))
            {
                rest.at = number_end;
                rest.at = value_blanks_end(&rest);
                if ((value_byte(&rest, rest.at) == 'R') && (value_plain_end(&rest, rest.at) == (rest.at + 1ULL)))
                {
                    kind = PDF_TOKEN_REFERENCE;
                    end = rest.at + 1ULL;
                }
            }
        }
    }
    token->end = end;
    cursor->at = end;
    return kind;
}

unsigned int pdf_value_next(PdfValue *cursor, int references, PdfValue *value)
{
    const unsigned int kind = pdf_token(cursor, references, value);
    if ((kind != PDF_TOKEN_ARRAY) && (kind != PDF_TOKEN_DICTIONARY))
    {
        return kind;
    }
    unsigned int depth = 1u;
    while (depth != 0u)
    {
        PdfValue token;
        const unsigned int inside = pdf_token(cursor, 0, &token);
        if (inside == PDF_TOKEN_END)
        {
            break;
        }
        depth += ((inside == PDF_TOKEN_ARRAY) || (inside == PDF_TOKEN_DICTIONARY)) ? 1u : 0u;
        depth -= ((inside == PDF_TOKEN_ARRAY_END) || (inside == PDF_TOKEN_DICTIONARY_END)) ? 1u : 0u;
    }
    value->end = cursor->at;
    return kind;
}

unsigned int pdf_kind(PdfValue value)
{
    PdfValue token;
    return pdf_token(&value, 1, &token);
}

// whether `value` holds the bytes of `text` alone after its first `skip`
static int value_reads(PdfValue value, unsigned long long skip, const char *text)
{
    if ((value.bytes == EMBED_NULL) || ((value.end - value.at) < skip))
    {
        return 0;
    }
    const unsigned long long length = value.end - value.at - skip;
    return (cellul.len(&(CatenaFinitaCfg){.src = text, .cap = length + 1ULL}) == length) &&
           (memor.cmp(&(MemoriaCfg){.src = value.bytes + value.at + skip, .other = text, .bytes = length}) == 0);
}

int pdf_named(PdfValue value, const char *name)
{
    return (value.bytes != EMBED_NULL) && (value.at < value.end) && (value.bytes[value.at] == '/') &&
           value_reads(value, 1ULL, name);
}

int pdf_worded(PdfValue value, const char *word)
{
    return value_reads(value, 0ULL, word);
}

float pdf_number(PdfValue value, float otherwise)
{
    if ((value.bytes == EMBED_NULL) || (value.at >= value.end))
    {
        return otherwise;
    }
    unsigned long long at = value.at;
    const unsigned int first = value.bytes[at];
    const int negative = first == '-';
    // each byte is a step of the number. A sign can stand more than once in files that are not exact
    while ((at < value.end) && ((value.bytes[at] == '-') || (value.bytes[at] == '+')))
    {
        at += 1ULL;
    }
    double number = 0.0;
    double place = 1.0;
    int pointed = 0;
    unsigned int digits = 0u;
    for (; at < value.end; at += 1ULL)
    {
        const unsigned int byte = value.bytes[at];
        if ((byte == '.') && !pointed)
        {
            pointed = 1;
            continue;
        }
        if ((byte < '0') || (byte > '9'))
        {
            break;
        }
        number = (number * 10.0) + (double)(byte - '0');
        place *= pointed ? 10.0 : 1.0;
        digits += 1u;
    }
    if (digits == 0u)
    {
        return otherwise;
    }
    number /= place;
    // a number of a page is far inside a float
    return (float)(negative ? -number : number);
}

long long pdf_whole(PdfValue value, long long otherwise)
{
    if ((value.bytes == EMBED_NULL) || (value.at >= value.end))
    {
        return otherwise;
    }
    const int negative = value.bytes[value.at] == '-';
    const unsigned long long from = value.at + ((negative || (value.bytes[value.at] == '+')) ? 1ULL : 0ULL);
    unsigned long long end = from;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = (const char *)(const void *)value.bytes, .at = from,
                   .size = value.end, .end = &end);
    if ((end == from) || (number > 0x7fffffffffffULL))
    {
        return otherwise;
    }
    // the bound keeps the number far inside 63 bits
    return negative ? -(long long)number : (long long)number;
}

// the value of a hex digit, 16 for any other byte
static unsigned int value_hex(unsigned int byte)
{
    if ((byte >= '0') && (byte <= '9'))
    {
        return byte - '0';
    }
    const unsigned int lower = byte | 0x20u;
    return ((lower >= 'a') && (lower <= 'f')) ? (lower - 'a') + 10u : 16u;
}

unsigned long long pdf_string(PdfValue value, unsigned char *out, unsigned long long capacity)
{
    unsigned long long count = 0ULL;
    if ((value.bytes == EMBED_NULL) || ((value.end - value.at) < 2ULL))
    {
        return 0ULL;
    }
    unsigned long long at = value.at + 1ULL;
    const unsigned long long end = value.end - 1ULL;
    if (value.bytes[value.at] == '<')
    {
        // each digit is half a byte, and an odd one at the end has a zero after it
        unsigned int half = 0u;
        unsigned int digits = 0u;
        for (; (at < end) && (count < capacity); at += 1ULL)
        {
            const unsigned int digit = value_hex(value.bytes[at]);
            if (digit > 15u)
            {
                continue;
            }
            half = (half << 4u) | digit;
            digits += 1u;
            if ((digits % 2u) == 0u)
            {
                out[count] = (unsigned char)(half & 0xffu);
                count += 1ULL;
            }
        }
        if (((digits % 2u) != 0u) && (count < capacity))
        {
            out[count] = (unsigned char)((half << 4u) & 0xffu);
            count += 1ULL;
        }
        return count;
    }
    while ((at < end) && (count < capacity))
    {
        // the bytes up to the next backslash go as they are
        const unsigned char *const mark =
            memor.chr(&(MemoriaCfg){.src = value.bytes + at, .val = '\\', .bytes = end - at});
        // the mark is inside the string
        unsigned long long plain = (mark != EMBED_NULL) ? (unsigned long long)(mark - (value.bytes + at)) : (end - at);
        plain = (plain > (capacity - count)) ? capacity - count : plain;
        memor.cpy(&(MemoriaCfg){.dst = out + count, .src = value.bytes + at, .bytes = plain});
        count += plain;
        at += plain;
        if ((mark == EMBED_NULL) || (count >= capacity) || ((at + 1ULL) >= end))
        {
            break;
        }
        const unsigned int byte = value.bytes[at + 1ULL];
        at += 2ULL;
        if ((byte >= '0') && (byte <= '7'))
        {
            // one to three digits of base eight
            unsigned int code = byte - '0';
            for (unsigned int digit = 0u;
                 (digit < 2u) && (at < end) && (value.bytes[at] >= '0') && (value.bytes[at] <= '7'); digit += 1u)
            {
                code = (code * 8u) + (value.bytes[at] - (unsigned int)'0');
                at += 1ULL;
            }
            out[count] = (unsigned char)(code & 0xffu);
            count += 1ULL;
            continue;
        }
        if ((byte == '\r') || (byte == '\n'))
        {
            // a line that goes on
            at += ((byte == '\r') && (at < end) && (value.bytes[at] == '\n')) ? 1ULL : 0ULL;
            continue;
        }
        static const char s_from[5] = {'n', 'r', 't', 'b', 'f'};
        static const char s_to[5] = {'\n', '\r', '\t', '\b', '\f'};
        const char *const known =
            memor.chr(&(MemoriaCfg){.src = s_from, .val = (int)byte, .bytes = EMBED_SIZEOF(s_from)});
        out[count] = (known != EMBED_NULL) ? (unsigned char)s_to[known - s_from] : (unsigned char)byte;
        count += 1ULL;
    }
    return count;
}

unsigned long long pdf_found(const unsigned char *bytes, unsigned long long at, unsigned long long size,
                             const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 64ULL});
    while ((at + length) <= size)
    {
        const unsigned char *const mark = memor.chr(
            &(MemoriaCfg){.src = bytes + at, .val = (unsigned char)text[0], .bytes = (size - at - length) + 1ULL});
        if (mark == EMBED_NULL)
        {
            return size;
        }
        // the mark is inside the bytes
        at = (unsigned long long)(mark - bytes);
        if (memor.cmp(&(MemoriaCfg){.src = mark, .other = text, .bytes = length}) == 0)
        {
            return at;
        }
        at += 1ULL;
    }
    return size;
}
