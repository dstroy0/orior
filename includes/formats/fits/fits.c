// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fits.c: the units of a FITS file walked header by header, and the lattice of one read as little-endian elements.
// The lattice is an image, a row per group of random groups, or a table's rows of bytes. A unit with no data gives
// its header
#include "fits_internal.h"

unsigned int fits_multiply(unsigned long long left, unsigned long long right, unsigned long long *product)
{
    if ((left != 0ULL) && (right > (FITS_BYTES_LIMIT / left)))
    {
        return 0u;
    }
    *product = left * right;
    return 1u;
}

// the cards before the first card: one group, no scaling, and no axis beyond the first
static void fits_cards_begun(FitsCards *cards)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cards, .bytes = sizeof(*cards), .val = 0);
    cards->gcount = 1LL;
    cards->scale = 1LL;
    cards->rest = 1ULL;
}

// A keyword name starts at byte 1, and spaces fill it to 8 bytes (Sect. 4.1.2.1)
static unsigned int fits_named(const unsigned char *card, const char *name)
{
    unsigned int at = 0u;
    while ((at < 8u) && (name[at] != '\0'))
    {
        if (card[at] != (unsigned char)name[at])
        {
            return 0u;
        }
        at += 1u;
    }
    while ((at < 8u) && (card[at] == ' '))
    {
        at += 1u;
    }
    return (at == 8u) ? 1u : 0u;
}

static unsigned int fits_digit(unsigned char byte)
{
    return ((byte >= '0') && (byte <= '9')) ? 1u : 0u;
}

// The n of an indexed name such as NAXISn or TFORMn: one to three digits with no leading zero after the prefix
// (Sect. 4.1.2.1)
static unsigned int fits_indexed(const unsigned char *card, const char *prefix, long long *index)
{
    unsigned int at = 0u;
    while (prefix[at] != '\0')
    {
        if ((at >= 8u) || (card[at] != (unsigned char)prefix[at]))
        {
            return 0u;
        }
        at += 1u;
    }
    if ((at >= 8u) || !fits_digit(card[at]) || (card[at] == '0'))
    {
        return 0u;
    }
    long long number = 0LL;
    while ((at < 8u) && fits_digit(card[at]))
    {
        number = (number * 10LL) + (long long)(card[at] - '0');
        at += 1u;
    }
    while ((at < 8u) && (card[at] == ' '))
    {
        at += 1u;
    }
    if (at != 8u)
    {
        return 0u;
    }
    *index = number;
    return 1u;
}

// A value follows only where bytes 9 and 10 are "= " (Sect. 4.1.2.2)
static unsigned int fits_valued(const unsigned char *card)
{
    return ((card[8] == '=') && (card[9] == ' ')) ? 1u : 0u;
}

static unsigned int fits_value_start(const unsigned char *card)
{
    unsigned int at = 10u;
    while ((at < FITS_CARD) && (card[at] == ' '))
    {
        at += 1u;
    }
    return at;
}

// After a value come spaces, then a comment that starts with a slash, or nothing (Sect. 4.1.2.3)
static unsigned int fits_tail_clear(const unsigned char *card, unsigned int at)
{
    while ((at < FITS_CARD) && (card[at] == ' '))
    {
        at += 1u;
    }
    return ((at == FITS_CARD) || (card[at] == '/')) ? 1u : 0u;
}

// An integer value (Sect. 4.2.3)
static unsigned int fits_integer(const unsigned char *card, long long *value)
{
    unsigned int at = fits_value_start(card);
    unsigned int negative = 0u;
    if ((at < FITS_CARD) && ((card[at] == '-') || (card[at] == '+')))
    {
        negative = (card[at] == '-') ? 1u : 0u;
        at += 1u;
    }
    unsigned long long magnitude = 0ULL;
    unsigned int digits = 0u;
    while ((at < FITS_CARD) && fits_digit(card[at]))
    {
        if (magnitude > ((FITS_BYTES_LIMIT - 9ULL) / 10ULL))
        {
            return 0u;
        }
        magnitude = (magnitude * 10ULL) + (unsigned long long)(card[at] - '0');
        digits += 1u;
        at += 1u;
    }
    if ((digits == 0u) || !fits_tail_clear(card, at))
    {
        return 0u;
    }
    *value = (negative != 0u) ? -(long long)magnitude : (long long)magnitude;
    return 1u;
}

// A logical value, T or F (Sect. 4.2.2)
static unsigned int fits_logical(const unsigned char *card, unsigned int *value)
{
    const unsigned int at = fits_value_start(card);
    if ((at >= FITS_CARD) || ((card[at] != 'T') && (card[at] != 'F')) || !fits_tail_clear(card, at + 1u))
    {
        return 0u;
    }
    *value = (card[at] == 'T') ? 1u : 0u;
    return 1u;
}

// The text of a string value, its quotes and trailing spaces off, into `text` of `capacity` with its length. A pair
// of quotes inside stands for one (Sect. 4.2.1.1). 0 where the value is not a string or does not fit
static unsigned int fits_string_text(const unsigned char *card, char *text, unsigned int capacity,
                                     unsigned int *length)
{
    unsigned int at = fits_value_start(card);
    if ((at >= FITS_CARD) || (card[at] != '\''))
    {
        return 0u;
    }
    at += 1u;
    unsigned int count = 0u;
    unsigned int closed = 0u;
    while ((at < FITS_CARD) && (closed == 0u))
    {
        if (card[at] == '\'')
        {
            if (((at + 1u) < FITS_CARD) && (card[at + 1u] == '\''))
            {
                at += 1u;
            }
            else
            {
                closed = 1u;
                at += 1u;
                continue;
            }
        }
        if (count >= capacity)
        {
            return 0u;
        }
        text[count] = (char)card[at];
        count += 1u;
        at += 1u;
    }
    if ((closed == 0u) || !fits_tail_clear(card, at))
    {
        return 0u;
    }
    while ((count > 0u) && (text[count - 1u] == ' '))
    {
        count -= 1u;
    }
    *length = count;
    return 1u;
}

static char fits_upper(char letter)
{
    return ((letter >= 'a') && (letter <= 'z')) ? (char)(letter - ('a' - 'A')) : letter;
}

// 1 where a string value is `word`. `fold` 1 takes the letters in either case, as the standard reads the reserved
// column names and algorithm names (Sect. 10.1.3)
static unsigned int fits_string_is(const unsigned char *card, const char *word, unsigned int fold)
{
    char text[FITS_CARD];
    unsigned int length = 0u;
    if (!fits_string_text(card, text, sizeof(text), &length))
    {
        return 0u;
    }
    unsigned int at = 0u;
    while ((at < length) && (word[at] != '\0'))
    {
        const char have = (fold != 0u) ? fits_upper(text[at]) : text[at];
        if (have != word[at])
        {
            return 0u;
        }
        at += 1u;
    }
    return ((at == length) && (word[at] == '\0')) ? 1u : 0u;
}

// A real value (Sect. 4.2.4) that is an integer, as BZERO and BSCALE are for the elements the engine takes. Zeros at
// the end of the fraction stay out of the count, so that a long fixed form such as 3.276800000000000E+04 still fits.
// A value that is not an integer, or does not fit, gives 0
static unsigned int fits_whole(const unsigned char *card, long long *value)
{
    unsigned int at = fits_value_start(card);
    unsigned int negative = 0u;
    if ((at < FITS_CARD) && ((card[at] == '-') || (card[at] == '+')))
    {
        negative = (card[at] == '-') ? 1u : 0u;
        at += 1u;
    }
    unsigned long long magnitude = 0ULL;
    unsigned int digits = 0u;
    long long places = 0LL;
    unsigned int pending = 0u;
    unsigned int fraction = 0u;
    while ((at < FITS_CARD) && (fits_digit(card[at]) || ((card[at] == '.') && (fraction == 0u))))
    {
        if (card[at] == '.')
        {
            fraction = 1u;
            at += 1u;
            continue;
        }
        const unsigned long long digit = (unsigned long long)(card[at] - '0');
        digits += 1u;
        at += 1u;
        if ((fraction != 0u) && (digit == 0ULL))
        {
            pending += 1u;
            continue;
        }
        for (unsigned int zero = 0u; zero < (pending + 1u); zero += 1u)
        {
            if (magnitude > (FITS_BYTES_LIMIT / 10ULL))
            {
                return 0u;
            }
            magnitude *= 10ULL;
        }
        if (magnitude > (FITS_BYTES_LIMIT - digit))
        {
            return 0u;
        }
        magnitude += digit;
        places += (fraction != 0u) ? (long long)(pending + 1u) : 0LL;
        pending = 0u;
    }
    long long exponent = 0LL;
    if ((at < FITS_CARD) && ((card[at] == 'E') || (card[at] == 'D')))
    {
        at += 1u;
        unsigned int below = 0u;
        if ((at < FITS_CARD) && ((card[at] == '-') || (card[at] == '+')))
        {
            below = (card[at] == '-') ? 1u : 0u;
            at += 1u;
        }
        unsigned int exponent_digits = 0u;
        while ((at < FITS_CARD) && fits_digit(card[at]))
        {
            exponent = (exponent < 1000LL) ? ((exponent * 10LL) + (long long)(card[at] - '0')) : exponent;
            exponent_digits += 1u;
            at += 1u;
        }
        if (exponent_digits == 0u)
        {
            return 0u;
        }
        exponent = (below != 0u) ? -exponent : exponent;
    }
    if ((digits == 0u) || !fits_tail_clear(card, at))
    {
        return 0u;
    }
    for (long long power = exponent - places; (magnitude != 0ULL) && (power > 0LL); power -= 1LL)
    {
        if (magnitude > (FITS_BYTES_LIMIT / 10ULL))
        {
            return 0u;
        }
        magnitude *= 10ULL;
    }
    for (long long power = exponent - places; (magnitude != 0ULL) && (power < 0LL); power += 1LL)
    {
        if ((magnitude % 10ULL) != 0ULL)
        {
            return 0u;
        }
        magnitude /= 10ULL;
    }
    *value = (negative != 0u) ? -(long long)magnitude : (long long)magnitude;
    return 1u;
}

// A header holds only bytes 32 through 126 (Sect. 3.2)
static unsigned int fits_card_text(const unsigned char *card)
{
    unsigned int bad = 0u;
    for (unsigned int at = 0u; at < FITS_CARD; at += 1u)
    {
        bad |= ((card[at] < 32u) || (card[at] > 126u)) ? 1u : 0u;
    }
    return (bad == 0u) ? 1u : 0u;
}

// The first card names the unit: SIMPLE = T opens the primary, XTENSION every other (Sect. 4.4.1)
static unsigned int fits_first_card(const unsigned char *card, unsigned int primary, FitsCards *cards)
{
    unsigned int simple = 0u;
    if (primary != 0u)
    {
        cards->primary = 1u;
        cards->image = 1u;
        // SIMPLE = F says the file does not conform (Sect. 4.4.1.1). Its structure reads the same, and astropy
        // reads it. The reader takes it and keeps its word
        return (fits_named(card, "SIMPLE") && fits_valued(card) && fits_logical(card, &simple)) ? 1u : 0u;
    }
    if (!fits_named(card, "XTENSION") || !fits_valued(card))
    {
        return 0u;
    }
    cards->image = fits_string_is(card, "IMAGE", 0u);
    cards->table = fits_string_is(card, "BINTABLE", 0u);
    return 1u;
}

static unsigned int fits_axis_card(const unsigned char *card, long long axis, FitsCards *cards)
{
    long long size = 0LL;
    // NAXISn come in the order of n, once each, and only up to NAXIS (Sect. 4.4.1)
    if (!cards->has_naxis || (axis != (cards->axes_seen + 1LL)) || (axis > cards->naxis) ||
        !fits_integer(card, &size) || (size < 0LL))
    {
        return 0u;
    }
    cards->axes_seen = axis;
    if (axis <= (long long)ENGINE_ARRAY_RANK)
    {
        cards->sizes[axis - 1LL] = (unsigned long long)size;
    }
    if (axis == 1LL)
    {
        cards->first_size = (unsigned long long)size;
        return 1u;
    }
    if (!fits_multiply(cards->rest, (unsigned long long)size, &cards->rest))
    {
        cards->overflow = 1u;
    }
    return 1u;
}

// ZNAXISn, in the order of n up to ZNAXIS, each at least 1 (Sect. 10.1.1)
static unsigned int fits_zaxis_card(const unsigned char *card, long long axis, FitsCards *cards)
{
    long long size = 0LL;
    if (!cards->has_znaxis || (axis != (cards->zaxes_seen + 1LL)) || (axis > cards->znaxis) ||
        !fits_integer(card, &size) || (size < 1LL))
    {
        return 0u;
    }
    cards->zaxes_seen = axis;
    if (axis <= (long long)ENGINE_ARRAY_RANK)
    {
        cards->zsizes[axis - 1LL] = (unsigned long long)size;
    }
    return 1u;
}

// The bytes of one element of a column by its TFORMn letter (Table 18). A bit column counts bits; its bytes come
// from the repeat count. 0 for a letter the table does not know
static unsigned long long fits_column_bytes(char type)
{
    switch (type)
    {
    case 'L':
    case 'B':
    case 'A':
        return 1ULL;
    case 'I':
        return 2ULL;
    case 'J':
    case 'E':
        return 4ULL;
    case 'K':
    case 'D':
    case 'C':
    case 'P':
        return 8ULL;
    case 'M':
    case 'Q':
        return 16ULL;
    default:
        return 0ULL;
    }
}

// TFORMn: a repeat count, 1 where none, then the type letter; a P or Q column holds one descriptor or none (Sect.
// 7.3.1, 7.3.5). The cards must come in order because the column's start in the row is the sum of the columns
// before it
static unsigned int fits_form_card(const unsigned char *card, long long index, FitsCards *cards)
{
    char text[FITS_CARD];
    unsigned int length = 0u;
    if ((index < 1LL) || !fits_string_text(card, text, sizeof(text), &length))
    {
        return 0u;
    }
    if (index > (long long)FITS_COLUMNS_MAX)
    {
        cards->columns_over = 1u;
        return 1u;
    }
    FitsColumn *const column = &cards->columns[index - 1LL];
    if ((column->has_form != 0u) || ((index > 1LL) && (cards->columns[index - 2LL].has_form == 0u)))
    {
        return 0u;
    }
    unsigned int at = 0u;
    unsigned long long repeat = 0ULL;
    unsigned int digits = 0u;
    while ((at < length) && fits_digit((unsigned char)text[at]))
    {
        if (repeat > ((FITS_BYTES_LIMIT - 9ULL) / 10ULL))
        {
            return 0u;
        }
        repeat = (repeat * 10ULL) + (unsigned long long)(text[at] - '0');
        digits += 1u;
        at += 1u;
    }
    repeat = (digits == 0u) ? 1ULL : repeat;
    if (at >= length)
    {
        return 0u;
    }
    const char type = text[at];
    const unsigned long long each = fits_column_bytes(type);
    // a bit column, X, counts bits in its repeat and fills whole bytes (Table 18)
    if ((each == 0ULL) && (type != 'X'))
    {
        return 0u;
    }
    const unsigned int descriptor = (type == 'P') ? 4u : ((type == 'Q') ? 8u : 0u);
    if ((descriptor != 0u) && (repeat > 1ULL))
    {
        return 0u;
    }
    // a descriptor's form names the type of the array's elements after the P or Q, as 1PB(508) does
    const char array_type = ((descriptor != 0u) && ((at + 1u) < length)) ? text[at + 1u] : '\0';
    const unsigned long long array_bytes = (array_type != '\0') ? fits_column_bytes(array_type) : 0ULL;
    if ((descriptor != 0u) && ((array_bytes == 0ULL) || (array_type == 'P') || (array_type == 'Q')))
    {
        return 0u;
    }
    unsigned long long bytes = 0ULL;
    if (type == 'X')
    {
        bytes = (repeat + 7ULL) / 8ULL;
    }
    else if (!fits_multiply(repeat, each, &bytes))
    {
        return 0u;
    }
    column->has_form = 1u;
    column->repeat = repeat;
    column->type = type;
    column->descriptor = descriptor;
    column->bytes = bytes;
    column->at = (index > 1LL) ? (cards->columns[index - 2LL].at + cards->columns[index - 2LL].bytes) : 0ULL;
    column->array_type = array_type;
    column->array_bytes = array_bytes;
    return 1u;
}

// TTYPEn: the reserved names of a tile-compressed image's columns, in either case (Sect. 10.1.3)
static unsigned int fits_type_card(const unsigned char *card, long long index, FitsCards *cards)
{
    if ((index < 1LL) || (index > (long long)FITS_COLUMNS_MAX))
    {
        return 1u;
    }
    FitsColumn *const column = &cards->columns[index - 1LL];
    column->name = fits_string_is(card, "COMPRESSED_DATA", 1u)        ? FITS_COLUMN_COMPRESSED
                   : fits_string_is(card, "GZIP_COMPRESSED_DATA", 1u) ? FITS_COLUMN_GZIP
                   : fits_string_is(card, "UNCOMPRESSED_DATA", 1u)    ? FITS_COLUMN_UNCOMPRESSED
                   : fits_string_is(card, "ZSCALE", 1u)               ? FITS_COLUMN_SCALE
                   : fits_string_is(card, "ZZERO", 1u)                ? FITS_COLUMN_ZERO
                   : fits_string_is(card, "ZBLANK", 1u)               ? FITS_COLUMN_BLANK
                   : fits_string_is(card, "NULL_PIXEL_MASK", 1u)      ? FITS_COLUMN_MASK
                                                                      : FITS_COLUMN_OTHER;
    return 1u;
}

// ZCMPTYPE (Table 36). cfitsio wrote RICE_ONE for RICE_1 in early files, and reads it still
static unsigned int fits_codec_card(const unsigned char *card, FitsCards *cards)
{
    cards->codec = (fits_string_is(card, "RICE_1", 1u) || fits_string_is(card, "RICE_ONE", 1u)) ? FITS_CODEC_RICE
                   : fits_string_is(card, "GZIP_1", 1u)                                           ? FITS_CODEC_GZIP
                   : fits_string_is(card, "GZIP_2", 1u)      ? FITS_CODEC_GZIP_SHUFFLED
                   : fits_string_is(card, "PLIO_1", 1u)      ? FITS_CODEC_PLIO
                   : fits_string_is(card, "HCOMPRESS_1", 1u) ? FITS_CODEC_HCOMPRESS
                   : fits_string_is(card, "NOCOMPRESS", 1u)  ? FITS_CODEC_UNCOMPRESSED
                                                             : FITS_CODEC_OTHER;
    return 1u;
}

// One card after the first: 1 to go on, 2 at END, 0 where the header breaks the standard
static unsigned int fits_card(const unsigned char *card, FitsCards *cards)
{
    long long index = 0LL;
    if (fits_named(card, "END"))
    {
        return 2u;
    }
    if (!fits_valued(card))
    {
        return 1u;
    }
    if (fits_named(card, "BITPIX"))
    {
        cards->has_bitpix = fits_integer(card, &cards->bitpix);
        const long long bits = cards->bitpix;
        return ((cards->has_bitpix != 0u) && ((bits == 8LL) || (bits == 16LL) || (bits == 32LL) || (bits == 64LL) ||
                                              (bits == -32LL) || (bits == -64LL)))
                   ? 1u
                   : 0u;
    }
    if (fits_named(card, "NAXIS"))
    {
        cards->has_naxis = fits_integer(card, &cards->naxis);
        return ((cards->has_naxis != 0u) && (cards->naxis >= 0LL) && (cards->naxis <= FITS_AXES_MAX)) ? 1u : 0u;
    }
    if (fits_indexed(card, "NAXIS", &index))
    {
        return fits_axis_card(card, index, cards);
    }
    if (fits_named(card, "PCOUNT"))
    {
        cards->has_pcount = fits_integer(card, &cards->pcount);
        return ((cards->has_pcount != 0u) && (cards->pcount >= 0LL)) ? 1u : 0u;
    }
    if (fits_named(card, "GCOUNT"))
    {
        cards->has_gcount = fits_integer(card, &cards->gcount);
        return ((cards->has_gcount != 0u) && (cards->gcount >= 0LL)) ? 1u : 0u;
    }
    if (fits_named(card, "GROUPS"))
    {
        return fits_logical(card, &cards->groups);
    }
    // A BZERO or BSCALE that is not an integer marks the unit scaled. Its stored integers go in as they are, with no
    // flip of the sign (fits_element)
    if (fits_named(card, "BZERO"))
    {
        cards->scaled |= fits_whole(card, &cards->zero) ? 0u : 1u;
        return 1u;
    }
    if (fits_named(card, "BSCALE"))
    {
        cards->scaled |= fits_whole(card, &cards->scale) ? 0u : 1u;
        return 1u;
    }
    if (fits_named(card, "TFIELDS"))
    {
        cards->has_tfields = fits_integer(card, &cards->tfields);
        return ((cards->has_tfields != 0u) && (cards->tfields >= 0LL) && (cards->tfields <= 999LL)) ? 1u : 0u;
    }
    if (fits_named(card, "THEAP"))
    {
        cards->has_theap = fits_integer(card, &cards->theap);
        return ((cards->has_theap != 0u) && (cards->theap >= 0LL)) ? 1u : 0u;
    }
    if (fits_indexed(card, "TFORM", &index))
    {
        return fits_form_card(card, index, cards);
    }
    if (fits_indexed(card, "TTYPE", &index))
    {
        return fits_type_card(card, index, cards);
    }
    if (fits_named(card, "ZIMAGE"))
    {
        return fits_logical(card, &cards->zimage);
    }
    if (fits_named(card, "ZBITPIX"))
    {
        cards->has_zbitpix = fits_integer(card, &cards->zbitpix);
        const long long bits = cards->zbitpix;
        return ((cards->has_zbitpix != 0u) && ((bits == 8LL) || (bits == 16LL) || (bits == 32LL) || (bits == 64LL) ||
                                               (bits == -32LL) || (bits == -64LL)))
                   ? 1u
                   : 0u;
    }
    if (fits_named(card, "ZNAXIS"))
    {
        cards->has_znaxis = fits_integer(card, &cards->znaxis);
        return ((cards->has_znaxis != 0u) && (cards->znaxis >= 0LL) && (cards->znaxis <= FITS_AXES_MAX)) ? 1u : 0u;
    }
    if (fits_indexed(card, "ZNAXIS", &index))
    {
        return fits_zaxis_card(card, index, cards);
    }
    if (fits_indexed(card, "ZTILE", &index))
    {
        long long size = 0LL;
        if (!fits_integer(card, &size) || (size < 1LL))
        {
            return 0u;
        }
        if (index <= (long long)ENGINE_ARRAY_RANK)
        {
            cards->ztile[index - 1LL] = (unsigned long long)size;
        }
        else
        {
            cards->ztile_bad = 1u;
        }
        return 1u;
    }
    if (fits_named(card, "ZCMPTYPE"))
    {
        return fits_codec_card(card, cards);
    }
    if (fits_indexed(card, "ZNAME", &index))
    {
        if ((index >= 1LL) && (index <= (long long)FITS_ZVALS))
        {
            cards->zname[index - 1LL] = fits_string_is(card, "BLOCKSIZE", 1u) ? FITS_ZNAME_BLOCKSIZE
                                        : fits_string_is(card, "BYTEPIX", 1u) ? FITS_ZNAME_BYTEPIX
                                        : fits_string_is(card, "SCALE", 1u)   ? FITS_ZNAME_SCALE
                                        : fits_string_is(card, "SMOOTH", 1u)  ? FITS_ZNAME_SMOOTH
                                                                              : FITS_ZNAME_OTHER;
        }
        return 1u;
    }
    if (fits_indexed(card, "ZVAL", &index))
    {
        if ((index >= 1LL) && (index <= (long long)FITS_ZVALS))
        {
            cards->zval_whole[index - 1LL] = fits_whole(card, &cards->zval[index - 1LL]);
        }
        return 1u;
    }
    return 1u;
}

unsigned int fits_fetch(const FitsSource *source, unsigned long long offset, unsigned long long bytes,
                        unsigned char *out)
{
    if ((offset > source->length) || (bytes > (source->length - offset)) ||
        ((unsigned long long)(size_t)bytes != bytes))
    {
        return 0u;
    }
    if (bytes == 0ULL)
    {
        return 1u;
    }
    if (source->memory != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = source->memory + offset, .bytes = (size_t)bytes);
        return 1u;
    }
    const EngineFileRange range = {source->path, offset, bytes, out};
    const long long got = source->tools->read(&range);
    return ((got >= 0LL) && ((unsigned long long)got == bytes)) ? 1u : 0u;
}

// The size of the unit's data from its header (Eq. 1, Eq. 2 and Eq. 4), the fill to the next block apart
static unsigned int fits_data_bytes(const FitsCards *cards, unsigned long long *bytes)
{
    const unsigned int extension = (cards->primary == 0u) ? 1u : 0u;
    if ((cards->has_bitpix == 0u) || (cards->has_naxis == 0u) || (cards->axes_seen != cards->naxis) ||
        (cards->overflow != 0u) || ((extension != 0u) && ((cards->has_pcount == 0u) || (cards->has_gcount == 0u))))
    {
        return 0u;
    }
    // NAXIS 0 means no data follow the header (Sect. 4.4.1)
    if (cards->naxis == 0LL)
    {
        *bytes = 0ULL;
        return 1u;
    }
    // Random groups leave NAXIS1 at 0 and count the rest (Sect. 6). A primary array without groups has no PCOUNT or
    // GCOUNT in its size (Eq. 1), and an extension has both (Eq. 2)
    const unsigned int grouped = ((cards->primary != 0u) && (cards->groups != 0u) && (cards->first_size == 0ULL));
    unsigned long long elements = 0ULL;
    if (!fits_multiply((grouped != 0u) ? 1ULL : cards->first_size, cards->rest, &elements))
    {
        return 0u;
    }
    const unsigned int counted = ((extension != 0u) || (grouped != 0u)) ? 1u : 0u;
    const unsigned long long element_bytes =
        (unsigned long long)((cards->bitpix < 0LL) ? -cards->bitpix : cards->bitpix) / 8ULL;
    const unsigned long long pcount = (counted != 0u) ? (unsigned long long)cards->pcount : 0ULL;
    const unsigned long long gcount = (counted != 0u) ? (unsigned long long)cards->gcount : 1ULL;
    unsigned long long groups_bytes = 0ULL;
    if ((pcount > (FITS_BYTES_LIMIT - elements)) || !fits_multiply(element_bytes, gcount, &groups_bytes) ||
        !fits_multiply(groups_bytes, pcount + elements, bytes))
    {
        return 0u;
    }
    return 1u;
}

// The unit whose header starts at `at`. 0 where no unit starts there: the file ends, or what follows is special
// records (Sect. 3.5) or broken
unsigned int fits_unit(const FitsSource *source, unsigned long long at, FitsUnit *unit)
{
    const unsigned long long length = source->length;
    unsigned char block[FITS_BLOCK];
    FitsCards cards;
    fits_cards_begun(&cards);
    unsigned long long place = at;
    unsigned int state = 1u;
    unsigned int first = 1u;
    while (state == 1u)
    {
        if (!fits_fetch(source, place, FITS_BLOCK, block))
        {
            return 0u;
        }
        for (unsigned int card = 0u; (state == 1u) && (card < FITS_CARDS); card += 1u)
        {
            const unsigned char *const record = block + (card * FITS_CARD);
            if (!fits_card_text(record))
            {
                return 0u;
            }
            state = (first != 0u) ? fits_first_card(record, (at == 0ULL) ? 1u : 0u, &cards) : fits_card(record, &cards);
            first = 0u;
        }
        place += FITS_BLOCK;
    }
    unsigned long long data_bytes = 0ULL;
    if ((state != 2u) || !fits_data_bytes(&cards, &data_bytes) || (data_bytes > (length - place)))
    {
        return 0u;
    }
    const unsigned long long fill = (FITS_BLOCK - (data_bytes % FITS_BLOCK)) % FITS_BLOCK;
    unit->at = at;
    unit->data_at = place;
    unit->data_bytes = data_bytes;
    // A last unit that lacks its fill still reads, and the walk stops at the end of the file
    unit->next_at = (fill > (length - place - data_bytes)) ? length : (place + data_bytes + fill);
    unit->cards = cards;
    return 1u;
}

// The element of the unit as the file stores it, with the bit each element flips. 8-bit FITS integers have no sign,
// the wider ones two's complement, and the floats IEEE 754 (Table 8, Sect. 5.2, 5.3). A BZERO of half the range with
// BSCALE 1 moves a stored integer to the other sign. A flip of its top bit does that exactly (Sect. 4.4.2.5, Table
// 11).
//
// Under any other BZERO or BSCALE the stored integers go in as they are. The file keeps those and the crystal gives
// the file back. A BZERO of 2^63 passes no integer card, and a 64-bit image under it stays two's complement in the
// extent
unsigned int fits_element(const FitsCards *cards, long long bitpix, EngineArrayExtent *extent, unsigned int *flip)
{
    const unsigned int bits = (unsigned int)((bitpix < 0LL) ? -bitpix : bitpix);
    const unsigned int real = (bitpix < 0LL) ? 1u : 0u;
    const long long half = (bits == 8u)    ? -128LL
                           : (bits == 16u) ? 32768LL
                           : (bits == 32u) ? 2147483648LL
                                           : 0LL;
    const unsigned int moved =
        ((real == 0u) && (cards->scaled == 0u) && (cards->scale == 1LL) && (half != 0LL) && (cards->zero == half))
            ? 1u
            : 0u;
    extent->element_bytes = bits / 8u;
    extent->element_type = (real != 0u)                         ? ENGINE_ELEMENT_FLOAT
                           : ((bits == 8u) != (moved != 0u)) ? ENGINE_ELEMENT_UNSIGNED
                                                                : ENGINE_ELEMENT_SIGNED;
    *flip = (moved != 0u) ? 0x80u : 0u;
    return 1u;
}

// the lattice of a unit: its form, its extent, and where its bytes lie in the file
typedef struct
{
    FitsForm form;
    EngineArrayExtent extent;
    unsigned int flip;
    unsigned long long at;
    unsigned long long bytes;
} FitsLattice;

static void fits_two_axes(EngineArrayExtent *extent, unsigned long long rows, unsigned long long columns)
{
    extent->rank = 2u;
    for (unsigned int axis = 0u; axis < ENGINE_ARRAY_RANK; axis += 1u)
    {
        extent->sizes[axis] = 0ULL;
        extent->axes[axis] = '\0';
    }
    extent->sizes[0] = rows;
    extent->sizes[1] = columns;
    extent->axes[0] = 'y';
    extent->axes[1] = 'x';
}

static void fits_byte_element(EngineArrayExtent *extent)
{
    extent->element_bytes = 1u;
    extent->element_type = ENGINE_ELEMENT_UNSIGNED;
}

// The unit as an array: the last FITS axis first, as C order counts them, since NAXIS1 varies fastest (Sect. 3.3.2).
// A plain image gives its NAXISn, and a tile-compressed one its ZNAXISn. Random groups give a row per group, its
// PCOUNT parameters then its elements (Sect. 6).
//
// Any other unit of data gives its rows of bytes, NAXIS1 elements each, and a unit of no data its header. 0 only
// where no form fits: an image of more axes than the engine takes
static unsigned int fits_lattice(const FitsUnit *unit, FitsLattice *lattice)
{
    const FitsCards *const cards = &unit->cards;
    EngineArrayExtent *const extent = &lattice->extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lattice, .bytes = sizeof(*lattice), .val = 0);
    lattice->at = unit->data_at;
    lattice->bytes = unit->data_bytes;
    const unsigned long long element_bytes = (unsigned long long)((cards->bitpix < 0LL) ? -cards->bitpix : cards->bitpix) / 8ULL;
    if (unit->data_bytes == 0ULL)
    {
        lattice->form = FITS_FORM_HEADER;
        lattice->at = unit->at;
        lattice->bytes = unit->data_at - unit->at;
        fits_byte_element(extent);
        fits_two_axes(extent, lattice->bytes / FITS_CARD, FITS_CARD);
        return 1u;
    }
    if (fits_tiled(unit))
    {
        lattice->form = FITS_FORM_TILED;
        unsigned long long image = 0ULL;
        unsigned int sized = fits_tiled_extent(unit, extent, &lattice->flip);
        sized = sized && fits_multiply(1ULL, extent->element_bytes, &image);
        for (unsigned int axis = 0u; sized && (axis < extent->rank); axis += 1u)
        {
            sized = fits_multiply(image, extent->sizes[axis], &image);
        }
        lattice->bytes = image;
        return sized;
    }
    const unsigned int grouped = ((cards->primary != 0u) && (cards->groups != 0u) && (cards->first_size == 0ULL)) ||
                                 ((cards->primary == 0u) && (cards->gcount != 1LL));
    if (grouped != 0u)
    {
        // a group is PCOUNT parameters and then the array, all of BITPIX; an extension of several groups the same
        lattice->form = FITS_FORM_GROUPS;
        unsigned long long elements = 0ULL;
        if (!fits_element(cards, cards->bitpix, extent, &lattice->flip) ||
            !fits_multiply((cards->primary != 0u) ? 1ULL : cards->first_size, cards->rest, &elements))
        {
            return 0u;
        }
        fits_two_axes(extent, (unsigned long long)cards->gcount, (unsigned long long)cards->pcount + elements);
        return 1u;
    }
    if ((cards->image != 0u) && (cards->pcount == 0LL))
    {
        if ((cards->naxis > (long long)ENGINE_ARRAY_RANK) || !fits_element(cards, cards->bitpix, extent, &lattice->flip))
        {
            return 0u;
        }
        lattice->form = FITS_FORM_IMAGE;
        static const char letters[5] = {'\0', 'x', 'y', 'z', 't'};
        extent->rank = (unsigned int)cards->naxis;
        for (unsigned int axis = 0u; axis < ENGINE_ARRAY_RANK; axis += 1u)
        {
            const unsigned int named = extent->rank - axis;
            extent->sizes[axis] = (axis < extent->rank) ? cards->sizes[named - 1u] : 0ULL;
            extent->axes[axis] = ((axis < extent->rank) && (named <= 4u)) ? letters[named] : '\0';
        }
        return 1u;
    }
    // a table's rows: NAXIS1 elements of BITPIX each, the heap of PCOUNT bytes after them (Sect. 7.3.2)
    lattice->form = FITS_FORM_TABLE;
    unsigned long long row_bytes = 0ULL;
    unsigned long long main_bytes = 0ULL;
    if (!fits_multiply(cards->first_size, element_bytes, &row_bytes) || !fits_multiply(row_bytes, cards->rest, &main_bytes) ||
        (main_bytes > unit->data_bytes))
    {
        return 0u;
    }
    lattice->bytes = main_bytes;
    fits_byte_element(extent);
    fits_two_axes(extent, cards->rest, row_bytes);
    return 1u;
}

// The member as a unit's place in the file: decimal digits only
static unsigned int fits_member_place(const char *member, unsigned long long *place)
{
    unsigned long long number = 0ULL;
    unsigned int at = 0u;
    while (fits_digit((unsigned char)member[at]))
    {
        if (number > ((FITS_BYTES_LIMIT - 9ULL) / 10ULL))
        {
            return 0u;
        }
        number = (number * 10ULL) + (unsigned long long)(member[at] - '0');
        at += 1u;
    }
    *place = number;
    return ((at != 0u) && (member[at] == '\0')) ? 1u : 0u;
}

// the order the reader's own choice prefers the forms in: an image first, then data of another shape, then a header
static unsigned int fits_form_rank(FitsForm form)
{
    return ((form == FITS_FORM_IMAGE) || (form == FITS_FORM_TILED)) ? 0u
           : ((form == FITS_FORM_GROUPS) || (form == FITS_FORM_TABLE)) ? 1u
                                                                       : 2u;
}

// The unit at the member's place, or the reader's own choice: the first unit of the most preferred form. The walk
// goes through every unit. Bytes after the last unit that form no unit are special records (Sect. 3.5), which the
// side bytes keep; a first unit that does not read refuses the file
static unsigned int fits_resolve(const FitsSource *source, const char *member, FitsUnit *unit, FitsLattice *lattice,
                                 EngineError *error)
{
    unsigned long long wanted = 0ULL;
    if (!FITS_CHECK((member == NULL) || fits_member_place(member, &wanted), member, error, ENGINE_ERROR_REQUEST))
    {
        return 0u;
    }
    unsigned long long at = 0ULL;
    unsigned int best = 3u;
    for (unsigned long long place = 0ULL; at < source->length; place += 1ULL)
    {
        FitsUnit found;
        FitsLattice candidate;
        const unsigned int walked = fits_unit(source, at, &found);
        if ((walked == 0u) && (place > 0ULL))
        {
            break;
        }
        if (!FITS_CHECK(walked != 0u, &found, error, ENGINE_ERROR_REQUEST))
        {
            return 0u;
        }
        const unsigned int readable = fits_lattice(&found, &candidate);
        if ((member != NULL) && (place == wanted))
        {
            *unit = found;
            *lattice = candidate;
            return FITS_CHECK(readable != 0u, &found, error, ENGINE_ERROR_REQUEST) ? 1u : 0u;
        }
        if ((member == NULL) && (readable != 0u) && (fits_form_rank(candidate.form) < best))
        {
            best = fits_form_rank(candidate.form);
            *unit = found;
            *lattice = candidate;
        }
        at = found.next_at;
    }
    if ((member == NULL) && (best < 3u))
    {
        return 1u;
    }
    // no unit at the member's place, or no unit at all
    (void)FITS_CHECK(0, &at, error, ENGINE_ERROR_REQUEST);
    return 0u;
}

static unsigned int fits_file_source(const char *path, const EngineIngestTools *tools, FitsSource *source,
                                     EngineError *error)
{
    if (!FITS_CHECK((path != NULL) && (tools != NULL) && (tools->read != NULL) && (tools->size != NULL), tools, error,
                    ENGINE_ERROR_REQUEST))
    {
        return 0u;
    }
    const long long size = tools->size(path);
    if (!FITS_CHECK(size >= 0LL, path, error, ENGINE_ERROR_REQUEST))
    {
        return 0u;
    }
    source->tools = tools;
    source->path = path;
    source->memory = NULL;
    source->length = (unsigned long long)size;
    return 1u;
}

static unsigned int fits_same_extent(const EngineArrayExtent *found, const EngineArrayExtent *given)
{
    unsigned int same = (found->rank == given->rank) && (found->element_bytes == given->element_bytes) &&
                        (found->element_type == given->element_type);
    for (unsigned int axis = 0u; (same != 0u) && (axis < found->rank); axis += 1u)
    {
        same = (found->sizes[axis] == given->sizes[axis]) && (found->axes[axis] == given->axes[axis]);
    }
    return same;
}

// FITS stores the most significant byte first (Sect. 3.3.2), and the engine takes the least significant first. The
// top bit of the element flips where BZERO moves it by half its range. `to_file` 1 turns elements into the file's
// words, and 0 the file's words into elements. The flip sits on the most significant byte: the last byte of an
// element and the first of a file word
void fits_turn(unsigned char *bytes, unsigned long long total, unsigned int element_bytes, unsigned int flip,
               unsigned int to_file)
{
    if (element_bytes == 1u)
    {
        for (unsigned long long at = 0ULL; (flip != 0u) && (at < total); at += 1ULL)
        {
            bytes[at] = (unsigned char)(bytes[at] ^ flip);
        }
        return;
    }
    const unsigned int top = (to_file != 0u) ? (element_bytes - 1u) : 0u;
    for (unsigned long long at = 0ULL; at < total; at += element_bytes)
    {
        unsigned char *const element = bytes + at;
        element[top] = (unsigned char)(element[top] ^ flip);
        for (unsigned int low = 0u; low < (element_bytes / 2u); low += 1u)
        {
            const unsigned int high = element_bytes - 1u - low;
            const unsigned char kept = element[low];
            element[low] = element[high];
            element[high] = kept;
        }
    }
}

void fits_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
}

unsigned int fits_side_taken(const FitsSource *source, unsigned long long bytes, unsigned long long leaves,
                             EngineSideBytes *side, EngineError *error)
{
    const char *name = source->path;
    for (const char *at = source->path; *at != '\0'; at += 1)
    {
        name = ((*at == '/') || (*at == '\\')) ? (at + 1) : name;
    }
    unsigned long long name_length = 0ULL;
    while (name[name_length] != '\0')
    {
        name_length += 1ULL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
    const size_t words = (size_t)leaves + 1u;
    side->pixel_at = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                 platform_place_g_program_owner, 0);
    side->pixel_stored = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner, 0);
    side->byte_start = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner, 0);
    side->bytes = (unsigned char *)(((unsigned long long)(size_t)bytes == bytes)
                                        ? platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner, 0)
                                        : NULL);
    side->name_start = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner, 0);
    side->names = (char *)platform_cell_taken((size_t)name_length + 1u, platform_place_g_program_owner, 0);
    side->member_crc = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner, 0);
    side->member_bytes = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner, 0);
    if (!FITS_CHECK((leaves != 0ULL) && (side->pixel_at != NULL) && (side->pixel_stored != NULL) &&
                        (side->byte_start != NULL) && (side->bytes != NULL) && (side->name_start != NULL) &&
                        (side->names != NULL) && (side->member_crc != NULL) && (side->member_bytes != NULL),
                    side, error, ENGINE_ERROR_RESOURCE))
    {
        fits_side_release(side);
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->names, .src = name, .bytes = (size_t)name_length);
    for (unsigned long long leaf = 1ULL; leaf <= leaves; leaf += 1ULL)
    {
        side->name_start[leaf] = name_length;
    }
    for (unsigned long long leaf = 0ULL; leaf < leaves; leaf += 1ULL)
    {
        side->member_bytes[leaf] = source->length;
    }
    side->byte_start[leaves] = bytes;
    side->leaves = leaves;
    return 1u;
}

// One unit of the lattice, and the leaf of the construction set that rebuilds it. A tile-compressed unit keeps a
// byte per tile, `rows` of them. It gives back the holes its coder fills, and a plain unit the run of its lattice.
// `kinds_at` and `holes_at` place the leaf's record and holes in the stack's cells
typedef struct
{
    FitsUnit unit;
    FitsLattice lattice;
    unsigned long long rows;
    unsigned long long kinds_at;
    unsigned long long holes_at;
    unsigned long long holes;
} FitsLeaf;

// The units that make the lattice, in file order. Image units of one shape, element and flip stack along t, a leaf
// each. The tower takes one x y z and a lattice per t. Any other form stands alone. `unit_rows` is how many rows
// of the stacked first axis each leaf gives, and `row_bytes` the bytes of one such row
typedef struct
{
    FitsLeaf *leaves;
    unsigned long long count;
    EngineArrayExtent extent;
    unsigned int flip;
    unsigned long long unit_rows;
    unsigned long long row_bytes;
} FitsStack;

static void fits_stack_release(FitsStack *stack)
{
    platform_cell_released(stack->leaves, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stack, .bytes = sizeof(*stack), .val = 0);
}

// 1 where the unit is an image, plain or tiled, of the chosen lattice's shape, element and flip: one that stacks
static unsigned int fits_stacks(const FitsLattice *candidate, const FitsLattice *chosen)
{
    return (((candidate->form == FITS_FORM_IMAGE) || (candidate->form == FITS_FORM_TILED)) &&
            (candidate->flip == chosen->flip) && fits_same_extent(&candidate->extent, &chosen->extent))
               ? 1u
               : 0u;
}

// The units that stack with the chosen lattice, counted, and into `leaves` where that is not NULL. The walk ends as
// fits_resolve's does: at the end of the file, or at bytes after the first unit that form no unit
static unsigned long long fits_stack_walked(const FitsSource *source, const FitsLattice *chosen, FitsLeaf *leaves)
{
    unsigned long long at = 0ULL;
    unsigned long long count = 0ULL;
    for (unsigned long long place = 0ULL; at < source->length; place += 1ULL)
    {
        FitsUnit found;
        FitsLattice candidate;
        if (!fits_unit(source, at, &found))
        {
            break;
        }
        if (fits_lattice(&found, &candidate) && fits_stacks(&candidate, chosen))
        {
            if (leaves != NULL)
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &leaves[count], .bytes = sizeof(leaves[count]), .val = 0);
                leaves[count].unit = found;
                leaves[count].lattice = candidate;
            }
            count += 1ULL;
        }
        at = found.next_at;
    }
    return count;
}

// The stack of the member's unit, or of the reader's own choice with every image unit that stacks with it. The
// stacked extent puts the leaves on a t axis before the unit's axes. A unit of four axes already has a t, and the
// leaves multiply it
static unsigned int fits_stack_taken(const FitsSource *source, const char *member, FitsStack *stack,
                                     EngineError *error)
{
    FitsUnit chosen;
    FitsLattice lattice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stack, .bytes = sizeof(*stack), .val = 0);
    if (!fits_resolve(source, member, &chosen, &lattice, error))
    {
        return 0u;
    }
    const unsigned int stacked =
        ((member == NULL) && ((lattice.form == FITS_FORM_IMAGE) || (lattice.form == FITS_FORM_TILED))) ? 1u : 0u;
    const unsigned long long count = (stacked != 0u) ? fits_stack_walked(source, &lattice, NULL) : 1ULL;
    stack->leaves = (FitsLeaf *)platform_cell_taken((count * sizeof(FitsLeaf)) + 1ULL, platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY);
    if (!FITS_CHECK((count != 0ULL) && (stack->leaves != NULL), stack, error, ENGINE_ERROR_RESOURCE))
    {
        fits_stack_release(stack);
        return 0u;
    }
    if (stacked != 0u)
    {
        if (!FITS_CHECK(fits_stack_walked(source, &lattice, stack->leaves) == count, stack, error, ENGINE_ERROR_LOGIC))
        {
            fits_stack_release(stack);
            return 0u;
        }
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = stack->leaves, .bytes = sizeof(FitsLeaf), .val = 0);
        stack->leaves[0].unit = chosen;
        stack->leaves[0].lattice = lattice;
    }
    stack->count = count;
    stack->flip = lattice.flip;
    stack->extent = lattice.extent;
    stack->unit_rows = lattice.extent.sizes[0];
    if ((count > 1ULL) && (lattice.extent.rank < ENGINE_ARRAY_RANK))
    {
        for (unsigned int axis = lattice.extent.rank; axis > 0u; axis -= 1u)
        {
            stack->extent.sizes[axis] = lattice.extent.sizes[axis - 1u];
            stack->extent.axes[axis] = lattice.extent.axes[axis - 1u];
        }
        stack->extent.sizes[0] = count;
        stack->extent.axes[0] = 't';
        stack->extent.rank = lattice.extent.rank + 1u;
        stack->unit_rows = 1ULL;
    }
    else if (count > 1ULL)
    {
        if (!FITS_CHECK(fits_multiply(lattice.extent.sizes[0], count, &stack->extent.sizes[0]), stack, error,
                        ENGINE_ERROR_REQUEST))
        {
            fits_stack_release(stack);
            return 0u;
        }
    }
    unsigned int ok = (stack->unit_rows != 0ULL) && ((lattice.bytes % stack->unit_rows) == 0ULL);
    stack->row_bytes = ok ? (lattice.bytes / stack->unit_rows) : 0ULL;
    for (unsigned long long leaf = 0ULL; ok && (leaf < count); leaf += 1ULL)
    {
        FitsLeaf *const one = &stack->leaves[leaf];
        one->rows = (one->lattice.form == FITS_FORM_TILED) ? fits_tiled_rows(&one->unit) : 0ULL;
        ok = (one->lattice.bytes == lattice.bytes) && ((one->lattice.form != FITS_FORM_TILED) || (one->rows != 0ULL));
    }
    if (!FITS_CHECK(ok, stack, error, ENGINE_ERROR_LOGIC))
    {
        fits_stack_release(stack);
        return 0u;
    }
    return 1u;
}
long fits_describe(const EngineDescribeRequest *request)
{
    if ((request == NULL) || (request->error == NULL) || (request->extent == NULL))
    {
        return -1L;
    }
    FitsSource source;
    FitsStack stack;
    if (!fits_file_source(request->path, request->tools, &source, request->error) ||
        !fits_stack_taken(&source, request->member, &stack, request->error))
    {
        return -1L;
    }
    *request->extent = stack.extent;
    fits_stack_release(&stack);
    return 0L;
}

// The side bytes of a whole read: the file less every region the lattice gives back. The regions are the plain
// leaves' runs and the tiled leaves' holes, in file order. The first leaf opens with its tile record and carries that
// file; each other leaf carries its record alone. The file's CRC-32 runs over its bytes in order. A plain leaf's run
// comes from `out` before the turn, and a hole from the file again
static unsigned int fits_side_built(const FitsSource *source, const FitsStack *stack, const unsigned char *kinds,
                                    unsigned long long records, const FitsRegion *regions, const unsigned char *out,
                                    EngineSideBytes *side, EngineError *error)
{
    unsigned long long removed = 0ULL;
    unsigned long long largest = 0ULL;
    unsigned long long end = 0ULL;
    unsigned int ok = 1u;
    for (unsigned long long leaf = 0ULL; ok && (leaf < stack->count); leaf += 1ULL)
    {
        const FitsLeaf *const one = &stack->leaves[leaf];
        for (unsigned long long hole = 0ULL; ok && (hole < one->holes); hole += 1ULL)
        {
            const FitsRegion *const region = &regions[one->holes_at + hole];
            // every region lies in the file, after the one before it
            ok = (region->offset >= end) && (region->offset <= source->length) &&
                 (region->bytes <= (source->length - region->offset));
            end = region->offset + region->bytes;
            removed += region->bytes;
            largest = ((one->rows != 0ULL) && (region->bytes > largest)) ? region->bytes : largest;
        }
    }
    if (!FITS_CHECK(ok, regions, error, ENGINE_ERROR_LOGIC) ||
        !fits_side_taken(source, records + (source->length - removed), stack->count, side, error))
    {
        return 0u;
    }
    unsigned char *const scratch = (largest != 0ULL) ? (unsigned char *)platform_cell_taken(
                                                           largest + 1ULL, platform_place_g_program_owner,
                                                           PLATFORM_TIER_TEMPORARY)
                                                     : NULL;
    ok = FITS_CHECK((largest == 0ULL) || (scratch != NULL), &scratch, error, ENGINE_ERROR_RESOURCE);
    unsigned char *const bytes = side->bytes;
    unsigned long long written = 0ULL;
    unsigned long long crc = 0ULL;
    unsigned long long cursor = 0ULL;
    // the first leaf's record leads, then the file less the regions
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = kinds + stack->leaves[0].kinds_at,
               .bytes = (size_t)stack->leaves[0].rows);
    written += stack->leaves[0].rows;
    for (unsigned long long leaf = 0ULL; ok && (leaf < stack->count); leaf += 1ULL)
    {
        const FitsLeaf *const one = &stack->leaves[leaf];
        for (unsigned long long hole = 0ULL; ok && (hole < one->holes); hole += 1ULL)
        {
            const FitsRegion *const region = &regions[one->holes_at + hole];
            const unsigned long long gap = region->offset - cursor;
            ok = FITS_CHECK(fits_fetch(source, cursor, gap, bytes + written), side, error, ENGINE_ERROR_RESOURCE);
            crc = zip_crc32_continue(crc, bytes + written, gap);
            written += gap;
            if (one->rows == 0ULL)
            {
                // the plain leaf's run is the slice of `out` before its turn: the file's own words
                crc = zip_crc32_continue(crc, out + (leaf * stack->unit_rows * stack->row_bytes), region->bytes);
            }
            else
            {
                ok = ok && FITS_CHECK(fits_fetch(source, region->offset, region->bytes, scratch), side, error,
                                      ENGINE_ERROR_RESOURCE);
                crc = zip_crc32_continue(crc, scratch, region->bytes);
            }
            cursor = region->offset + region->bytes;
        }
    }
    const unsigned long long rest = source->length - cursor;
    ok = ok && FITS_CHECK(fits_fetch(source, cursor, rest, bytes + written), side, error, ENGINE_ERROR_RESOURCE);
    crc = zip_crc32_continue(crc, bytes + written, rest);
    written += rest;
    side->byte_start[1] = written;
    for (unsigned long long leaf = 1ULL; leaf < stack->count; leaf += 1ULL)
    {
        const FitsLeaf *const one = &stack->leaves[leaf];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + written, .src = kinds + one->kinds_at,
                   .bytes = (size_t)one->rows);
        written += one->rows;
        side->byte_start[leaf + 1ULL] = written;
    }
    ok = ok && FITS_CHECK(written == (records + (source->length - removed)), side, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long leaf = 0ULL; leaf < stack->count; leaf += 1ULL)
    {
        const FitsLeaf *const one = &stack->leaves[leaf];
        side->pixel_at[leaf] = (one->rows != 0ULL) ? one->unit.data_at : one->lattice.at;
        // the count plus one marks a tiled leaf, whose record leads its bytes; 0 marks a plain one
        side->pixel_stored[leaf] = (one->rows != 0ULL) ? (one->rows + 1ULL) : 0ULL;
        side->member_crc[leaf] = crc;
    }
    platform_cell_released(scratch, platform_place_g_program_owner);
    if (!ok)
    {
        fits_side_release(side);
    }
    return ok;
}

long long fits_read(const EngineArrayRead *request)
{
    if ((request == NULL) || (request->error == NULL) || (request->extent == NULL))
    {
        return -1LL;
    }
    EngineError *const error = request->error;
    FitsSource source;
    FitsStack stack;
    if (!fits_file_source(request->path, request->tools, &source, error) ||
        !fits_stack_taken(&source, request->member, &stack, error))
    {
        return -1LL;
    }
    const unsigned long long rows = stack.extent.sizes[0];
    const unsigned int agrees = fits_same_extent(&stack.extent, request->extent) && (request->first <= request->end) &&
                                (request->end <= rows);
    const unsigned long long count = (agrees != 0u) ? (request->end - request->first) : 0ULL;
    unsigned long long wanted = 0ULL;
    // the side bytes hold the file less the whole lattice. A read that takes them thus takes the whole lattice
    const unsigned int whole = (request->first == 0ULL) && (request->end == rows);
    if (!FITS_CHECK((agrees != 0u) && fits_multiply(count, stack.row_bytes, &wanted) &&
                        (wanted <= request->out_capacity) && ((request->side == NULL) || (whole != 0u)),
                    request, error, ENGINE_ERROR_REQUEST))
    {
        fits_stack_release(&stack);
        return -1LL;
    }
    // the record of the tiled leaves and the regions of every leaf, for the side bytes
    unsigned long long records = 0ULL;
    unsigned long long region_count = 0ULL;
    for (unsigned long long leaf = 0ULL; leaf < stack.count; leaf += 1ULL)
    {
        FitsLeaf *const one = &stack.leaves[leaf];
        one->kinds_at = records;
        one->holes_at = region_count;
        records += one->rows;
        region_count += (one->rows != 0ULL) ? one->rows : 1ULL;
    }
    unsigned char *kinds = NULL;
    FitsRegion *regions = NULL;
    unsigned int ok = 1u;
    if (request->side != NULL)
    {
        kinds = (unsigned char *)platform_cell_taken(records + 1ULL, platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY);
        regions = (FitsRegion *)platform_cell_taken((region_count * sizeof(FitsRegion)) + 1ULL,
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = FITS_CHECK((kinds != NULL) && (regions != NULL), &kinds, error, ENGINE_ERROR_RESOURCE);
    }
    unsigned char *const out = request->out;
    const unsigned long long unit_bytes = stack.unit_rows * stack.row_bytes;
    for (unsigned long long leaf = 0ULL; ok && (leaf < stack.count); leaf += 1ULL)
    {
        FitsLeaf *const one = &stack.leaves[leaf];
        const unsigned long long leaf_first = leaf * stack.unit_rows;
        const unsigned long long low = (request->first > leaf_first) ? request->first : leaf_first;
        const unsigned long long high =
            (request->end < (leaf_first + stack.unit_rows)) ? request->end : (leaf_first + stack.unit_rows);
        if (low >= high)
        {
            continue;
        }
        unsigned char *const slice = out + ((low - request->first) * stack.row_bytes);
        const unsigned long long slice_bytes = (high - low) * stack.row_bytes;
        if (one->rows == 0ULL)
        {
            // the run of the file; the turn to the engine's words comes after the side bytes take its CRC-32
            ok = FITS_CHECK(fits_fetch(&source, one->lattice.at + ((low - leaf_first) * stack.row_bytes), slice_bytes,
                                       slice),
                            slice, error, ENGINE_ERROR_RESOURCE);
            if (regions != NULL)
            {
                regions[one->holes_at].offset = one->lattice.at;
                regions[one->holes_at].bytes = one->lattice.bytes;
                one->holes = 1ULL;
            }
            continue;
        }
        // the tiles give the whole unit; a read of some of its rows takes them from it
        const unsigned int all = ((low == leaf_first) && (high == (leaf_first + stack.unit_rows))) ? 1u : 0u;
        unsigned char *const image =
            (all != 0u) ? slice
                        : (unsigned char *)platform_cell_taken(unit_bytes + 1ULL, platform_place_g_program_owner,
                                                               PLATFORM_TIER_TEMPORARY);
        ok = FITS_CHECK(image != NULL, &image, error, ENGINE_ERROR_RESOURCE);
        const long long got = ok ? fits_tiled_decoded(&source, &one->unit, &one->lattice.extent, one->lattice.flip,
                                                      image, unit_bytes, (kinds != NULL) ? (kinds + one->kinds_at) : NULL,
                                                      (regions != NULL) ? (regions + one->holes_at) : NULL, &one->holes,
                                                      error)
                                 : -1LL;
        ok = ok && (got == (long long)unit_bytes);
        if (all == 0u)
        {
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slice, .src = image + ((low - leaf_first) * stack.row_bytes),
                           .bytes = (size_t)slice_bytes);
            }
            platform_cell_released(image, platform_place_g_program_owner);
        }
    }
    ok = ok && ((request->side == NULL) ||
                fits_side_built(&source, &stack, kinds, records, regions, out, request->side, error));
    // the plain leaves' runs become the engine's words
    for (unsigned long long leaf = 0ULL; ok && (leaf < stack.count); leaf += 1ULL)
    {
        const FitsLeaf *const one = &stack.leaves[leaf];
        const unsigned long long leaf_first = leaf * stack.unit_rows;
        const unsigned long long low = (request->first > leaf_first) ? request->first : leaf_first;
        const unsigned long long high =
            (request->end < (leaf_first + stack.unit_rows)) ? request->end : (leaf_first + stack.unit_rows);
        if ((one->rows == 0ULL) && (low < high))
        {
            fits_turn(out + ((low - request->first) * stack.row_bytes), (high - low) * stack.row_bytes,
                      stack.extent.element_bytes, stack.flip, 0u);
        }
    }
    platform_cell_released(kinds, platform_place_g_program_owner);
    platform_cell_released(regions, platform_place_g_program_owner);
    fits_stack_release(&stack);
    return ok ? (long long)wanted : -1LL;
}

long long fits_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                            unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                            EngineError *error)
{
    if (!FITS_CHECK((side != NULL) && (out != NULL) && (pixels != NULL) && (leaf == 0ULL) && (side->leaves != 0ULL) &&
                        ((pixel_bytes % side->leaves) == 0ULL),
                    side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned long long leaves = side->leaves;
    const unsigned long long slice_bytes = pixel_bytes / leaves;
    const unsigned long long whole = side->member_bytes[0];
    // the first leaf opens with its tile record, and the file less every region follows it
    const unsigned long long first_records = (side->pixel_stored[0] != 0ULL) ? (side->pixel_stored[0] - 1ULL) : 0ULL;
    const unsigned long long first_bytes = side->byte_start[1] - side->byte_start[0];
    if (!FITS_CHECK((first_records <= first_bytes) && (whole <= capacity), side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned char *const literal = side->bytes + side->byte_start[0] + first_records;
    const unsigned long long literal_bytes = first_bytes - first_records;
    const FitsSource rebuilt = {NULL, NULL, out, whole};
    unsigned long long file_at = 0ULL;
    unsigned long long literal_at = 0ULL;
    unsigned long long walk_at = 0ULL;
    unsigned int ok = 1u;
    for (unsigned long long at = 0ULL; ok && (at < leaves); at += 1ULL)
    {
        const unsigned long long target = side->pixel_at[at];
        const unsigned int tiled = (side->pixel_stored[at] != 0ULL) ? 1u : 0u;
        const unsigned long long records = tiled ? (side->pixel_stored[at] - 1ULL) : 0ULL;
        const unsigned long long gap = target - file_at;
        ok = FITS_CHECK((target >= file_at) && (gap <= (literal_bytes - literal_at)) &&
                            (records <= (side->byte_start[at + 1ULL] - side->byte_start[at])),
                        side, error, ENGINE_ERROR_LOGIC);
        if (!ok)
        {
            break;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + file_at, .src = literal + literal_at, .bytes = (size_t)gap);
        file_at += gap;
        literal_at += gap;
        const unsigned char *const slice = pixels + (at * slice_bytes);
        if (tiled == 0u)
        {
            // the run goes in first, since the lattice may be the header the walk below must read
            ok = FITS_CHECK(slice_bytes <= (whole - file_at), side, error, ENGINE_ERROR_LOGIC);
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + file_at, .src = slice, .bytes = (size_t)slice_bytes);
            }
        }
        // The walk of the rebuilt file gives the leaf's unit again. Its lattice must lie where the read found it,
        // with the bytes the read gave, and its form gives the turn back
        FitsUnit unit;
        FitsLattice lattice;
        unsigned int walked = 0u;
        while (ok && (walked == 0u) && (walk_at <= target) && (walk_at < whole) && fits_unit(&rebuilt, walk_at, &unit))
        {
            walked = (fits_lattice(&unit, &lattice) && (lattice.at == target) && (lattice.bytes == slice_bytes) &&
                      ((lattice.form == FITS_FORM_TILED) == (tiled != 0u)))
                         ? 1u
                         : 0u;
            walk_at = unit.next_at;
        }
        ok = ok && FITS_CHECK(walked != 0u, out, error, ENGINE_ERROR_LOGIC);
        if (!ok)
        {
            break;
        }
        if (tiled != 0u)
        {
            ok = fits_tiled_written(side->bytes + side->byte_start[at], &unit, &lattice.extent, lattice.flip, slice,
                                    slice_bytes, out, whole, literal, literal_bytes, &file_at, &literal_at, error);
        }
        else
        {
            fits_turn(out + file_at, slice_bytes, lattice.extent.element_bytes, lattice.flip, 1u);
            file_at += slice_bytes;
        }
    }
    if (!ok)
    {
        return -1LL;
    }
    const unsigned long long rest = whole - file_at;
    if (!FITS_CHECK((literal_at + rest) == literal_bytes, side, error, ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + file_at, .src = literal + literal_at, .bytes = (size_t)rest);
    return (long long)whole;
}

